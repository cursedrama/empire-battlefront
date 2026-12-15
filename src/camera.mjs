import { spawn } from 'node:child_process';
import { createInterface } from 'node:readline';
import { fileURLToPath, pathToFileURL } from 'node:url';
import { Bridge } from './bridge.mjs';
import { poseGeometry } from './pose.mjs';

export function cameraFeed(bridge, timeout = 500) {
  let source, last = -1, time = -1, timer, active = false;
  function clear(reason) {
    clearTimeout(timer);
    if (active) bridge.emit('action', source, { valid: false, reason });
    active = false;
  }
  function push(line) {
    const match = /^@(camera|candidate|pose) (\d+) (\d+) (invalid|\S+(?: \S+)*)$/.exec(line);
    if (!match) throw Error('Malformed camera frame');
    const mode = match[1]==='pose'?'cameraController':match[1]==='candidate'?'cameraCandidate':'camera';
    if (source && mode !== source) throw Error('Camera source changed mid-stream');
    source = mode;
    const seq = Number(match[2]), elapsedMs = Number(match[3]);
    if (![seq, elapsedMs].every(Number.isSafeInteger) || seq <= last || elapsedMs < time)
      throw Error('Invalid camera ordering');
    const values = match[4].split(' ').map(Number);
    const position = values.slice(0,3);
    const isPose=mode==='cameraController';
    if (match[4] !== 'invalid' && ((isPose?![9,12].includes(values.length):values.length!==3) || !values.every(Number.isFinite) || /[^0-9eE+. -]/.test(match[4]) || (isPose && (values[7]<-0.001||values[7]>1.001||values[8]<0||values[8]>1))))
      throw Error('Invalid camera coordinates');
    last = seq;
    time = elapsedMs;
    if (match[4] === 'invalid') return clear('invalid');
    clearTimeout(timer);
    active = true;
    timer = setTimeout(() => clear('timeout'), timeout);
    bridge.emit('action', source, { valid: true, seq, elapsedMs, position, space: 'foc-native', ...(isPose?{focus:values.slice(3,6),rotationRaw:values[6],zoom:values[7],zoomTarget:values[8],...(values.length===12?{pitchRaw:values[9],distanceRaw:values[10],fovRaw:values[11]}:{}),...poseGeometry(position,values.slice(3,6))}:{}) });
  }
  return { push, close: () => clear('closed') };
}

export async function runCamera(bridge, target) {
  const fixture = ['--fixture', '--gap-fixture'].includes(target);
  if (!fixture && !/^[1-9]\d*$/.test(target)) throw Error('Expected PID or --fixture');
  const watcher = fileURLToPath(new URL('../build/native/x64/camera_watch.exe', import.meta.url));
  const child = spawn(watcher, fixture ? [target] : [target, '--stream'],
    { stdio: ['inherit', 'pipe', 'inherit'] });
  let failure;
  child.on('error', error => { failure = error; });
  const done = new Promise(resolve => child.once('close', resolve));
  const feed = cameraFeed(bridge);
  try {
    for await (const line of createInterface({ input: child.stdout, crlfDelay: Infinity })) {
      if (line.startsWith('@camera') || line.startsWith('@candidate')) feed.push(line);
      else console.log(line);
    }
    const code = await done;
    if (failure) throw failure;
    if (code === 3) throw Error('Camera tracking lost at end of recording. Check Lost and Tracking lines above.');
    if (code !== 0) throw Error('Watcher exited with code ' + code);
  } finally {
    feed.close();
    if (child.exitCode === null && child.pid) child.kill();
  }
}

if (process.argv[1] && import.meta.url === pathToFileURL(process.argv[1]).href) {
  const bridge = new Bridge();
  let count = 0;
  bridge.attach('action', frame => {
    if (!frame.valid || count++ % 20 === 0) console.log(JSON.stringify(frame));
  });
  try { await runCamera(bridge, process.argv[2]); }
  catch (error) { console.error(error.message); process.exitCode = 1; }
  console.log('Accepted diagnostic samples:', count);
  if (!count) process.exitCode = 1;
}




