import http from 'node:http';
import {spawn} from 'node:child_process';
import {readFileSync} from 'node:fs';
import {fileURLToPath} from 'node:url';
import {createInterface} from 'node:readline';
import {cameraFeed} from './camera.mjs';
import {Bridge} from './bridge.mjs';

const root=fileURLToPath(new URL('../',import.meta.url));
const game=process.argv[2] || 'E:\\SteamLibrary\\steamapps\\common\\Star Wars Empire at War';
const port=process.env.EB_DESKTOP==='1'?48732:48731;
const host='127.0.0.1:'+port, clients=new Set();
let child, controlChild, captureMode, captureRecording=false, waiting=false, history=[], stopped=false;
let controlState={phase:"idle",message:"No command submitted"};
const files=new Map([['/','panel/index.html'],['/icon.svg','panel/icon.svg'],['/ui.mjs','panel/ui.mjs'],['/heading.mjs','src/heading.mjs'],['/style.css','panel/style.css']]);
function send(obj){
  const data='data: '+JSON.stringify(obj)+'\n\n';
  if(obj.reset)history=[];
  history.push(data);
  // One bounded session, retained for reconnects including discovery and settings.
  for(const res of clients)res.write(data);
}
function launch(cmd,args,env={}){
  const proc=child=spawn(cmd,args,{cwd:root,windowsHide:true,env:{...process.env,...env}});
  proc.on('error',e=>send({log:e.message}));
  proc.stdin.on('error',()=>{});
  createInterface({input:proc.stderr}).on('line',log=>send({log}));
  return proc;
}
function finish(code){
  child=null;captureMode=null;captureRecording=false;waiting=false;
  send({status:stopped?'Stopped':code===0?'Complete':'Failed',busy:false,log:'Session ended • '+(stopped?'cancelled':'exit '+code)});
}
function start({mode,frames,interval,stability,pair,timeout}){
  if(!['controller','stream','heading','fixture','pose-fixture'].includes(mode) ||
    [[frames,20,12000],[interval,20,250],[stability,.001,1],[pair,.001,1],[timeout,300,5000]].some(([n,a,b])=>!Number.isFinite(n)||n<a||n>b) ||
    ![frames,interval,timeout].every(Number.isInteger))throw Error('Invalid acquisition settings');
  stopped=false;captureMode=mode;captureRecording=false;
  send({reset:true,mode,status:'Starting',busy:true,log:mode.endsWith('fixture')?'Synthetic test':game,settings:{frames,interval,stability,pair,timeout}});
  function watch(pid,base){
    const bridge=new Bridge();
    bridge.attach('action',frame=>send({frame}));
    const feed=cameraFeed(bridge,timeout);
    const proc=launch('build/native/x64/camera_watch.exe',pid?(mode==='controller'?[pid,'--controller-stream',base]:[pid,'--'+mode]):[mode==='pose-fixture'?'--pose-fixture':'--gap-fixture'],
      {EB_FRAMES:String(frames),EB_INTERVAL:String(interval),EB_PAIR:String(pair),EB_STABILITY:String(stability)});
    captureRecording=!!pid&&mode==='controller';
    send({status:pid?(mode==='controller'?'Recording':'Discovering'):'Testing',pid});
    createInterface({input:proc.stdout}).on('line',log=>{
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
function zoomControl(data,fixture=false){
  const zoom=fixture?0.65:data.zoom;
  if(controlChild)throw Error('A camera command is already running');
  if(child&&!(captureRecording&&['controller','stream'].includes(captureMode)))throw Error('Wait for live recording or finish the current diagnostic');
  if(!fixture&&(port!==48732||!Number.isFinite(zoom)||zoom<0||zoom>1))
    throw Error('Use the desktop panel and enter a target from 0 to 1');
  const output=[];
  const onLine=log=>{
    output.push(log);send({log:'[zoom] '+log});
  };
  updateControl({phase:'running',zoom,fixture,message:fixture?'Running disposable native fixture':'Switch back to the running land battle now. Waiting up to 20 seconds for active camera updates.'});
  function finishControl(code,confirmed,clean){
    controlChild=null;
    const ok=code===0&&confirmed&&clean;
    const useful=output.filter(l=>l.trim()&&!/^\s*(?:\+|At |CategoryInfo|FullyQualifiedErrorId)/.test(l));
    const detail=useful.slice(-4).join(' | ');
    updateControl({phase:ok?'success':'failed',zoom,fixture,exitCode:code,confirmed,clean,output,
      message:ok?(fixture?'Fixture passed; no game changed':'Engine accepted target; original update resumed and debugger detached'):
      'Command failed (exit '+code+'). '+(detail||'No native output')});
  }
  function observe(pid,base){
    let confirmed=false,clean=false;
    const proc=controlChild=spawn('build/native/x64/camera_observe.exe',
      fixture?['--entry-self-test']:[pid,base,'--entry-zoom',String(zoom)],
      {cwd:root,windowsHide:true,detached:true,stdio:['ignore','pipe','pipe']});
    function line(log){
      onLine(log);
      if(/Engine zoom returned\..*verified=1 originalUpdate=resumed/.test(log))confirmed=true;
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
    onLine('Verified FoC PID '+match[1]+'; launching native EntryZoom');
    observe(match[1],match[2]);
  });
}
http.createServer(async(req,res)=>{
  res.setHeader('Cache-Control','no-store');
  res.setHeader('Content-Security-Policy',"default-src 'self'; frame-ancestors 'none'; object-src 'none'");
  if(req.headers.host!==host)return res.writeHead(403).end();
  if(req.method==='GET'&&files.has(req.url)){
    const type=req.url==='/'?'text/html':req.url.endsWith('css')?'text/css':req.url.endsWith('svg')?'image/svg+xml':'text/javascript';
    return res.writeHead(200,{'Content-Type':type+';charset=utf-8'}).end(readFileSync(root+files.get(req.url)));
  }
  if(req.method==='GET'&&req.url==='/events'){
    res.writeHead(200,{'Content-Type':'text/event-stream'});
    res.write(': ready\n\n'+history.join('')+'data: '+JSON.stringify({control:controlState})+'\n\n');clients.add(res);
    res.on('close',()=>{clients.delete(res);setTimeout(()=>{if(!clients.size&&child){stopped=true;child.kill();}},5000).unref();});return;
  }
  if(req.method!=='POST'||req.headers.origin!=='http://'+host||req.headers['content-type']!=='application/json')return res.writeHead(403).end();
  try{
    let body='';for await(const chunk of req){body+=chunk;if(body.length>1024)throw Error('Request too long');}
    const data=JSON.parse(body);
    if(req.url==='/start'&&!child&&!controlChild)start(data);
    else if(req.url==='/zoom')zoomControl(data);
    else if(req.url==='/zoom-test')zoomControl(data,true);
    else if(req.url==='/next'&&waiting&&child){waiting=false;send({prompt:'',status:'Sampling'});child.stdin.write('\n');}
    else if(req.url==='/stop'&&child){stopped=true;child.kill();}
    else throw Error('Action unavailable');
    res.end('OK');
  }catch(e){if(req.url==='/zoom'||req.url==='/zoom-test')send({log:'[zoom rejected] '+e.message});res.writeHead(400).end(e.message);}
}).listen(port,'127.0.0.1',()=>console.log('Empire Battlefront panel - native zoom v2 - http://'+host));
process.on('SIGINT',()=>{if(controlChild){console.log('Camera command still running. Wait for cleanup before stopping this server.');return;}process.exit(0);});
process.on('exit',()=>child?.kill());








