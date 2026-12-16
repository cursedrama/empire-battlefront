import {selectionLabel} from './selection.mjs';
import {planarFrame,fromHeadingLog} from './heading.mjs';
const $=id=>document.getElementById(id), put=(id,v)=>$(id).textContent=v;
const single=[[1502.872,2095.897,385.6],[1502.872,2095.897,385.6],[1502.872,2095.897,385.6],[1502.872,2095.897,385.6],[1502.872,2095.897,385.6],[1502.872,2095.897,385.6],[1502.872,2095.897,385.6],[1448.899,2101.512,387.383],[1395.959,2169.334,401.094],[1391.571,2127.151,469.83],[1391.571,2127.15,469.837],[1375.145,1969.229,906.308],[1375.145,1969.229,906.308],[1382.153,2036.603,906.308],[1665.63,2127.118,906.308],[1686.183,2324.716,411.566],[1685.675,2319.835,403.205],[1388.743,2171.886,444.253],[1387.468,2159.626,470.372],[1387.198,2157.029,474.266],[1370.772,1999.108,906.308],[1370.772,1999.108,906.308],[1370.772,1999.108,906.308],[1370.772,1999.108,906.308],[1370.772,1999.108,906.308],[1650.547,1717.372,461.934],[1473.467,2071.304,458.807],[1351.905,2199.451,484.009],[1602.131,2233.973,398.848],[1596.484,2179.681,467.598]];
const ms=[0,1015,2015,3031,4031,5047,6047,7047,8062,9078,10078,11094,12094,13109,14109,15125,16125,17125,18140,19140,20156,21156,22172,23172,24172,25187,26187,27203,28203,29219];
const green='#5ee2c2',amber='#ffbf71',keys=['interval','stability','pair','timeout'];
const val=id=>$(id).valueAsNumber, settings=()=>({frames:600,...Object.fromEntries(keys.map(k=>[k,val(k)]))});
function estimate(){put('estimate',(1000/val('interval')).toFixed(1)+' Hz target - Continuous')}
$('settings').oninput=estimate;estimate();
function surface(id){
 const c=$(id),w=c.clientWidth,h=c.clientHeight,d=devicePixelRatio;
 c.width=w*d;c.height=h*d;const g=c.getContext('2d');g.scale(d,d);
 g.font='12px Consolas';g.fillStyle='#96aebb';
 const line=(x,y,a,b,color,width=1)=>{g.strokeStyle=color;g.lineWidth=width;g.beginPath();g.moveTo(x,y);g.lineTo(a,b);g.stroke()};
 return {w,h,g,line};
}
function calibration(){
 const {w,g,line}=surface('compass'),x=w/2,y=78;
 g.strokeStyle='#385362';g.beginPath();g.arc(x,y,62,0,Math.PI*2);g.stroke();
 line(x-70,y,x+70,y,'#385362');line(x,y-70,x,y+70,'#385362');
 g.fillText('+X',x+74,y+4);g.fillText('+Y',x-7,10);
 try{
  const f=planarFrame(val('yaw'),val('up'));
  for(const [a,b,color,label] of [[1,0,green,'R'],[0,1,amber,'U']]){
   const [u,v]=f.toWorld(a,b);line(x,y,x+55*u,y-55*v,color,2);g.fillStyle=color;g.fillText(label,x+67*u-3,y-67*v+4);
  }
  const [a,b]=f.toWorld(val('dx'),val('dy'));
  put('result','ΔX '+a.toFixed(3)+'   ΔY '+b.toFixed(3)+'  ·  '+(val('up')-val('yaw')).toFixed(4)+'°');
 }catch(e){put('result',e.message)}
}
for(const key of ['yaw','up','dx','dy'])$(key).oninput=()=>{put('origin','MANUAL');calibration()};
$('reset').onclick=()=>{$('settings').reset();for(const k of ['yaw','up','dx','dy'])$(k).value=$(k).defaultValue;put('origin','REFERENCE');estimate();calibration()};
let points,logs,meta,addresses,stages,valid,streak,longest,timer,active,busy=false,pose,totalSamples=0,autoCapture=false;
let controlBusy=false,controlConnected=false,lastControl=null;
const desktop=document.documentElement.dataset.desktop==='true';
const freeKeys=['freeX','freeY','freeZ','freeBearing','freePitch','freeRoll'];
let freeActive=false,freeReady=false,freeStopping=false,freeDirty=false,freeTimer,lastFreeEdit=0;
const orbitKeys=['orbitDistance','orbitHeight','orbitBearing','orbitSmooth','orbitAuto'];
function orbitValues(){
 return [...orbitKeys.map(k=>k==='orbitAuto'?Number($(k).value):val(k)),Number($('topDown').checked)];
}
let formationTrace=[];
let following=false,orbitTimer,selection='offline';
function showSelection(){
 put('followId',selectionLabel(controlConnected,members.includes(memberChoice.value)?memberChoice.value:selection,lastControl));
}
$('orbit').onsubmit=e=>e.preventDefault();
$('orbit').oninput=()=>{
 controlButtons();clearTimeout(orbitTimer);
 if(following&&lastControl.ready&&$('orbit').checkValidity())
   orbitTimer=setTimeout(()=>command('follow/settings',{orbit:orbitValues()}),75);
};
$('startFollow').onclick=()=>command('follow/start',{orbit:orbitValues()});
const memberChoice=$('memberChoice');
let members=[];
function updateMembers(ids){
 const choice=selection==='empty'||selection==='offline'?'':memberChoice.value;
 members=ids;
 memberChoice.replaceChildren(new Option('First eligible',''),...ids.map(id=>new Option('#'+id,id)));
 if(choice&&!ids.includes(choice))memberChoice.add(new Option('#'+choice+' (absent)',choice));
 memberChoice.value=choice;
}
memberChoice.onchange=()=>{showSelection();controlButtons()};
$('enterSoldier').onclick=()=>command('soldier/start',{id:memberChoice.value||selection,pick:!!memberChoice.value});
$('exitSoldier').onclick=()=>command('soldier/stop');
$('stopFollow').onclick=()=>{clearTimeout(orbitTimer);command('free-camera/stop')};
$('previewInput').onclick=()=>command('follow/input',{enabled:!lastControl?.inputPreview,layout:document.getElementById('inputLayout').value});
function movementStatus(state){
 const enabled=following&&state.inputPreview;
 const m=state.intent,last=state.lastMove;
 const f=m?.formation;
 $('formation').hidden=!enabled||!f;
 if(f)put('formation',f.error?'Formation unavailable / '+f.error:
  'Team yaw '+f.teamYaw.toFixed(1)+' deg / Member yaw '+f.memberYaw.toFixed(1)+' deg / Slot error '+f.baseError.toFixed(2)+' / With jitter '+f.combinedError.toFixed(2));
 $('inputLayout').disabled=!!enabled;
 if(enabled&&state.inputLayout)$('inputLayout').value=state.inputLayout;
 const layout=state.inputLayout==='numpad'?'8456':'WASD';
 $('inputLast').hidden=!enabled||!last;
 put('previewInput',enabled?'Stop preview':'Preview movement');
 if(!enabled){
   put('inputState','Preview reads movement keys while FoC is focused. No orders are sent. Existing game shortcuts still work.');
   return;
 }
 const keys=v=>[v.forward>0?layout[0]:v.forward<0?layout[2]:'',v.right>0?layout[3]:v.right<0?layout[1]:''].join('')||'Idle';
 put('inputState',m?'Preview only / '+(m.active?keys(m):'Switch to FoC')+' / Team candidate '+m.team:'Waiting for input...');
 if(last)put('inputLast','Last proposal #'+last.id+' / '+keys(last)+' / XYZ '+last.xyz.map(x=>x.toFixed(2)).join(', '));
}
function controlButtons(){
 $('previewInput').disabled=!controlConnected||!following||!lastControl?.ready||!!lastControl?.stopping;
 const blocked=controlBusy||!controlConnected||(busy&&!(meta?.status==='Recording'&&['controller','stream'].includes(meta.mode)));
 const stopping=!!lastControl?.stopping;
 const controlling=controlBusy&&lastControl?.kind==='soldier';
 const absent=memberChoice.value&&!members.includes(memberChoice.value);
 memberChoice.disabled=blocked||!desktop||!members.length;
 $('enterSoldier').disabled=!!absent||blocked||!desktop||!/^\d+$/.test(selection)||meta?.mode!=='controller'||meta?.status!=='Recording';
 $('exitSoldier').disabled=!controlConnected||!controlling||stopping;
 put('soldierStatus',!controlConnected?'Disconnected':!desktop?'Open the desktop panel for live control':
   controlling||lastControl?.kind==='soldier'&&lastControl.phase==='failed'?lastControl.message:
   controlBusy?'Stop the active camera first':absent?'Choose a selected member':$('enterSoldier').disabled?'Waiting for a squad':'Ready to enter');
 $('orbitFields').disabled=controlBusy&&(!following||!lastControl?.ready||stopping);
 $('startFollow').disabled=blocked||!desktop||!/^\d+$/.test(selection)||!$('orbit').checkValidity();
 $('stopFollow').disabled=!controlConnected||!following||stopping;
 $('applyZoom').disabled=blocked||!desktop||!$('editZoom').validity.valid||!Number.isFinite(val('editZoom'));
 $('testZoom').disabled=blocked;
 $('editZoom').disabled=$('zoomSlider').disabled=controlBusy;
 $('copyZoom').disabled=controlBusy||!Number.isFinite(pose?.zoomTarget);
 $('poseFields').disabled=controlBusy&&!freeActive;
 $('freeSeconds').disabled=controlBusy;
 $('applyPose').disabled=blocked||!desktop||!$('freePose').checkValidity();
 $('startFree').disabled=blocked||!desktop||!$('freePose').checkValidity();
 $('stopFree').disabled=!freeActive||freeStopping;
 $('testFreePose').disabled=blocked;
 
 $('copyPose').disabled=(controlBusy&&!freeActive)||!pose?.position||!Number.isFinite(pose.bearing)||!Number.isFinite(pose.pitch);
 if(!desktop&&$('controlStatus').textContent==='READY')put('controlHint','Live control requires Debug-Panel.cmd on your desktop. The fixture is available here.');
}
$('editZoom').oninput=()=>{$('zoomSlider').value=$('editZoom').value;controlButtons()};
$('zoomSlider').oninput=()=>{$('editZoom').value=$('zoomSlider').value;controlButtons()};
$('copyZoom').onclick=()=>{if(Number.isFinite(pose?.zoomTarget)){$('editZoom').value=pose.zoomTarget.toFixed(2);$('zoomSlider').value=$('editZoom').value;}controlButtons()};
$('applyZoom').onclick=()=>command('zoom',{zoom:val('editZoom')});
$('testZoom').onclick=()=>command('zoom-test');
function queueFreePose(){
 freeDirty=true;lastFreeEdit=Date.now();controlButtons();
 clearTimeout(freeTimer);
 if(freeReady&&!freeStopping&&$('freePose').checkValidity())
   freeTimer=setTimeout(()=>command('free-camera/pose',{pose:freeKeys.map(val)}),100);
}
$('freePose').oninput=queueFreePose;
$('startFree').onclick=()=>{
 if(!freeDirty&&pose?.position&&Number.isFinite(pose.bearing)&&Number.isFinite(pose.pitch)){
  [...pose.position,pose.bearing,Math.max(-89,Math.min(89,pose.pitch)),0].forEach((v,i)=>$(freeKeys[i]).value=v.toFixed(3));
 }
 if($('freePose').reportValidity())command('free-camera/start',{pose:freeKeys.map(val)});
};
$('stopFree').onclick=()=>{clearTimeout(freeTimer);freeStopping=true;controlButtons();command('free-camera/stop')};
$('copyPose').onclick=()=>{
 if(!pose?.position||!Number.isFinite(pose.bearing)||!Number.isFinite(pose.pitch))return;
 [...pose.position,pose.bearing,Math.max(-89,Math.min(89,pose.pitch)),0].forEach((value,i)=>$(freeKeys[i]).value=value.toFixed(3));
 queueFreePose();
};
$('applyPose').onclick=()=>{if($('freePose').reportValidity())command('preview',{pose:freeKeys.map(val),seconds:val('freeSeconds')})};
$('testFreePose').onclick=()=>command('free-camera/test');
function displayPose(p){
 pose=p;controlButtons();
 for(const [id,key] of [['rawRotation','rotationRaw'],['bearing','bearing'],['pitch','pitch'],['distance','distance'],['zoom','zoom'],['zoomTarget','zoomTarget'],['pitchRaw','pitchRaw'],['distanceRaw','distanceRaw'],['fovRaw','fovRaw']])put(id,Number.isFinite(p?.[key])?p[key].toFixed(3):'-');
 put('focus',p?.focus?p.focus.map(v=>v.toFixed(2)).join(', '):'-');
 if(p&&Number.isFinite(p.right)&&Number.isFinite(p.bearing)){
   yaw.value=p.right;up.value=p.bearing;put('origin','LIVE LOOK VECTOR');calibration();
 }else if(meta?.mode==='controller'||meta?.mode==='pose-fixture')put('origin','NO LIVE POSE');
}
function clear(mode){
 clearInterval(timer);meta={mode};points=[];logs=[];addresses=new Map();stages=[];valid=streak=longest=totalSamples=0;active=false;displayPose(null);
 $('seek').hidden=mode!=='reference';$('next').hidden=true;
 for(const k of ['source','pid','log','stages','addresses','hint'])put(k,'');
}
let redraw=false;
function draw(){if(!redraw){redraw=true;requestAnimationFrame(()=>{redraw=false;paint()})}}
function paint(){
 const {g,line,w,h}=surface('plot'),data=points.slice(-600),ok=data.filter(p=>p.position);
 for(let x=0;x<w;x+=35)line(x,0,x,h,'#182634');
 for(let y=0;y<h;y+=35)line(0,y,w,y,'#182634');
 g.fillText('Y ↑   X →',12,18);g.fillText('Z / TIME →',12,218);
 line(0,201,w,201,'#344757');
 if(ok.length){
  const bounds=[0,1,2].map(i=>{const a=ok.map(p=>p.position[i]);return [Math.min(...a),Math.max(...a)]});
  const mid=i=>(bounds[i][0]+bounds[i][1])/2,span=i=>bounds[i][1]-bounds[i][0];
  const scale=Math.min((w-60)/Math.max(1,span(0)),146/Math.max(1,span(1)));
  let prev;
  data.forEach(({position:p},i)=>{
   if(!p){prev=null;return}
   const a=w/2+(p[0]-mid(0))*scale,b=101-(p[1]-mid(1))*scale,c=12+(w-24)*i/Math.max(1,data.length-1),d=245-46*(p[2]-mid(2))/Math.max(1,span(2));
   if(prev){line(prev.a,prev.b,a,b,green,2);line(prev.c,prev.d,c,d,amber,2)}
   prev={a,b,c,d};g.fillStyle=green;g.beginPath();g.arc(a,b,i===data.length-1?5:2,0,Math.PI*2);g.fill();
  });
  g.fillStyle='#96aebb';g.fillText('Auto scale • '+Math.round(35/scale)+' units/grid',12,192);
 }
 const p=points.at(-1),ref=meta.mode==='reference';
 ['x','y','z'].forEach((k,i)=>put(k,active&&p?.position?p.position[i].toFixed(3):'—'));
 put('seq',p?.seq??'—');put('gap',longest+' samples');put('accepted',ref?'600 / 600':valid+' / '+totalSamples);
 put('rate',p?.elapsedMs?(1000*p.seq/p.elapsedMs).toFixed(2)+' Hz':'—');
}
function log(text){
 logs.push(text);if(logs.length>2000)logs.splice(0,logs.length-2000);const el=$('log');el.textContent=logs.slice(-100).join('\n');el.scrollTop=el.scrollHeight;
 const stage=text.match(/Stage (\d+) surviving transforms: (\d+) matching gap: (\d+)/);
 if(stage){stages[+stage[1]]=stage[2]+' ('+stage[3]+' paired)';put('stages',stages.join('  →  '))}
 const addr=text.match(/^(?:Dropped )?A=(0x\w+)/);
 if(addr){addresses.set(addr[1],text);$('addresses').replaceChildren(...Array.from(addresses.values(),s=>{const d=document.createElement('div');d.textContent=s;return d}))}
}
function preview(i){
 points=single.slice(0,i+1).map((position,n)=>({position,seq:20*n,elapsedMs:ms[n]}));active=true;$('seek').value=i;draw();
}
function reference(){
 clear('reference');put('status','Recorded trace');put('source','SINGLE · HISTORICAL');put('pid','OFFLINE REPLAY');
 put('hint','30 rounded snapshots from a 600-sample run. Drag the timeline to inspect.');
 put('stages','233 stable  →  1 moved  →  1 zoomed');
 log('A=0x1eafeea8cd0 paired=0 • historical address only');
 log('Tracking valid=600/600 longestGapSamples=0 finalGapSamples=0');
 log('Separate heading test • paired and single agreed • turn 58.7495° • axes 89.9983°');
 preview(29);
}
reference();calibration();window.onresize=()=>{draw();calibration()};
$('seek').oninput=()=>{clearInterval(timer);preview(val('seek'))};
$('replay').onclick=()=>{reference();let i=0;preview(i);timer=setInterval(()=>{preview(++i);if(i===29)clearInterval(timer)},350)};
async function command(action,data={}){
 try{const r=await fetch('/'+action,{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(data)});if(!r.ok)throw Error(await r.text())}catch(e){if(action.startsWith('soldier/'))put('soldierStatus',e.message);else if(action.startsWith('follow/'))put('followHint',e.message);else if(action.startsWith('zoom')||action.startsWith('preview')||action.startsWith('free-camera')){put(action.startsWith('preview')||action.startsWith('free-camera')?'poseHint':'controlHint',e.message);log('[control request error] '+e.message)}else put('hint',e.message)}
}
for(const mode of ['controller','stream','heading','fixture','pose-fixture'])$(mode).onclick=()=>{if($('settings').reportValidity())command('start',{mode,...settings()})};
$('next').onclick=()=>{$('next').hidden=true;command('next')};$('stop').onclick=()=>command('stop');
$('save').onclick=()=>{
 const link=document.createElement('a');link.href=URL.createObjectURL(new Blob([JSON.stringify({meta,points,logs,lastControl,formationTrace,totalSamples,retainedSamples:points.length,angles:[val('yaw'),val('up')]},null,2)],{type:'application/json'}));
 link.download='eb-'+meta.mode+'-'+Date.now()+'.json';link.click();setTimeout(()=>URL.revokeObjectURL(link.href),1000);
};
const events=new EventSource('/events');
events.onopen=()=>{controlConnected=true;showSelection();put('link','LOCAL / TELEMETRY');controlButtons()};
events.onerror=()=>{controlConnected=false;selection='offline';showSelection();controlButtons();put('link','○ RECONNECTING');active=false;displayPose(null);draw()};
events.onmessage=({data})=>{
 const e=JSON.parse(data);
 if(e.enterKey){
  const age=Date.now()-e.enterKey;
  if(age>=0&&age<750&&!$('enterSoldier').disabled)$('enterSoldier').onclick();
  return;
 }
 if('autoCapture' in e){autoCapture=e.autoCapture;$('stop').disabled=!busy&&!autoCapture;}
 if(e.selection!==undefined){selection=e.selection;updateMembers(e.members??(/^\d+$/.test(selection)?[selection]:[]));showSelection();controlButtons();}
 if(e.control){
  const entering=e.control.kind==='follow'&&!following;
  lastControl=e.control;
  following=e.control.kind==='follow'&&e.control.phase==='running';
  if(!following||e.control.stopping)clearTimeout(orbitTimer);
  if(entering&&following)formationTrace=[];
  if(e.control.intent?.formation&&e.control.intent.sample!==formationTrace.at(-1)?.sample){
    formationTrace.push(e.control.intent);
    if(formationTrace.length>600)formationTrace.shift();
  }
  movementStatus(e.control);
  const source=e.control.facingSource;
  $('facingStatus').hidden=!following||!source||source==='fixed';
  if(following&&source&&source!=='fixed'){
    const degrees=e.control.appliedPose?.[3];
    put('facingStatus','Rotation source / '+source+(Number.isFinite(degrees)?' / camera '+degrees.toFixed(1)+' deg':''));
  }
  if(entering&&e.control.orbit){
    e.control.orbit.slice(0,5).forEach((v,i)=>$(orbitKeys[i]).value=v);
    $('topDown').checked=e.control.orbit[5]===1;
  }
  showSelection();
  if(e.control.kind==='follow')put('followHint',e.control.message);
  freeActive=e.control.kind==='free'&&e.control.phase==='running';
  freeReady=freeActive&&!!e.control.ready;freeStopping=freeActive&&!!e.control.stopping;
  if(freeReady&&e.control.appliedPose&&Date.now()-lastFreeEdit>300&&!freeKeys.some(k=>document.activeElement===document.getElementById(k))){
    e.control.appliedPose.forEach((v,i)=>document.getElementById(freeKeys[i]).value=v.toFixed(3));
  }
  if(!freeActive)clearTimeout(freeTimer);
  controlBusy=e.control.phase==='running';put('controlStatus',e.control.phase==='idle'?'READY':e.control.fixture?'TEST '+e.control.phase.toUpperCase():e.control.phase.toUpperCase());
  if(e.control.phase!=='idle'){put('controlHint',e.control.message);if(e.control.kind==='preview'||e.control.kind==='free')put('poseHint',e.control.message);}
  if(e.control.phase==='success'||e.control.phase==='failed'){put('link','LOCAL / TELEMETRY');}
  controlButtons();
 }
 if(e.reset){clear(e.mode);meta=e;draw();put('hint',e.mode==='fixture'?'Simulating a 21-sample dropout.':e.mode==='controller'?'Resolving land controller; no movement prompts.':'Hold still while locating candidates.');if(e.mode==='heading')put('origin','PREVIOUS')}
 if(e.pid){meta.pid=e.pid;put('pid','PID '+e.pid)}
 if(e.log)log(e.log);
 if(e.status){meta.status=e.status;put('status',e.status);controlButtons()}
 if('prompt' in e){put('hint',e.prompt.replace(/press ENTER/i,'click Sample now'));$('next').hidden=!e.prompt}
 if(e.status==='Recording')put('hint','Live capture continues until Stop.');
 if('busy' in e){
  meta.busy=busy=e.busy;controlButtons();for(const k of ['controller','pose-fixture','fixture','stream','heading','replay','controls','reset'])$(k).disabled=busy;
  $('stop').disabled=!busy&&!autoCapture;
  if(!busy){
   $('next').hidden=true;put('hint',e.status==='Waiting for FoC'?'Open an offline land skirmish. Capture will begin automatically.':e.status==='Failed'?'See session log below.':'Recording ended. History retained.');
   if(meta.mode==='heading'&&e.status==='Complete'){
    try{fromHeadingLog(logs.join('\n'));const m=logs[logs.indexOf('Heading geometry consistent')-1].match(/rotatedRight=(\S+) .*screenUp=(\S+)/);
     $('yaw').value=m[1];$('up').value=m[2];put('origin','MEASURED');calibration();
    }catch(err){put('hint',err.message)}
   }
  }
 }
 if(e.frame){active=e.frame.valid;if(e.frame.type==='cameraController')displayPose(active?e.frame:null);put('source',(e.frame.type==='cameraController'?(meta.mode==='pose-fixture'?'POSE FIXTURE':'CONTROLLER'):e.frame.type==='cameraCandidate'?'SINGLE':meta.mode==='fixture'?'SYNTHETIC':'PAIRED')+' · '+(active?'VALID':e.frame.reason.toUpperCase()));if(!active)draw()}
 if(e.sample){
  const [,seq,ms,...xyz]=e.sample.split(' '),position=xyz[0]==='invalid'?null:xyz.slice(0,3).map(Number);
  points.push({seq:+seq,elapsedMs:+ms,position,...(pose&&position?{focus:pose.focus,rotationRaw:pose.rotationRaw,zoom:pose.zoom,zoomTarget:pose.zoomTarget,pitchRaw:pose.pitchRaw,distanceRaw:pose.distanceRaw,fovRaw:pose.fovRaw,bearing:pose.bearing,pitch:pose.pitch,distance:pose.distance}: {})});
  totalSamples++;if(points.length>12000)points.splice(0,points.length-12000);
  if(position){valid++;streak=0}else longest=Math.max(longest,++streak);
  draw();
 }
};
