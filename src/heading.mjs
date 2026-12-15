// Ground-plane displacements in FoC units. No screen pixels, scale or Z mapping.
export function planarFrame(rightDegrees, upDegrees) {
  if (![rightDegrees, upDegrees].every(v => Number.isFinite(v) && Math.abs(v) <= 180))
    throw Error('Expected angles in [-180,180]');
  const radians = Math.PI / 180;
  const a = rightDegrees * radians;
  const delta = (upDegrees - rightDegrees) * radians;
  if (Math.abs(Math.cos(delta)) > Math.sin(10 * radians) + 1e-12)
    throw Error('Inconsistent movement axes');
  const sign = Math.sign(Math.sin(delta));
  const c = Math.cos(a), s = Math.sin(a);
  function project(x, y, cos, sin, vertical) {
    if (![x,y].every(Number.isFinite)) throw Error('Invalid displacement');
    return [x*cos - y*sin*vertical, x*sin + y*cos*vertical];
  }
  return {
    toWorld: (right, up) => project(right, up, c, s, sign),
    toControls: (x, y) => project(x, y, c, -s*sign, sign),
    handedness: sign
  };
}

export function fromHeadingLog(log) {
  const frames = [];
  let row;
  for (const line of log.split(/\r?\n/)) {
    if (line.startsWith('XY degrees:')) {
      row = / rotatedRight=(\S+) turn=(\S+) screenUp=(\S+) axisSeparation=/.exec(line);
    } else if (line === 'Heading geometry consistent') {
      if (!row || !Number.isFinite(+row[2]) || Math.abs(+row[2]) < 15)
        throw Error('Incomplete calibration');
      frames.push(planarFrame(+row[1], +row[3]));
      row = null;
    } else row = null;
  }
  if (!frames.length) throw Error('No consistent heading');
  const [x,y] = frames[0].toWorld(1,0);
  for (const f of frames) {
    const [u,v] = f.toWorld(1,0);
    if (f.handedness !== frames[0].handedness || x*u+y*v < Math.cos(Math.PI/180))
      throw Error('Heading candidates disagree');
  }
  return frames[0];
}

if (typeof process !== "undefined" && process.argv[1] && import.meta.url === (await import("node:url")).pathToFileURL(process.argv[1]).href) {
  const {readFileSync} = await import("node:fs");
  const frame = fromHeadingLog(readFileSync(0, 'utf8'));
  console.log(JSON.stringify({space:'foc-native', rightXY:frame.toWorld(1,0), upXY:frame.toWorld(0,1)}));
}

