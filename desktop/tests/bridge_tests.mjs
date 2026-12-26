// Follows desktop/gnome/orlok-bridge@orlok.dev/bridge.js: Orlok's calls checked and handed to a desktop.
// Run with: node --test desktop/tests/
import test from 'node:test';
import assert from 'node:assert/strict';

import {VERSION, answer, answerOne} from '../gnome/orlok-bridge@orlok.dev/bridge.js';

function fakeDesktop() {
    const wins = new Map([[7, {id: 7, x: 0, y: 0, w: 100, h: 100, minimized: false, fullscreen: false}]]);
    const done = [];
    return {
        done,
        wins,
        name: 'gnome',
        version: '47.1',
        windows: () => [...wins.values()].map(w => ({...w})),
        displays: () => [{id: 0, x: 0, y: 0, w: 1920, h: 1080, work: {x: 0, y: 32, w: 1920, h: 1048}, scale: 1, primary: true}],
        find: id => wins.get(id) ?? null,
        place: (win, r) => { done.push(['place', win.id, r]); Object.assign(win, r); },
        focus: win => done.push(['focus', win.id]),
        close: win => done.push(['close', win.id]),
        hide: win => { done.push(['hide', win.id]); win.minimized = true; },
        show: win => { done.push(['show', win.id]); win.minimized = false; },
        fullscreen: (win, on) => { done.push(['fullscreen', win.id, on]); win.fullscreen = on; },
        border: (win, style) => done.push(['border', win ? win.id : null, style]),
    };
}

test('hello says the version and the desktop', () => {
    const d = fakeDesktop();
    assert.deepEqual(answerOne(d, {id: 1, do: 'hello'}),
        {id: 1, ok: true, version: VERSION, desktop: 'gnome', desktop_version: '47.1'});
});

test('windows and displays are listed', () => {
    const d = fakeDesktop();
    assert.equal(answerOne(d, {id: 2, do: 'windows'}).windows[0].id, 7);
    assert.equal(answerOne(d, {id: 3, do: 'displays'}).displays[0].work.y, 32);
});

test('place moves the window to the rectangle asked', () => {
    const d = fakeDesktop();
    const a = answerOne(d, {id: 4, do: 'place', window: 7, x: 10, y: 20, w: 300, h: 400});
    assert.deepEqual(a, {id: 4, ok: true});
    assert.deepEqual(d.done, [['place', 7, {x: 10, y: 20, w: 300, h: 400}]]);
});

test('place refuses a rectangle that is not one', () => {
    const d = fakeDesktop();
    for (const bad of [
        {x: 0, y: 0, w: 0, h: 10},
        {x: 0, y: 0, w: 10, h: -1},
        {x: 0.5, y: 0, w: 10, h: 10},
        {x: 0, y: 0, w: 10},
        {x: '0', y: 0, w: 10, h: 10},
        {x: 0, y: 0, w: 1e9, h: 10},
    ]) {
        assert.deepEqual(answerOne(d, {id: 5, do: 'place', window: 7, ...bad}), {id: 5, ok: false, error: 'bad arguments'});
    }
    assert.equal(d.done.length, 0);
});

test('a window that is gone is said to be gone, and nothing is done', () => {
    const d = fakeDesktop();
    for (const call of ['place', 'focus', 'close', 'hide', 'show']) {
        assert.equal(answerOne(d, {id: 6, do: call, window: 99, x: 0, y: 0, w: 1, h: 1}).error, 'no such window');
    }
    assert.equal(answerOne(d, {id: 6, do: 'border', window: 99}).error, 'no such window');
    assert.equal(d.done.length, 0);
});

test('hide and show, focus, close and full screen reach the desktop', () => {
    const d = fakeDesktop();
    for (const call of [
        {do: 'hide', window: 7}, {do: 'show', window: 7}, {do: 'focus', window: 7},
        {do: 'fullscreen', window: 7, on: true}, {do: 'close', window: 7},
    ]) assert.equal(answerOne(d, {id: 8, ...call}).ok, true);
    assert.deepEqual(d.done.map(x => x[0]), ['hide', 'show', 'focus', 'fullscreen', 'close']);
    assert.equal(answerOne(d, {id: 8, do: 'fullscreen', window: 7, on: 'yes'}).error, 'bad arguments');
});

test('the border takes a colour, a width and a corner, and goes with null', () => {
    const d = fakeDesktop();
    assert.equal(answerOne(d, {id: 9, do: 'border', window: 7, color: '#E5484D', width: 3, radius: 8}).ok, true);
    assert.equal(answerOne(d, {id: 9, do: 'border', window: null}).ok, true);
    assert.equal(answerOne(d, {id: 9, do: 'border', window: 7, color: 'red'}).error, 'bad arguments');
    assert.equal(answerOne(d, {id: 9, do: 'border', window: 7, width: 0}).error, 'bad arguments');
    assert.deepEqual(d.done, [
        ['border', 7, {color: '#E5484D', width: 3, radius: 8}],
        ['border', null, null],
    ]);
});

test('an unknown call, a call that is no object and text that is no JSON are answered', () => {
    const d = fakeDesktop();
    assert.deepEqual(answerOne(d, {id: 10, do: 'format_disk'}), {id: 10, ok: false, error: 'unknown call'});
    assert.deepEqual(answerOne(d, {id: 10, do: 'constructor'}), {id: 10, ok: false, error: 'unknown call'});
    assert.deepEqual(answerOne(d, {id: 10, do: 'toString'}), {id: 10, ok: false, error: 'unknown call'});
    assert.deepEqual(answerOne(d, null), {id: null, ok: false, error: 'bad call'});
    assert.deepEqual(JSON.parse(answer(d, '{')), {id: null, ok: false, error: 'not JSON'});
});

test('an array of calls gets an array of answers in the same order', () => {
    const d = fakeDesktop();
    const out = JSON.parse(answer(d, JSON.stringify([
        {id: 1, do: 'place', window: 7, x: 0, y: 0, w: 50, h: 50},
        {id: 2, do: 'place', window: 99, x: 0, y: 0, w: 50, h: 50},
        {id: 3, do: 'hide', window: 7},
    ])));
    assert.deepEqual(out.map(a => [a.id, a.ok]), [[1, true], [2, false], [3, true]]);
});

test('a desktop that throws gives an answer, not an exception', () => {
    const d = fakeDesktop();
    d.focus = () => { throw new Error('mutter said no'); };
    assert.deepEqual(answerOne(d, {id: 11, do: 'focus', window: 7}), {id: 11, ok: false, error: 'failed: mutter said no'});
});
