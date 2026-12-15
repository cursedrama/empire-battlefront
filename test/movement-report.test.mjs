import {test} from 'node:test';
import assert from 'node:assert/strict';
import {movementReport} from '../src/movement-report.mjs';
test('WASD export keeps each direction, team changes and focus loss after stop',()=>{
 const {report,record}=movementReport();
 const m={id:'40165',team:'40175(both)',active:true,forward:1,right:0,xyz:[1,2,3]};
 assert.match(record(m),/WASD W soldier=40165/);
 assert.equal(record({...m,xyz:[3,4,5]}),undefined);
 for(const [forward,right] of [[0,-1],[-1,0],[0,1]])record({...m,forward,right});
 assert.match(record({...m,forward:0,right:1,team:'unknown'}),/team=unknown/);
 record({...m,active:false});
 const saved=JSON.parse(JSON.stringify(report));
 assert.deepEqual(Object.keys(saved.directions),['W','A','S','D','unfocused']);
 assert.deepEqual(saved.directions.W.last.xyz,[3,4,5]);
 assert.equal(saved.focused,6);
 assert.equal(saved.teams['40175(both)'],6);
 assert.equal(movementReport().report.samples,0);
});
test('numpad preview reports physical keys separately from WASD',()=>{
 const {report,record}=movementReport();
 report.layout='numpad';
 for(const [forward,right,key] of [[1,0,'8'],[0,-1,'4'],[-1,0,'5'],[0,1,'6']]){
   assert.ok(record({id:'1',team:'2',active:true,forward,right,xyz:[0,0,0]}).startsWith('Numpad '+key+' '));
 }
});
import {formationSample} from '../src/movement-report.mjs';
test('formation telemetry matches the tracked soldier and compares both offsets',()=>{
 const line='Formation 40165 40175 90 45 7 3 4 -1 3 4 19 3';
 const f=formationSample(line,'40165');
 assert.equal(f.baseError,5);
 assert.equal(f.combinedError,0);
 assert.deepEqual(f.proposed,[19,3]);
 assert.equal(formationSample(line,'40166'),null);
 assert.equal(formationSample(line.replace('45','NaN'),'40165'),null);
 assert.equal(formationSample('Formation unavailable changed','40165'),null);
});
test('startup lag does not become movement input and a key offsets the assigned slot',()=>{
 const idle=formationSample('Formation 40194 40196 126.942 127.965 -6.762 11.7118 0 12 0.0456762 -0.135096 -6.762 11.7118','40194');
 assert.ok(idle.combinedError>6.8);
 assert.deepEqual(idle.proposedBase,[0,12]);
 const forward=formationSample('Formation 40194 40196 126.942 127.14 0.44511 11.7533 0 12 0.16874 -0.212522 10.0361 4.54121','40194');
 assert.ok(Math.abs(Math.hypot(...forward.inputDelta)-12)<0.001);
 assert.ok(Math.abs(forward.proposedBase[1]-4.78791)<0.001);
});

test('live quarter turn, yaw wrap and reversal preserve the assigned slot without input',()=>{
 const rows=[
  "Formation 40165 40175 36.2939 17.6063 16.3637 2.34379 12 -12 0.323416 0.362378 16.3637 2.34379",
  "Formation 40165 40175 356.173 311.173 10.7671 10.172 12 -12 0.36531 0.398959 10.7671 10.172",
  "Formation 40165 40175 359.785 349.611 7.05152 -10.3088 12 -12 0.445933 0.427658 7.05152 -10.3088",
  "Formation 40165 40175 0.04776 354.662 7.57604 -10.8498 12 -12 0.402898 0.424112 7.57604 -10.8498",
  "Formation 40165 40175 305.304 76.5584 11.3699 5.71752 12 -12 0.479301 0.451058 11.3699 5.71752",
  "Formation 40165 40175 230.424 125.929 -8.72829 4.54119 12 -12 0.501272 0.401974 -8.72829 4.54119",
  "Formation 40165 40175 174.264 148.526 -8.36189 -8.63867 12 -12 0.483442 0.390452 -8.36189 -8.63867",
  "Formation 40165 40175 181.331 181.263 12.9915 -11.755 12 -12 0.259294 0.233211 12.9915 -11.755"
];
 const frames=rows.map(line=>formationSample(line,'40165'));
 for(const f of frames){
   assert.deepEqual(f.inputDelta,[0,0]);
   assert.deepEqual(f.proposedBase,[12,-12]);
 }
 assert.ok(frames[5].combinedError>26.66);
 assert.ok(frames.at(-1).combinedError<0.74);
});
