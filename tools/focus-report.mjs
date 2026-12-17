import {readFileSync} from 'node:fs';
import {pathToFileURL} from 'node:url';

function distance(a,b){
  return Math.hypot(a[0]-b[0],a[1]-b[1]);
}
export function focusIntervals(rows){
  const groups=[];
  let previous;
  for(const row of rows){
    if(!Number.isFinite(row.t) || !row.member || ![row.xy,row.slot].every(p=>
      Array.isArray(p) && p.length>=2 && p.slice(0,2).every(Number.isFinite))){
      previous=undefined;
      continue;
    }
    if(!previous || row.member!==previous.member || row.focus!==previous.focus ||
       row.window!==previous.window || row.t<=previous.t || row.t-previous.t>500){
      groups.push({focus:row.focus,window:row.window??'unknown',member:row.member,
        start:row.t,end:row.t,samples:1,memberTravel:0,slotTravel:0});
    }else{
      const g=groups.at(-1);
      g.end=row.t;
      g.samples++;
      g.memberTravel+=distance(previous.xy,row.xy);
      g.slotTravel+=distance(previous.slot,row.slot);
    }
    previous=row;
  }
  return groups;
}

// Counters can be observed without a selected unit. Never bridge a focus
// transition, reset, unavailable read, or a long sampling gap.
export function clockIntervals(rows,stalls=[]){
  const runs=[];
  let prev,holdStart,holdRender,stall;
  for(const {t,focus,window,clockCandidate:c,appForeground:app=null,landPause:land=null,playback=null,advance} of rows){
    const singleStep=advance?.gates?.[0]??null;
    if(!Number.isFinite(t)||!Array.isArray(c)||c.length!==3||
       !c.every(n=>Number.isSafeInteger(n)&&n>=0)||c[2]>1){
      prev=null;
      continue;
    }
    const last=runs.at(-1);
    if(!prev||last.focus!==focus||last.window!==window||last.flag!==c[2]||last.app!==app||last.land!==land||last.playback!==playback||last.singleStep!==singleStep||
        t<=last.end||t-last.end>500||c[0]<prev[0]||c[1]<prev[1]){
      runs.push({focus,window,app,land,playback,singleStep,flag:c[2],start:t,end:t,samples:1,simulation:0,render:0,stallMs:0,renderDuringStall:0});
      stall=null;
      holdStart=t;
      holdRender=c[1];
    }else{
      last.end=t;
      last.samples++;
      last.simulation+=c[0]-prev[0];
      last.render+=c[1]-prev[1];
      if(c[0]!==prev[0]){
        stall=null;
        holdStart=t;
        holdRender=c[1];
      }else{
        if(t-holdStart>=1000){
          if(!stall){
            stall={focus,app,land,playback,singleStep,start:holdStart};
            stalls.push(stall);
          }
          stall.ms=t-holdStart;
          stall.render=c[1]-holdRender;
        }
        if(t-holdStart>last.stallMs){
          last.stallMs=t-holdStart;
          last.renderDuringStall=c[1]-holdRender;
        }
      }
    }
    prev=c;
  }
  return runs;
}
if(process.argv[1] && import.meta.url===pathToFileURL(process.argv[1]).href){
  const file=process.argv[2];
  if(!file)throw Error('Usage: node tools/focus-report.mjs capture.local.jsonl');
  const rows=readFileSync(file,'utf8').replace(/^\uFEFF/,'').trim().split(/\r?\n/).map(s=>JSON.parse(s));
  const stalls=[];
  const clocks=clockIntervals(rows,stalls);
  if(stalls.length)console.table(stalls);
  if(clocks.length)console.table(clocks.map(({start,end,...g})=>({...g,seconds:(end-start)/1000})));
  console.table(focusIntervals(rows).map(({start,end,memberTravel,slotTravel,...g})=>({
    ...g,seconds:(end-start)/1000,memberXY:+memberTravel.toFixed(3),slotXY:+slotTravel.toFixed(3)
  })));
}
