import {movementReport,formationSample} from './movement-report.mjs';
import http from 'node:http';
import {spawn} from 'node:child_process';
import {readFileSync} from 'node:fs';
import {fileURLToPath} from 'node:url';
import {createInterface} from 'node:readline';
import {cameraFeed} from './camera.mjs';
import {Bridge} from './bridge.mjs';

const root=fileURLToPath(new URL('../',import.meta.url));
const game=process.argv[2] || 'E:\\SteamLibrary\\steamapps\\common\\Star Wars Empire at War';
const desktop=process.env.EB_DESKTOP==='1';
let port=desktop?48732:48731;
const clients=new Set();
let child, controlChild, captureMode, captureRecording=false, waiting=false, history=[], stopped=false;
let controlState={phase:"idle",message:"No command submitted"};
let freeSession=null;
let lastSoldierExit=0;
let autoCapture=desktop, retryTimer, sessionReset=null, sessionStatus={};
let autoSettings={mode:"controller",frames:600,interval:50,stability:.05,pair:.02,timeout:500};
const files=new Map([['/','panel/index.html'],['/icon.svg','panel/icon.svg'],['/ui.mjs','panel/ui.mjs'],['/selection.mjs','panel/selection.mjs'],['/heading.mjs','src/heading.mjs'],['/style.css','panel/style.css']]);
function send(obj){
  const data='data: '+JSON.stringify(obj)+'\n\n';
  if(obj.reset){history=[];sessionReset=data;sessionStatus={};}
  else {
    history.push(data);
    if(history.length>48000)history.splice(0,history.length-48000);
  }
  for(const key of ["status","busy","pid","prompt","selection","members"])if(key in obj)sessionStatus[key]=obj[key];
  for(const res of clients){res.write(data);if(res.writableLength>16*1024*1024)res.destroy();}
}
function launch(cmd,args,env={}){
  const proc=child=spawn(cmd,args,{cwd:root,windowsHide:true,env:{...process.env,...env}});
  proc.on('error',e=>send({log:e.message}));
  proc.stdin.on('error',()=>{});
  createInterface({input:proc.stderr}).on('line',log=>send({log}));
  return proc;
}
function scheduleAuto(delay=3000){
  clearTimeout(retryTimer);
  if(!autoCapture||!clients.size)return;
  retryTimer=setTimeout(()=>{
    if(!autoCapture||!clients.size)return;
    if(child||controlChild){scheduleAuto();return;}
    start(autoSettings);
  },delay);
}
function finish(code){
  child=null;captureMode=null;captureRecording=false;waiting=false;
  send({selection:'offline',members:[],status:stopped?'Stopped':autoCapture?'Waiting for FoC':code===0?'Complete':'Failed',busy:false,autoCapture,log:'Session ended • '+(stopped?'cancelled':'exit '+code)});
  scheduleAuto();
}
function start({mode,frames,interval,stability,pair,timeout}){
  if(!['controller','stream','heading','fixture','pose-fixture'].includes(mode) ||
    [[frames,20,12000],[interval,20,250],[stability,.001,1],[pair,.001,1],[timeout,300,5000]].some(([n,a,b])=>!Number.isFinite(n)||n<a||n>b) ||
    ![frames,interval,timeout].every(Number.isInteger))throw Error('Invalid acquisition settings');
  stopped=false;captureMode=mode;captureRecording=false;
  send({reset:true,mode,selection:'offline',status:'Starting',busy:true,autoCapture,log:mode.endsWith('fixture')?'Synthetic test':game,settings:{frames,interval,stability,pair,timeout}});
  function watch(pid,base){
    const bridge=new Bridge();
    bridge.attach('action',frame=>send({frame}));
    const feed=cameraFeed(bridge,timeout);
    const proc=launch('build/native/x64/camera_watch.exe',pid?(mode==='controller'?[pid,'--controller-stream',base]:[pid,'--'+mode]):[mode==='pose-fixture'?'--pose-fixture':'--gap-fixture'],
      {EB_SOLDIER_KEYS:desktop?"1":"0",EB_SELECTION:mode==="controller"?"1":"0",EB_CONTINUOUS:pid&&["controller","stream"].includes(mode)?"1":"0",EB_FRAMES:String(frames),EB_INTERVAL:String(interval),EB_PAIR:String(pair),EB_STABILITY:String(stability)});
    captureRecording=!!pid&&mode==='controller';
    send({status:pid?(mode==='controller'?'Recording':'Discovering'):'Testing',pid});
    createInterface({input:proc.stdout}).on('line',log=>{
      if(log==='@soldier-toggle'){
        if(!desktop||mode!=='controller'||child!==proc||!captureRecording)return;
        // Native F8 also stops the observer independently if capture stalls.
        if(freeSession?.soldier){requestFreeStop();return;}
        if(controlChild||Date.now()-lastSoldierExit<500)return;
        // Transient only. Never replay a key press in event history.
        const client=clients.values().next().value;
        client?.write('data: '+JSON.stringify({enterKey:Date.now()})+'\n\n');
        return;
      }
      const selected=/^@selection (empty|unavailable|unsupported|\d+(?:,\d+)*)$/.exec(log);
      if(selected&&mode==='controller'){
        const members=/^\d/.test(selected[1])?selected[1].split(','):[];
        send({selection:members[0]??selected[1],members});
        return;
      }
      if(/^@(camera|candidate|pose) /.test(log)){
        try{feed.push(log);send({sample:log});}catch(e){send({log:e.message});proc.kill();}
      }else{
        if(/^Recording/.test(log))captureRecording=true;
        if(/press ENTER/i.test(log))waiting=true;
        send({log,...(waiting?{prompt:log}:{}),...(/^Recording/.test(log)?{status:'Recording'}:{})});
      }
    });
    proc.on('close',code=>{feed.close();finish(code);});
  }
  if(mode.endsWith('fixture'))return watch();
  const verify=launch('powershell.exe',['-NoProfile','-NonInteractive','-File','tools/watch-foc-camera.ps1','-GameRoot',game,'-VerifyOnly',...(mode==='controller'?['-Controller']:[])]);
  let id='';
  verify.stdout.on('data',chunk=>id+=chunk);
  verify.on('close',code=>{
    const match=(mode==='controller'?/^(\d+) (\d+)$/:/^(\d+)$/).exec(id.trim());
    if(stopped||code!==0||!match)return finish(1);
    watch(match[1],match[2]);
  });
}
function updateControl(state){
  controlState=state;send({control:state});
}
function requestFreeStop(){
  if(!freeSession||freeSession.stopping)return;
  freeSession.stopping=true;
  clearTimeout(freeSession.timer);
  if(freeSession.proc?.stdin.writable)freeSession.proc.stdin.end("STOP\n");
  updateControl({...controlState,message:"Restoring the RTS camera…",stopping:true});
}
function validFreePose(pose,follow=false){
  return Array.isArray(pose)&&pose.length===6&&pose.every(Number.isFinite)&&
    pose.slice(0,3).every(v=>Math.abs(v)<=100000)&&Math.abs(pose[3])<=360&&(Math.abs(pose[4])<=89||(follow&&pose[4]===-90))&&Math.abs(pose[5])<=180;
}
function validateOrbit(v){
  const limits=[[5,250],[1,150],[-180,180],[0,500],[0,1],[0,1]];
  if(!Array.isArray(v)||![4,5,6].includes(v.length)||!v.slice(4).every(Number.isInteger)||!v.every((n,i)=>Number.isFinite(n)&&n>=limits[i][0]&&n<=limits[i][1]))throw Error('Invalid follow settings');
}
function previewInput(enabled,layout='numpad'){
  if(!['numpad','wasd'].includes(layout))throw Error('Unknown movement layout');
  if(typeof enabled!=='boolean'||!freeSession?.follow||freeSession.stopping||!controlState.ready||
     !freeSession.proc?.stdin.writable)throw Error('Start following a soldier first');
  freeSession.proc.stdin.write('INPUT '+(enabled?(layout==='numpad'?2:1):0)+'\n');
}
function changeOrbit(v){
  validateOrbit(v);
  if(!freeSession?.follow||freeSession.stopping||!freeSession.proc?.stdin.writable)throw Error('Follow mode is inactive');
  freeSession.proc.stdin.write('FOLLOW '+v.join(' ')+'\n');
  updateControl({...controlState,orbit:v});
}
function sendFreePose(pose){
  if(freeSession?.follow||freeSession?.soldier)throw Error('Exit soldier mode before editing the free camera');
  if(!freeSession||freeSession.stopping||!freeSession.proc)throw Error("Free camera is not active");
  if(!validFreePose(pose))throw Error("Invalid camera pose");
  freeSession.latest=pose;
  function flush(){
    if(!freeSession||freeSession.stopping||!freeSession.proc?.stdin.writable)return;
    freeSession.timer=null;
    if(!freeSession.latest)return;
    if(freeSession.proc.stdin.writableLength>4096){freeSession.timer=setTimeout(flush,33);return;}
    const value=freeSession.latest;freeSession.latest=null;
    freeSession.proc.stdin.write("POSE "+value.join(" ")+"\n");
  }
  if(!freeSession.timer)freeSession.timer=setTimeout(flush,33);
}
function cameraControl(data,kind,fixture=false){
  const follow=kind==='follow';
  const soldier=kind==='soldier';
  if(soldier){
    const selected=data.pick===true?sessionStatus.members?.includes(data.id):data.id===sessionStatus.selection;
    if(!captureRecording||captureMode!=='controller'||typeof data.id!=='string'||!/^\d+$/.test(data.id)||!selected)
      throw Error('Select one friendly Stormtrooper squad in live capture.');
  }
  const movement=movementReport();
  let pendingFormation=null;
  const interactive=kind==="free"||follow||soldier;
  if(follow)validateOrbit(data.orbit);
  const preview=kind==="preview"||interactive;
  const zoom=fixture?0.65:data.zoom;
  const pose=fixture?[1000,2000,300,90,-20,10]:data.pose;
  const seconds=fixture?0.5:data.seconds;
  const details=soldier?{kind,soldier:data.id}:follow?{kind,orbit:data.orbit}:interactive?{kind,pose}:preview?{kind,pose,seconds}:{kind,zoom};
  if(controlChild)throw Error('A camera command is already running');
  if(interactive&&!fixture&&!clients.size)throw Error("Keep the dashboard connected during free camera");
  if(child&&!(captureRecording&&['controller','stream'].includes(captureMode)))throw Error('Wait for live recording or finish the current diagnostic');
  if(!fixture&&!desktop)throw Error('Live camera control requires the desktop panel');
  if(!fixture&&!preview&&(!Number.isFinite(zoom)||zoom<0||zoom>1))throw Error('Enter a zoom target from 0 to 1');
  if(!fixture&&!follow&&!soldier&&preview&&(!validFreePose(pose)||(!interactive&&(!Number.isFinite(seconds)||seconds<1||seconds>15))))throw Error("Invalid XYZ, bearing, pitch, roll or preview duration");
  if(interactive)freeSession={follow,soldier,proc:null,latest:null,timer:null,stopping:false};
  const output=[];
  const onLine=log=>{
    output.push(log);if(output.length>400)output.shift();send({log:'['+kind+'] '+log});
  };
  updateControl({phase:'running',...details,fixture,message:fixture?'Running disposable native fixture':'Switch back to the running land battle now. Waiting up to 20 seconds for active camera updates.'});
  function finishControl(code,confirmed,clean){
    if(soldier)lastSoldierExit=Date.now();
    controlChild=null;
    if(interactive){clearTimeout(freeSession?.timer);freeSession=null;}
    const ok=code===0&&confirmed&&clean;
    const useful=output.filter(l=>l.trim()&&!/^\s*(?:\+|At |CategoryInfo|FullyQualifiedErrorId)/.test(l));
    const detail=useful.slice(-4).join(' | ');
    if(follow){
      details.movement=movement.report;
      onLine('Movement summary '+JSON.stringify(movement.report));
    }
    updateControl({phase:ok?'success':'failed',...details,fixture,exitCode:code,confirmed,clean,output,
      message:ok?(soldier?'Soldier control ended. RTS camera restored.':fixture?'Fixture passed; no game changed':preview?'Custom pose copied and normal camera restored':'Engine accepted target; original update resumed and debugger detached'):
      'Command failed (exit '+code+'). '+(detail||'No native output')});
  }
  function observe(pid,base){
    let confirmed=false,clean=false;
    const proc=controlChild=spawn('build/native/x64/camera_observe.exe',
      soldier?[pid,base,'--soldier-control',data.pick===true?'pick='+data.id:data.id]:fixture?[interactive?'--interactive-self-test':preview?'--preview-self-test':'--entry-self-test']:follow?[pid,base,'--follow',...data.orbit.map(String)]:interactive?[pid,base,'--render-interactive',...pose.map(String)]:preview?[pid,base,'--render-preview',...pose.map(String),String(seconds)]:[pid,base,'--entry-zoom',String(zoom)],
      {cwd:root,windowsHide:true,detached:true,stdio:[interactive?'pipe':'ignore','pipe','pipe']});
    if(interactive){freeSession.proc=proc;proc.stdin.on('error',()=>{});if(freeSession.stopping)proc.stdin.end('STOP\n');}
    function line(log){
      if(soldier&&/^Soldier switched \d+$/.test(log)){
        details.soldier=log.split(' ')[2];
        updateControl({...controlState,soldier:details.soldier});
        onLine(log);return;
      }
      if(soldier&&log.startsWith('Soldier status ')){
        if(!controlState.stopping)updateControl({...controlState,message:log.slice(15)});
        return;
      }
      if(soldier&&log==='Free camera stopping.')requestFreeStop();
      if(soldier&&log.startsWith('Free camera pose applied revision=')){
        updateControl({...controlState,ready:true});
        return;
      }
      if(follow&&/^Input layout (numpad|wasd)$/.test(log)){
        const inputLayout=log.split(' ')[2];
        movement.report.layout=inputLayout;
        updateControl({...controlState,inputLayout});
        onLine(log);return;
      }
      if(follow&&/^Input preview [01]$/.test(log)){
        if(log.endsWith('1'))movement.report.enabled=true;
        onLine(log);
        updateControl({...controlState,inputPreview:log.endsWith('1'),intent:null,lastMove:null});
        return;
      }
      if(follow&&log.startsWith('Formation ')){
        pendingFormation=formationSample(log,controlState.soldier)||
          {error:log.startsWith('Formation unavailable ')?log.slice(22):'invalid'};
        return;
      }
      if(follow&&log.startsWith('Intent ')){
        const formation=pendingFormation;pendingFormation=null;
        if(!controlState.inputPreview||controlState.stopping)return;
        const [,id,team,active,f,r,...xyz]=log.split(' ');
        if(id!==controlState.soldier||xyz.length!==3||!xyz.every(x=>Number.isFinite(Number(x))))return;
        const intent={sample:movement.report.samples+1,id,team,active:active==='1',forward:+f,right:+r,xyz:xyz.map(Number)};
        if(formation&&(formation.error||team===formation.team+'(both)')){
          intent.formation=formation;
          if(formation.error!==undefined&&movement.report.formationError!==formation.error)
            onLine('Formation unavailable '+formation.error);
          movement.report.formationError=formation.error;
        }
        const transition=movement.record(intent);
        if(transition)onLine(transition);
        const lastMove=intent.active&&(intent.forward||intent.right)?intent:controlState.lastMove;
        updateControl({...controlState,intent,lastMove});
        return;
      }
      if(follow&&log.startsWith('Facing source ')){
        updateControl({...controlState,facingSource:log.slice(14)});
        return;
      }
      if(follow&&log.startsWith('Following soldier ')){
        updateControl({...controlState,soldier:log.split(' ').pop(),message:log});
      }
      if(follow&&log.startsWith('Follow target lost'))updateControl({...controlState,stopping:true,message:log});
      if(interactive&&log.startsWith('Free camera pose applied revision=')){
        const match=/revision=(\d+).* pose=(.*)$/.exec(log);
        if(match){
          const current=match[2].split(' ').map(Number);
          if(validFreePose(current,follow)){
            updateControl({...controlState,phase:'running',ready:true,appliedPose:current,revision:+match[1],message:controlState.stopping?controlState.message:follow?'Following soldier '+controlState.soldier:'Free camera active'});
            if(fixture&&+match[1]===1){const session=freeSession;setTimeout(()=>{if(freeSession===session&&!session.stopping)sendFreePose([1100,2100,320,110,-15,5])},1800);}
            if(fixture&&+match[1]===2)requestFreeStop();
          }
        }
        return;
      }
      if(interactive&&log.startsWith('Free camera progress '))return;
      onLine(log);
      if(preview){
        const summary=/^Preview writes=(\d+) copies=(\d+) restored=1$/.exec(log);
        if(summary&&+summary[1]>0&&summary[1]===summary[2])confirmed=true;
        if(/^Preview progress /.test(log))updateControl({phase:'running',...details,fixture,message:log});
      }else if(/Engine zoom returned\..*verified=1 originalUpdate=resumed/.test(log))confirmed=true;
      if(/cleanup=ok/.test(log))clean=true;
    }
    createInterface({input:proc.stdout}).on('line',line);
    createInterface({input:proc.stderr}).on('line',line);
    proc.on('error',e=>line(e.message));
    proc.on('close',code=>finishControl(code,confirmed,clean));
  }
  if(fixture)return observe();
  // Keep verification separate from the native observer, using the same PID/base
  // resolver as direct capture. The actual engine call runs directly, not via PS.
  const verify=controlChild=spawn('powershell.exe',['-NoProfile','-NonInteractive','-File','tools/watch-foc-camera.ps1',
    '-GameRoot',game,'-VerifyOnly','-Controller'],{cwd:root,windowsHide:true,stdio:['ignore','pipe','pipe']});
  let identity='';
  verify.stdout.on('data',buf=>identity+=buf.toString());
  createInterface({input:verify.stderr}).on('line',onLine);
  verify.on('error',e=>onLine(e.message));
  verify.on('close',code=>{
    const match=/^(\d+) (\d+)$/.exec(identity.trim());
    if(code!==0||!match){
      onLine('Process verification failed'+(identity.trim()?': '+identity.trim():''));
      return finishControl(code||2,false,false);
    }
    if(soldier&&(!captureRecording||match[1]!==sessionStatus.pid||!sessionStatus.members?.includes(data.id))){
      onLine('Capture or soldier changed before entry.');
      return finishControl(2,false,false);
    }
    if(interactive&&freeSession.stopping){onLine('Free camera cancelled before launch');return finishControl(0,false,true);}
    onLine('Verified FoC PID '+match[1]+'; launching native '+kind);
    observe(match[1],match[2]);
  });
}
const server=http.createServer(async(req,res)=>{
  const host='127.0.0.1:'+port;
  res.setHeader('Cache-Control','no-store');
  res.setHeader('Content-Security-Policy',"default-src 'self'; frame-ancestors 'none'; object-src 'none'");
  if(req.headers.host!==host)return res.writeHead(403).end();
  if(req.method==='GET'&&files.has(req.url)){
    const type=req.url==='/'?'text/html':req.url.endsWith('css')?'text/css':req.url.endsWith('svg')?'image/svg+xml':'text/javascript';
    const file=readFileSync(root+files.get(req.url));
    const body=req.url==='/'&&desktop?file.toString().replace('<html ','<html data-desktop="true" '):file;
    return res.writeHead(200,{'Content-Type':type+';charset=utf-8'}).end(body);
  }
  if(req.method==='GET'&&req.url==='/events'){
    res.writeHead(200,{'Content-Type':'text/event-stream'});
    res.write(': ready\n\n'+(sessionReset||'')+history.join('')+'data: '+JSON.stringify({...sessionStatus,autoCapture,control:controlState})+'\n\n');clients.add(res);
    if(autoCapture&&!child)scheduleAuto(0);
    res.on('close',()=>{clients.delete(res);if(!clients.size&&freeSession?.soldier)requestFreeStop();setTimeout(()=>{if(!clients.size){requestFreeStop();clearTimeout(retryTimer);if(child){stopped=true;child.kill();}}},5000).unref();});return;
  }
  if(req.method!=='POST'||req.headers.origin!=='http://'+host||req.headers['content-type']!=='application/json')return res.writeHead(403).end();
  try{
    let body='';for await(const chunk of req){body+=chunk;if(body.length>1024)throw Error('Request too long');}
    const data=JSON.parse(body);
    if(req.url==='/start'&&!child&&!controlChild){clearTimeout(retryTimer);autoCapture=data.mode==='controller'&&desktop;if(autoCapture)autoSettings={...data};start(data);}
    else if(req.url==='/zoom')cameraControl(data,'zoom');
    else if(req.url==='/zoom-test')cameraControl(data,'zoom',true);
    else if(req.url==='/preview')cameraControl(data,'preview');
    else if(req.url==='/preview-test')cameraControl(data,'preview',true);
    else if(req.url==='/follow/start')cameraControl(data,'follow');
    else if(req.url==='/soldier/start')cameraControl(data,'soldier');
    else if(req.url==='/soldier/stop'&&freeSession?.soldier)requestFreeStop();
    else if(req.url==='/follow/input')previewInput(data.enabled,data.layout);
    else if(req.url==='/follow/settings')changeOrbit(data.orbit);
    else if(req.url==='/free-camera/start')cameraControl(data,'free');
    else if(req.url==='/free-camera/test')cameraControl(data,'free',true);
    else if(req.url==='/free-camera/pose')sendFreePose(data.pose);
    else if(req.url==='/free-camera/stop'&&freeSession)requestFreeStop();
    else if(req.url==='/next'&&waiting&&child){waiting=false;send({prompt:'',status:'Sampling'});child.stdin.write('\n');}
    else if(req.url==='/stop'&&(child||autoCapture)){autoCapture=false;clearTimeout(retryTimer);stopped=true;send({autoCapture:false});if(child)child.kill();else send({status:'Stopped',busy:false});}
    else throw Error('Action unavailable');
    res.end('OK');
  }catch(e){if(/^\/(zoom|preview)(-test)?$/.test(req.url))send({log:'[camera control rejected] '+e.message});res.writeHead(400).end(e.message);}
});
server.on('error',error=>{
  if(!desktop||error.code!=='EADDRINUSE'||port>=65535)throw error;
  server.listen(++port,'127.0.0.1');
});
server.once('listening',()=>console.log('Empire Battlefront panel - native zoom v2 - http://127.0.0.1:'+port));
server.listen(port,'127.0.0.1');
process.on('SIGINT',()=>{if(controlChild){requestFreeStop();console.log('Camera command still running. Wait for cleanup before stopping this server.');return;}process.exit(0);});
process.on('exit',()=>child?.kill());
