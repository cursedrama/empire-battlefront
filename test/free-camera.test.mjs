import test from 'node:test';
import assert from 'node:assert/strict';
import {spawn} from 'node:child_process';
import {createInterface} from 'node:readline';
import {existsSync} from 'node:fs';
import {fileURLToPath} from 'node:url';
const exe=fileURLToPath(new URL('../build/native/x64/camera_observe.exe',import.meta.url));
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
