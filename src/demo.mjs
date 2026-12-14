import net from 'node:net';
import { once } from 'node:events';
import { startBridge, DEFAULT_PIPE } from './server.mjs';
const address = DEFAULT_PIPE + '-' + process.pid;
const server = startBridge(address);
await once(server, 'listening');
function adapter(role) {
  const socket = net.createConnection(address);
  let seq = 0, buffer = '', messages = [], waiters = [];
  socket.setEncoding('utf8');
  const send = (type, extra = {}) => socket.write(JSON.stringify({v:1, type, seq:seq++, ...extra}) + '\n');
  socket.on('data', chunk => {
    buffer += chunk; let i;
    while ((i = buffer.indexOf('\n')) >= 0) {
      const message = JSON.parse(buffer.slice(0, i)); buffer = buffer.slice(i + 1);
      const waiter = waiters.shift(); if (waiter) waiter(message); else messages.push(message);
    }
  });
  socket.on('connect', () => send('hello', {role}));
  return {socket, send, next: () => messages.length ? Promise.resolve(messages.shift()) : new Promise(resolve => waiters.push(resolve))};
}
const rts = adapter('rts'), action = adapter('action');
try {
  console.log(await rts.next(), await action.next());
  rts.send('grant', {entity:'test-unit-1'});
  const grant = await action.next(); console.log(grant);
  await rts.next();
  action.send('motion', {lease:grant.lease,position:[1,0,2]});
  const motion = await rts.next(); console.log('RTS receives:', motion);
  rts.send('state', {lease:grant.lease,position:motion.position});
  console.log('Action receives:', await action.next());
  rts.send('release',{lease:grant.lease});
  console.log(await action.next());
} finally { rts.socket.destroy(); action.socket.destroy(); server.close(); }
