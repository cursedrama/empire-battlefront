import {readFileSync,writeFileSync} from 'node:fs';
import {formationPreview,delta,length,wrap,degrees,viewRotation} from '../src/fusion.mjs';

// Match observations on the dashboard clock. Never interpolate a missing slot.
export function formationTrace(rows,start,end,model){
  const hosts=rows.foc.filter(r=>r.seq>=start && r.seq<=end);
  if(!Number.isSafeInteger(start)||!Number.isSafeInteger(end)||end<=start||hosts.length!==end-start+1)
    throw Error('Incomplete FoC range');
  const guests=rows.bf2;
  let j=0,origin,first,previous,previousGuest;
  const trace=[];
  for(const host of hosts){
    while(j+1<guests.length && guests[j+1].t<=host.t)j++;
    if(!guests[j]||guests[j].t>host.t)throw Error('Missing guest at start');
    const guest=guests[j];
    if(!origin){
      origin={foc:host,bf2:guest};
      first=host.t;
      previousGuest=j;
      if(!model){
        const rotation=viewRotation(host.camera,guest.camera);
        if(rotation===null)throw Error('No starting view reference');
        model={angle:rotation*Math.PI/180,scale:5.251088};
      }
    }
    if(host.seq!==start+trace.length || previous && (host.t<=previous.t||host.t-previous.t>500))
      throw Error('Discontinuous host stream');
    for(let i=previousGuest+1;i<=j;i++){
      const a=guests[i-1],b=guests[i];
      if(b.seq!==a.seq+1 || b.t<a.t || b.t-a.t>500 || !b.position || b.id!==origin.bf2.id)
        throw Error('Discontinuous guest stream');
    }
    const preview=formationPreview(origin,host,guest,model);
    if(!preview)throw Error('Unavailable pair at FoC sequence '+host.seq);
    trace.push({...preview,ms:host.t-first,seq:host.seq,member:host.position.slice(0,2),skew:host.t-guest.t});
    previous=host;previousGuest=j;
  }
  return trace;
}

if(import.meta.main){
  const [file,start,end]=process.argv.slice(2);
  if(!file||!end)throw Error('Usage: node tools/replay-formation.mjs capture.local.json hostStart hostEnd');
  const data=JSON.parse(readFileSync(file,'utf8').replace(/^\uFEFF/,''));
  const frames=formationTrace(data.rows??data,+start,+end,data.model);
  const peak=frames.reduce((a,b)=>a.memberError>b.memberError?a:b);
  const last=frames.at(-1);
  const max=f=>Math.max(...frames.map(f));
  console.log({samples:frames.length,peak:peak.memberError,peakSeq:peak.seq,final:last.memberError,
    maxSkew:max(r=>r.skew),maxTargetShift:max(r=>length(delta(r.target,frames[0].target))),
    maxBoundedRadius:max(r=>length(delta(r.bounded,r.slot))),outside:frames.filter(r=>r.limited).length,
    endCorrection:last.correction});
  const template=readFileSync(new URL('../panel/formation-replay.html',import.meta.url),'utf8');
  const json=JSON.stringify({frames,peak:peak.ms}).replaceAll('<','\\u003c');
  writeFileSync(new URL('../build/formation-replay.html',import.meta.url),template.replace('/*FRAMES*/',()=>json));
}
