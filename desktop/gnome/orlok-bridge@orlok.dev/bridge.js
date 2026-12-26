// Orlok's calls to the desktop, checked before anything is moved. Plain JavaScript with no GNOME in it, so
// that desktop/tests/bridge_tests.mjs runs it under Node. extension.js gives it GNOME's windows.
// The protocol is in docs/desktop-bridge.md.

export const VERSION = 1;

// The largest coordinate or size that a call may carry. Anything beyond is a mistake, not a display.
const FAR = 1 << 20;

const isWhole = n => Number.isInteger(n) && Math.abs(n) <= FAR;
const isId = n => Number.isInteger(n) && n >= 0;

function rectOf(call) {
    const {x, y, w, h} = call;
    if (![x, y, w, h].every(isWhole) || w <= 0 || h <= 0) return null;
    return {x, y, w, h};
}

function borderOf(call) {
    const color = call.color ?? '#e5484d';
    const width = call.width ?? 2;
    const radius = call.radius ?? 0;
    if (typeof color !== 'string' || !/^#[0-9a-fA-F]{6}$/.test(color)) return null;
    if (!Number.isInteger(width) || width < 1 || width > 32) return null;
    if (!Number.isInteger(radius) || radius < 0 || radius > 64) return null;
    return {color, width, radius};
}

// Each call by name: what it needs and what it does. `win` is the desktop's own window, already found.
const CALLS = {
    hello: {run: d => ({version: VERSION, desktop: d.name, desktop_version: d.version})},
    windows: {run: d => ({windows: d.windows()})},
    displays: {run: d => ({displays: d.displays()})},
    place: {
        window: true,
        run: (d, call, win) => {
            const rect = rectOf(call);
            if (!rect) return {error: 'bad arguments'};
            d.place(win, rect);
            return {};
        },
    },
    focus: {window: true, run: (d, call, win) => { d.focus(win); return {}; }},
    close: {window: true, run: (d, call, win) => { d.close(win); return {}; }},
    hide: {window: true, run: (d, call, win) => { d.hide(win); return {}; }},
    show: {window: true, run: (d, call, win) => { d.show(win); return {}; }},
    fullscreen: {
        window: true,
        run: (d, call, win) => {
            if (typeof call.on !== 'boolean') return {error: 'bad arguments'};
            d.fullscreen(win, call.on);
            return {};
        },
    },
    border: {
        run: (d, call) => {
            if (call.window === null || call.window === undefined) { d.border(null, null); return {}; }
            if (!isId(call.window)) return {error: 'bad arguments'};
            const win = d.find(call.window);
            if (!win) return {error: 'no such window'};
            const style = borderOf(call);
            if (!style) return {error: 'bad arguments'};
            d.border(win, style);
            return {};
        },
    },
};

// One call in, one answer out. Never throws: a desktop that fails says so in the answer.
export function answerOne(desktop, call) {
    const id = call && isId(call.id) ? call.id : null;
    const done = extra => extra.error
        ? {id, ok: false, error: extra.error}
        : {id, ok: true, ...extra};
    if (!call || typeof call !== 'object' || Array.isArray(call)) return done({error: 'bad call'});
    const entry = Object.prototype.hasOwnProperty.call(CALLS, call.do) ? CALLS[call.do] : null;
    if (!entry) return done({error: 'unknown call'});
    try {
        let win = null;
        if (entry.window) {
            if (!isId(call.window)) return done({error: 'bad arguments'});
            win = desktop.find(call.window);
            if (!win) return done({error: 'no such window'});
        }
        return done(entry.run(desktop, call, win));
    } catch (e) {
        return done({error: `failed: ${e && e.message ? e.message : e}`});
    }
}

// A JSON call, or an array of them, in. The answer, or an array of answers in the same order, out.
export function answer(desktop, text) {
    let parsed;
    try {
        parsed = JSON.parse(text);
    } catch {
        return JSON.stringify({id: null, ok: false, error: 'not JSON'});
    }
    if (Array.isArray(parsed)) return JSON.stringify(parsed.map(call => answerOne(desktop, call)));
    return JSON.stringify(answerOne(desktop, parsed));
}

// The kind of a window, from the desktop's own word for it.
export const KINDS = ['normal', 'dialog', 'utility', 'popup', 'splash', 'other'];
