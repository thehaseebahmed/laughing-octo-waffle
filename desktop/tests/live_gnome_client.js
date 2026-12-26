// Plays Orlok's side against the real extension in a running GNOME Shell: owns dev.orlok.Orlok, opens a GTK
// window of its own, and checks each call and event. Run by desktop/tests/live_gnome.sh. Exits 0 when all pass.
// gjs -m desktop/tests/live_gnome_client.js

import Gio from 'gi://Gio';
import GLib from 'gi://GLib';

const SHELL = 'dev.orlok.Shell';
const PATH = '/dev/orlok/Shell';
const IFACE = 'dev.orlok.Bridge1';
const TITLE = `orlok-live-${GLib.random_int()}`;

const bus = Gio.DBus.session;
const loop = new GLib.MainLoop(null, false);
const events = [];
let failures = 0;
let nextId = 1;

function check(ok, what, detail = '') {
    print(`${ok ? 'ok' : 'FAIL'} - ${what}${!ok && detail ? `: ${detail}` : ''}`);
    if (!ok) failures++;
}

function call(request) {
    const reply = bus.call_sync(SHELL, PATH, IFACE, 'Call',
        new GLib.Variant('(s)', [JSON.stringify({id: nextId++, ...request})]),
        new GLib.VariantType('(s)'), Gio.DBusCallFlags.NONE, 5000, null);
    return JSON.parse(reply.deep_unpack()[0]);
}

// Lets the main loop run until `test` finds what it waits for among the events, or the time is up.
function waitFor(test, ms = 5000) {
    const until = GLib.get_monotonic_time() + ms * 1000;
    const ctx = GLib.MainContext.default();
    while (GLib.get_monotonic_time() < until) {
        const found = events.find(test);
        if (found) return found;
        ctx.iteration(false);
        GLib.usleep(5000);
    }
    return null;
}

bus.signal_subscribe(SHELL, IFACE, 'Event', PATH, null, Gio.DBusSignalFlags.NONE,
    (c, sender, path, iface, signal, params) => events.push(JSON.parse(params.deep_unpack()[0])));

const ownId = Gio.bus_own_name_on_connection(bus, 'dev.orlok.Orlok', Gio.BusNameOwnerFlags.NONE, null, null);

check(waitFor(e => e.event === 'ready') !== null, 'the extension says it is ready once Orlok owns its name');

const hello = call({do: 'hello'});
check(hello.ok && hello.version === 1 && hello.desktop === 'gnome', 'hello', JSON.stringify(hello));

const shown = call({do: 'displays'});
check(shown.ok && shown.displays.length === 1 && shown.displays[0].w === 1920, 'one display of 1920', JSON.stringify(shown));

// A window of our own, as a separate Wayland client.
const child = Gio.Subprocess.new(['gjs', '-c', `
imports.gi.versions.Gtk = '4.0';
const {Gtk, GLib} = imports.gi;
Gtk.init();
const w = new Gtk.Window({title: '${TITLE}', default_width: 400, default_height: 300});
w.present();
new GLib.MainLoop(null, false).run();
`], Gio.SubprocessFlags.NONE);

const opened = waitFor(e => e.event === 'opened' && e.window.title === TITLE, 15000);
check(opened !== null, 'opened arrives for a new window, with its title',
    `windows now: ${JSON.stringify(call({do: 'windows'}).windows.map(w => w.title))}, events: ${JSON.stringify(events)}`);
const id = opened ? opened.window.id : -1;
if (opened) check(opened.window.kind === 'normal' && opened.window.resizable === true, 'it is a normal, resizable window', JSON.stringify(opened.window));

const listed = call({do: 'windows'});
check(listed.ok && listed.windows.some(w => w.id === id), 'windows lists it');

events.length = 0;
const placed = call({do: 'place', window: id, x: 100, y: 120, w: 640, h: 480});
check(placed.ok, 'place answers ok', JSON.stringify(placed));
const moved = waitFor(e => e.event === 'moved' && e.window === id && e.w === 640 && e.h === 480);
check(moved !== null, 'moved reports the size asked', JSON.stringify(events.filter(e => e.event === 'moved')));
const after = call({do: 'windows'}).windows.find(w => w.id === id);
check(after && after.x === 100 && after.y === 120 && after.w === 640 && after.h === 480,
    'the window is where it was put', JSON.stringify(after));

const batch = JSON.parse(bus.call_sync(SHELL, PATH, IFACE, 'Call', new GLib.Variant('(s)', [JSON.stringify([
    {id: 90, do: 'border', window: id, color: '#e5484d', width: 3, radius: 6},
    {id: 91, do: 'place', window: 999999, x: 0, y: 0, w: 10, h: 10},
    {id: 92, do: 'place', window: id, x: 0, y: 0, w: 0, h: 10},
])]), new GLib.VariantType('(s)'), Gio.DBusCallFlags.NONE, 5000, null).deep_unpack()[0]);
check(batch.map(a => a.ok).join() === 'true,false,false', 'a batch answers each call in order', JSON.stringify(batch));

events.length = 0;
check(call({do: 'hide', window: id}).ok, 'hide answers ok');
check(waitFor(e => e.event === 'minimized' && e.window === id) !== null, 'minimized arrives');
check(call({do: 'show', window: id}).ok, 'show answers ok');
check(waitFor(e => e.event === 'shown' && e.window === id) !== null, 'shown arrives');
check(call({do: 'focus', window: id}).ok, 'focus answers ok');
check(waitFor(e => e.event === 'focused' && e.window === id) !== null, 'focused arrives');
check(call({do: 'border', window: null}).ok, 'the border can be taken away');

// Somebody else on the bus is turned away.
const other = Gio.DBusConnection.new_for_address_sync(
    Gio.dbus_address_get_for_bus_sync(Gio.BusType.SESSION, null),
    Gio.DBusConnectionFlags.AUTHENTICATION_CLIENT | Gio.DBusConnectionFlags.MESSAGE_BUS_CONNECTION, null, null);
let refused = false;
try {
    other.call_sync(SHELL, PATH, IFACE, 'Call', new GLib.Variant('(s)', ['{"id":1,"do":"windows"}']),
        new GLib.VariantType('(s)'), Gio.DBusCallFlags.NONE, 5000, null);
} catch (e) {
    refused = String(e.message).includes('AccessDenied');
}
check(refused, 'a program that is not Orlok is refused');

events.length = 0;
check(call({do: 'close', window: id}).ok, 'close answers ok');
check(waitFor(e => e.event === 'closed' && e.window === id, 8000) !== null, 'closed arrives');

child.force_exit();
Gio.bus_unown_name(ownId);
print(failures ? `${failures} failed` : 'all passed');
void loop;
imports.system.exit(failures ? 1 : 0);
