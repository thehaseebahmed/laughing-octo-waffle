// Orlok's bridge inside GNOME Shell. On Wayland no program may move another one's windows, so this extension
// does it for Orlok: it lists windows and displays, moves, focuses, hides and closes them, draws the border
// around the window with the focus, and tells Orlok when windows open, close, move or get the focus.
//
// It answers on the session bus as dev.orlok.Shell, and only to the program that owns dev.orlok.Orlok. Events
// go to that program alone, so no other program learns window titles from it. With no Orlok it does nothing.
// The protocol is in docs/desktop-bridge.md. For GNOME 45 and later.

import Gio from 'gi://Gio';
import GLib from 'gi://GLib';
import Meta from 'gi://Meta';
import St from 'gi://St';

import * as Config from 'resource:///org/gnome/shell/misc/config.js';
import * as Main from 'resource:///org/gnome/shell/ui/main.js';
import {Extension} from 'resource:///org/gnome/shell/extensions/extension.js';

import {VERSION, answer} from './bridge.js';

const BUS_NAME = 'dev.orlok.Shell';
const OBJECT_PATH = '/dev/orlok/Shell';
const INTERFACE = 'dev.orlok.Bridge1';
const ORLOK = 'dev.orlok.Orlok';

const IFACE_XML = `
<node>
  <interface name="${INTERFACE}">
    <method name="Call">
      <arg type="s" direction="in" name="request"/>
      <arg type="s" direction="out" name="answer"/>
    </method>
    <signal name="Event">
      <arg type="s" name="event"/>
    </signal>
    <property name="Version" type="u" access="read"/>
  </interface>
</node>`;

// Windows that are part of the desktop itself, and never Orlok's to move.
const NOT_LISTED = [Meta.WindowType.DESKTOP, Meta.WindowType.DOCK];

function kindOf(win) {
    const T = Meta.WindowType;
    switch (win.get_window_type()) {
    case T.NORMAL: return 'normal';
    case T.DIALOG:
    case T.MODAL_DIALOG: return 'dialog';
    case T.UTILITY:
    case T.TOOLBAR:
    case T.MENU: return 'utility';
    case T.SPLASHSCREEN: return 'splash';
    case T.DROPDOWN_MENU:
    case T.POPUP_MENU:
    case T.TOOLTIP:
    case T.NOTIFICATION:
    case T.COMBO:
    case T.DND: return 'popup';
    default: return 'other';
    }
}

// GNOME 49 asks is_maximized(); before it, get_maximized() answered with flags.
function isMaximized(win) {
    if (typeof win.is_maximized === 'function') return win.is_maximized();
    return win.get_maximized() !== 0;
}

function unmaximize(win) {
    if (Meta.MaximizeFlags) win.unmaximize(Meta.MaximizeFlags.BOTH);
    else win.unmaximize();
}

function rectJson(r) {
    return {x: r.x, y: r.y, w: r.width, h: r.height};
}

function isMoveGrab(op) {
    const G = Meta.GrabOp;
    const plain = G.WINDOW_FLAG_UNCONSTRAINED ? op & ~G.WINDOW_FLAG_UNCONSTRAINED : op;
    return plain === G.MOVING || plain === G.KEYBOARD_MOVING;
}

export default class OrlokBridge extends Extension {
    enable() {
        this._orlok = null; // unique bus name of the program that owns dev.orlok.Orlok
        this._signals = []; // [object, handler id]
        this._perWindow = new Map(); // Meta.Window -> [object, handler id][]
        this._opened = new Set(); // windows that Orlok has been told about
        this._grabbed = null; // the window a person is dragging
        this._pendingMoves = new Map(); // Meta.Window -> idle source
        this._displaysPending = 0;
        this._border = null;
        this._bordered = null;

        this._dbus = Gio.DBusExportedObject.wrapJSObject(IFACE_XML, this);
        this._dbus.export(Gio.DBus.session, OBJECT_PATH);
        this._nameId = Gio.bus_own_name_on_connection(Gio.DBus.session, BUS_NAME,
            Gio.BusNameOwnerFlags.NONE, null, null);
        this._watchId = Gio.bus_watch_name_on_connection(Gio.DBus.session, ORLOK,
            Gio.BusNameWatcherFlags.NONE,
            (connection, name, owner) => {
                this._orlok = owner;
                this._emit({event: 'ready', version: VERSION});
            },
            () => {
                this._orlok = null;
                this._setBorder(null, null);
            });

        const display = global.display;
        this._connect(display, 'window-created', (d, win) => this._track(win));
        this._connect(display, 'notify::focus-window', () => this._focusChanged());
        this._connect(display, 'grab-op-begin', (d, win) => { this._grabbed = win; });
        this._connect(display, 'grab-op-end', (d, win, op) => this._grabEnded(win, op));
        this._connect(display, 'restacked', () => this._placeBorder());
        this._connect(display, 'workareas-changed', () => this._displaysChanged());
        this._connect(Main.layoutManager, 'monitors-changed', () => this._displaysChanged());

        for (const actor of global.get_window_actors()) {
            const win = actor.get_meta_window();
            this._track(win);
            this._opened.add(win);
            this._trackActor(win);
        }
    }

    disable() {
        for (const [object, id] of this._signals) object.disconnect(id);
        this._signals = [];
        for (const win of [...this._perWindow.keys()]) this._untrack(win);
        for (const source of this._pendingMoves.values()) GLib.source_remove(source);
        this._pendingMoves.clear();
        if (this._displaysPending) GLib.source_remove(this._displaysPending);
        this._displaysPending = 0;
        this._setBorder(null, null);
        Gio.bus_unwatch_name(this._watchId);
        Gio.bus_unown_name(this._nameId);
        this._dbus.unexport();
        this._dbus = null;
        this._opened.clear();
        this._orlok = null;
        this._grabbed = null;
    }

    // ---- The bus ----

    get Version() {
        return VERSION;
    }

    CallAsync(params, invocation) {
        if (!this._orlok || invocation.get_sender() !== this._orlok) {
            invocation.return_dbus_error('org.freedesktop.DBus.Error.AccessDenied',
                `Only the owner of ${ORLOK} may call this`);
            return;
        }
        const [request] = params;
        invocation.return_value(new GLib.Variant('(s)', [answer(this, request)]));
    }

    _emit(event) {
        if (!this._orlok) return;
        Gio.DBus.session.emit_signal(this._orlok, OBJECT_PATH, INTERFACE, 'Event',
            new GLib.Variant('(s)', [JSON.stringify(event)]));
    }

    // ---- What bridge.js asks of the desktop ----

    get name() {
        return 'gnome';
    }

    get version() {
        return Config.PACKAGE_VERSION;
    }

    _listed(win) {
        return !win.is_override_redirect() && !NOT_LISTED.includes(win.get_window_type());
    }

    windows() {
        return global.get_window_actors()
            .map(actor => actor.get_meta_window())
            .filter(win => this._listed(win))
            .map(win => this._describe(win));
    }

    _describe(win) {
        const parent = win.get_transient_for();
        return {
            id: win.get_id(),
            pid: win.get_pid(),
            app: win.get_wm_class() ?? '',
            title: win.get_title() ?? '',
            ...rectJson(win.get_frame_rect()),
            display: win.get_monitor(),
            kind: kindOf(win),
            parent: parent ? parent.get_id() : null,
            resizable: win.resizeable,
            minimized: win.minimized,
            fullscreen: win.is_fullscreen(),
            maximized: isMaximized(win),
            focused: win.has_focus(),
            skip_taskbar: win.is_skip_taskbar(),
        };
    }

    displays() {
        const display = global.display;
        const primary = display.get_primary_monitor();
        const workspace = global.workspace_manager.get_active_workspace();
        const out = [];
        for (let i = 0; i < display.get_n_monitors(); i++) {
            out.push({
                id: i,
                ...rectJson(display.get_monitor_geometry(i)),
                work: rectJson(workspace.get_work_area_for_monitor(i)),
                scale: display.get_monitor_scale(i),
                primary: i === primary,
            });
        }
        return out;
    }

    find(id) {
        for (const actor of global.get_window_actors()) {
            const win = actor.get_meta_window();
            if (win.get_id() === id && this._listed(win)) return win;
        }
        return null;
    }

    place(win, rect) {
        if (win.is_fullscreen()) win.unmake_fullscreen();
        if (isMaximized(win)) unmaximize(win);
        win.move_resize_frame(true, rect.x, rect.y, rect.w, rect.h);
    }

    focus(win) {
        Main.activateWindow(win);
    }

    close(win) {
        win.delete(global.get_current_time());
    }

    hide(win) {
        const actor = win.get_compositor_private();
        if (actor) Main.wm.skipNextEffect(actor);
        win.minimize();
    }

    show(win) {
        const actor = win.get_compositor_private();
        if (actor) Main.wm.skipNextEffect(actor);
        win.unminimize();
    }

    fullscreen(win, on) {
        if (on) win.make_fullscreen();
        else win.unmake_fullscreen();
    }

    border(win, style) {
        this._setBorder(win, style);
    }

    // ---- Watching windows ----

    _connect(object, signal, handler) {
        this._signals.push([object, object.connect(signal, handler)]);
    }

    _track(win) {
        if (this._perWindow.has(win)) return;
        const ids = [];
        const on = (object, signal, handler) => ids.push([object, object.connect(signal, handler)]);
        on(win, 'unmanaged', () => this._closed(win));
        on(win, 'position-changed', () => this._moved(win));
        on(win, 'size-changed', () => this._moved(win));
        on(win, 'notify::minimized', () => {
            this._send(win, {event: win.minimized ? 'minimized' : 'shown', window: win.get_id()});
            this._placeBorder();
        });
        on(win, 'notify::fullscreen', () => {
            this._send(win, {event: 'fullscreen', window: win.get_id(), on: win.is_fullscreen()});
            this._placeBorder();
        });
        on(win, 'notify::title', () => this._send(win, {event: 'title', window: win.get_id(), title: win.get_title() ?? ''}));
        // On Wayland a window often has no actor yet when it is created. 'shown' comes once it is on screen.
        on(win, 'shown', () => this._open(win));
        const actor = win.get_compositor_private();
        if (actor) on(actor, 'first-frame', () => this._open(win));
        this._perWindow.set(win, ids);
    }

    // What needs the window's actor, which exists by the time the window is on screen.
    _trackActor(win) {
        const ids = this._perWindow.get(win);
        const actor = win.get_compositor_private();
        if (!ids || !actor || ids.actorTracked) return;
        ids.actorTracked = true;
        ids.push([actor, actor.connect('notify::visible', () => this._placeBorder())]);
    }

    _untrack(win) {
        for (const [object, id] of this._perWindow.get(win) ?? []) object.disconnect(id);
        this._perWindow.delete(win);
        const source = this._pendingMoves.get(win);
        if (source) GLib.source_remove(source);
        this._pendingMoves.delete(win);
    }

    // Orlok hears of a window only once it is listed and has drawn itself, so that its place is real.
    _send(win, event) {
        if (this._opened.has(win) && this._listed(win)) this._emit(event);
    }

    _open(win) {
        this._trackActor(win);
        if (this._opened.has(win)) return;
        this._opened.add(win);
        if (this._listed(win)) this._emit({event: 'opened', window: this._describe(win)});
    }

    _closed(win) {
        this._send(win, {event: 'closed', window: win.get_id()});
        this._opened.delete(win);
        this._untrack(win);
        if (this._bordered === win) this._setBorder(null, null);
        if (this._grabbed === win) this._grabbed = null;
    }

    // A move and a resize often come together: one event once GNOME is idle, and none while a person drags.
    _moved(win) {
        if (win === this._bordered) this._placeBorder();
        if (win === this._grabbed || this._pendingMoves.has(win)) return;
        const source = GLib.idle_add(GLib.PRIORITY_DEFAULT_IDLE, () => {
            this._pendingMoves.delete(win);
            this._send(win, {event: 'moved', window: win.get_id(), ...rectJson(win.get_frame_rect())});
            return GLib.SOURCE_REMOVE;
        });
        this._pendingMoves.set(win, source);
    }

    _grabEnded(win, op) {
        this._grabbed = null;
        if (!win) return;
        this._send(win, {
            event: 'grab_end',
            window: win.get_id(),
            op: isMoveGrab(op) ? 'move' : 'resize',
            ...rectJson(win.get_frame_rect()),
        });
    }

    _focusChanged() {
        const win = global.display.focus_window;
        if (win && this._opened.has(win) && this._listed(win)) this._emit({event: 'focused', window: win.get_id()});
        else this._emit({event: 'focused', window: null});
    }

    _displaysChanged() {
        if (this._displaysPending) return;
        this._displaysPending = GLib.idle_add(GLib.PRIORITY_DEFAULT_IDLE, () => {
            this._displaysPending = 0;
            this._emit({event: 'displays'});
            return GLib.SOURCE_REMOVE;
        });
    }

    // ---- The border around the window with the focus ----

    _setBorder(win, style) {
        if (this._border) {
            this._border.destroy();
            this._border = null;
        }
        this._bordered = win;
        if (!win) return;
        this._border = new St.Widget({
            reactive: false,
            can_focus: false,
            track_hover: false,
            style: `border: ${style.width}px solid ${style.color}; border-radius: ${style.radius}px;`,
        });
        this._border.borderWidth = style.width;
        global.window_group.add_child(this._border);
        this._placeBorder();
    }

    _placeBorder() {
        const win = this._bordered;
        const border = this._border;
        if (!win || !border) return;
        const actor = win.get_compositor_private();
        const shown = actor && actor.visible && !win.minimized && !win.is_fullscreen();
        border.visible = Boolean(shown);
        if (!shown) return;
        const r = win.get_frame_rect();
        const w = border.borderWidth;
        border.set_position(r.x - w, r.y - w);
        border.set_size(r.width + 2 * w, r.height + 2 * w);
        if (actor.get_parent() === global.window_group) global.window_group.set_child_above_sibling(border, actor);
    }
}

