import test from 'node:test';
import assert from 'node:assert/strict';
import {spawn} from 'node:child_process';
import {createInterface} from 'node:readline';
import {existsSync} from 'node:fs';
import {fileURLToPath} from 'node:url';
const exe=fileURLToPath(new URL('../build/native/x64/camera_observe.exe',import.meta.url));
for(const stop of ['STOP\n',''])test('soldier camera restores on '+(stop?'exit':'pipe disconnect'),
 {skip:process.platform!=='win32'||!existsSync(exe),timeout:9000},async()=>{
  const p=spawn(exe,['--soldier-self-test']);
  const lines=[];
  p.stdin.on('error',()=>{});
  createInterface({input:p.stdout}).on('line',line=>{
    lines.push(line);
    if(line.includes('Custom render transform copied'))p.stdin.end(stop);
  });
  const code=await new Promise((resolve,reject)=>{p.on('error',reject);p.on('close',resolve)});
  const output=lines.join('\n');
  assert.equal(code,0,output);
  assert.match(output,/Secondary hits=[1-9]/);
  assert.match(output,/Original render transform resumed/);
  assert.match(output,/cleanup=ok/);
});
test('interactive renderer accepts another pose beyond its prior fixture time cap and restores on STOP',
 {skip:process.platform!=='win32'||!existsSync(exe),timeout:9000},async()=>{
 const p=spawn(exe,['--interactive-self-test']);
 p.stdin.on('error',()=>{});
 let logs=[],sent=false,stop=false,timer;
 const reader=createInterface({input:p.stdout});
 reader.on('line',l=>{
  logs.push(l);
  if(l.includes('pose applied revision=1')&&!sent){
   sent=true;timer=setTimeout(()=>p.stdin.write('POSE 1100 2100 320 110 -15 5\n'),1800);
  }
  if(l.includes('pose applied revision=2')&&!stop){stop=true;p.stdin.end('STOP\n')}
 });
 const code=await new Promise((resolve,reject)=>{p.on('error',reject);p.on('close',resolve)});
 clearTimeout(timer);
 assert.equal(code,0,logs.join('\n'));assert.ok(sent&&stop);
 assert.ok(logs.some(l=>l.includes('Original render transform resumed')));
 assert.ok(logs.some(l=>l.includes('cleanup=ok')));
});
test('follow renderer accepts live orbit changes and restores on deselection',
 {skip:process.platform!=='win32'||!existsSync(exe),timeout:10000},async()=>{
 const p=spawn(exe,['--follow-render-test']);
 const logs=[];
 let sent=false;
 p.stdin.on('error',()=>{});
 createInterface({input:p.stdout}).on('line',line=>{
   logs.push(line);
   if(!sent&&line.includes('pose applied')&&line.includes('pose=1000 ')){
     sent=true;
     p.stdin.write('INPUT 2\nFOLLOW 40 18 90 0 1\n');
   }
 });
 const code=await new Promise((resolve,reject)=>{p.on('error',reject);p.on('close',resolve)});
 const output=logs.join('\n');
 assert.equal(code,0,output);
 assert.match(output,/Following soldier 40165/);
 assert.match(output,/Input layout numpad/);
 assert.match(output,/Input preview 1/);
 assert.match(output,/Preview keys unfocused/);
 assert.match(output,/Preview selection empty[\s\S]*Follow target lost/);
 assert.match(output,/Intent 40165 unknown 0 0 0 1000 /);
 assert.match(output,/Facing source fixture/);
 assert.match(output,/pose=960 [\d.]+ 318 0 /);
 assert.match(output,/Facing source movement/);
 assert.match(output,/pose=1000 [\d.]+ 318 90 /);
 assert.match(output,/Follow target lost/);
 assert.match(output,/Original render transform resumed/);
 assert.match(output,/cleanup=ok/);
});

test('follow toggles overhead and back without releasing the soldier',
 {skip:process.platform!=='win32'||!existsSync(exe),timeout:10000},async()=>{
 const p=spawn(exe,['--follow-render-test']);
 const logs=[];
 let stage=0;
 p.stdin.on('error',()=>{});
 createInterface({input:p.stdout}).on('line',line=>{
   logs.push(line);
   if(!line.includes('pose applied'))return;
   if(stage===0){
     stage++;p.stdin.write('FOLLOW 50 12 90 0 0 1\n');
   }else if(stage===1&&/pose=1000 [\d.]+ 650 90 -90 0/.test(line)){
     stage++;p.stdin.write('FOLLOW 50 12 90 0 0 0\n');
   }else if(stage===2&&/pose=1000 [\d.]+ 312 90 -7\./.test(line)){
     stage++;p.stdin.end('STOP\n');
   }
 });
 const code=await new Promise((resolve,reject)=>{p.on('error',reject);p.on('close',resolve)});
 assert.equal(code,0,logs.join('\n'));
 assert.equal(stage,3,logs.join('\n'));
 assert.ok(logs.includes('Original render transform resumed.'));
});
