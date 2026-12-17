import {ground,delta,length,fit,project,degrees,viewRotation,wrap,formationPreview} from './fusion.mjs';
const $=id=>document.getElementById(id), sides=['foc','bf2'], colors=['#62d6ed','#ffb867'];
const num=(n,k=2)=>Number.isFinite(n)?n.toFixed(k):'—', xyz=p=>p?p.map(x=>num(x)).join('   '):'—';
const rows={foc:[],bf2:[]}, latest={}, traces={}, origin={};
let session,stopped=false,paired=false,model={scale:1,angle:0},reference=null,mode='Unscaled preview',lastGood=0;
for(const side of sides){
  const host=side==='foc';
  $(side).innerHTML='<div class="bar"><h2>'+(host?'Forces of Corruption':'Battlefront II')+'</h2><span class="status"></span></div><dl></dl><canvas></canvas><div class="bar"><small>'+(host?'X / Y · Z UP':'−X / Z · Y UP')+'</small><span class="muted"></span></div>';
}
function plot(canvas,paths,heading=null,color='#fff',slot=null){
  const w=canvas.clientWidth,h=canvas.clientHeight,r=devicePixelRatio;
  canvas.width=w*r;canvas.height=h*r;
  const ctx=canvas.getContext('2d');ctx.scale(r,r);
  const points=paths.flatMap(p=>p.line);
  const radius=Math.max(1,slot?72+length(slot):0,...points.map(([x,y])=>Math.max(Math.abs(x),Math.abs(y))));
  const grid=10**Math.floor(Math.log10(radius/2)),step=grid*(radius/grid>6?2:1);
  const scale=(Math.min(w,h)/2-14)/radius;
  ctx.translate(w/2,h/2);
  for(let i=0;i<w/2+h/2;i+=step*scale){
    ctx.strokeStyle=i?'#172635':'#344456';ctx.beginPath();
    for(const a of [i,-i]){ctx.moveTo(a,-h/2);ctx.lineTo(a,h/2);ctx.moveTo(-w/2,a);ctx.lineTo(w/2,a)}
    ctx.stroke();
  }
  if(slot){
    ctx.save();ctx.setLineDash([4,5]);ctx.strokeStyle='#708195';
    ctx.beginPath();ctx.arc(slot[0]*scale,-slot[1]*scale,72*scale,0,Math.PI*2);ctx.stroke();ctx.restore();
  }
  for(const {line,color} of paths){
    if(!line.length)continue;
    ctx.beginPath();ctx.strokeStyle=color;ctx.lineWidth=2;
    for(const [x,y] of line)ctx.lineTo(x*scale,-y*scale);
    ctx.stroke();
    const [x,y]=line.at(-1);ctx.fillStyle=color;ctx.beginPath();ctx.arc(x*scale,-y*scale,4,0,Math.PI*2);ctx.fill();
  }
  if(Number.isFinite(heading)){
    ctx.translate(w/2-44,0);
    ctx.strokeStyle='#415365';ctx.lineWidth=1;ctx.beginPath();ctx.arc(0,0,26,0,2*Math.PI);ctx.stroke();
    ctx.fillStyle='#a2b2c5';ctx.font='10px monospace';ctx.textAlign='center';ctx.fillText('VIEW',0,42);
    ctx.rotate(-heading*Math.PI/180);
    ctx.fillStyle=color;ctx.beginPath();ctx.moveTo(21,0);ctx.lineTo(-11,-8);ctx.lineTo(-6,0);ctx.lineTo(-11,8);ctx.fill();
  }
  return +step.toPrecision(3);
}
function clearStarts(){paired=false;for(const s of sides){origin[s]=null;traces[s]=[]}}
clearStarts();
function mark(){
  if(!sides.every(s=>latest[s]?.position))return;
  for(const s of sides){origin[s]=latest[s];traces[s]=[[0,0]]}
  paired=true;
}
function setModel(m,label){
  model=m;mode=label;
  $('scale').value=+m.scale.toPrecision(8);$('angle').value=+degrees(m.angle).toFixed(5);
}
$('anchor').onclick=mark;
$('rts').onclick=()=>{
  reference=null;
  setModel({scale:5.251088,angle:model.angle},'RTS speed estimate · provisional');
};
$('walk').onclick=()=>{
  reference=null;
  setModel({scale:5.94,angle:model.angle},'Walk speed estimate · provisional');
};
$('align').onclick=()=>{
  const angle=viewRotation(latest.foc?.camera,latest.bf2?.camera);
  if(angle===null)return;
  reference=sides.map(s=>latest[s]);
  setModel({scale:model.scale,angle:angle*Math.PI/180},'View reference · scale retained');
};
$('fit').onclick=()=>{
  const m=fit(traces.foc.at(-1),traces.bf2.at(-1));
  if(!m)return;
  reference=sides.map(s=>({start:origin[s],end:latest[s]}));
  setModel(m,'Endpoint fit · provisional');
};
$('reset').onclick=()=>{reference=null;clearStarts();setModel({scale:1,angle:0},'Unscaled preview')};
for(const id of ['scale','angle'])$(id).onchange=()=>{
  const scale=$('scale').valueAsNumber,deg=$('angle').valueAsNumber;
  if(scale>0 && scale<1e6 && Math.abs(deg)<=3600){reference=null;setModel({scale,angle:deg*Math.PI/180},'Manual preview')}
  else setModel(model,mode);
};
$('save').onclick=()=>{
  const link=document.createElement('a');
  link.href=URL.createObjectURL(new Blob([JSON.stringify({model,mode,reference,paired,origin,rows})],{type:'application/json'}));
  link.download='fusion-'+Date.now()+'.local.json';link.click();setTimeout(()=>URL.revokeObjectURL(link.href),1000);
};
$('stop').onclick=async()=>{
  const response=await fetch('/stop',{method:'POST'});
  if(response.ok){stopped=true;offline('Readers stopped')}
};
function offline(reason){
  clearStarts();
  for(const s of sides)latest[s]=null;
  render({now:0,problems:{foc:reason,bf2:reason}});
}
function render(data){
  for(const [i,s] of sides.entries()){
    const el=$(s),host=!i,a=latest[s],c=a?.camera;
    const status=el.querySelector('.status');
    status.classList.toggle('off',!a);
    status.textContent=a?'● LIVE  '+(data.now-a.t)+' ms':data.problems[s]||'No fresh samples';
    const state=a?.id?'#'+a.id:({empty:'Select a Stormtrooper', 'no-match':'Clear and reselect infantry','no-unit':'Awaiting deployment'})[a?.state]||a?.state||'—';
    const info={'Soldier':state,'Position XYZ':xyz(a?.position),'Camera XYZ':xyz(c?.position),
      [host?'Bearing / pitch':'Yaw / pitch']:num(c?.bearing,1)+'° / '+num(c?.pitch,1)+'°',
      [host?'FOV · raw':'FOV · H / V']:host?num(c?.fovRaw):num(c?.h,1)+'° / '+num(c?.v,1)+'°',
      [host?'Camera focus':'Body yaw']:host?xyz(c?.focus):num(a?.body,1)+'°'};
    el.querySelector('dl').innerHTML=Object.entries(info).map(([k,v])=>'<dt>'+k+'</dt><dd>'+v+'</dd>').join('');
    const heading=Number.isFinite(c?.bearing)?c.bearing+(host?0:90):null;
    const step=plot(el.querySelector('canvas'),[{line:traces[s],color:colors[i]}],heading,colors[i]);
    el.querySelector('.muted').textContent='Grid '+step+'  ·  Δ '+num(traces[s].length?length(traces[s].at(-1)):null);
  }
  const both=latest.foc && latest.bf2;
  const rot=viewRotation(latest.foc?.camera,latest.bf2?.camera);
  $('align').disabled=rot===null;
  $('angles').textContent=rot===null?'Waiting for both cameras':
    'Heading difference after rotation '+num(wrap(rot-degrees(model.angle)))+'°   ·   Pitch difference '+num(latest.foc.camera.pitch-latest.bf2.camera.pitch)+'°   ·   FoC controller vs BF2 view';
  $('sync').textContent=both?'Receipt gap '+Math.abs(latest.foc.t-latest.bf2.t)+' ms':'Waiting for both streams';
  $('anchor').disabled=!sides.every(s=>latest[s]?.position);
  const h=traces.foc.at(-1),g=traces.bf2.at(-1);
  $('fit').disabled=!paired||!fit(h,g);
  $('mode').textContent=(paired?'Starts marked · ':h&&g?'Independent starts · ':'')+mode.toUpperCase();
  $('summary').textContent=h&&g?'FoC Δ '+num(length(h))+' · BF2 Δ '+num(length(g))+' · Projected XY '+xyz(project(g,model))+' · Endpoint gap '+num(length(delta(h,project(g,model))))+' FoC units':'Select and deploy both soldiers to compare displacement.';
  const preview=paired && formationPreview(origin,latest.foc,latest.bf2,model);
  const slot=preview ? delta(preview.slot,origin.foc.position) : null;
  const paths=[{line:traces.foc,color:colors[0]},{line:traces.bf2.map(p=>project(p,model)),color:colors[1]}];
  if(preview){
    const relative=p=>delta(p,origin.foc.position);
    if(preview.limited)paths.push({line:[relative(preview.target),relative(preview.bounded)],color:'#92e3b5'});
    $('world').textContent='FoC target '+xyz(preview.target)+' · Slot distance '+num(preview.distance)+
      ' / 72 · '+(preview.limited?'Boundary XY '+xyz(preview.bounded)+' · Excess '+num(preview.correction):'Inside radius')+
      ' · Soldier to slot '+num(preview.memberError);
  }else $('world').textContent=paired?'Preview unavailable. Check slot, team and receipt gap (≤100 ms).':
    'Mark both starts with a valid formation slot to preview a FoC world position.';
  $('grid').textContent=plot($('overlay'),paths,null,'#fff',slot)+' FoC units / grid';
}
async function update(){
  if(stopped)return;
  try{
    const query=new URLSearchParams(sides.map(s=>[s,rows[s].at(-1)?.seq??-1]));
    const data=await (await fetch('/frames?'+query,{signal:AbortSignal.timeout(1200)})).json();
    if(stopped)return;
    if(session && session!==data.session){location.reload();return}
    session=data.session;
    for(const s of sides){
      for(const a of data[s]){
        const prev=rows[s].at(-1);
        if(!a.position || prev && (prev.id!==a.id || a.seq!==prev.seq+1 || a.t-prev.t>500) ||
           (paired && s==='foc' && a.slot && a.slot.team!==origin.foc.slot?.team)){
          paired=false;origin[s]=null;traces[s]=[];
        }
        if(a.position){
          origin[s]??=a;
          traces[s].push(delta(ground(s,a.position),ground(s,origin[s].position)));
          if(traces[s].length>3600)traces[s].shift();
        }
        rows[s].push(a);
        if(rows[s].length>3600)rows[s].shift();
      }
      const a=rows[s].at(-1);
      latest[s]=a && data.now-a.t<500 && !data.problems[s]?a:null;
      if(!latest[s] && origin[s])clearStarts();
    }
    lastGood=performance.now();render(data);
  }catch(e){if(performance.now()-lastGood>500)offline('Disconnected')}
  if(!stopped)setTimeout(update,150);
}
update();
