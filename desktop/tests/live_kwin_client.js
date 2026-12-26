// Plays Orlok's side against the real KWin script in a running KWin: owns dev.orlok.Orlok, serves Take, Answer
// and Event, loads the script, rings it through KDE's shortcut service, opens a GTK window of its own, and
// checks each call and event. Run by desktop/tests/live_kwin.sh. Exits 0 when all pass.
// gjs -m desktop/tests/live_kwin_client.js /path/to/main.js

import Gio from 'gi://Gio';
import GLib from 'gi://GLib';
import System from 'system';

const SCRIPT = System.programArgs[0];
const TITLE = `orlok-live-${GLib.random_int()}`;
const bus = Gio.DBus.session;
const events = [];
const answers = [];
let pending = [];
let failures = 0;
let nextId = 1;

function check(ok, what, detail = '') {
    print(`${ok ? 'ok' : 'FAIL'} - ${what}${!ok && detail ? `: ${detail}` : ''}`);
    if (!ok) failures++;
}

function spin(test, ms = 5000) {
    const until = GLib.get_monotonic_time() + ms * 1000;
    const ctx = GLib.MainContext.default();
    while (GLib.get_monotonic_time() < until) {
        const found = test();
        if (found) return found;
        ctx.iteration(false);
        GLib.usleep(5000);
    }
    return null;
}

const waitFor = (test, ms) => spin(() => events.find(test), ms);

// ---- What Orlok serves to the script ----

const IFACE = `<node><interface name="dev.orlok.Bridge1">
  <method name="Take"><arg type="s" direction="out" name="calls"/></method>
  <method name="Answer"><arg type="s" direction="in" name="answers"/></method>
  <method name="Event"><arg type="s" direction="in" name="event"/></method>
</interface></node>`;

const served = Gio.DBusExportedObject.wrapJSObject(IFACE, {
    Take() {
        const out = JSON.stringify(pending);
        pending = [];
        return out;
    },
    Answer(text) { answers.push(...JSON.parse(text)); },
    Event(text) { events.push(JSON.parse(text)); },
});
served.export(bus, '/dev/orlok/KWin');
let owned = false;
Gio.bus_own_name_on_connection(bus, 'dev.orlok.Orlok', Gio.BusNameOwnerFlags.NONE, () => { owned = true; }, null);
spin(() => owned);

function ring() {
    bus.call_sync('org.kde.kglobalaccel', '/component/kwin', 'org.kde.kglobalaccel.Component', 'invokeShortcut',
        new GLib.Variant('(s)', ['orlok-bridge-wake']), null, Gio.DBusCallFlags.NONE, 5000, null);
}

// Holds the calls, rings the script, and waits for every answer.
function calls(list) {
    const withIds = list.map(c => ({id: nextId++, ...c}));
    pending = withIds;
    ring();
    const ids = withIds.map(c => c.id);
    const got = spin(() => (ids.every(id => answers.some(a => a.id === id)) ? true : null), 5000);
    if (!got) return withIds.map(c => ({id: c.id, ok: false, error: 'no answer'}));
    return ids.map(id => answers.find(a => a.id === id));
}
const call = c => calls([c])[0];

// ---- Load the script ----

const loaded = bus.call_sync('org.kde.KWin', '/Scripting', 'org.kde.kwin.Scripting', 'loadScript',
    new GLib.Variant('(ss)', [SCRIPT, 'orlok-bridge-live']), null, Gio.DBusCallFlags.NONE, 5000, null).deep_unpack()[0];
check(loaded >= 0, 'KWin loads the script', String(loaded));
bus.call_sync('org.kde.KWin', '/Scripting', 'org.kde.kwin.Scripting', 'start', null, null, Gio.DBusCallFlags.NONE, 5000, null);

check(waitFor(e => e.event === 'ready', 8000) !== null, 'the script says it is ready');

const hello = call({do: 'hello'});
check(hello.ok && hello.desktop === 'kde', 'hello, rung through the shortcut service', JSON.stringify(hello));

const shown = call({do: 'displays'});
check(shown.ok && shown.displays.length === 1 && shown.displays[0].w === 1920, 'one display of 1920', JSON.stringify(shown));

const child = Gio.Subprocess.new(['gjs', '-c', `
imports.gi.versions.Gtk = '4.0';
const {Gtk, GLib} = imports.gi;
Gtk.init();
const w = new Gtk.Window({title: '${TITLE}', default_width: 400, default_height: 300});
w.present();
new GLib.MainLoop(null, false).run();
`], Gio.SubprocessFlags.NONE);

let opened = waitFor(e => e.event === 'opened', 15000);
// GTK sets its title a moment after the window appears, so the title may come in a 'title' event.
spin(() => (call({do: 'windows'}).windows || []).find(w => w.title === TITLE), 5000);
const listed = call({do: 'windows'});
const mine = (listed.windows || []).find(w => w.title === TITLE);
check(opened !== null, 'opened arrives for a new window', JSON.stringify(events));
check(Boolean(mine), 'windows lists it with its title', JSON.stringify(listed));
const id = mine ? mine.id : -1;
if (mine) check(mine.kind === 'normal' && mine.resizable, 'it is a normal, resizable window', JSON.stringify(mine));

events.length = 0;
const placed = call({do: 'place', window: id, x: 100, y: 120, w: 640, h: 480});
check(placed.ok, 'place answers ok', JSON.stringify(placed));
const moved = waitFor(e => e.event === 'moved' && e.window === id && e.w === 640 && e.h === 480);
check(moved !== null, 'moved reports the size asked', JSON.stringify(events));
const after = (call({do: 'windows'}).windows || []).find(w => w.id === id);
check(after && after.x === 100 && after.y === 120 && after.w === 640 && after.h === 480,
    'the window is where it was put', JSON.stringify(after));

const batch = calls([
    {do: 'border', window: id},
    {do: 'place', window: 999999, x: 0, y: 0, w: 10, h: 10},
    {do: 'place', window: id, x: 0, y: 0, w: 0, h: 10},
]);
check(batch.map(a => a.error).join() === 'unsupported,no such window,bad arguments', 'a batch answers each call in order', JSON.stringify(batch));

events.length = 0;
check(call({do: 'hide', window: id}).ok, 'hide answers ok');
check(waitFor(e => e.event === 'minimized' && e.window === id) !== null, 'minimized arrives');
check(call({do: 'show', window: id}).ok, 'show answers ok');
check(waitFor(e => e.event === 'shown' && e.window === id) !== null, 'shown arrives');
check(call({do: 'focus', window: id}).ok, 'focus answers ok');

events.length = 0;
check(call({do: 'close', window: id}).ok, 'close answers ok');
check(waitFor(e => e.event === 'closed' && e.window === id, 8000) !== null, 'closed arrives');

const before = answers.length;
pending = [];
ring();
spin(() => false, 500);
check(answers.length === before, 'a ring with nothing held sends nothing back');

child.force_exit();
print(failures ? `${failures} failed` : 'all passed');
System.exit(failures ? 1 : 0);
