import {readFileSync,writeFileSync} from 'node:fs';
import {compareWalks,fit,leg,velocity,degrees,project,unproject,length,delta} from '../src/fusion.mjs';

const [file,hostFit,guestFit,hostCheck,guestCheck,tail]=process.argv.slice(2);
if(!guestCheck)throw Error('Usage: node tools/replay-fusion.mjs capture.local.json hostStart:end guestStart:end hostCheck:end guestCheck:end [guestReplayEnd]');
const data=JSON.parse(readFileSync(file,'utf8').replace(/^\uFEFF/,''));
const rows=data.rows??data;
function path(side,range){
  if(!/^\d+:\d+$/.test(range))throw Error('Use inclusive sequence numbers start:end');
  return leg(rows[side],side,...range.split(':').map(Number));
}
const model=fit(velocity(path('foc',hostFit)),velocity(path('bf2',guestFit)));
if(!model)throw Error('Need two nonzero calibration walks');
const host=path('foc',hostCheck),check=path('bf2',guestCheck);
const guest=tail?path('bf2',guestCheck.split(':')[0]+':'+tail):check;
if(guest.length<check.length)throw Error('Replay end must include check segment');
const metrics=compareWalks(host,check,model);
const anchor=rows.foc.find(r=>r.seq===Number(hostCheck.split(':')[0])).position.slice(0,2);
const projected=guest.map(({ms,xy})=>({ms,xy:project(xy,model)}));
const roundTrip=Math.max(...guest.map(({xy},i)=>length(delta(unproject(projected[i].xy,model),[-xy[0],xy[1]]))));
const report={...metrics,scale:model.scale,rotation:degrees(model.angle),roundTrip,
  duration:check.at(-1).ms,anchor,host,projected};
console.log({...metrics,model,roundTrip});
const html=readFileSync(new URL('../panel/fusion-replay.html',import.meta.url),'utf8');
// Only numeric positions, times and calculated metrics enter the offline report.
writeFileSync(new URL('../build/fusion-replay.html',import.meta.url),html.replace('/*CAPTURE*/',JSON.stringify(report)));
