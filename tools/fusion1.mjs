import {spawn} from 'node:child_process';
import {createInterface} from 'node:readline';
import {fileURLToPath} from 'node:url';

const args = process.argv.slice(2);
const fixture = args.length === 1 && args[0] === '--fixture';
if (!fixture && (args.length !== 3 || !args.every(x => /^[1-9]\d*$/.test(x)))) {
  throw Error('Use tools/fusion1.ps1 for offline capture or --fixture for synthetic data');
}
const [host, base, guest] = args;
const env = {...process.env, EB_SELECTION:'0', EB_SOLDIER_KEYS:'0', EB_CONTINUOUS:'0',
  EB_FRAMES:fixture ? '20' : '600', EB_INTERVAL:'50'};
const children = [];
const start = performance.now();
const latest = {};
let overlap = false;
function fail(message) {
  if (process.exitCode) return;
  process.exitCode = 1;
  console.error(message);
  for (const child of children) if (child.exitCode === null) child.kill();
}
function watch(source, executable, params) {
  const path = fileURLToPath(new URL('../build/native/' + executable, import.meta.url));
  const child = spawn(path, params, {env, windowsHide:true, stdio:['ignore','pipe','inherit']});
  children.push(child);
  let expected = 0, last = -1;
  const tag = source === 'foc' ? '@pose' : '@bf2';
  child.on('error', e => fail(e.message));
  createInterface({input:child.stdout}).on('line', line => {
    if (process.exitCode || !line.startsWith(tag + ' ')) return;
    const [,s,t,...fields] = line.trim().split(/\s+/);
    const seq = Number(s), elapsedMs = Number(t);
    if (seq !== expected || !Number.isSafeInteger(elapsedMs) || elapsedMs < last || elapsedMs < 0)
      return fail(source + ' invalid sequence or time');
    expected++;
    last = elapsedMs;
    const receivedMs = Math.round(performance.now() - start);
    let data;
    if (source === 'bf2') {
      if (!/^[01] 1$/.test(fields.join(' '))) return fail('Invalid guest status');
      data = {pauseFlag:Number(fields[0]), localViews:1};
    } else if (fields.length === 1 && fields[0] === 'invalid') {
      data = null;
    } else {
      const v = fields.map(Number);
      if (v.length !== 12 || !v.every(Number.isFinite)) return fail('Invalid host pose');
      data = {space:'foc-native', eye:v.slice(0,3), focus:v.slice(3,6)};
    }
    latest[source] = data ? receivedMs : undefined;
    if (Math.abs(latest.foc - latest.bf2) <= 100) overlap = true;
    console.log(JSON.stringify({source,fixture,seq,elapsedMs,receivedMs,data}));
  });
  child.on('close', code => {
    if (code !== 0 || expected !== Number(env.EB_FRAMES)) fail(source + ' capture incomplete');
    else if (children.every(c => c.exitCode === 0) && !overlap) fail('No overlapping valid observations');
  });
}
watch('foc','x64/camera_watch.exe',fixture ? ['--controller-fixture'] : [host,'--controller-stream',base]);
watch('bf2','x86/probe.exe',fixture ? ['--bf2-fixture'] : ['--bf2-status',guest]);
process.on('SIGINT', () => fail('Capture stopped'));
const timeout = setTimeout(() => fail('Capture timed out'), 45000);
timeout.unref();
