// Follows desktop/kde/orlok-bridge/contents/code/main.js: the KWin script, run against a made-up KWin 6 and
// KWin 5 with the session bus replaced by a list of what it sent. Run with: node --test desktop/tests/
import test from 'node:test';
import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
import vm from 'node:vm';

const SCRIPT = readFileSync(new URL('../kde/orlok-bridge/contents/code/main.js', import.meta.url), 'utf8');

function signal() {
    const handlers = [];
    return {connect: f => handlers.push(f), fire: (...args) => handlers.forEach(f => f(...args))};
}

let uuid = 0;

function fakeWindow(props) {
    const win = {
        internalId: `{0000-${++uuid}}`,
        pid: 100 + uuid,
        resourceClass: 'org.gnome.Terminal',
        caption: 'Terminal',
        frameGeometry: {x: 10, y: 20, width: 300, height: 200},
        normalWindow: true,
        deleted: false, desktopWindow: false, dock: false, managed: true,
        resizeable: true, minimized: false, fullScreen: false, skipTaskbar: false,
        maximizeMode: 0, transientFor: null, move: false, resize: false,
        frameGeometryChanged: signal(), minimizedChanged: signal(), fullScreenChanged: signal(),
        captionChanged: signal(), moveResizedChanged: signal(),
        interactiveMoveResizeFinished: signal(), clientFinishUserMovedResized: signal(),
        closed: false,
        closeWindow() { this.closed = true; },
        setMaximize(v, h) { this.maximizeMode = (v ? 1 : 0) | (h ? 2 : 0); },
        ...props,
    };
    return win;
}

function fakeKWin({six = true, windows = []} = {}) {
    const screen = {geometry: {x: 0, y: 0, width: 1920, height: 1080}, devicePixelRatio: 1.25, name: 'eDP-1'};
    const sent = [];
    const shortcuts = {};
    let takeReply = '[]';
    const workspace = {
        currentDesktop: 1,
        virtualScreenGeometryChanged: signal(),
        clientArea: (option, s) => (option === 'max'
            ? {x: 0, y: 32, width: 1920, height: 1048}
            : {x: 0, y: 0, width: 1920, height: 1080}),
    };
    if (six) {
        Object.assign(workspace, {
            windowList: () => windows,
            windowAdded: signal(), windowRemoved: signal(), windowActivated: signal(),
            screensChanged: signal(), screens: [screen], screenOrder: [screen], activeWindow: null,
        });
        for (const w of windows) w.output = screen;
    } else {
        Object.assign(workspace, {
            clientList: () => windows,
            clientAdded: signal(), clientRemoved: signal(), clientActivated: signal(),
            numberScreensChanged: signal(), numScreens: 1, activeClient: null,
        });
        for (const w of windows) w.screen = 0;
    }
    const context = {
        workspace,
        KWin: {MaximizeArea: 'max', ScreenArea: 'screen'},
        callDBus: (service, path, iface, method, ...args) => {
            const callback = typeof args[args.length - 1] === 'function' ? args.pop() : null;
            sent.push({service, path, iface, method, args});
            if (method === 'Take' && callback) callback(takeReply);
        },
        registerShortcut: (name, text, keys, callback) => { shortcuts[name] = {keys, callback}; },
    };
    vm.createContext(context);
    vm.runInContext(SCRIPT, context, {filename: 'main.js'});
    return {
        workspace, sent, shortcuts, screen,
        events: () => sent.filter(s => s.method === 'Event').map(s => JSON.parse(s.args[0])),
        answers: () => sent.filter(s => s.method === 'Answer').map(s => JSON.parse(s.args[0])),
        ring(calls) {
            takeReply = JSON.stringify(calls);
            shortcuts['orlok-bridge-wake'].callback();
            const all = sent.filter(s => s.method === 'Answer');
            return all.length ? JSON.parse(all[all.length - 1].args[0]) : null;
        },
        clear() { sent.length = 0; },
    };
}

for (const six of [true, false]) {
    const kwin = six ? 'KWin 6' : 'KWin 5';

    test(`${kwin}: says it is ready, with a wake shortcut that takes no keys`, () => {
        const k = fakeKWin({six});
        assert.deepEqual(k.events(), [{event: 'ready', version: 1}]);
        assert.equal(k.shortcuts['orlok-bridge-wake'].keys, '');
        assert.ok(k.sent.every(s => s.service === 'dev.orlok.Orlok' && s.path === '/dev/orlok/KWin' && s.iface === 'dev.orlok.Bridge1'));
    });

    test(`${kwin}: lists the windows that were there before it, with their kind and display`, () => {
        const term = fakeWindow();
        const dialog = fakeWindow({normalWindow: false, dialog: true, transientFor: term, resizeable: false});
        const desktop = fakeWindow({normalWindow: false, desktopWindow: true});
        const k = fakeKWin({six, windows: [term, dialog, desktop]});
        const [a] = k.ring([{id: 1, do: 'windows'}]);
        assert.equal(a.ok, true);
        assert.equal(a.windows.length, 2);
        const [t, d] = a.windows;
        assert.deepEqual([t.x, t.y, t.w, t.h, t.display, t.kind, t.app], [10, 20, 300, 200, 0, 'normal', 'org.gnome.Terminal']);
        assert.deepEqual([d.kind, d.parent, d.resizable], ['dialog', t.id, false]);
    });

    test(`${kwin}: lists displays with the part that panels leave free`, () => {
        const k = fakeKWin({six});
        const [a] = k.ring([{id: 1, do: 'displays'}]);
        assert.deepEqual(a.displays[0].work, {x: 0, y: 32, w: 1920, h: 1048});
        assert.deepEqual([a.displays[0].w, a.displays[0].h, a.displays[0].primary], [1920, 1080, true]);
    });

    test(`${kwin}: places a window, leaving maximized and full screen first`, () => {
        const term = fakeWindow({maximizeMode: 3, fullScreen: true});
        const k = fakeKWin({six, windows: [term]});
        const id = k.ring([{id: 1, do: 'windows'}])[0].windows[0].id;
        const [a] = k.ring([{id: 2, do: 'place', window: id, x: 5, y: 6, w: 700, h: 500}]);
        assert.deepEqual(a, {id: 2, ok: true});
        assert.deepEqual({...term.frameGeometry}, {x: 5, y: 6, width: 700, height: 500});
        assert.equal(term.maximizeMode, 0);
        assert.equal(term.fullScreen, false);
    });

    test(`${kwin}: refuses bad rectangles and windows it does not know, and touches nothing`, () => {
        const term = fakeWindow();
        const k = fakeKWin({six, windows: [term]});
        const id = k.ring([{id: 1, do: 'windows'}])[0].windows[0].id;
        const out = k.ring([
            {id: 2, do: 'place', window: id, x: 0, y: 0, w: 0, h: 10},
            {id: 3, do: 'place', window: 999, x: 0, y: 0, w: 10, h: 10},
            {id: 4, do: 'nope'},
            {id: 5, do: 'border', window: id},
        ]);
        assert.deepEqual(out.map(a => a.error), ['bad arguments', 'no such window', 'unknown call', 'unsupported']);
        assert.deepEqual({...term.frameGeometry}, {x: 10, y: 20, width: 300, height: 200});
    });

    test(`${kwin}: hides, shows, focuses and closes`, () => {
        const term = fakeWindow();
        const k = fakeKWin({six, windows: [term]});
        const id = k.ring([{id: 1, do: 'windows'}])[0].windows[0].id;
        k.ring([{id: 2, do: 'hide', window: id}]);
        assert.equal(term.minimized, true);
        k.ring([{id: 3, do: 'focus', window: id}]);
        assert.equal(term.minimized, false);
        assert.equal(six ? k.workspace.activeWindow : k.workspace.activeClient, term);
        k.ring([{id: 4, do: 'close', window: id}]);
        assert.equal(term.closed, true);
    });

    test(`${kwin}: nothing is sent back when Orlok holds nothing`, () => {
        const k = fakeKWin({six});
        k.clear();
        assert.equal(k.ring([]), null);
        assert.deepEqual(k.sent.map(s => s.method), ['Take']);
    });

    test(`${kwin}: tells Orlok of a new window, its moves, a drag that ended, and its closing`, () => {
        const k = fakeKWin({six});
        k.clear();
        const win = fakeWindow({caption: 'Files'});
        if (six) win.output = k.screen; else win.screen = 0;
        (six ? k.workspace.windowAdded : k.workspace.clientAdded).fire(win);
        const [opened] = k.events();
        assert.equal(opened.event, 'opened');
        assert.equal(opened.window.title, 'Files');
        const id = opened.window.id;

        win.frameGeometry = {x: 1, y: 2, width: 3, height: 4};
        win.frameGeometryChanged.fire();
        win.resize = true;
        win.moveResizedChanged.fire();
        win.frameGeometry = {x: 1, y: 2, width: 30, height: 40};
        win.frameGeometryChanged.fire(); // while dragging: not sent
        win.resize = false;
        (six ? win.interactiveMoveResizeFinished : win.clientFinishUserMovedResized).fire(win);
        win.caption = 'Files: Home';
        win.captionChanged.fire();
        (six ? k.workspace.windowActivated : k.workspace.clientActivated).fire(win);
        (six ? k.workspace.windowRemoved : k.workspace.clientRemoved).fire(win);

        assert.deepEqual(k.events().slice(1), [
            {event: 'moved', window: id, x: 1, y: 2, w: 3, h: 4},
            {event: 'grab_end', window: id, op: 'resize', x: 1, y: 2, w: 30, h: 40},
            {event: 'title', window: id, title: 'Files: Home'},
            {event: 'focused', window: id},
            {event: 'closed', window: id},
        ]);
        assert.equal(k.ring([{id: 1, do: 'focus', window: id}])[0].error, 'no such window');
    });

    test(`${kwin}: tells Orlok when the displays change`, () => {
        const k = fakeKWin({six});
        k.clear();
        (six ? k.workspace.screensChanged : k.workspace.numberScreensChanged).fire();
        assert.deepEqual(k.events(), [{event: 'displays'}]);
    });
}
