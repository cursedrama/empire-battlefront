import test from 'node:test';
import assert from 'node:assert/strict';
import { existsSync } from 'node:fs';
import { setTimeout as delay } from 'node:timers/promises';
import { Bridge } from '../src/bridge.mjs';
import { cameraFeed, runCamera } from '../src/camera.mjs';

function setup() {
  const bridge = new Bridge(), frames = [];
  bridge.attach('action', m => frames.push(m));
  return { bridge, frames };
}

test('camera ordering, invalidation and recovery without possession', async () => {
  const { bridge, frames } = setup();
  const feed = cameraFeed(bridge, 10);
  feed.push('@camera 1 10 1 -2 3e1');
  assert.deepEqual(frames[0].position, [1,-2,30]);
  for (const bad of ['1 11 invalid','2 9 invalid','2 11 1 2','2 11 1 2 1e999','2 11 0xff 2 3'])
    assert.throws(() => feed.push('@camera ' + bad));
  feed.push('@camera 2 11 invalid');
  assert.equal(frames.at(-1).reason, 'invalid');
  feed.push('@camera 3 12 1 2 3');
  await delay(30);
  assert.equal(frames.at(-1).reason, 'timeout');
  feed.close();
  assert.equal(frames.length, 4);
  assert.equal(bridge.lease, null);
});

test('native fixture through action receiver', {
  skip: process.platform !== 'win32' || !existsSync(new URL('../build/native/x64/camera_watch.exe', import.meta.url))
}, async () => {
  const { bridge, frames } = setup();
  await runCamera(bridge, '--fixture');
  assert.deepEqual(frames.filter(f => f.valid).map(f => f.seq), [0,1,2,3,4]);
  assert.equal(frames.at(-1).reason, 'closed');
});

test('native stream recovers after 21 mismatched samples', {
  skip: process.platform !== 'win32' || !existsSync(new URL('../build/native/x64/camera_watch.exe', import.meta.url))
}, async () => {
  const { bridge, frames } = setup();
  await runCamera(bridge, '--gap-fixture');
  assert.deepEqual(frames.map(f => f.valid ? f.seq : f.reason), [0, 'invalid', 22, 'closed']);
});

test('single transforms remain diagnostic across loss and recovery', () => {
  const { bridge, frames } = setup();
  const feed = cameraFeed(bridge);
  feed.push('@candidate 0 0 1547.15 2030.73 383.895');
  assert.throws(() => feed.push('@camera 1 50 1 2 3'), /source changed/);
  feed.push('@candidate 1 50 invalid');
  feed.push('@candidate 2 100 1 2 3');
  feed.close();
  assert.deepEqual(frames.map(f => f.valid), [true,false,true,false]);
  assert.ok(frames.every(f => f.type === 'cameraCandidate'));
});
