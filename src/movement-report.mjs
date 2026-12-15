// Retain compact evidence for each direction even after the observer exits.
export function movementReport(){
  const report={enabled:false,samples:0,focused:0,teams:{},directions:{}};
  let previous='';
  function record(intent){
    const {id,team,active,forward,right,xyz}=intent;
    const layout=report.layout==='numpad'?'8456':'WASD';
    const keys=active?((forward>0?layout[0]:forward<0?layout[2]:'')+(right>0?layout[3]:right<0?layout[1]:''))||'idle':'unfocused';
    report.soldier=id;
    report.samples++;
    if(active)report.focused++;
    report.teams[team]=(report.teams[team]||0)+1;
    const entry=report.directions[keys]??={samples:0};
    entry.samples++;
    entry.last={team,xyz};
    const signature=keys+' '+team;
    if(previous===signature)return;
    previous=signature;
    return (layout==='8456'?'Numpad ':'WASD ')+keys+' soldier='+id+' team='+team+' proposedXYZ=['+xyz.join(',')+']';
  }
  return {report,record};
}

export function formationSample(line,soldier){
  const a=line.split(' ');
  if(a[0]!=='Formation'||a[1]!==soldier||a.length!==13||
     !a.slice(1).every(x=>x!==''&&Number.isFinite(Number(x))))return null;
  const [,id,team]=a;
  const [teamYaw,memberYaw,x,y,bx,by,jx,jy,px,py]=a.slice(3).map(Number);
  return {id,team,teamYaw,memberYaw,observed:[x,y],base:[bx,by],jiggle:[jx,jy],
    // Preserve the assigned slot when idle, even while the member catches up.
    inputDelta:[px-x,py-y],proposedBase:[bx+(px-x),by+(py-y)],
    proposed:[px,py],baseError:Math.hypot(x-bx,y-by),combinedError:Math.hypot(x-bx-jx,y-by-jy)};
}
