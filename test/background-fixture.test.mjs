import test from 'node:test';
import assert from 'node:assert/strict';
import {Fixture,summarize} from '../tools/background-fixture.mjs';

const row=(t,extra={})=>({t,focus:'bf2',window:'captioned',appForeground:0,playback:1,landPause:0,
  clockCandidate:[10,50,0],guest:[1,2,3],unit:'a',
  advance:{mode:3,rate:30,override30:0,override120:0,gates:[0,0,0,0]},...extra});

test('local clock keeps 30 Hz and suspends on either pause or lost focus',()=>{
  const f=new Fixture();
  for(let t=0;t<=5000;t++){
    if(t%125===0)f.sample(row(t),t);
    f.wake(t);
  }
  assert.ok(Math.abs(f.run.ticks.length-150)<=1);
  for(const change of [{playback:0},{advance:{gates:[1,0,0,0]}},{focus:'other'},{guest:null},{advance:null}]){
    const t=f.prev.t+1000;
    f.sample(row(t),t);
    f.sample(row(t+10,change),t+10);
    assert.equal(f.wake(t+50),false);
  }
});
test('expiry, delayed wake, invalid input, redeploy and stop never create catch-up ticks',()=>{
  const f=new Fixture();
  f.sample(row(0),0);
  assert.ok(f.wake(220));
  assert.equal(f.wake(221),false);
  assert.equal(f.wake(350),false);
  f.sample(row(501),501,400);
  assert.equal(f.wake(550),false);
  f.sample(row(601),601);
  assert.equal(f.wake(620),false);
  f.sample(row(630,{unit:'b'}),630);
  assert.equal(f.wake(640),false);
  assert.ok(f.wake(664));
  f.sample({stop:true},665);
  f.sample(row(700),700);
  assert.equal(f.wake(760),false);
  assert.equal(summarize(f).reduce((n,r)=>n+r.ticks,0),2);
});
test('a new match resets the timing baseline and requires a second fresh sample',()=>{
  const f=new Fixture();
  f.sample(row(1),1);
  f.sample(row(100,{clockCandidate:[1,2,0]}),100);
  assert.equal(f.wake(145),false);
  f.sample(row(200,{clockCandidate:[2,3,0]}),200);
  assert.equal(f.wake(215),false);
  assert.ok(f.wake(234));
});
test('adjacent millisecond timestamps tolerate local clock skew but never extend expiry',()=>{
  const f=new Fixture();
  f.sample(row(0),0,-1);
  assert.ok(f.wake(34));
  assert.equal(f.wake(350),false);
  f.sample(row(400),400,-20);
  assert.equal(f.wake(440),false);
});
