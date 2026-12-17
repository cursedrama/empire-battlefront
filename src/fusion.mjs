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
  let camera=null, position=null, id=null, state='unavailable',slot=null;
  if(values.length===12 && values.every(Number.isFinite)){
    const eye=values.slice(0,3),focus=values.slice(3,6);
    const {bearing,pitch}=poseGeometry(eye,focus);
    camera={position:eye,focus,bearing,pitch,fovRaw:values[11]};
  }
  if(member?.[1]===seq){
    const xyz=member.slice(3,6).map(Number);
    if(/^\d+$/.test(member[2]) && [6,9].includes(member.length) && xyz.every(Number.isFinite)){
      position=xyz; id=member[2]; state='selected';
      const xy=member.slice(7).map(Number);
      if(/^\d+$/.test(member[6]) && xy.length===2 && xy.every(Number.isFinite))
        slot={team:member[6],xy};
    }else if(['empty','no-match'].includes(member[2])) state=member[2];
  }
  return {seq:+seq,elapsedMs:+elapsed,camera,position,id,state,slot};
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

// Return native BF2 X,Z displacement, undoing both the fit and X reflection.
export function unproject(xy,{scale,angle}){
  const [x,z]=project(xy,{scale:1/scale,angle:-angle});
  return [-x,z];
}
export function targetXY(anchor,displacement,model){
  const [x,y]=project(displacement,model);
  return [anchor[0]+x,anchor[1]+y];
}

// Diagnostic geometry only. The host still owns collision and pathfinding.
export function formationPreview(origin,host,guest,model){
  const valid=r=>r?.id && r.position?.length===3 && r.position.every(Number.isFinite);
  if(![origin?.foc,origin?.bf2,host,guest].every(valid) ||
    host.id!==origin.foc.id || guest.id!==origin.bf2.id ||
    !host.slot?.team || host.slot.team!==origin.foc.slot?.team ||
    host.slot.xy?.length!==2 || !host.slot.xy.every(Number.isFinite) ||
    !Number.isFinite(host.t) || !Number.isFinite(guest.t) || Math.abs(host.t-guest.t)>100 ||
    !Number.isFinite(model?.scale) || model.scale<=0 || !Number.isFinite(model.angle))return null;
  const movement=delta(ground('bf2',guest.position),ground('bf2',origin.bf2.position));
  const target=targetXY(origin.foc.position,movement,model);
  const slot=host.slot.xy, offset=delta(target,slot), distance=length(offset);
  if(!Number.isFinite(distance))return null;
  const limited=distance>72;
  const bounded=limited?slot.map((x,i)=>x+offset[i]*72/distance):target;
  return {slot,target,bounded,distance,limited,correction:Math.max(0,distance-72),
    memberError:length(delta(host.position.slice(0,2),slot))};
}

// Compare asynchronous walks by their individual elapsed clocks. Never
// interpolate across a missing member, stalled reader or redeployment.
export function leg(rows,side,start,end){
  const a=rows.filter(r=>r.seq>=start && r.seq<=end);
  if(start>=end || a.length!==end-start+1)throw Error(side+' incomplete interval');
  const origin=a[0];
  return a.map((r,i)=>{
    const dt=i?r.elapsedMs-a[i-1].elapsedMs:0;
    if(r.seq!==start+i || !r.id || r.id!==origin.id ||
      !Array.isArray(r.position) || r.position.length!==3 || !r.position.every(Number.isFinite) ||
      !Number.isFinite(r.elapsedMs) || (i && (dt<=0 || dt>500)))
      throw Error(side+' discontinuity at '+r.seq);
    return {ms:r.elapsedMs-origin.elapsedMs,xy:delta(ground(side,r.position),ground(side,origin.position))};
  });
}
export function velocity(path){
  const {ms,xy}=path.at(-1);
  return xy.map(x=>x*1000/ms);
}
export function compareWalks(host,guest,model){
  const h=velocity(host),g=project(velocity(guest),model);
  if(Math.min(length(h),length(g))<1e-5)throw Error('Need two moving segments');
  return {hostSpeed:length(h),guestSpeed:length(velocity(guest)),projectedSpeed:length(g),
    speedErrorPct:100*(length(g)/length(h)-1),
    headingErrorDeg:wrap(degrees(Math.atan2(g[1],g[0])-Math.atan2(h[1],h[0])))};
}
