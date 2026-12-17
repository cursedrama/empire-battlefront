import test from 'node:test';
import assert from 'node:assert/strict';
import {focusIntervals} from '../tools/focus-report.mjs';
const row=(t,x,fields={})=>({t,focus:'foc',window:'captioned',member:'42',xy:[x,0,8],slot:[0,x],...fields});
test('focus report measures path and excludes focus transitions',()=>{
  const runs=focusIntervals([row(0,0),row(125,4),row(250,0),row(375,50,{focus:'other'}),row(500,50,{focus:'other'})]);
  assert.deepEqual(runs.map(g=>[g.samples,g.memberTravel,g.slotTravel]),[[3,8,8],[2,0,0]]);
});
test('focus report breaks at loss, stalls, window changes and member changes',()=>{
  const runs=focusIntervals([row(0,1),row(125,2,{slot:null}),row(250,5),row(900,7),
    row(1000,8,{window:'minimized'}),row(1100,9,{window:'minimized',member:'43'})]);
  assert.equal(runs.length,5);
  assert.ok(runs.every(g=>g.memberTravel===0));
});
import {clockIntervals} from '../tools/focus-report.mjs';
test('frame diagnostics separate pause, focus, gaps and resets without a selection',()=>{
  const sample=(t,c,focus='foc')=>({t,clockCandidate:c,focus,window:'captioned'});
  const runs=clockIntervals([sample(0,[10,80,0]),sample(125,[12,90,0]),
    sample(250,[12,105,1]),sample(375,[12,120,1]),sample(500,[12,120,0],'bf2'),
    sample(625,[12,120,0],'bf2'),sample(750,[0,0,0],'bf2'),sample(875,null),
    sample(1000,[0,0,0],'bf2'),sample(1800,[0,0,0],'bf2')]);
  assert.deepEqual(runs.map(g=>[g.samples,g.simulation,g.render]),[
    [2,2,10],[2,0,15],[2,0,0],[1,0,0],[1,0,0],[1,0,0]]);
});
test('the same flag can accompany a rendering pause menu and a frozen background',()=>{
  const rows=[[0,0,0],[125,4,20],[250,4,40],[375,4,60],[500,8,80],[625,8,80],[750,8,80]]
    .map(([t,f,r])=>({t,clockCandidate:[f,r,0],focus:t<625?'foc':'bf2'}));
  assert.deepEqual(clockIntervals(rows).map(g=>[g.stallMs,g.renderDuringStall]),[[250,40],[125,0]]);
});
test('internal foreground evidence stays separate from OS focus and pause',()=>{
  const rows=[0,0,1,1,null,null].map((appForeground,i)=>({
    t:125*i,focus:'other',window:'captioned',clockCandidate:[10+i,40+i,0],appForeground
  }));
  assert.deepEqual(clockIntervals(rows).map(g=>[g.focus,g.app,g.flag,g.samples]),[
    ['other',0,0,2],['other',1,0,2],['other',null,0,2]]);
  const legacy=rows.map(({appForeground,...r})=>r);
  assert.equal(clockIntervals(legacy)[0].samples,6);
});
test('land pause transitions and unavailable reads split clock intervals',()=>{
  const rows=[0,0,1,1,null,0].map((landPause,i)=>({landPause,t:i*125,clockCandidate:[7,i,0]}));
  assert.deepEqual(clockIntervals(rows).map(g=>[g.land,g.samples]),[[0,2],[1,2],[null,1],[0,1]]);
});
test('playback changes split clock intervals independently of the mode byte',()=>{
  const rows=[1,1,0,0,1,2,null].map((playback,i)=>({playback,landPause:0,t:i*125,clockCandidate:[7,i,0]}));
  assert.deepEqual(clockIntervals(rows).map(g=>[g.playback,g.samples]),[[1,2],[0,2],[1,1],[2,1],[null,1]]);
});
test('reports each one-second simulation stall with its own render delta',()=>{
  const stalls=[];
  const rows=[0,0,0,0,1,1,1,2,2].map((n,i)=>({t:i*500,clockCandidate:[n,i*10,0]}));
  const [run]=clockIntervals(rows,stalls);
  assert.deepEqual(stalls.map(s=>[s.start,s.ms,s.render]),[[0,1500,30],[2000,1000,20]]);
  assert.equal(run.render,80);
});
test('single-step transitions split otherwise identical clock intervals',()=>{
  const rows=[0,0,1,1,0].map((step,i)=>({t:i*125,clockCandidate:[7,i,0],advance:{gates:[step,0,0,0]}}));
  assert.deepEqual(clockIntervals(rows).map(g=>[g.singleStep,g.samples]),[[0,2],[1,2],[0,1]]);
});
