import net from 'node:net';
import { pathToFileURL } from 'node:url';
import { Bridge, VERSION } from './bridge.mjs';
export const DEFAULT_PIPE = process.platform === 'win32' ? '\\\\.\\pipe\\empire-battlefront-dev' : '/tmp/empire-battlefront-dev.sock';
export function startBridge(address = DEFAULT_PIPE) {
  const bridge = new Bridge();
  const server = net.createServer(socket => {
    let role = null, pending = '';
    socket.setEncoding('utf8');
    const send = m => { if (!socket.destroyed) socket.write(JSON.stringify(m) + '\n'); };
    socket.on('error', () => {});
    socket.on('close', () => { if (role) bridge.detach(role); });
    socket.on('data', chunk => {
      pending += chunk;
      if (pending.length > 65536) { socket.destroy(); return; }
      let i;
      while ((i = pending.indexOf('\n')) >= 0) {
        const line = pending.slice(0, i); pending = pending.slice(i + 1);
        try {
          const m = JSON.parse(line);
          if (!role) {
            if (m.v !== VERSION || m.type !== 'hello') throw Error('expected hello');
            bridge.attach(m.role, send); role = m.role;
            send({ v: VERSION, type: 'ready', role });
          } else bridge.receive(role, m);
        } catch (error) { send({ v: VERSION, type: 'error', message: error.message }); }
      }
    });
  });
  server.listen(address);
  return server;
}
if (process.argv[1] && import.meta.url === pathToFileURL(process.argv[1]).href) {
  const server = startBridge();
  server.on('listening', () => console.log('Bridge ready:', DEFAULT_PIPE));
}
