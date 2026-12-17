import test from 'node:test';
import assert from 'node:assert/strict';
import {execFileSync} from 'node:child_process';
import {existsSync} from 'node:fs';

const ready = ['x86/probe.exe','x64/camera_watch.exe'].every(x => existsSync('build/native/' + x));
test('Fusion 1 reads concurrent native fixtures and preserves pause transitions', {skip:!ready}, () => {
  const output = execFileSync(process.execPath,['tools/fusion1.mjs','--fixture'],{encoding:'utf8'});
  const events = output.trim().split(/\r?\n/).map(line => JSON.parse(line));
  assert.equal(events.length,40);
  assert.ok(events.every(e => e.fixture && e.receivedMs >= 0));
  for (const source of ['foc','bf2']) {
    const rows = events.filter(e => e.source === source);
    assert.equal(rows.length,20);
    rows.forEach(({seq,data},i) => {
      assert.equal(seq,i);
      if (source === 'bf2') assert.deepEqual(data,{pauseFlag:Number(i>=5 && i<15),localViews:1});
      else assert.equal(data.eye.length,3);
    });
  }
});
