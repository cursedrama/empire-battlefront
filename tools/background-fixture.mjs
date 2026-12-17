import {createInterface} from 'node:readline';
import {pathToFileURL} from 'node:url';
import {backgroundBlock} from './simulate-background.mjs';

const period=1000/30, timeout=350;

// Pure timing state. Every wake can produce at most one local tick.
export class Fixture {
  status='waiting';
  next=Infinity;
  expires=Infinity;
  runs=[];
  change(status,now){
    if(this.status===status||this.status==='stopped')return;
    if(this.run)this.run.end=now;
    this.status=status;
    this.next=Infinity;
    this.expires=Infinity;
    if(status==='stopped')return;
    this.run={status,start:now,ticks:[]};
    this.runs.push(this.run);
    if(status==='eligible')this.next=now+period;
  }
  sample(row,now,age=0){
    if(this.status==='stopped')return;
    if(row.stop===true)return this.change('stopped',now);
    if(now>=this.expires)this.change('expired',now);
    const c=row.clockCandidate;
    // Local producers can round wall-clock timestamps onto adjacent milliseconds.
    if(age>=-2&&age<0)age=0;
    if(!Number.isFinite(age)||age<0||age>=timeout||!Number.isFinite(row.t)||
       !row.advance||!Array.isArray(c)||c.length!==3||!c.every(n=>Number.isSafeInteger(n)&&n>=0))
      return this.change('invalid',now);
    const prev=this.prev;
    if(prev&&row.t<=prev.t)return this.change('reset',now);
    if(prev&&(c[0]<prev.clockCandidate[0]||c[1]<prev.clockCandidate[1])){
      this.prev=row;
      return this.change('reset',now);
    }
    if(prev&&(prev.unit!==row.unit||row.t-prev.t>=timeout))this.change('break',now);
    this.prev=row;
    this.change(backgroundBlock(row,true,false)??'eligible',now);
    this.expires=now+timeout-age;
  }
  wake(now){
    if(now>=this.expires)this.change('expired',now);
    if(now<this.next)return false;
    this.run.ticks.push(now);
    // Keep phase for ordinary timer jitter, drop missed deadlines after a stall.
    this.next=Math.max(this.next+period,now+period*0.85);
    return true;
  }
}

export function summarize({runs}){
  return runs.filter(r=>r.end>r.start).map(({status,start,end,ticks})=>{
    const gaps=ticks.slice(1).map((t,i)=>t-ticks[i]);
    const ms=end-start;
    return {status,ms:Math.round(ms),ticks:ticks.length,hz:+(ticks.length*1000/ms).toFixed(2),
      minMs:gaps.length?+Math.min(...gaps).toFixed(2):null,maxMs:gaps.length?+Math.max(...gaps).toFixed(2):null};
  });
}

if(process.argv[1]&&import.meta.url===pathToFileURL(process.argv[1]).href){
  const fixture=new Fixture();
  let timer;
  function schedule(){
    clearTimeout(timer);
    const due=Math.min(fixture.next,fixture.expires);
    if(Number.isFinite(due))timer=setTimeout(()=>{
      fixture.wake(performance.now());
      schedule();
    },Math.max(1,due-performance.now()));
  }
  const input=createInterface({input:process.stdin});
  input.on('line',line=>{
    const row=JSON.parse(line);
    fixture.sample(row,performance.now(),Date.now()-row.sent);
    schedule();
    if(row.stop===true){ input.close(); process.stdin.pause(); }
  });
  input.on('close',()=>{
    clearTimeout(timer);
    fixture.change('stopped',performance.now());
    console.table(summarize(fixture));
  });
  process.once('SIGINT',()=>{ input.close(); process.stdin.pause(); });
}
