// The aircraft of the program's icon (.claude/docs/build.md "The icon"): a small model of this project's own, made for
// the icon alone, and its drawing into a canvas (a depth buffer, a light, smooth bodies). Metres: x right, s back from
// the nose, z up. Used by generate.py's page.

const PAINT = {
  body: '#05c3c3', under: '#0a9fa2', nose: '#f7f9f9', tip: '#0f6b1c', dark: '#15191c', frame: '#5a6063',
  engine: '#868b8f', collar: '#6b7174', nozzle: '#4b5053', flame: '#a9efcb',
};

// The model's faces: a colour, the corners, and for a smooth body the corners' normals.
function aircraftFaces() {
  const faces = [];
  const face = (colour, ...corners) => faces.push({colour, corners});

  // A body along the axis: rings of `n` points, each [s, half width, top, bottom], round (k = 1) or squarer (k < 1).
  const body = (centre, rings, colour, n, k = 1) => {
    const points = rings.map(([s, w, top, bottom]) => Array.from({length: n}, (_, i) => {
      const angle = 2 * Math.PI * (i + 0.5) / n, bend = v => Math.sign(v) * Math.pow(Math.abs(v), k);
      return [centre + w * bend(Math.sin(angle)), s, (top + bottom) / 2 + (top - bottom) / 2 * bend(Math.cos(angle))];
    }));
    const normals = points.map((ring, r) => ring.map((p, i) => {
      const next = ring[(i + 1) % n], last = ring[(i + n - 1) % n];
      const behind = points[Math.min(r + 1, points.length - 1)][i], before = points[Math.max(r - 1, 0)][i];
      const u = next.map((v, j) => v - last[j]), v = behind.map((x, j) => x - before[j]);
      let normal = [u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]];
      const middle = (rings[r][2] + rings[r][3]) / 2;
      if (normal[0] * (p[0] - centre) + normal[2] * (p[2] - middle) < 0) normal = normal.map(x => -x);
      const length = Math.hypot(...normal) || 1;
      return normal.map(x => x / length);
    }));
    const at = (r, i) => typeof colour === 'function' ? colour(r, i) : colour;
    for (let r = 0; r + 1 < points.length; r++) {
      for (let i = 0; i < n; i++) {
        const j = (i + 1) % n;
        faces.push({colour: at(r, i), corners: [points[r][i], points[r][j], points[r + 1][j], points[r + 1][i]],
                    normals: [normals[r][i], normals[r][j], normals[r + 1][j], normals[r + 1][i]]});
      }
    }
    face(at(points.length - 1, -1), ...points[points.length - 1]);
    face(at(-1, -1), ...points[0]);
  };
  const under = (i, n) => Math.abs((i + 0.5) / n - 0.5) < 0.2;

  // The nose, the back and the tail's end; the body that runs into the wings; the canopy.
  body(0, [[0, .02, -.13, -.17], [.5, .22, .1, -.36], [1.2, .42, .33, -.5], [2.5, .66, .68, -.62], [4.2, .82, .98, -.64],
           [6.5, .95, 1.2, -.55], [8.6, 1.05, 1.36, -.3], [11.5, 1, 1.28, -.1], [15, .78, 1.06, -.05],
           [18.5, .5, .84, .05], [20.7, .32, .72, .2], [21.4, .22, .66, .3], [21.9, .05, .56, .44]],
       (r, i) => r < 3 || r > 9 ? PAINT.nose : under(i, 24) ? PAINT.under : PAINT.body, 24, 0.95);
  body(0, [[5, .75, .55, .35], [6.4, 1.05, .9, .2], [8, 1.55, 1, .1], [10, 2.4, .95, .05], [13, 2.75, .86, .05],
           [16, 2.75, .76, .05], [19.2, 2.55, .62, .12]], (r, i) => under(i, 24) ? PAINT.under : PAINT.body, 24);
  body(0, [[3.3, .05, .86, .8], [3.8, .32, 1.3, .7], [4.5, .47, 1.66, .8], [5.3, .52, 1.83, .8], [6.3, .48, 1.78, .9],
           [7.4, .34, 1.58, 1], [8.2, .1, 1.38, 1.2]], r => r > 3 ? PAINT.frame : PAINT.dark, 20);

  for (const m of [-1, 1]) {
    // The intake, the engine standing out of the back, its nozzle and flame.
    body(m * 1.42, [[7.9, .62, .35, -.95], [10, .68, .4, -1.12], [14, .72, .4, -1.1], [18.4, .68, .3, -.86]],
         r => r < 0 ? PAINT.dark : PAINT.under, 20, 0.45);
    body(m * 1.42, [[12.3, .08, .86, .7], [12.8, .36, 1.02, .2], [13.6, .55, 1.12, -.2], [15, .62, 1.16, -.6],
                    [18.6, .62, 1.04, -.72]], r => r < 2 ? PAINT.body : PAINT.engine, 20);
    body(m * 1.42, [[18.6, .64, 1.06, -.74], [19.4, .62, .98, -.72], [20.6, .46, .74, -.5]],
         r => r > 1 ? PAINT.dark : r > 0 ? PAINT.nozzle : PAINT.collar, 20);
    body(m * 1.42, [[20.6, .2, .34, -.1], [22.2, .02, .14, .1]], PAINT.flame, 12);

    // The flat parts, `half` thick to each side: the wing's root, the wing, the tailplane, the wing's tip.
    const plate = (half, outline) => {
      const top = outline.map(p => [m * p[0], p[1], p[2] + half]), low = outline.map(p => [m * p[0], p[1], p[2] - half]);
      face(PAINT.body, ...top);
      face(PAINT.under, ...low);
      top.forEach((p, i) => { const j = (i + 1) % top.length; face(PAINT.body, p, top[j], low[j], low[i]); });
    };
    plate(.06, [[.7, 5, .46], [1.15, 6.6, .46], [1.85, 8.4, .44], [2.9, 10, .42], [2.9, 14.8, .42], [2.75, 19.2, .36],
                [.7, 19.2, .4]]);
    plate(.07, [[2.7, 9.7, .42], [7, 13.6, .3], [7, 15.6, .3], [2.7, 14.9, .42]]);
    plate(.06, [[2.6, 16.2, .25], [5, 18.6, .16], [5, 19.9, .16], [4.6, 20.2, .16], [2.6, 19.4, .25]]);
    plate(.1, [[6.95, 12.7, .32], [7.18, 12.7, .32], [7.18, 16, .32], [6.95, 16, .32]]);

    // The fin, its tip in its own colour.
    const front = z => 14.3 + (z - .4) * .76, back = z => 18.6 - (z - .4) * .02;
    const fin = (x, low, top) => [[x, front(low), low], [x, front(top), top], [x, back(top), top], [x, back(low), low]];
    for (const [colour, low, top] of [[PAINT.body, .4, 3.55], [PAINT.tip, 3.55, 4.25]]) {
      const inner = fin(m * 2.45, low, top), outer = fin(m * 2.6, low, top);
      face(colour, ...inner);
      face(colour, ...outer);
      inner.forEach((p, i) => { const j = (i + 1) % 4; face(colour, p, inner[j], outer[j], outer[i]); });
    }
  }
  return faces;
}

// The aircraft alone on a clear canvas of `size` pixels, turned by the pose's angles (degrees), and where it lies.
function drawAircraft(size, {yaw, pitch, roll, elevation, light}) {
  const canvas = document.createElement('canvas');
  canvas.width = canvas.height = size;
  const context = canvas.getContext('2d'), image = context.createImageData(size, size), out = image.data;
  const depth = new Float32Array(size * size).fill(-1e9), distance = 60, scale = 1.05 * size / 24;
  const turn = (p, degrees, i, j) => {
    const s = Math.sin(degrees * Math.PI / 180), c = Math.cos(degrees * Math.PI / 180), q = p.slice();
    q[i] = c * p[i] - s * p[j];
    q[j] = s * p[i] + c * p[j];
    return q;
  };
  const pose = p => turn(turn(turn(p, roll, 2, 0), pitch, 1, 2), yaw, 0, 1);
  const lightLength = Math.hypot(...light), lit = n => (n[0] * light[0] + n[1] * light[1] + n[2] * light[2]) / lightLength;
  let left = size, right = 0, top = size, bottom = 0;
  for (const {colour, corners, normals} of aircraftFaces()) {
    const world = corners.map(p => pose([p[0], 11 - p[1], p[2] - .4]));
    const seen = world.map(p => turn(p, elevation, 1, 2)); // from -y
    // A flat face's own normal, on the side of the eye.
    const n = [0, 0, 0];
    world.forEach((a, i) => {
      const b = world[(i + 1) % world.length];
      n[0] += (a[1] - b[1]) * (a[2] + b[2]);
      n[1] += (a[2] - b[2]) * (a[0] + b[0]);
      n[2] += (a[0] - b[0]) * (a[1] + b[1]);
    });
    const facing = turn(n, elevation, 1, 2), middle = [0, 1, 2].map(k => seen.reduce((sum, p) => sum + p[k] / seen.length, 0));
    const side = -facing[0] * middle[0] - facing[1] * (distance + middle[1]) - facing[2] * middle[2] < 0 ? -1 : 1;
    const flat = side * lit(n) / (Math.hypot(...n) || 1);
    const smooth = normals && normals.map(q => lit(pose([q[0], -q[1], q[2]])));
    const paint = [1, 3, 5].map(at => parseInt(colour.slice(at, at + 2), 16));
    const points = seen.map(p => {
      const near = distance / (distance + p[1]);
      return [size / 2 + p[0] * near * scale, size / 2 - p[2] * near * scale, -p[1]];
    });
    for (let t = 1; t + 1 < points.length; t++) {
      const [a, b, c] = [points[0], points[t], points[t + 1]];
      const area = (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0]);
      if (Math.abs(area) < 1e-6) continue;
      for (let y = Math.floor(Math.min(a[1], b[1], c[1])); y <= Math.max(a[1], b[1], c[1]); y++) {
        for (let x = Math.floor(Math.min(a[0], b[0], c[0])); x <= Math.max(a[0], b[0], c[0]); x++) {
          const u = ((b[0] - x) * (c[1] - y) - (b[1] - y) * (c[0] - x)) / area;
          const v = ((c[0] - x) * (a[1] - y) - (c[1] - y) * (a[0] - x)) / area, w = 1 - u - v;
          if (u < 0 || v < 0 || w < 0 || x < 0 || y < 0 || x >= size || y >= size) continue;
          const z = u * a[2] + v * b[2] + w * c[2], at = y * size + x;
          if (z <= depth[at]) continue;
          depth[at] = z;
          const l = smooth ? u * smooth[0] + v * smooth[t] + w * smooth[t + 1] : flat;
          const shade = .5 + .6 * Math.max(0, l) + .12 * Math.min(0, l), shine = 4 + 26 * Math.pow(Math.max(0, l), 14);
          for (let k = 0; k < 3; k++) out[4 * at + k] = Math.min(255, paint[k] * shade + shine);
          out[4 * at + 3] = 255;
          left = Math.min(left, x); right = Math.max(right, x); top = Math.min(top, y); bottom = Math.max(bottom, y);
        }
      }
    }
  }
  context.putImageData(image, 0, 0);
  return {canvas, x: left, y: top, width: right - left + 1, height: bottom - top + 1};
}
