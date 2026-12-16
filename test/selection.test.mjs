import test from 'node:test';
import assert from 'node:assert/strict';
import {selectionLabel} from '../panel/selection.mjs';
test('selection is visible before follow and locked target wins during multi-selection',()=>{
  const label=(selection,control)=>selectionLabel(true,selection,control);
  assert.equal(label('empty'),'NO SELECTION');
  assert.equal(label('40165',{phase:'idle'}),'READY #40165');
  const active={kind:'follow',phase:'running',soldier:'40165'};
  assert.equal(label('40174',active),'FOLLOWING #40165');
  assert.equal(label('40174',{...active,phase:'success'}),'READY #40174');
  assert.equal(label('unsupported'),'SELECT A FRIENDLY STORMTROOPER');
  assert.equal(label('unavailable'),'SELECTION UNAVAILABLE');
  assert.equal(selectionLabel(false,'40165',active),'DISCONNECTED');
});

import {readFileSync} from 'node:fs';
import {runInNewContext} from 'node:vm';
test('desktop panel enables follow on a selection event and stop during follow',()=>{
 const ui=readFileSync(new URL('../panel/ui.mjs',import.meta.url),'utf8');
 const nodes=new Map();
 const getElementById=id=>{
   if(!nodes.has(id))nodes.set(id,{disabled:true,valueAsNumber:1,validity:{valid:true},checkValidity:()=>true});
   return nodes.get(id);
 };
 let events;
 const context={document:{getElementById},location:{port:'48732'},window:{},selectionLabel,
   EventSource:class{constructor(){events=this}},clearInterval,clearTimeout};
 runInNewContext(ui.replace(/^import .*$/gm,'').replace('reference();calibration();','clear("controller");'),context);
 const send=e=>events.onmessage({data:JSON.stringify(e)});
 const start=getElementById('startFollow'),stop=getElementById('stopFollow');
 events.onopen();
 send({status:'Recording',busy:true,selection:'empty'});
 assert.equal(start.disabled,true);
 send({selection:'40165'});
 assert.equal(start.disabled,false);
 assert.equal(stop.disabled,true);
 const enter=getElementById('enterSoldier'),exit=getElementById('exitSoldier');
 assert.equal(enter.disabled,false);
 send({control:{kind:'soldier',phase:'running',soldier:'40165',ready:true}});
 assert.equal(enter.disabled,true);
 assert.equal(exit.disabled,false);
 assert.equal(start.disabled,true);
 send({selection:'empty'});
 assert.equal(exit.disabled,false);
 send({control:{kind:'soldier',phase:'running',stopping:true}});
 assert.equal(exit.disabled,true);
 send({control:{kind:'soldier',phase:'success'},selection:'40165'});
 assert.equal(enter.disabled,false);
 send({control:{kind:'follow',phase:'running',ready:true,soldier:'40165'}});
 assert.equal(start.disabled,true);
 assert.equal(stop.disabled,false);
 send({selection:'empty'});
 assert.equal(stop.disabled,false);
 send({control:{kind:'follow',phase:'success'}});
 assert.equal(start.disabled,true);
 assert.equal(stop.disabled,true);
});
