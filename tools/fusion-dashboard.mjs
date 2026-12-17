import {createServer} from 'node:http';
import {spawn} from 'node:child_process';
import {createInterface} from 'node:readline';
import {readFileSync} from 'node:fs';
import {fileURLToPath} from 'node:url';
import {hostFrame,guestFrame} from '../src/fusion.mjs';

const args=process.argv.slice(2);
if(args.length!==3 || !args.every(s=>/^[1-9]\d*$/.test(s))) throw Error('Launch with tools/fusion1.ps1 -Dashboard');
const [pid,base,guest]=args, port=48741, origin='http://127.0.0.1:'+port;
const assets=new Map([['/','panel/fusion.html'],['/ui.mjs','panel/fusion.mjs'],
  ['/fusion.mjs','src/fusion.mjs'],['/pose.mjs','src/pose.mjs']].map(([k,f])=>[k,new URL('../'+f,import.meta.url)]));
const streams={foc:[],bf2:[]}, problems={}, children=[];
const now=()=>Math.round(performance.now());
let lastVisit=now(),stopping=false;
function stop(){
  if(stopping)return;
  stopping=true;
  for(const child of children) if(child.exitCode===null)child.kill();
  clearInterval(timer);
  server.close();
}
function start(side,file,params){
  const child=spawn(fileURLToPath(new URL('../build/native/'+file,import.meta.url)),params,
    {windowsHide:true,stdio:['ignore','pipe','inherit'],env:{...process.env,EB_CONTINUOUS:'1',
      EB_FUSION:'1',EB_INTERVAL:'50',EB_SELECTION:'0',EB_SOLDIER_KEYS:'0'}});
  children.push(child);
  let member,expected=0;
  child.on('error',e=>{problems[side]=e.code});
  child.on('close',()=>{problems[side]??='Reader stopped. Restart dashboard.';if(children.every(c=>c.exitCode!==null))stop()});
  createInterface({input:child.stdout}).on('line',line=>{
    if(problems[side])return;
    try {
      if(side==='foc' && line.startsWith('@member ')){member=line.split(/\s+/);return}
      if(side==='foc' && !line.startsWith('@pose '))return;
      const frame=side==='foc'?hostFrame(line,member):guestFrame(JSON.parse(line));
      if(frame.seq!==expected++)throw Error('Sequence gap');
      const rows=streams[side];
      rows.push({...frame,t:now()});
      if(rows.length>3600)rows.shift();
    }catch{problems[side]='Invalid stream';child.kill()}
  });
}
const server=createServer((req,res)=>{
  res.setHeader('Cache-Control','no-store');
  res.setHeader('Content-Security-Policy',"default-src 'self'; img-src 'self' data:; style-src 'self' 'unsafe-inline'; frame-ancestors 'none'");
  if(req.headers.host!=='127.0.0.1:'+port || (req.headers.origin && req.headers.origin!==origin)){
    res.writeHead(403).end();return;
  }
  const url=new URL(req.url,origin);
  if(req.method==='POST' && url.pathname==='/stop' && req.headers.origin===origin){
    res.end('Stopped');stop();return;
  }
  if(req.method!=='GET'){res.writeHead(405).end();return}
  if(url.pathname==='/frames'){
    lastVisit=now();
    const body={now:lastVisit,problems,session:process.pid};
    for(const side of Object.keys(streams)){
      const cursor=Number(url.searchParams.get(side)??-1);
      body[side]=streams[side].filter(r=>r.seq>cursor);
    }
    res.setHeader('Content-Type','application/json');res.end(JSON.stringify(body));return;
  }
  if(!assets.has(url.pathname)){res.writeHead(404).end();return}
  res.setHeader('Content-Type',url.pathname==='/'?'text/html; charset=utf-8':'text/javascript');
  res.end(readFileSync(assets.get(url.pathname)));
});
const timer=setInterval(()=>{if(now()-lastVisit>180000)stop()},5000);
process.on('SIGINT',stop);
process.on('SIGTERM',stop);
server.listen(port,'127.0.0.1',()=>{
  console.log(origin);
  start('foc','x64/camera_watch.exe',[pid,'--controller-stream',base]);
  start('bf2','x86/probe.exe',['--bf2-player',guest]);
  if(process.env.EB_OPEN_FUSION==='1'){
    spawn('explorer.exe',[origin+'/'],{windowsHide:true,stdio:'ignore'})
      .on('error',()=>console.log('Open '+origin+' in your browser.'));
  }
});
