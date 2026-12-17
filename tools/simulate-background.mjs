import {readFileSync} from 'node:fs';
import {pathToFileURL} from 'node:url';
import {clockIntervals} from './focus-report.mjs';

// Limit automatic replay to the observed land skirmish timing path.
// A legacy assumption must never override a missing or blocked live sample.
function timingEligible(row){
  if(!Object.hasOwn(row,'advance'))return row.paused===false;
  const a=row.advance;
  return (row.paused===undefined||row.paused===false)&&row.landPause===0&&row.playback===1&&
    a?.mode===3&&a.rate===30&&a.override30===0&&a.override120===0&&
    Array.isArray(a.gates)&&a.gates.length===4&&a.gates.every(v=>v===0);
}

export function backgroundBlock(row,enabled,stopped){
  if(row.focus!=='bf2')return 'outside BF2';
  let block=null;
  if(enabled!==true||stopped)block='disabled or stopped';
  else if(row.appForeground!==0||row.window!=='captioned')block='window state';
  else if(row.paused===true||row.clockCandidate?.[2]===1||row.landPause===1)block='pause flag';
  else if(row.playback===0)block='playback paused';
  else if(row.advance?.gates?.[0]===1)block='single-step';
  else if(row.clockCandidate?.[2]!==0||!timingEligible(row))block='unverified timing';
  else if(typeof row.unit!=='string'||!row.unit||!Array.isArray(row.guest)||
    row.guest.length!==3||!row.guest.every(Number.isFinite))block='guest unavailable';
  return block;
}

export function simulateBackground(rows,{enabled=false,hz=30,audit}={}){
  if(!Number.isFinite(hz)||hz<=0)throw new RangeError('Expected a positive tick rate');
  const output=[];
  let segment=[],unit,reason,stopped=false;
  function flush(){
    for(const run of clockIntervals(segment)){
      const ms=run.end-run.start;
      const result={unit,ms,observed:run.simulation,modeled:reason?0:Math.floor(ms*hz/1000)};
      if(!reason)output.push(result);
      audit?.push({start:run.start,status:reason??'eligible',...result});
    }
    segment=[];
  }
  for(const row of rows){
    if(row.stop===true)stopped=true;
    if(row.focus!=='bf2'){
      flush();
      continue;
    }
    const block=backgroundBlock(row,enabled,stopped);
    if(block!==reason||row.unit!==unit)flush();
    reason=block;
    unit=row.unit;
    segment.push(row);
  }
  flush();
  return output;
}

if(process.argv[1]&&import.meta.url===pathToFileURL(process.argv[1]).href){
  const file=process.argv[2];
  if(!file||process.argv.length>4||process.argv[3]!==undefined&&process.argv[3]!=='--assume-unpaused')
    throw Error('Usage: node tools/simulate-background.mjs capture.local.jsonl [--assume-unpaused]');
  const rows=readFileSync(file,'utf8').replace(/^\uFEFF/,'').trim().split(/\r?\n/)
    .map(line=>JSON.parse(line));
  if(process.argv[3]&&rows.every(r=>!Object.hasOwn(r,'advance'))){
    console.log('Legacy capture. Assuming unpaused where unspecified.');
    for(const row of rows)if(!Object.hasOwn(row,'paused'))row.paused=false;
  }
  console.log('Offline BF2 intervals, at 30 Hz. Modeled ticks are hypothetical.');
  const audit=[];
  simulateBackground(rows,{enabled:true,audit});
  console.table(audit);
}
