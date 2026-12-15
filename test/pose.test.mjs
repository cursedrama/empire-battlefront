import test from 'node:test';
import assert from 'node:assert/strict';
import {execFileSync,spawn} from 'node:child_process';
import {fileURLToPath} from 'node:url';
import {existsSync} from 'node:fs';
import {cameraFeed} from '../src/camera.mjs';
import {poseGeometry} from '../src/pose.mjs';
import {Bridge} from '../src/bridge.mjs';

test('live log geometry agrees with raw rotation and downward look angle',()=>{
 for(const [eye,focus,rotation] of [
  [[2112.99,2245.6,423.283],[2120.16,2509.35,46.4729],1.55807],
  [[2031.37,2294.96,451.81],[1795.52,2413.25,75.0001],-63.3636],
  [[1719.79,2187.97,1575.69],[1719.79,2465.8,0],0]
 ]){
   const g=poseGeometry(eye,focus);
   assert.ok(Math.abs(g.right+rotation)<0.01);
   assert.ok(g.pitch < -50 && g.pitch > -81);
 }
});
test('controller feed rejects malformed pose and keeps distinct source',()=>{
 const b=new Bridge(), frames=[];b.attach('action',f=>frames.push(f));
 const feed=cameraFeed(b);
 try{
  feed.push('@pose 0 0 1 2 3 1 3 0 0 1 1');
  assert.equal(frames[0].type,'cameraController');
  assert.deepEqual(frames[0].focus,[1,3,0]);
  assert.throws(()=>feed.push('@pose 1 50 1 2 3'));
  assert.throws(()=>feed.push('@pose 1 50 1 2 3 1 3 0 0 1 5'));
  feed.push('@pose 1 50 invalid');
  assert.equal(frames[1].reason,'invalid');
 }finally{feed.close()}
});
const exe=fileURLToPath(new URL('../build/native/x64/camera_watch.exe',import.meta.url));
test('native pose fixture streams valid, invalid, recovered and closed',{skip:process.platform!=='win32'||!existsSync(exe)},()=>{
 const b=new Bridge(),frames=[];b.attach('action',f=>frames.push(f));
 const feed=cameraFeed(b);
 try{for(const l of execFileSync(exe,['--pose-fixture'],{encoding:'utf8'}).trim().split(/\r?\n/))feed.push(l)}finally{feed.close()}
 assert.deepEqual(frames.map(f=>f.valid?f.seq:f.reason),[0,'invalid',2,'closed']);
});

test('symbol-derived controller fields are optional for older pose streams',()=>{
 const b=new Bridge(),frames=[];b.attach('action',f=>frames.push(f));
 const feed=cameraFeed(b);
 try{
  feed.push('@pose 0 0 1 2 3 1 3 0 0 1 1 55 460 35');
  assert.equal(frames[0].pitchRaw,55);
  assert.equal(frames[0].distanceRaw,460);
  assert.equal(frames[0].fovRaw,35);
  feed.push('@pose 1 50 1 2 3 1 3 0 0 1 1');
  assert.equal(frames[1].pitchRaw,undefined);
  assert.throws(()=>feed.push('@pose 2 100 1 2 3 1 3 0 0 1 1 55 460'));
 }finally{feed.close()}
});

test('controller continuous capture exceeds the legacy frame cap until stopped',{skip:process.platform!=='win32'||!existsSync(exe),timeout:6000},async()=>{
 const proc=spawn(exe,['--controller-fixture'],{env:{...process.env,EB_FRAMES:'20',EB_INTERVAL:'20',EB_CONTINUOUS:'1'}});
 let count=0,buf='';
 await new Promise((resolve,reject)=>{
  proc.on('error',reject);
  proc.stdout.on('data',chunk=>{
   buf+=chunk.toString();
   let end;
   while((end=buf.indexOf('\n'))!==-1){
    const line=buf.slice(0,end);buf=buf.slice(end+1);
    if(line.startsWith('@pose '))count++;
   }
   if(count>=30)proc.kill();
  });
  proc.on('close',()=>{try{assert.ok(count>=30);resolve()}catch(e){reject(e)}});
 });
});
