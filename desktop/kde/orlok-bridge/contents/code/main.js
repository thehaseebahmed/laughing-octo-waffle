// Orlok's bridge inside KWin. On Wayland no program may move another one's windows, so this script does it
// for Orlok: it lists windows and displays, moves, focuses, hides and closes them, and tells Orlok when windows
// open, close, move or get the focus. For KWin 5.27 and 6.
//
// A KWin script can call out over the session bus but cannot be called. So Orlok, as dev.orlok.Orlok, holds
// its calls, and rings this script with the shortcut "orlok-bridge-wake", which has no keys:
//
//     org.kde.kglobalaccel /component/kwin org.kde.kglobalaccel.Component.invokeShortcut orlok-bridge-wake
//
// The script then asks Orlok for the calls (Take), carries them out and gives the answers back (Answer).
// Nothing runs while nothing happens. The protocol is in docs/desktop-bridge.md, and the calls are checked as
// desktop/gnome/orlok-bridge@orlok.dev/bridge.js checks them, with the same answers.

var VERSION = 1;
var ORLOK = "dev.orlok.Orlok";
var ORLOK_PATH = "/dev/orlok/KWin";
var ORLOK_INTERFACE = "dev.orlok.Bridge1";
var FAR = 1 << 20;

// KWin 6 speaks of windows, KWin 5 of clients.
var SIX = typeof workspace.windowList === "function";

function allWindows() { return SIX ? workspace.windowList() : workspace.clientList(); }
function activeWindow() { return SIX ? workspace.activeWindow : workspace.activeClient; }
function activate(win) { if (SIX) workspace.activeWindow = win; else workspace.activeClient = win; }
function screens() {
    if (SIX) return workspace.screens;
    var out = [];
    for (var i = 0; i < workspace.numScreens; i++) out.push(i);
    return out;
}
function displayOf(win) { return SIX ? screens().indexOf(win.output) : win.screen; }

// ---- Window numbers: KWin's ids are long strings, Orlok's are numbers that live as long as the window ----

var numbers = {}; // internalId -> number
var byNumber = {}; // number -> window
var next = 1;

function numberOf(win) {
    var key = String(win.internalId);
    if (!numbers.hasOwnProperty(key)) {
        numbers[key] = next++;
        byNumber[numbers[key]] = win;
    }
    return numbers[key];
}

function forget(win) {
    var key = String(win.internalId);
    if (!numbers.hasOwnProperty(key)) return;
    delete byNumber[numbers[key]];
    delete numbers[key];
}

function listed(win) {
    return !win.deleted && !win.desktopWindow && !win.dock && win.managed !== false;
}

function kindOf(win) {
    if (win.normalWindow) return "normal";
    if (win.dialog) return "dialog";
    if (win.utility || win.toolbar || win.menu) return "utility";
    if (win.splash) return "splash";
    if (win.dropdownMenu || win.popupMenu || win.tooltip || win.notification || win.criticalNotification
        || win.comboBox || win.dndIcon || win.popupWindow) return "popup";
    return "other";
}

function rectJson(r) {
    return {x: Math.round(r.x), y: Math.round(r.y), w: Math.round(r.width), h: Math.round(r.height)};
}

function isMaximized(win) {
    return typeof win.maximizeMode === "number" ? win.maximizeMode !== 0 : false;
}

function describe(win) {
    var parent = win.transientFor;
    var r = rectJson(win.frameGeometry);
    return {
        id: numberOf(win),
        pid: win.pid,
        app: String(win.resourceClass || ""),
        title: String(win.caption || ""),
        x: r.x, y: r.y, w: r.w, h: r.h,
        display: displayOf(win),
        kind: kindOf(win),
        parent: parent && listed(parent) ? numberOf(parent) : null,
        resizable: Boolean(win.resizeable),
        minimized: Boolean(win.minimized),
        fullscreen: Boolean(win.fullScreen),
        maximized: isMaximized(win),
        focused: win === activeWindow(),
        skip_taskbar: Boolean(win.skipTaskbar)
    };
}

function displays() {
    var all = screens();
    var primary = SIX && workspace.screenOrder && workspace.screenOrder.length ? workspace.screenOrder[0] : all[0];
    var out = [];
    for (var i = 0; i < all.length; i++) {
        var screen = all[i];
        var whole = SIX ? screen.geometry : workspace.clientArea(KWin.ScreenArea, screen, workspace.currentDesktop);
        var work = workspace.clientArea(KWin.MaximizeArea, screen, workspace.currentDesktop);
        var w = rectJson(whole);
        out.push({
            id: i,
            x: w.x, y: w.y, w: w.w, h: w.h,
            work: rectJson(work),
            scale: SIX ? screen.devicePixelRatio : 1,
            primary: screen === primary
        });
    }
    return out;
}

// ---- The calls ----

function isWhole(n) { return typeof n === "number" && n % 1 === 0 && Math.abs(n) <= FAR; }
function isId(n) { return typeof n === "number" && n % 1 === 0 && n >= 0; }

function find(id) {
    var win = byNumber[id];
    return win && listed(win) ? win : null;
}

function place(win, call) {
    var r = [call.x, call.y, call.w, call.h];
    for (var i = 0; i < 4; i++) if (!isWhole(r[i])) return {error: "bad arguments"};
    if (call.w <= 0 || call.h <= 0) return {error: "bad arguments"};
    if (win.fullScreen) win.fullScreen = false;
    if (isMaximized(win)) win.setMaximize(false, false);
    win.frameGeometry = {x: call.x, y: call.y, width: call.w, height: call.h};
    return {};
}

var CALLS = {
    hello: {run: function () {
        return {version: VERSION, desktop: "kde", desktop_version: SIX ? "6" : "5"};
    }},
    windows: {run: function () {
        var out = [];
        var all = allWindows();
        for (var i = 0; i < all.length; i++) if (listed(all[i])) out.push(describe(all[i]));
        return {windows: out};
    }},
    displays: {run: function () { return {displays: displays()}; }},
    place: {window: true, run: function (call, win) { return place(win, call); }},
    focus: {window: true, run: function (call, win) {
        if (win.minimized) win.minimized = false;
        activate(win);
        return {};
    }},
    close: {window: true, run: function (call, win) { win.closeWindow(); return {}; }},
    hide: {window: true, run: function (call, win) { win.minimized = true; return {}; }},
    show: {window: true, run: function (call, win) { win.minimized = false; return {}; }},
    fullscreen: {window: true, run: function (call, win) {
        if (typeof call.on !== "boolean") return {error: "bad arguments"};
        win.fullScreen = call.on;
        return {};
    }},
    // KWin draws the focus itself, in the window's decoration, and a script has nothing to draw with.
    border: {run: function () { return {error: "unsupported"}; }}
};

function answerOne(call) {
    var id = call && isId(call.id) ? call.id : null;
    function done(extra) {
        var out = {id: id, ok: !extra.error};
        if (extra.error) out.error = extra.error;
        else for (var k in extra) if (extra.hasOwnProperty(k)) out[k] = extra[k];
        return out;
    }
    if (!call || typeof call !== "object" || Array.isArray(call)) return done({error: "bad call"});
    var entry = CALLS.hasOwnProperty(call["do"]) ? CALLS[call["do"]] : null;
    if (!entry) return done({error: "unknown call"});
    try {
        var win = null;
        if (entry.window) {
            if (!isId(call.window)) return done({error: "bad arguments"});
            win = find(call.window);
            if (!win) return done({error: "no such window"});
        }
        return done(entry.run(call, win));
    } catch (e) {
        return done({error: "failed: " + (e && e.message ? e.message : e)});
    }
}

function answer(text) {
    var parsed;
    try {
        parsed = JSON.parse(text);
    } catch (e) {
        return JSON.stringify({id: null, ok: false, error: "not JSON"});
    }
    if (Array.isArray(parsed)) return JSON.stringify(parsed.map(answerOne));
    return JSON.stringify(answerOne(parsed));
}

// ---- Talking to Orlok ----

function emit(event) {
    callDBus(ORLOK, ORLOK_PATH, ORLOK_INTERFACE, "Event", JSON.stringify(event));
}

// Orlok rang: take what it holds, do it, and answer. Its answer to Take is a JSON array, maybe empty.
function wake() {
    callDBus(ORLOK, ORLOK_PATH, ORLOK_INTERFACE, "Take", function (calls) {
        if (typeof calls !== "string" || calls === "" || calls === "[]") return;
        callDBus(ORLOK, ORLOK_PATH, ORLOK_INTERFACE, "Answer", answer(calls));
    });
}

// ---- Watching windows ----

var opened = {}; // number -> true, for windows Orlok has been told about

function send(win, event) {
    if (listed(win) && opened[numberOf(win)]) emit(event);
}

function track(win) {
    if (!listed(win)) return;
    var id = numberOf(win);
    win.frameGeometryChanged.connect(function () {
        if (win.move || win.resize) return; // a person is dragging; grab_end says where it ended
        var r = rectJson(win.frameGeometry);
        send(win, {event: "moved", window: id, x: r.x, y: r.y, w: r.w, h: r.h});
    });
    var finished = SIX ? win.interactiveMoveResizeFinished : win.clientFinishUserMovedResized;
    if (finished) {
        finished.connect(function () {
            var r = rectJson(win.frameGeometry);
            send(win, {event: "grab_end", window: id, op: lastOp[id] || "move", x: r.x, y: r.y, w: r.w, h: r.h});
            delete lastOp[id];
        });
    }
    if (win.moveResizedChanged) {
        win.moveResizedChanged.connect(function () {
            if (win.move) lastOp[id] = "move";
            else if (win.resize) lastOp[id] = "resize";
        });
    }
    win.minimizedChanged.connect(function () {
        send(win, {event: win.minimized ? "minimized" : "shown", window: id});
    });
    win.fullScreenChanged.connect(function () {
        send(win, {event: "fullscreen", window: id, on: Boolean(win.fullScreen)});
    });
    win.captionChanged.connect(function () {
        send(win, {event: "title", window: id, title: String(win.caption || "")});
    });
}

var lastOp = {}; // number -> "move" | "resize", while a person drags

function opening(win) {
    if (!listed(win)) return;
    track(win);
    opened[numberOf(win)] = true;
    emit({event: "opened", window: describe(win)});
}

function closing(win) {
    var key = String(win.internalId);
    if (numbers.hasOwnProperty(key)) {
        var id = numbers[key];
        if (opened[id]) emit({event: "closed", window: id});
        delete opened[id];
        delete lastOp[id];
    }
    forget(win);
}

(SIX ? workspace.windowAdded : workspace.clientAdded).connect(opening);
(SIX ? workspace.windowRemoved : workspace.clientRemoved).connect(closing);
(SIX ? workspace.windowActivated : workspace.clientActivated).connect(function (win) {
    emit({event: "focused", window: win && listed(win) && opened[numberOf(win)] ? numberOf(win) : null});
});
if (SIX) workspace.screensChanged.connect(function () { emit({event: "displays"}); });
else workspace.numberScreensChanged.connect(function () { emit({event: "displays"}); });
workspace.virtualScreenGeometryChanged.connect(function () { emit({event: "displays"}); });

var already = allWindows();
for (var i = 0; i < already.length; i++) {
    if (!listed(already[i])) continue;
    track(already[i]);
    opened[numberOf(already[i])] = true;
}

registerShortcut("orlok-bridge-wake", "Orlok: carry out window commands", "", wake);
emit({event: "ready", version: VERSION});
