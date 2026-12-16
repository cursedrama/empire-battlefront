import {readFileSync} from 'node:fs';
import {pathToFileURL} from 'node:url';

// Split by observer launch, including repeated entries on the same soldier.
export function soldierRuns(logs){
  const runs=[];
  let run,phase;
  for(const line of logs){
    if(!line.startsWith('[soldier] '))continue;
    const log=line.slice(10);
    if(log.endsWith('launching native soldier')){
      run={phases:[],summary:[]};
      runs.push(run);
      phase=null;
    }
    if(!run)continue; // A rolling export may begin halfway through a run.
    if(/^Soldier switched \d+$/.test(log)){
      run.id=log.split(' ')[2];
      phase=null;
      continue;
    }
    if(!log.startsWith('Sample ')){
      if(/^(Other members=|Secondary hits=|Render copies verified=|Preview writes=)|cleanup=/.test(log))
        run.summary.push(log);
      continue;
    }
    const fields=Object.fromEntries(log.slice(7).split(' ').map(pair=>pair.split('=')));
    const {id,xy}=fields;
    const [ms,keys,recall,armed,focus,hold,error,peakDrift]=
      ['ms','keys','recall','armed','focus','hold','error','peakDrift'].map(k=>Number(fields[k]));
    const [x,y]=xy?.split(',').map(Number)??[];
    if(!/^\d+$/.test(id)||![ms,keys,recall,armed,focus,hold,error,peakDrift,x,y].every(Number.isFinite)||
       (phase&&ms<phase.endMs)||(run.id&&run.id!==id))throw Error('Invalid soldier sample: '+log);
    run.id=id;
    run.peakDrift=Math.max(run.peakDrift??0,peakDrift);
    const action=!focus?'unfocused':recall?'recall':!armed?'unarmed':hold?'hold':keys?'input':'neutral';
    if(!phase||phase.action!==action||phase.keys!==keys||ms-phase.endMs>1000){
      phase={id,action,keys,startMs:ms,startXY:[x,y],startError:error,maxTravel:0};
      run.phases.push(phase);
    }
    phase.endMs=ms;
    phase.endError=error;
    phase.maxTravel=Math.max(phase.maxTravel,Math.hypot(x-phase.startXY[0],y-phase.startXY[1]));
    // A key press alone is not movement. Both observations must be past 30 seconds.
    if(action==='input'&&ms>30000){
      phase.after30XY??=[x,y];
      phase.travelAfter30=Math.max(phase.travelAfter30??0,Math.hypot(x-phase.after30XY[0],y-phase.after30XY[1]));
    }
  }
  return runs;
}

if(process.argv[1]&&import.meta.url===pathToFileURL(process.argv[1]).href){
  const {logs}=JSON.parse(readFileSync(process.argv[2],'utf8'));
  const runs=soldierRuns(logs);
  if(!runs.length)throw Error('No soldier launch in retained logs');
  for(const {id,peakDrift,phases,summary} of runs){
    console.log({id,peakDrift});
    console.table(phases.map(({startXY,after30XY,...row})=>row));
    console.log(summary.join('\n'));
  }
}
