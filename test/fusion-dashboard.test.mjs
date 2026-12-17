import test from 'node:test';
import assert from 'node:assert/strict';
import {hostFrame,guestFrame,ground,fit,project,delta,length,viewRotation} from '../src/fusion.mjs';
test('yaw from +Z maps to bearing from +X after the horizontal reflection',()=>{
  assert.equal(viewRotation({bearing:90},{bearing:0}),0);
  assert.equal(viewRotation({bearing:-170},{bearing:110}),-10);
  assert.equal(viewRotation({bearing:null},{bearing:0}),null);
});

test('only a matched selection sample accompanies the FoC controller',()=>{
  const line='@pose 4 101 2 3 4 2 4 3 0 1 1 0 0 55';
  const member=['@member','4','123','4','5','6'];
  const f=hostFrame(line,member);
  assert.deepEqual(f.position,[4,5,6]);
  assert.equal(f.camera.bearing,90);
  assert.equal(f.camera.pitch,-45);
  member[1]='3';
  assert.equal(hostFrame(line,member).position,null);
  member[1]='4';
  assert.equal(hostFrame('@pose 4 101 invalid',member).camera,null);
  assert.equal(hostFrame(line,['@member','4','empty']).state,'empty');
});
test('camera survives BF2 unit loss, and a new life has a new ID',()=>{
  const a={state:'no-unit',playerId:0,characterEpoch:1,camera:{position:[0,0,0],yawRad:Math.PI,pitchRad:0,horizontalFovRad:1,verticalFovRad:0.6}};
  assert.equal(guestFrame(a).id,null);
  assert.equal(guestFrame(a).camera.bearing,180);
  a.pose={position:[1,2,3],yawRad:0};
  assert.notEqual(guestFrame({...a,unitEpoch:1}).id,guestFrame({...a,unitEpoch:2}).id);
});
test('assigned slot is optional, sequence-bound and independent of member position',()=>{
  const parse=s=>hostFrame('@pose 4 100 invalid',s.split(' '));
  const row=parse('@member 4 40165 1466 2936 160 40175 1467 2937');
  assert.deepEqual(row.slot,{team:'40175',xy:[1467,2937]});
  assert.deepEqual(row.position,[1466,2936,160]);
  assert.equal(parse('@member 3 40165 1466 2936 160 40175 1467 2937').slot,null);
  assert.equal(parse('@member 4 40165 1466 2936 160 40175 NaN 2937').slot,null);
  assert.equal(parse('@member 4 40165 1466 2936 160').slot,null);
});
test('relative fit preserves a second perpendicular displacement and ignores elevation',()=>{
  const h=ground('foc',[0,10,200]),g=ground('bf2',[-2,20,0]);
  const m=fit(h,g);
  assert.equal(m.scale,5);
  assert.ok(length(delta(project(g,m),h))<1e-8);
  assert.ok(length(delta(project(ground('bf2',[0,-1,3]),m),[-15,0]))<1e-8);
  assert.equal(fit([0,0],g),null);
  assert.equal(fit(h,null),null);
});

import {leg,velocity,compareWalks,unproject,targetXY} from '../src/fusion.mjs';
test('Fusion 2 compares unequal durations with a frozen velocity fit',()=>{
  const segment=(side,end,ms)=>leg([0,1,2].map(i=>({
    id:'1',seq:i,elapsedMs:i*ms/2,position:end.map(x=>x*i/2)
  })),side,0,2);
  const host=segment('foc',[10,0,3],1000),guest=segment('bf2',[0,2,1],500);
  const model=fit(velocity(host),velocity(guest));
  const result=compareWalks(segment('foc',[0,10,0],1000),segment('bf2',[1,0,0],500),model);
  assert.ok(Math.abs(result.headingErrorDeg)<1e-9);
  assert.ok(Math.abs(result.speedErrorPct)<1e-9);
  const xy=project(ground('bf2',[4,-1,8]),model);
  assert.ok(length(delta(unproject(xy,model),[4,8]))<1e-9);
  assert.ok(length(delta(targetXY([10,20,30],[0,1],model),[15,20]))<1e-9);
});
test('replay rejects a missing sample, stalled clock, loss and changed identity',()=>{
  const a={seq:0,elapsedMs:0,position:[1,2,3],id:'1'};
  for(const change of [{seq:2},{elapsedMs:650},{position:null},{id:'2'}]){
    assert.throws(()=>leg([a,{...a,seq:1,elapsedMs:50,...change}],'bf2',0,1));
  }
});
