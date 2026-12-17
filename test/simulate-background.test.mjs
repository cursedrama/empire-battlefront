import test from 'node:test';
import assert from 'node:assert/strict';
import {simulateBackground} from '../tools/simulate-background.mjs';

const sample=(t,changes={})=>({t,focus:'bf2',window:'captioned',appForeground:0,
  paused:false,unit:'a',guest:[0,1,2],clockCandidate:[77,89,0],...changes});
const replay=rows=>simulateBackground(rows,{enabled:true}).map(r=>r.modeled);

test('background model requires opt-in and accumulates fractional ticks within a run',()=>{
  const rows=Array.from({length:9},(_,i)=>sample(i*125));
  assert.deepEqual(simulateBackground(rows),[]);
  assert.deepEqual(simulateBackground(rows,{enabled:true}),[{unit:'a',ms:1000,observed:0,modeled:30}]);
});
test('pause, focus changes and telemetry loss discard elapsed time without catch-up',()=>{
  for(const change of [{paused:true},{paused:undefined},{focus:'other'},{focus:'foc'},
    {appForeground:1},{window:'minimized'},{unit:null},{guest:null},{clockCandidate:null},
    {clockCandidate:[77,89,1]}]){
    assert.deepEqual(replay([sample(0),sample(100),sample(200,change),sample(300),sample(400)]),[3,3]);
  }
});
test('stop is terminal and clock gaps, resets and redeployment break continuity',()=>{
  assert.deepEqual(replay([sample(0),sample(100),sample(200,{stop:true}),sample(300),sample(400)]),[3]);
  assert.deepEqual(replay([sample(0),sample(100),sample(800),sample(900),
    sample(1000,{clockCandidate:[1,2,0]}),sample(1100),sample(1200,{unit:'b'}),sample(1300,{unit:'b'})]),[3,3,3,3]);
});
test('single-step and unknown scheduling state veto replay even with a legacy assumption',()=>{
  const advance={mode:3,rate:30,override30:0,override120:0,gates:[0,0,0,0]};
  const live=(t,changes={})=>sample(t,{paused:undefined,landPause:0,playback:1,advance,...changes});
  assert.deepEqual(replay([live(0),live(500)]),[15]);
  for(const change of [{advance:null},{paused:true},{landPause:1},{playback:0},
    ...[{mode:0},{rate:60},{override120:1},{gates:[1,0,0,0]},{gates:[0,1,0,0]},{gates:[]}]
      .map(fields=>({advance:{...advance,...fields}}))]){
    assert.deepEqual(replay([live(0),live(100),live(200,{paused:false,...change}),live(300),live(400)]),[3,3]);
  }
});
test('BF2 audit keeps paused intervals visible without adding ticks on resume',()=>{
  const audit=[];
  const row=(t,step,playback)=>sample(t,{landPause:0,playback,paused:undefined,
    advance:{mode:3,rate:30,override30:0,override120:0,gates:[step,0,0,0]}});
  const rows=[row(0,1,1),row(500,1,1),row(600,0,0),row(1100,0,0),row(1200,0,1),row(1700,0,1)];
  assert.deepEqual(simulateBackground(rows,{enabled:true,audit}).map(r=>r.modeled),[15]);
  assert.deepEqual(audit.map(r=>[r.status,r.modeled]),[['single-step',0],['playback paused',0],['eligible',15]]);
});
test('17 December switches retain both pause modes and only model the running control',()=>{
  const rows=[],audit=[];
  let t=0;
  for(const [duration,step,playback] of [[11131,1,1],[7366,1,0],[12510,0,1]]){
    const fields={paused:undefined,landPause:0,playback,
      advance:{mode:3,rate:30,override30:0,override120:0,gates:[step,0,0,0]}};
    rows.push(sample(t,{...fields,focus:'foc',appForeground:1}));
    t+=125;
    for(let dt=0;dt<duration;dt+=125)rows.push(sample(t+dt,fields));
    t+=duration;
    rows.push(sample(t,fields));
    t+=125;
  }
  const result=simulateBackground(rows,{enabled:true,audit});
  assert.deepEqual(audit.map(r=>[r.status,r.ms,r.modeled]),[
    ['single-step',11131,0],['playback paused',7366,0],['eligible',12510,375]]);
  assert.equal(result.length,1);
});
