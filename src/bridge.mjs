export const VERSION = 1;
export const roles = new Set(['rts', 'action']);
export class Bridge {
  constructor() { this.peers = new Map(); this.lease = null; this.nextLease = 0; }
  attach(role, send) {
    if (!roles.has(role) || this.peers.has(role)) throw Error('invalid or occupied role');
    this.peers.set(role, { send, seq: -1 });
  }
  detach(role) {
    this.peers.delete(role);
    if (this.lease) this.release('disconnect');
  }
  emit(role, type, payload = {}) { this.peers.get(role)?.send({ v: VERSION, type, ...payload }); }
  release(reason) {
    if (!this.lease) return;
    const lease = this.lease; this.lease = null;
    for (const role of roles) this.emit(role, 'released', { lease: lease.id, entity: lease.entity, reason });
  }
  receive(role, m) {
    const p = this.peers.get(role);
    if (!p || m.v !== VERSION || !Number.isSafeInteger(m.seq) || m.seq < 0 || m.seq <= p.seq) throw Error('invalid version or sequence');
    p.seq = m.seq;
    switch (m.type) {
      case 'grant':
        if (role !== 'rts' || this.lease || !this.peers.has('action') || typeof m.entity !== 'string' || !m.entity || m.entity.length > 128) throw Error('invalid grant');
        this.lease = { id: ++this.nextLease, entity: m.entity };
        for (const r of roles) this.emit(r, 'granted', { lease: this.lease.id, entity: m.entity });
        break;
      case 'motion':
      case 'state': {
        const expected = m.type === 'motion' ? 'action' : 'rts';
        if (role !== expected || !this.lease || m.lease !== this.lease.id || !Array.isArray(m.position) || m.position.length !== 3 || !m.position.every(v => typeof v === 'number' && Number.isFinite(v))) throw Error('invalid lease or position');
        this.emit(role === 'rts' ? 'action' : 'rts', m.type, { lease: m.lease, entity: this.lease.entity, position: m.position });
        break;
      }
      case 'release':
        if (!this.lease || m.lease !== this.lease.id) throw Error('invalid release');
        this.release('requested'); break;
      default: throw Error('unknown message');
    }
  }
}
