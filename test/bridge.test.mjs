import test from 'node:test';
import assert from 'node:assert/strict';
import { Bridge } from '../src/bridge.mjs';
test('single lease, authority, stale sequence and disconnect', () => {
  const b = new Bridge(), rts=[], action=[];
  b.attach('rts',m=>rts.push(m)); b.attach('action',m=>action.push(m));
  assert.throws(()=>b.attach('action',()=>{}));
  b.receive('rts',{v:1,seq:0,type:'grant',entity:'unit-1'});
  const lease=action[0].lease;
  assert.throws(()=>b.receive('rts',{v:1,seq:1,type:'grant',entity:'unit-2'}));
  b.receive('action',{v:1,seq:0,type:'motion',lease,position:[1,2,3]});
  assert.deepEqual(rts.at(-1).position,[1,2,3]);
  assert.throws(()=>b.receive('action',{v:1,seq:0,type:'motion',lease,position:[1,2,3]}));
  assert.throws(()=>b.receive('action',{v:1,seq:1,type:'state',lease,position:[1,2,3]}));
  assert.throws(()=>b.receive('action',{v:1,seq:2,type:'motion',lease,position:[1,NaN,3]}));
  b.receive('rts',{v:1,seq:2,type:'state',lease,position:[0,2,3]});
  assert.deepEqual(action.at(-1).position,[0,2,3]);
  b.detach('action'); assert.equal(rts.at(-1).type,'released'); assert.equal(b.lease,null);
});
