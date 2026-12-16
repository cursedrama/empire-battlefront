import test from 'node:test';
import assert from 'node:assert/strict';
import {soldierRuns} from '../tools/soldier-report.mjs';

const launch='[soldier] Verified FoC PID 1; launching native soldier';
const sample=(ms,x,keys=1,extra='')=>
  `[soldier] Sample ms=${ms} id=41 keys=${keys} recall=0 armed=1 focus=1 hold=0 state=42 xy=${x},10 error=4 peakDrift=0 ${extra}`;

test('soldier report separates post-30s displacement, gaps, focus loss and re-entry',()=>{
  const runs=soldierRuns([sample(1,2),launch,sample(29800,1),sample(30200,4),sample(30700,9),
    sample(33000,30),sample(33200,30,0,'hold=1'),sample(33700,30,0,'hold=1'),
    sample(33800,30,0,'recall=1'),sample(34300,25,0,'focus=0'),
    '[soldier] Preview writes=25 copies=25 restored=1',launch,sample(0,10)]);
  assert.equal(runs.length,2);
  const [walk,gap,hold,recall,focus]=runs[0].phases;
  assert.equal(walk.maxTravel,8);
  assert.equal(walk.travelAfter30,5);
  assert.equal(gap.travelAfter30,0);
  assert.equal(hold.action,'hold');
  assert.equal(hold.maxTravel,0);
  assert.equal(recall.action,'recall');
  assert.equal(focus.action,'unfocused');
  assert.equal(runs[0].summary.length,1);
  assert.equal(runs[1].phases[0].travelAfter30,undefined);
  assert.throws(()=>soldierRuns([launch,sample(10,1),sample(5,2)]));
});
test('a confirmed switch starts a new measurement phase on the same timeline',()=>{
  const next=sample(600,40).replace('id=41','id=42');
  const [run]=soldierRuns([launch,sample(100,2),'[soldier] Soldier switched 42',next]);
  assert.deepEqual(run.phases.map(p=>[p.id,p.maxTravel]),[['41',0],['42',0]]);
  assert.throws(()=>soldierRuns([launch,sample(100,2),next]));
});
