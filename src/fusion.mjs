import {poseGeometry} from './pose.mjs';

export const degrees = rad => rad * 180 / Math.PI;
export const ground = (side,[x,y,z]) => side==='foc' ? [x,y] : [-x,z];
export const delta = (p,q) => p.map((v,i)=>v-q[i]);
export const length = p => Math.hypot(...p);
export const wrap = deg => ((deg+180)%360+360)%360-180;
export function viewRotation(host,guest){
  if(!Number.isFinite(host?.bearing) || !Number.isFinite(guest?.bearing))return null;
  return wrap(host.bearing-90-guest.bearing);
}
export function hostFrame(line,member){
  const [,seq,elapsed,...fields]=line.trim().split(/\s+/);
  const values=fields.map(Number);
  let camera=null, position=null, id=null, state='unavailable';
  if(values.length===12 && values.every(Number.isFinite)){
    const eye=values.slice(0,3),focus=values.slice(3,6);
    const {bearing,pitch}=poseGeometry(eye,focus);
    camera={position:eye,focus,bearing,pitch,fovRaw:values[11]};
  }
  if(member?.[1]===seq){
    const xyz=member.slice(3).map(Number);
    if(/^\d+$/.test(member[2]) && xyz.length===3 && xyz.every(Number.isFinite)){
      position=xyz; id=member[2]; state='selected';
    }else if(['empty','no-match'].includes(member[2])) state=member[2];
  }
  return {seq:+seq,elapsedMs:+elapsed,camera,position,id,state};
}
export function guestFrame(row){
  const c=row.camera;
  return {seq:row.seq,elapsedMs:row.elapsedMs,position:row.pose?.position??null,
    id:row.pose ? [row.playerId,row.characterEpoch,row.unitEpoch].join('.') : null,
    state:row.state,body:row.pose ? degrees(row.pose.yawRad):null,
    camera:c ? {position:c.position,bearing:degrees(c.yawRad),pitch:degrees(c.pitchRad),
      h:degrees(c.horizontalFovRad),v:degrees(c.verticalFovRad),zoom:c.zoom}:null};
}
// Fit ground-plane displacement only. Height has no matched reference yet.
export function fit(host,guest){
  if(!host || !guest || length(host)<1e-5 || length(guest)<1e-5) return null;
  return {scale:length(host)/length(guest),
    angle:Math.atan2(host[1]*guest[0]-host[0]*guest[1],host[0]*guest[0]+host[1]*guest[1])};
}
export function project([x,y],{scale,angle}){
  const c=Math.cos(angle),s=Math.sin(angle);
  return [scale*(c*x-s*y),scale*(s*x+c*y)];
}
