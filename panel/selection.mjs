export function selectionLabel(connected,selection,control){
  if(!connected)return 'DISCONNECTED';
  if(control?.kind==='soldier'&&control.phase==='running'){
    if(control.stopping)return 'RESTORING CAMERA';
    return (control.ready?'CONTROLLING #':'ENTERING #')+control.soldier;
  }
  if(control?.kind==='follow'&&control.phase==='running'){
    if(control.stopping)return 'RESTORING CAMERA';
    return control.soldier?'FOLLOWING #'+control.soldier:'ACQUIRING TARGET';
  }
  if(/^\d+$/.test(selection))return 'READY #'+selection;
  if(selection==='empty')return 'NO SELECTION';
  if(selection==='unsupported')return 'SELECT A FRIENDLY STORMTROOPER';
  if(selection==='unavailable')return 'SELECTION UNAVAILABLE';
  return 'WAITING FOR CAPTURE';
}
