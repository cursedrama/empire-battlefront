import test from 'node:test';
import assert from 'node:assert/strict';
import {formationPreview} from '../src/fusion.mjs';
import {formationTrace} from '../tools/replay-formation.mjs';

const host={id:'1',position:[10,20,0],slot:{team:'2',xy:[10,20]},t:100,seq:0};
const guest={id:'3',position:[20,20,0],t:100,seq:0};
const origin={foc:host,bf2:guest};
const model={scale:2,angle:0};
test('a moving slot clips a fixed target only beyond its radius',()=>{
  for(const d of [0,71,72,73,300]){
    const current={...host,slot:{team:'2',xy:[10+d,20]}};
    const result=formationPreview(origin,current,guest,model);
    assert.deepEqual(result.target,[10,20]);
    assert.deepEqual(result.bounded,[10+Math.max(0,d-72),20]);
    assert.equal(result.limited,d>72);
  }
});
test('a stale frame, new life or changed slot owner suppresses the preview',()=>{
  for(const change of [{id:'4'},{position:null},{t:201}])
    assert.equal(formationPreview(origin,host,{...guest,...change},model),null);
  for(const slot of [null,{team:'4',xy:[0,0]},{team:'2',xy:[Infinity,0]}])
    assert.equal(formationPreview(origin,{...host,slot},guest,model),null);
});
test('formation replay uses only previously received observations and detects gaps',()=>{
  const rows={foc:[host,{...host,seq:1,t:160}],bf2:[guest,{...guest,t:150,seq:1,position:[10,3,1]},{...guest,t:170,seq:2}]};
  const trace=formationTrace(rows,0,1,model);
  assert.deepEqual(trace[1].target,[30,22]);
  assert.equal(trace[1].skew,10);
  rows.bf2[1].seq=5;
  assert.throws(()=>formationTrace(rows,0,1,model));
});
