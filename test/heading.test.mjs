import test from 'node:test';
import assert from 'node:assert/strict';
import { fromHeadingLog, planarFrame } from '../src/heading.mjs';

const live = 'XY degrees: initialRight=0 rotatedRight=58.7495 turn=58.7495 screenUp=148.748 axisSeparation=89.9983\r\nHeading geometry consistent\r\n';
test('paired and single live headings reconstruct rounded FoC moves', () => {
  const f = fromHeadingLog(live + live);
  const [right, drift] = f.toControls(1956.83-1914.49,2475.69-2405.9);
  const [cross, up] = f.toControls(1859.97-1956.83,2534.48-2475.69);
  assert.ok(right>81 && up>113 && Math.abs(drift)<0.02 && Math.abs(cross)<0.02);
});
test('planar displacement round trip across wrap and mirrored axes', () => {
  for (const f of [planarFrame(179,-91),planarFrame(35,-55)]) {
    const [r,u] = f.toControls(...f.toWorld(3,-7));
    assert.ok(Math.hypot(r-3,u+7)<1e-10);
  }
});
test('reject missing, conflicting and malformed observations', () => {
  assert.throws(()=>fromHeadingLog(''));
  assert.throws(()=>fromHeadingLog(live+live.replace('58.7495','61.7495')));
  assert.throws(()=>planarFrame(0,0));
  assert.throws(()=>planarFrame(NaN,90));
});
