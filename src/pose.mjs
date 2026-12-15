export function poseGeometry(position, focus) {
  const [x,y,z] = focus.map((v,i)=>v-position[i]);
  const h = Math.hypot(x,y);
  const deg=180/Math.PI;
  const bearing = h>1e-6 ? Math.atan2(y,x)*deg : null;
  const right = bearing===null?null:((bearing-90+540)%360)-180;
  return {bearing,right,pitch:Math.hypot(h,z)>1e-6?Math.atan2(z,h)*deg:null,distance:Math.hypot(h,z)};
}
