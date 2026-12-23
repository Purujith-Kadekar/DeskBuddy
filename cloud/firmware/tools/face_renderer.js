/* ============================================================
   Desk Buddy face renderer (JS twin of src/faces.cpp + animations.cpp)
   Same maths, same spans-only rasteriser => same pixels as the OLED.
   Tables (EXPR / PACKS / MOODS) are prepended by tools/gen_faces.py
   ============================================================ */
const NP = 15, PW = 0, PH = 1, PR = 2, PDX = 3, PDY = 4, PLID = 5, PLIDB = 6, PSL = 7, PCHK = 8, PSH = 9, PIRIS = 10, PBY = 11, PBI = 12, PBO = 13, PARCH = 14;
const NEU = [24, 30, .45, 22, 0, 0, 0, 0, 0, .5, .58, 0, 0, 0, 1.5];
const MPN = 11, MW = 0, MOP = 1, ML = 2, MR = 3, MMU = 4, MY = 5, MX = 6, MTEETH = 7, MTONG = 8, MTILT = 9, MWAVE = 10;
const MNEU = [7, 0, 1.2, 1.2, 0, 0, 0, 0, 0, 0, 0];
const CHK = [1, 1, 1, 1, 1, 1, 1, 1, 1, 1, .85, 1.45, 1.45, 1.45, 1.2];
const MPK = [.8, .7, .75, .75, .8, .7, .7, .9, .9, .45, 1];
const F_JIGGLE = 1, F_TREMBLE = 2, F_WOBBLE = 4, F_LOOK_SIDE = 8, F_LOOK_UP = 16, F_AVERT = 32, F_LOOK_DOWN = 64;
const PK_BOXY = 0, PK_ORB = 1, PK_MORPH = 2, PK_PIXEL = 3, PK_SLEEK = 4, PK_CAT = 5, PK_HUMAN = 6;
const rnd = x => x < 0 ? -Math.round(-x) : Math.round(x);
const q64 = x => rnd(x * 64) / 64;
const clampf = (v, a, b) => v < a ? a : (v > b ? b : v);

/* ---------- rig ---------- */
function makeRig() {
  return {
    lookTX: 0, lookTY: 0, lx: 0, lv: 0, ly: 0, lyv: 0, sq: 1, sqv: 0,
    blink: 0, blinkT: 0, blinkSpeed: 1, bph: 0, by: 0, bamp: 1, wob: 0, wph: 0, tempo: 1,
    cur: [NEU.slice(), NEU.slice()], vel: [new Array(NP).fill(0), new Array(NP).fill(0)],
    tgt: [NEU.slice(), NEU.slice()], gl: 0, glv: 0, glT: 0, ln: 0, lnv: 0, lnT: 0, mouth: 0, mouthT: 0, ms: 1, msv: 0, blush: 0, blushT: 0, glyph: 0, glyphT: 0, acc: 0, flags: 0,
    mcur: MNEU.slice(), mvel: new Array(MPN).fill(0), mtgt: MNEU.slice(),
    t: 0, spin: 0
  };
}
function rigCloseEyes(r) { for (let e = 0; e < 2; e++) { r.cur[e][PH] = 2; r.vel[e][PH] = 0; } }
function rigImpulse(r, a) { r.sqv += a * 6; }
function rigLookAt(r, x, y) { r.lookTX = clampf(x, -1.3, 1.3); r.lookTY = clampf(y, -1.3, 1.3); }
function rigBlink(r, dt) {
  const sp = r.blinkSpeed;
  if (r.blinkT > r.blink) { r.blink += dt * 14 * sp; if (r.blink >= 1) { r.blink = 1; r.blinkT = 0; } }
  else if (r.blink > 0) { r.blink -= dt * 9 * sp; if (r.blink < 0) r.blink = 0; }
}
function rigTick(r, dt) {
  if (dt > .05) dt = .05;
  r.t += dt; r.spin += dt * 6;
  const tp = r.tempo, k = 125 * tp * tp, d = 13.8 * tp;
  const swapping = r.glyph !== r.glyphT;
  for (let e = 0; e < 2; e++) for (let p = 0; p < NP; p++) {
    let target = r.tgt[e][p];
    if (swapping && p === PH) target = 2;
    const ck = CHK[p];
    const a = (target - r.cur[e][p]) * k * ck * ck - r.vel[e][p] * d * ck;
    r.vel[e][p] += a * dt; r.cur[e][p] += r.vel[e][p] * dt;
  }
  for (let i = 0; i < MPN; i++) {
    const mk = MPK[i], a = (r.mtgt[i] - r.mcur[i]) * k * mk * mk - r.mvel[i] * d * mk;
    r.mvel[i] += a * dt; r.mcur[i] += r.mvel[i] * dt;
  }
  if (swapping && r.cur[0][PH] < 6) r.glyph = r.glyphT;
  const lk = 120 * tp * tp, ld = 15 * tp;
  r.lv += ((r.lookTX - r.lx) * lk - r.lv * ld) * dt; r.lx += r.lv * dt;
  r.lyv += ((r.lookTY - r.ly) * lk - r.lyv * ld) * dt; r.ly += r.lyv * dt;
  r.sqv += ((1 - r.sq) * 170 - r.sqv * 13) * dt; r.sq += r.sqv * dt;
  r.sq = clampf(r.sq, .55, 1.5);
  r.lnv += ((r.lnT - r.ln) * 60 - r.lnv * 9) * dt; r.ln += r.lnv * dt;
  { const tg = (r.mouth === r.mouthT) ? 1 : 0;
    r.msv += ((tg - r.ms) * 260 - r.msv * 22) * dt; r.ms += r.msv * dt;
    if (r.mouth !== r.mouthT && r.ms < .18) r.mouth = r.mouthT; }
  r.glv += ((r.glT - r.gl) * 90 - r.glv * 11) * dt; r.gl += r.glv * dt;
  r.bph += dt * 1.6 * tp; r.by = Math.sin(r.bph) * r.bamp;
  r.wph += dt * 14;
  if (r.wob > 0) { r.wob -= dt * .45; if (r.wob < 0) r.wob = 0; }
  r.blush += (r.blushT - r.blush) * Math.min(1, dt * 6);
}
function rigSetFace(r, e, pack, mood) {
  if (e < 0 || e >= EXPR.length) e = 0;
  if (pack === PK_HUMAN) { humanTargets(r, e, mood); return; }
  const x = EXPR[e], m = MOODS[mood] || MOODS[0], k = m.ex;
  for (let s = 0; s < 2; s++) {
    const inn = s ? x[2] : x[1];     // [w,h,r,dx,dy,lid,lidB,slope,cheek,shine]
    let w = 24 + (inn[0] - 24) * k, h = 30 + (inn[1] - 30) * k, dy = inn[4] * k;
    const lid = clampf(inn[5] * k, 0, .85), lidB = clampf(inn[6] * k, 0, .7);
    const slope = clampf(inn[7] * k, -1, 1), cheek = clampf(inn[8] * k, 0, 1);
    let dx = inn[3], frac = inn[2], shineK = 1;
    const rr = inn[2], shine = inn[9];
    if (x[3] === GL_NONE) switch (pack) {
      case PK_BOXY: frac = Math.min(.85, rr * 1.1); shineK = (shine >= .8) ? .5 : 0; break;
      case PK_ORB:
        if (h >= 14) { const sz = (w + h) * .5; w += (sz - w) * .75; h += (sz - h) * .75; }
        frac = 1; shineK = 1; break;
      case PK_MORPH: frac = .22 + .78 * (x[7] / 100); shineK = (shine >= .8) ? .8 : 0; break;
      case PK_PIXEL: frac = 0; shineK = 0; break;
      case PK_SLEEK: w *= 1.25; h = Math.max(3, h * .55); frac = 1; dx += 3; shineK = 0; break;
      case PK_CAT: w *= .8; h *= 1.12; frac = 1; shineK = 1; break;
    }
    r.tgt[s] = [w, h, frac, dx, dy, lid, lidB, slope, cheek, shine * shineK, NEU[10], 0, 0, 0, NEU[14]];
  }
  r.glyphT = x[3]; r.mouthT = x[8]; r.acc = x[5]; r.flags = x[6]; r.blushT = x[4];
  r.tempo = m.tp; r.blinkSpeed = m.bs; r.bamp = m.bo;
}

/* ---------- framebuffer: spans only, same as firmware ---------- */
class Fb {
  constructor() { this.b = new Uint8Array(128 * 64); this.c = 1; }
  clear() { this.b.fill(0); }
  px(x, y) { if (x < 0 || x > 127 || y < 0 || y > 63) return; this.b[y * 128 + x] = this.c; }
  span(x0, x1, y) {
    if (y < 0 || y > 63 || x0 > x1) return;
    if (x0 < 0) x0 = 0; if (x1 > 127) x1 = 127; if (x0 > x1) return;
    this.b.fill(this.c, y * 128 + x0, y * 128 + x1 + 1);
  }
  rbox(x, y, w, h, rad) {
    const mx = (Math.min(w, h) - 1) >> 1;
    if (rad > mx) rad = mx; if (rad < 0) rad = 0;
    for (let i = 0; i < h; i++) {
      const d = Math.min(i, h - 1 - i); let inset = 0;
      if (d < rad) { const t = rad - d - .5; inset = rnd(rad - Math.sqrt(Math.max(0, rad * rad - t * t))); }
      this.span(x + inset, x + w - 1 - inset, y + i);
    }
  }
  ellipse(cx, cy, rx, ry) {
    if (rx < 1) rx = 1; if (ry < 1) ry = 1;
    for (let yy = -ry; yy <= ry; yy++) {
      const t = yy / (ry + .5), hx = (rx + .5) * Math.sqrt(Math.max(0, 1 - t * t)), ix = Math.floor(hx);
      this.span(cx - ix, cx + ix, cy + yy);
    }
  }
  tri(x0, y0, x1, y1, x2, y2) {
    const xs = [x0, x1, x2], ys = [y0, y1, y2];
    const ymin = Math.min(y0, y1, y2), ymax = Math.max(y0, y1, y2);
    for (let y = ymin; y <= ymax; y++) {
      const yc = y + .5; let lo = 1e9, hi = -1e9, n = 0;
      for (let i = 0; i < 3; i++) {
        const j = (i + 1) % 3, ya = ys[i], yb = ys[j];
        if ((ya <= yc && yc < yb) || (yb <= yc && yc < ya)) {
          const xv = xs[i] + (yc - ya) * (xs[j] - xs[i]) / (yb - ya);
          if (xv < lo) lo = xv; if (xv > hi) hi = xv; n++;
        }
      }
      if (n >= 2) this.span(Math.ceil(lo - .5), Math.floor(hi - .5), y);
    }
  }
  line(x0, y0, x1, y1) {
    const dx = Math.abs(x1 - x0), sx = x0 < x1 ? 1 : -1, dy = -Math.abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    let err = dx + dy;
    for (; ;) {
      this.px(x0, y0);
      if (x0 === x1 && y0 === y1) break;
      const e2 = 2 * err;
      if (e2 >= dy) { err += dy; x0 += sx; }
      if (e2 <= dx) { err += dx; y0 += sy; }
    }
  }
}

function drawHeart(g, ex, ey, iw, ih, t, beat) {
  const b = 1 + .10 * Math.max(0, Math.sin(t * beat)), W = iw * b, H = ih * b;
  let rl = rnd(W * .27); if (rl < 2) rl = 2;
  const lx = rnd(ex - W * .235), rx = rnd(ex + W * .235), ly = rnd(ey - H * .13);
  g.ellipse(lx, ly, rl, rl); g.ellipse(rx, ly, rl, rl);
  const top = rnd(ey - H * .10), tip = rnd(ey + H * .50);
  g.tri(ex - rnd(W * .50), top, ex + rnd(W * .50), top, ex, tip);
  if (W >= 14) { g.c = 0; g.ellipse(lx - Math.trunc(rl / 3), ly - Math.trunc(rl / 3), 1, 1); g.c = 1; }
}
function drawFlame(g, ex, ey, iw, ih, t) {
  const W = iw, H = ih;
  const fl1 = Math.sin(t * 13) * .10 + Math.sin(t * 21) * .05, fl2 = Math.sin(t * 17 + 1) * .08, hs = 1 + .08 * Math.sin(t * 15);
  g.ellipse(ex, ey + rnd(H * .17), rnd(W * .36), rnd(H * .33));
  g.tri(rnd(ex - W * .32), rnd(ey + H * .10), rnd(ex + W * .32), rnd(ey + H * .10), rnd(ex + W * fl1), rnd(ey - H * .52 * hs));
  g.tri(rnd(ex - W * .36), rnd(ey + H * .12), rnd(ex - W * .05), rnd(ey - H * .02), rnd(ex - W * .30 + W * fl2), rnd(ey - H * .30));
  g.tri(rnd(ex + W * .05), rnd(ey - H * .02), rnd(ex + W * .36), rnd(ey + H * .12), rnd(ex + W * .30 - W * fl2), rnd(ey - H * .32));
  g.c = 0;
  g.ellipse(ex, ey + rnd(H * .24), rnd(W * .20), rnd(H * .19));
  g.tri(rnd(ex - W * .17), rnd(ey + H * .22), rnd(ex + W * .17), rnd(ey + H * .22), rnd(ex + W * fl1 * .6), rnd(ey - H * .18 * hs));
  g.c = 1;
  g.ellipse(ex, ey + rnd(H * .30), rnd(W * .08), rnd(H * .09));
}
function drawChevron(g, side, ex, ey, iw, ih) {
  const hw = Math.max(3, rnd(iw * .40)), hh = Math.max(3, rnd(ih * .36));
  const tipx = side < 0 ? ex + hw : ex - hw, backx = side < 0 ? ex - hw : ex + hw;
  const tk = iw >= 20 ? 3 : 2;
  for (let o = 0; o < tk; o++) { g.line(backx, ey - hh + o, tipx, ey + o); g.line(tipx, ey + o, backx, ey + hh + o); }
}
function drawPaw(g, ex, ey, iw, ih) {
  g.ellipse(ex, ey + rnd(ih * .08), rnd(iw * .42), rnd(ih * .38));
  const r = Math.max(1, rnd(iw * .11));
  g.ellipse(ex - rnd(iw * .25), ey - rnd(ih * .34), r, r); g.ellipse(ex + rnd(iw * .25), ey - rnd(ih * .34), r, r);
  g.c = 0; g.ellipse(ex - rnd(iw * .12), ey - rnd(ih * .02), 1, 1); g.c = 1;
}
function drawArch(g, ex, ey, iw, ih) {
  const hw = Math.max(4, (iw >> 1) - 1), ah = Math.max(3, rnd(ih * .38)), th = ih >= 18 ? 3 : 2;
  for (let x = -hw; x <= hw; x++) { const u = x / hw, y = rnd(ey + ah * .5 - ah * (1 - u * u)); for (let k = 0; k < th; k++) g.px(ex + x, y + k); }
}

function drawEye(g, side, p, w, h, exf, eyf, pack, glyph, gx, spin, tt, beat) {
  let iw = rnd(w), ih = rnd(h);
  if (iw < 2) iw = 2; if (ih < 2) ih = 2;
  let ex = rnd(exf), ey = rnd(eyf);
  if (pack === PK_PIXEL) { iw &= ~1; ih &= ~1; ex &= ~1; ey &= ~1; if (iw < 2) iw = 2; if (ih < 2) ih = 2; }
  const x0 = ex - (iw >> 1), y0 = ey - (ih >> 1), x1 = x0 + iw - 1, y1 = y0 + ih - 1;
  const bx = { x0, y0, x1, y1, ex, ey };
  g.c = 1;
  if (glyph === 2) {
    const hv = Math.max(3, Math.min(iw, ih) >> 1);
    for (let o = 0; o <= 1; o++) { g.line(ex - hv + o, ey - hv, ex + hv + o, ey + hv); g.line(ex - hv + o, ey + hv, ex + hv + o, ey - hv); }
    return bx;
  }
  if (glyph === GL_HEART)   { drawHeart(g, ex, ey, iw, ih, tt, beat); return bx; }
  if (glyph === GL_FLAME)   { drawFlame(g, ex, ey, iw, ih, tt);       return bx; }
  if (glyph === GL_CHEVRON) { drawChevron(g, side, ex, ey, iw, ih);   return bx; }
  if (glyph === GL_PAW)     { drawPaw(g, ex, ey, iw, ih);             return bx; }
  if (glyph === GL_ARCH)    { drawArch(g, ex, ey, iw, ih);            return bx; }
  if (glyph === 1) {
    const R = Math.min(iw, ih) / 2, n = 36; let lx = 0, ly = 0;
    for (let i = 0; i <= n; i++) {
      const u = i / n, ang = u * 3 * 6.2832 + spin, rad = u * R;
      const x = rnd(ex + Math.cos(ang) * rad), y = rnd(ey + Math.sin(ang) * rad);
      if (i > 0) g.line(lx, ly, x, y);
      lx = x; ly = y;
    }
    return bx;
  }
  const ell = (pack === PK_ORB || pack === PK_CAT || p[PR] >= .97);
  if (ell) g.ellipse(ex, ey, iw >> 1, ih >> 1);
  else g.rbox(x0, y0, iw, ih, pack === PK_PIXEL ? 0 : rnd(p[PR] * Math.min(iw, ih) / 2));

  const sh = p[PSH];
  if (pack === PK_CAT) {
    if (ih >= 10) {
      const pw = 2 + Math.trunc(sh * 4), ph = Math.trunc(ih * .85);
      g.c = 0; g.rbox(ex - (pw >> 1) + rnd(gx * .5), ey - (ph >> 1), pw, ph, pw >> 1); g.c = 1;
    }
  } else if (sh > .12 && ih >= 12 && iw >= 12) {
    const sr = Math.trunc(1.5 + sh * 3);
    g.c = 0; g.ellipse(ex - (iw >> 2) + rnd(gx * .6), ey - (ih >> 2), sr, sr); g.c = 1;
  }

  g.c = 0;
  const lid = p[PLID], sl = p[PSL];
  if (lid > .01 || Math.abs(sl) > .01) {
    const yo = y0 + ih * (lid - sl * .45), yi = y0 + ih * (lid + sl * .45);
    const yl = side < 0 ? yo : yi, yr = side < 0 ? yi : yo;
    const Yl = rnd(clampf(yl, y0 - 1, y1 + 1)), Yr = rnd(clampf(yr, y0 - 1, y1 + 1)), ya = y0 - 3;
    g.tri(x0 - 2, ya, x1 + 3, ya, x1 + 3, Yr);
    g.tri(x0 - 2, ya, x1 + 3, Yr, x0 - 2, Yl);
  }
  const lb = p[PLIDB];
  if (lb > .01) { const yb = y1 - rnd(lb * ih) + 1; for (let y = yb; y <= y1 + 2; y++) g.span(x0 - 2, x1 + 2, y); }
  const ck = p[PCHK];
  if (ck > .02) {
    const ry = ih * .65, rx = iw * .75, ccy = y1 + ry + 2 - ck * ih * .95;
    g.ellipse(ex, rnd(ccy), rnd(rx), rnd(ry));
  }
  g.c = 1;
  return bx;
}

function drop(g, x, y) { g.px(x, y - 2); g.span(x - 1, x + 1, y - 1); g.span(x - 1, x + 1, y); g.px(x, y + 1); }
function zglyph(g, x, y, s) { g.span(x, x + s, y); g.line(x + s, y, x, y + s); g.span(x, x + s, y + s); }

function insetAt(i, h, rad) {
  const d = Math.min(i, h - 1 - i);
  if (d >= rad) return 0;
  const t = rad - d - .5;
  return rnd(rad - Math.sqrt(Math.max(0, rad * rad - t * t)));
}
function frameRBox(g, x, y, w, h, rad, th) {
  const mx = (Math.min(w, h) - 1) >> 1;
  if (rad > mx) rad = mx; if (rad < 0) rad = 0;
  let irad = rad - th; if (irad < 0) irad = 0;
  const iw = w - 2 * th, ih = h - 2 * th;
  for (let i = 0; i < h; i++) {
    const ins = insetAt(i, h, rad), xl = x + ins, xr = x + w - 1 - ins;
    if (i < th || i >= h - th || iw <= 0 || ih <= 0) { g.span(xl, xr, y + i); continue; }
    const ii = insetAt(i - th, ih, irad), il = x + th + ii, ir = x + th + iw - 1 - ii;
    g.span(xl, il - 1, y + i); g.span(ir + 1, xr, y + i);
  }
}
function drawGlasses(g, gl, cx, cy, sc) {
  if (gl < .03) return;
  const lw = rnd(38 * sc), lh = rnd(40 * sc), rad = rnd(10 * sc), th = sc < .75 ? 1 : 2;
  let yo = -(1 - gl) * 50 * sc; if (yo > 6 * sc) yo = 6 * sc;
  const yoff = rnd(yo), dxl = rnd(22 * sc);
  const xL = cx - dxl - (lw >> 1), xR = cx + dxl - (lw >> 1), y0 = cy + yoff - (lh >> 1);
  frameRBox(g, xL, y0, lw, lh, rad, th); frameRBox(g, xR, y0, lw, lh, rad, th);
  const yb = cy + yoff - rnd(6 * sc);
  for (let k = 0; k < th; k++) g.span(xL + lw - 1, xR, yb + k);
  const ty = cy + yoff - rnd(8 * sc), ty2 = cy + yoff - rnd(13 * sc);
  for (let k = 0; k < th; k++) { g.line(xL, ty + k, 0, ty2 + k); g.line(xR + lw - 1, ty + k, 127, ty2 + k); }
}

function arcMouth(g, cx, my, hw, depth, th, smile) {
  if (hw < 1) hw = 1;
  for (let x = -hw; x <= hw; x++) { const u = x / hw, off = smile ? depth * (1 - u * u) : depth * u * u, y = my + rnd(off); for (let k = 0; k < th; k++) g.px(cx + x, y + k); }
}
function halfDisc(g, cx, my, hw, hh) {
  if (hh < 1) hh = 1;
  for (let i = 0; i <= hh; i++) { const u = i / (hh + .5), hx = Math.floor((hw + .5) * Math.sqrt(Math.max(0, 1 - u * u))); g.span(cx - hx, cx + hx, my + i); }
}
const KISS3 = ['.###.', '#...#', '....#', '..##.', '....#', '#...#', '.###.'];
function drawMouth(g, type, s, cx, my, t) {
  if (type === MO_NONE || s < .25) return;
  const th = s >= .8 ? 2 : 1;
  switch (type) {
    case MO_SMILE: arcMouth(g, cx, my, rnd(6 * s), rnd(3 * s), th, true); break;
    case MO_TINY: arcMouth(g, cx, my + 1, rnd(3 * s), rnd(1 * s), 1, true); break;
    case MO_FROWN: arcMouth(g, cx, my, rnd(6 * s), rnd(3 * s), th, false); break;
    case MO_POUT: arcMouth(g, cx, my + 1, rnd(3 * s), rnd(2 * s), th, false); break;
    case MO_FLAT: for (let k = 0; k < th; k++) g.span(cx - rnd(5 * s), cx + rnd(5 * s), my + 1 + k); break;
    case MO_OMEGA:
      arcMouth(g, cx - rnd(3 * s), my, rnd(3 * s), rnd(2 * s), th, true);
      arcMouth(g, cx + rnd(3 * s), my, rnd(3 * s), rnd(2 * s), th, true); break;
    case MO_GRIN: halfDisc(g, cx, my - 1, rnd(7 * s), rnd(6 * s)); break;
    case MO_LAUGH: halfDisc(g, cx, my - 1, rnd(9 * s), rnd(8 * s + 1.2 * Math.sin(t * 22))); break;
    case MO_WAIL: g.ellipse(cx, my + rnd(3 * s), rnd(7 * s), rnd((3 + 1.4 * Math.sin(t * 20)) * s)); break;
    case MO_O: g.ellipse(cx, my + rnd(2 * s), rnd(3 * s), rnd(3 * s)); break;
    case MO_SNORE: {
      const br = .5 + .5 * Math.sin(t * 1.7);
      g.ellipse(cx, my + 2, rnd(2.5 * s), rnd((1.5 + 1.3 * br) * s));
      const ph = (t * .5) % 1; if (ph < .85) drop(g, cx + rnd(4 * s), my + rnd((3 + ph * 5) * s));
      break; }
    case MO_YAWN: {
      const pulse = .5 + .5 * Math.sin(t * 1.6), ry = rnd((1.5 + 5 * pulse) * s);
      g.ellipse(cx, my + ry, rnd(4 * s), ry); break; }
    case MO_SMIRK:
      for (let k = 0; k < th; k++) g.span(cx - rnd(5 * s), cx + rnd(2 * s), my + 1 + k);
      g.line(cx + rnd(2 * s), my + 1, cx + rnd(6 * s), my - 1); break;
    case MO_WAVY: {
      const hw = rnd(7 * s);
      for (let x = -hw; x <= hw; x++) { const u = x / (hw > 0 ? hw : 1), y = my + 1 + rnd(1.4 * s * Math.sin(u * 9.42 + t * 9)); for (let k = 0; k < th; k++) g.px(cx + x, y + k); }
      break; }
    case MO_TONGUE:
      arcMouth(g, cx, my, rnd(6 * s), rnd(2 * s), th, true);
      g.ellipse(cx + rnd(2 * s), my + rnd(5 * s), rnd(2.6 * s), rnd(3.2 * s));
      g.c = 0; g.px(cx + rnd(2 * s), my + rnd(4 * s)); g.px(cx + rnd(2 * s), my + rnd(5 * s)); g.c = 1; break;
    case MO_KISS: {
      const k = s >= 1.2 ? 2 : 1;
      for (let rr = 0; rr < 7; rr++) for (let cc = 0; cc < 5; cc++) if (KISS3[rr][cc] === '#')
        for (let dy = 0; dy < k; dy++) g.span(cx - 2 * k + cc * k, cx - 2 * k + cc * k + k - 1, my - 2 + rr * k + dy);
      break; }
  }
}

/* ============================================================
   HUMAN face style (JS twin of src/faces_human.inc).  Tables HUMANS /
   EX_VAL / EX_ARO are prepended by tools/gen_faces.py.
   ============================================================ */
const HN_EYE = { w: 30, h: 25, lid: .16, iris: .62 };
const HN_MOUTH = { w: 7, l: 1.2, r: 1.2 };
const lerpN = (n, v, k) => n + (v - n) * k;

function humanTargets(r, e, mood) {
  if (e < 0 || e >= HUMANS.length) e = 0;
  const h = HUMANS[e], m = MOODS[mood] || MOODS[0], k = m.ex;
  // HUMANS row: [L(14), R(14), M(10), dx, tilt, glyph, blush, acc, flags]
  // eye: w,h,r,dy,lid,lidB,slope,cheek,iris,wet,by,bi,bo,arch
  for (let s = 0; s < 2; s++) {
    const i = s ? h[1] : h[0];
    r.tgt[s] = [
      lerpN(HN_EYE.w, i[0], k), lerpN(HN_EYE.h, i[1], k), i[2], h[3], i[3] * k,
      clampf(lerpN(HN_EYE.lid, i[4], k), 0, .97), clampf(i[5] * k, 0, .7), clampf(i[6] * k, -1, 1), clampf(i[7] * k, 0, 1),
      clampf(i[9], 0, 1), clampf(lerpN(HN_EYE.iris, i[8], k), .25, .95),
      i[10] * k, i[11] * k, i[12] * k, i[13]
    ];
  }
  const hm = h[2];     // w,o,l,r,mu,y,x,teeth,tongue,wave
  r.mtgt = [lerpN(HN_MOUTH.w, hm[0], k), hm[1] * k, lerpN(HN_MOUTH.l, hm[2], k), lerpN(HN_MOUTH.r, hm[3], k),
            hm[4] * k, hm[5], hm[6], hm[7], hm[8], h[4] * k, hm[9]];
  r.glyphT = h[5]; r.mouthT = 0; r.acc = h[7]; r.flags = h[8]; r.blushT = h[6];
  r.tempo = m.tp; r.blinkSpeed = m.bs; r.bamp = m.bo;
}

function tline(g, x0, y0, x1, y1, th) { for (let o = 0; o < th; o++) g.line(x0, y0 + o, x1, y1 + o); }
function tcurve(g, ax, ay, bx, by, cx, cy, th) {
  let px_ = ax, py_ = ay;
  for (let i = 1; i <= 8; i++) {
    const u = i / 8, iu = 1 - u;
    const x = rnd(iu * iu * ax + 2 * iu * u * bx + u * u * cx), y = rnd(iu * iu * ay + 2 * iu * u * by + u * u * cy);
    tline(g, px_, py_, x, y, th); px_ = x; py_ = y;
  }
}
function heartShape(g, ex, ey, iw, ih, color) {
  let rl = rnd(iw * .27); if (rl < 1) rl = 1;
  const lx = rnd(ex - iw * .235), rx = rnd(ex + iw * .235), ly = rnd(ey - ih * .13);
  g.c = color;
  g.ellipse(lx, ly, rl, rl); g.ellipse(rx, ly, rl, rl);
  const top = rnd(ey - ih * .10), tip = rnd(ey + ih * .50);
  g.tri(ex - rnd(iw * .50), top, ex + rnd(iw * .50), top, ex, tip);
  g.c = 1;
}
function sparkle(g, x, y, s) { g.px(x, y); for (let i = 1; i <= s; i++) { g.px(x - i, y); g.px(x + i, y); g.px(x, y - i); g.px(x, y + i); } }
function blushPatch(g, cx, cy, rx, ry, level) {
  for (let yy = -ry; yy <= ry; yy++) {
    const t = yy / (ry + .5), hx = Math.floor((rx + .5) * Math.sqrt(Math.max(0, 1 - t * t)));
    for (let xx = -hx; xx <= hx; xx++) {
      const X = cx + xx, Y = cy + yy;
      const on = level >= 2 ? (((X + Y) & 1) === 0) : (((X & 1) === 0) && ((Y & 1) === 0));
      if (on) g.px(X, Y);
    }
  }
}

function humanEye(g, side, p, exf, eyf, w, h, sc, lookX, lookY, bl, glyph, tt, spin, lidAdd) {
  let iw = rnd(w), ih = rnd(h);
  if (iw < 4) iw = 4; if (ih < 4) ih = 4;
  const ex = rnd(exf), ey = rnd(eyf);
  const x0 = ex - (iw >> 1), x1 = x0 + iw - 1, y0 = ey - (ih >> 1), y1 = y0 + ih - 1;
  const o = { ex, ey, x0, x1, y0, y1 };
  g.c = 1;
  if (glyph === GL_CHEVRON) { drawChevron(g, side, ex, ey, iw, ih); return o; }
  if (glyph === GL_ARCH)    { drawArch(g, ex, ey, iw, ih); return o; }
  if (glyph === GL_HEART) {
    const b = 1 + .10 * Math.max(0, Math.sin(tt * 8));
    const hs = rnd(Math.min(iw + 2, ih + 4) * b);
    heartShape(g, ex, ey, hs, hs, 1);
    g.c = 0; g.px(ex - Math.trunc(hs / 4), ey - Math.trunc(hs / 5)); g.c = 1;
    return o;
  }
  const rr = p[PR], ell = rr >= .9;
  if (ell) g.ellipse(ex, ey, iw >> 1, ih >> 1);
  else g.rbox(x0, y0, iw, ih, rnd(rr * Math.min(iw, ih) / 2));
  if (glyph === GL_X) {
    const hv = Math.max(3, Math.trunc(Math.min(iw, ih) / 3));
    g.c = 0;
    for (let q = 0; q <= 1; q++) { g.line(ex - hv + q, ey - hv, ex + hv + q, ey + hv); g.line(ex - hv + q, ey + hv, ex + hv + q, ey - hv); }
    g.c = 1;
    return o;
  }
  let irisR = p[PIRIS] * ih * .5;
  if (irisR > iw * .5 - 2) irisR = iw * .5 - 2;
  if (irisR < 2) irisR = 2;
  let ax = iw * .5 - irisR - 1, ay = ih * .5 - irisR - .5;
  if (ax < 0) ax = 0; if (ay < 0) ay = 0;
  let gx = clampf(lookX, -1.3, 1.3) * ax * .78, gy = clampf(lookY, -1.3, 1.3) * ay * .78;
  const rx2 = ax > .01 ? gx / ax : 0, ry2 = ay > .01 ? gy / ay : 0, n2 = rx2 * rx2 + ry2 * ry2;
  if (n2 > 1) { const inv = 1 / Math.sqrt(n2); gx *= inv; gy *= inv; }
  const icx = rnd(ex + gx), icy = rnd(ey + gy), ir = rnd(irisR);
  if (glyph === GL_SPIRAL) {
    const R = Math.min(iw, ih) / 2 - 1;
    g.c = 0;
    let lx = 0, ly = 0;
    for (let i = 0; i <= 30; i++) {
      const u = i / 30, ang = u * 3 * 6.2832 + spin, rad = u * R;
      const x = rnd(ex + Math.cos(ang) * rad), y = rnd(ey + Math.sin(ang) * rad);
      if (i > 0) g.line(lx, ly, x, y);
      lx = x; ly = y;
    }
    g.c = 1;
  } else {
    g.c = 0; g.ellipse(icx, icy, ir, ir); g.c = 1;
    const wet = p[PSH], cr = wet > .72 ? 1 : 0;
    const clx = icx - rnd(irisR * .38), cly = icy - rnd(irisR * .40);
    if (ir >= 3) {
      if (cr === 1) { g.ellipse(clx, cly, 1, 1); g.px(clx + rnd(irisR * .85), cly + rnd(irisR * 1.05)); }
      else if (wet > .15) { g.px(clx, cly); g.px(clx + 1, cly); g.px(clx, cly + 1); g.px(clx + 1, cly + 1); }
      else g.px(clx, cly);
    }
  }
  g.c = 0;
  let lid = clampf(p[PLID] + lidAdd, 0, .98);
  lid = lid + (.98 - lid) * bl;
  const lidB = p[PLIDB] + .10 * bl, sl = p[PSL], ck = p[PCHK], rx = iw * .5;
  const archK = ih * .10 * (1 - lid);
  const ytop = y0 - 3, ybot = y1 + 3;
  const yuc = new Array(72).fill(0);
  const contour = lid > .24 && lid < .9;
  for (let x = x0 - 1; x <= x1 + 1; x++) {
    let u = (x + .5 - ex) / rx;
    if (u > 1) u = 1; if (u < -1) u = -1;
    const tin = side < 0 ? u : -u, u2 = 1 - u * u;
    const yu = y0 + ih * lid + ih * .45 * sl * tin - archK * u2;
    const Yu = Math.ceil(yu - .5);
    for (let y = ytop; y < Yu && y <= ybot; y++) g.px(x, y);
    { const ci = x - (x0 - 1); if (ci >= 0 && ci < 72) yuc[ci] = Yu; }
    const yl = y1 + 1 - ih * lidB - ih * ck * (.12 + .55 * u2);
    const Yl = Math.floor(yl + .5);
    for (let y = (Yl < ytop ? ytop : Yl); y <= ybot; y++) g.px(x, y);
  }
  g.c = 1;
  if (contour) for (let x = x0 + 2; x <= x1 - 2; x++) { const ci = x - (x0 - 1); if (ci >= 0 && ci < 72) g.px(x, yuc[ci] - 2); }
  if (ih * (1 - lid) - ih * (lidB + ck * .45) <= 3.4) {
    g.c = 0;
    for (let y = y0 - 2; y <= y1 + 2; y++) g.span(x0 - 2, x1 + 2, y);
    g.c = 1;
    const th2 = sc >= .75 ? 2 : 1, bow = Math.max(1, .12 * ih);
    for (let x = x0 + 1; x <= x1 - 1; x++) {
      const u = (x + .5 - ex) / rx, tin = side < 0 ? u : -u;
      const yy = y0 + ih * .5 + ih * .12 * sl * tin + bow * (1 - u * u);
      for (let q = 0; q < th2; q++) g.px(x, rnd(yy) + q);
    }
  }
  return o;
}

function humanMouth(g, m, cx, my, sc, t) {
  const hw = rnd(m[MW] * sc);
  if (hw < 2) return;
  const O = m[MOP] * sc, MU = m[MMU] * sc, L = m[ML] * sc, R = m[MR] * sc, wave = m[MWAVE] * sc;
  const th = sc >= .8 ? 2 : 1, open = O >= (sc >= .8 ? 1.4 : 1.0);
  let prevU = 0, prevL = 0;
  for (let i = -hw; i <= hw; i++) {
    const u = i / hw, u2 = u * u, lift = (L * (1 - u) + R * (1 + u)) * .5;
    let yu = my - lift * u2;
    if (MU > .01) yu -= MU * Math.sqrt(Math.max(0, 1 - u2));
    if (wave > .01) yu += wave * Math.sin(u * 7.5 + t * 7);
    const Yu = rnd(yu), x = cx + i;
    if (!open) {
      for (let k = 0; k < th; k++) g.px(x, Yu + k);
      if (i > -hw && Math.abs(Yu - prevU) > 1) { const a = Math.min(prevU, Yu), b = Math.max(prevU, Yu); for (let y = a; y <= b; y++) g.px(x, y); }
      prevU = Yu; continue;
    }
    const yl = yu + O * Math.sqrt(Math.max(0, 1 - u2));
    let Yl = rnd(yl); if (Yl < Yu + 1) Yl = Yu + 1;
    for (let k = 0; k < th; k++) { g.px(x, Yu + k); g.px(x, Yl - k); }
    if (i === -hw || i === hw) for (let y = Yu; y <= Yl; y++) g.px(x, y);
    const teeth = m[MTEETH];
    if (teeth > .1) {
      const tb = Yu + th + rnd(Math.min(Yl - Yu - th - 1, 1 + 2.2 * teeth * sc));
      for (let y = Yu + th; y <= tb && y < Yl - 1; y++) g.px(x, y);
    }
    const tg = m[MTONG];
    if (tg > .1) {
      const tw = .62;
      if (Math.abs(u) < tw) {
        const prof = 1 - (u / tw) * (u / tw), th2 = rnd(prof * (Yl - Yu) * .55 * tg);
        for (let y = Yl - th2; y < Yl - th + 1; y++) g.px(x, y);
      }
    }
    prevU = Yu; prevL = Yl;
  }
}

function drawHuman(g, r, cy, sc) {
  g.c = 1;
  const cx = 64, fl = r.flags;
  const gl = clampf(r.gl, 0, 1), gk = 1 - .55 * gl, ln = clampf(r.ln, 0, 1.15);
  const lookX = q64(r.lx * gk), lookY = q64(r.ly * gk), sq = r.sq;
  const jig = (fl & F_JIGGLE) ? Math.sin(r.t * 18) * 1.2 : 0;
  const trem = (fl & F_TREMBLE) ? Math.sin(r.t * 60) * .9 : 0;
  const wob = ((fl & F_WOBBLE) ? Math.sin(r.t * 8) * 3 : 0) + Math.sin(r.wph) * r.wob * 4;
  const sway = Math.sin(r.t * .9) * .7 + Math.sin(r.t * .37 + 1.3) * .5;
  const offx = q64((trem + wob + sway) * sc), offy = q64((jig + r.by + ln * 3) * sc);
  const bl = r.glyph ? 0 : r.blink, tilt = q64(r.mcur[MTILT]);
  const eyeCY = q64(cy - 3 * sc);
  const eo = [], eyeH = [], eyeW = [], eyeLid = [], pq = [];
  for (let s = 0; s < 2; s++) {
    pq[s] = r.cur[s].map(q64);
    const p = pq[s];
    const w = q64(p[PW] * sc * (1 + (1 - sq) * .4));
    let h = q64(p[PH] * sc * sq * (1 - .08 * ln)); if (h < 3) h = 3;
    const lidAdd = q64(lookY > 0 ? .10 * lookY : .05 * lookY);
    const ex = q64(cx + (s ? p[PDX] : -p[PDX]) * sc + lookX * 2.2 * sc + offx);
    const ey = q64(eyeCY + p[PDY] * sc + lookY * 1.4 * sc + offy + (s ? .5 : -.5) * tilt * sc);
    eyeW[s] = w; eyeH[s] = h; eyeLid[s] = clampf(p[PLID] + lidAdd, 0, .98);
    eo[s] = humanEye(g, s ? 1 : -1, p, ex, ey, w, h, sc, lookX, lookY, bl, r.glyph, r.t, r.spin, lidAdd);
  }
  {
    const th = sc >= .75 ? 2 : 1;
    for (let s = 0; s < 2; s++) {
      const p = pq[s], side = s ? 1 : -1;
      const lidDrop = eyeLid[s] * eyeH[s] * .20;
      const baseY = q64(eo[s].ey - eyeH[s] * .5 - 4 * sc + p[PBY] * sc + lidDrop);
      const xi = q64(eo[s].ex - side * eyeW[s] * .40 + lookX * 1.2 * sc), xo = q64(eo[s].ex + side * eyeW[s] * .62 + lookX * 1.2 * sc);
      let yi = rnd(baseY + p[PBI] * sc), yo = rnd(baseY + p[PBO] * sc + 1 * sc);
      const mx = (xi + xo) * .5;
      let my2 = (yi + yo) * .5 - p[PARCH] * sc * 1.6;
      if (yi < 1) yi = 1; if (yo < 1) yo = 1; if (my2 < 2) my2 = 2;
      tcurve(g, rnd(xi), yi, mx, my2, rnd(xo), yo, th);
    }
  }
  if (r.blush > .3) {
    const lvl = r.blush > 1.2 ? 2 : 1;
    for (let s = 0; s < 2; s++) {
      const side = s ? 1 : -1;
      blushPatch(g, eo[s].ex + side * rnd(eyeW[s] * .22), eo[s].y1 + rnd(4 * sc), rnd(7 * sc), Math.max(1, rnd(2.4 * sc)), lvl);
    }
  }
  {
    const mq = r.mcur.map(q64);
    const mx = cx + rnd((mq[MX] + tilt * .6 + lookX * 1.6) * sc + offx);
    let my = rnd(cy + (21 + mq[MY]) * sc + offy + tilt * .4 * sc);
    if (gl > .5) { const mn = cy + rnd(24 * sc); if (my < mn) my = mn; }
    if (my > 60) my = 60;
    if (sc >= .45 && my < 62) humanMouth(g, mq, mx, my, sc, r.t);
  }
  const t = r.t;
  if (r.acc === AC_HEART) {
    const hs = rnd(12 * sc), b = 1 + .12 * Math.max(0, Math.sin(t * 7)), hh = rnd(hs * b);
    heartShape(g, cx + rnd(52 * sc), rnd(eyeCY - 15 * sc), hh, hh, 1);
  } else if (r.acc === AC_TEAR) {
    for (let s = 0; s < 2; s++) {
      const ph = (t * .75 + s * .4) % 1;
      if (ph < .9) { const tx = eo[s].ex + (s ? 1 : -1) * (((eo[s].x1 - eo[s].x0 + 1) >> 1) - 3); drop(g, tx, eo[s].y1 - 1 + Math.trunc(ph * 18 * sc)); }
    }
  } else if (r.acc === AC_SWEAT) {
    const ph = (t * .9) % 1; drop(g, eo[1].x1 + 4, eo[1].y0 - 3 + Math.trunc(ph * 14 * sc));
  } else if (r.acc === AC_ZZZ) {
    for (let k = 0; k < 2; k++) {
      const ph = (t * .4 + k * .5) % 1;
      if (ph < .85) zglyph(g, cx + rnd(30 * sc) + Math.trunc(ph * 12 * sc), rnd(eyeCY - 4 * sc) - Math.trunc(ph * 18 * sc), 3 + k);
    }
  } else if (r.acc === AC_SPARKLE) {
    const a = (t * 1.3) % 1, b = (t * 1.3 + .5) % 1;
    const sa = a < .5 ? 1 + Math.trunc(a * 4) : 1 + Math.trunc((1 - a) * 4);
    const sb = b < .5 ? 1 + Math.trunc(b * 4) : 1 + Math.trunc((1 - b) * 4);
    sparkle(g, cx + rnd(52 * sc), rnd(eyeCY - 14 * sc), sa);
    sparkle(g, cx - rnd(53 * sc), rnd(eyeCY - 4 * sc), sb);
  } else if (r.acc === AC_VEIN) {
    const vx = cx + rnd(52 * sc), vy = rnd(eyeCY - 15 * sc), pulse = .5 + .5 * Math.sin(t * 9), a = 2 + Math.trunc(pulse * 1.5);
    g.line(vx - a, vy - a, vx - 1, vy - 1); g.line(vx + 1, vy - 1, vx + a, vy - a);
    g.line(vx - a, vy + a, vx - 1, vy + 1); g.line(vx + 1, vy + 1, vx + a, vy + a);
  } else if (r.acc === AC_PUFF) {
    const ph = (t * .5) % 1;
    if (ph < .9) {
      const px0 = cx + 14 + Math.trunc(ph * 14 * sc), py0 = cy + rnd(22 * sc) - Math.trunc(ph * 6 * sc), rr2 = 1 + Math.trunc(ph * 2.5);
      g.ellipse(px0, py0, rr2 + 1, rr2); g.ellipse(px0 + 3, py0 - 1, rr2, rr2 > 1 ? rr2 - 1 : 1);
    }
  } else if (r.acc === AC_QMARK) {
    const qx = cx + rnd(52 * sc), qy = rnd(eyeCY - 17 * sc);
    g.px(qx - 1, qy); g.px(qx, qy - 1); g.px(qx + 1, qy - 1); g.px(qx + 2, qy); g.px(qx + 2, qy + 1);
    g.px(qx + 1, qy + 2); g.px(qx, qy + 3); g.px(qx, qy + 4); g.px(qx, qy + 6);
  } else if (r.acc === AC_DOTS) {
    const n = 1 + Math.trunc((t * 2) % 3), dx0 = cx + rnd(46 * sc), dy0 = rnd(eyeCY - 17 * sc);
    for (let i = 0; i < n; i++) { g.px(dx0 + i * 4, dy0); g.px(dx0 + i * 4 + 1, dy0); g.px(dx0 + i * 4, dy0 + 1); g.px(dx0 + i * 4 + 1, dy0 + 1); }
  }
  drawGlasses(g, r.gl, cx, rnd(eyeCY), sc);
}

function drawFace(g, r, pack, cy, sc) {
  if (sc === undefined) sc = 1;
  if (pack === PK_HUMAN) { drawHuman(g, r, cy, sc); return; }
  g.c = 1;
  const cx = 64, fl = r.flags;
  const gl = clampf(r.gl, 0, 1), gk = 1 - .65 * gl, ln = clampf(r.ln, 0, 1.15);
  const gazeX = r.lx * (pack === PK_SLEEK ? 9 : 7) * sc * gk, gazeY = r.ly * 4.5 * sc * gk, sq = r.sq;
  const jig = (fl & F_JIGGLE) ? Math.sin(r.t * 18) * 1.5 : 0;
  const trem = (fl & F_TREMBLE) ? Math.sin(r.t * 60) : 0;
  const wob = ((fl & F_WOBBLE) ? Math.sin(r.t * 8) * 3 : 0) + Math.sin(r.wph) * r.wob * 4;
  const offx = (trem + wob) * sc, offy = (jig + r.by + ln * 3) * sc;
  const bl = r.glyph ? 0 : r.blink;
  const box = [];
  for (let s = 0; s < 2; s++) {
    const p = r.cur[s].map(q64);
    const w = p[PW] * sc * (1 + (1 - sq) * .5);
    let h = p[PH] * sc * sq * (1 - bl) * (1 - .10 * ln); if (h < 2) h = 2;
    const ex = cx + (s ? p[PDX] : -p[PDX]) * sc + gazeX + offx, ey = cy + p[PDY] * sc + gazeY + offy;
    box[s] = drawEye(g, s ? 1 : -1, p, w, h, ex, ey, pack, r.glyph, gazeX, r.spin, r.t, 8 + 5 * ln);
  }
  if (r.blush > .3) {
    const n = r.blush > 1.4 ? 3 : 2, by = cy + rnd(19 * sc);
    for (let sd = -1; sd <= 1; sd += 2) {
      const bx = cx + sd * rnd(30 * sc);
      for (let i = 0; i < n; i++) { const x = bx - n * 2 - 1 + i * 5; g.line(x, by + 3, x + 3, by); }
    }
  }
  {
    const GBF = [.5, .5, .5, .5, .5, .38, .46, .26];
    const hb = q64(Math.max(r.cur[0][PH], r.cur[1][PH])), dyb = q64(Math.max(r.cur[0][PDY], r.cur[1][PDY]));
    let bf = GBF[r.glyph < 8 ? r.glyph : 0];
    if (r.glyph === GL_NONE) bf -= .32 * q64(Math.max(r.cur[0][PCHK], r.cur[1][PCHK]));
    let my = cy + rnd((dyb + hb * bf + 7) * sc + offy);
    if (gl > .5) { const mn = cy + rnd(24 * sc); if (my < mn) my = mn; }
    const mx = cy + rnd(27 * sc); if (my > mx) my = mx;
    if (sc >= .45 && my < 60) drawMouth(g, r.mouth, q64(r.ms * sc), cx, my, r.t);
  }
  if (r.acc === AC_HEART) {
    const hs = rnd(10 * sc); drawHeart(g, cx + rnd(36 * sc), cy - rnd(19 * sc), hs, hs - 1, r.t, 7);
  } else if (r.acc === 1) {
    for (let s = 0; s < 2; s++) {
      const ph = (r.t * .75 + s * .4) % 1;
      if (ph < .9) {
        const iw = box[s].x1 - box[s].x0 + 1, tx = box[s].ex + (s ? 1 : -1) * ((iw >> 1) - 4);
        drop(g, tx, box[s].y1 - 2 + Math.trunc(ph * 18 * sc));
      }
    }
  } else if (r.acc === 2) {
    const ph = (r.t * .9) % 1;
    drop(g, box[1].x1 + 4, box[1].y0 - 2 + Math.trunc(ph * 14 * sc));
  } else if (r.acc === 3) {
    for (let k = 0; k < 2; k++) {
      const ph = (r.t * .4 + k * .5) % 1;
      if (ph < .85) zglyph(g, cx + rnd(22 * sc) + Math.trunc(ph * 12 * sc), cy - rnd(6 * sc) - Math.trunc(ph * 18 * sc), 3 + k);
    }
  }
  drawGlasses(g, r.gl, cx, cy, sc);
}

/* ---------- paint the 128x64 buffer to a canvas as an OLED ---------- */
function paintOled(cv, g, scale, gap, color) {
  const W = 128 * scale, H = 64 * scale;
  if (cv.width !== W) { cv.width = W; cv.height = H; }
  const c = cv.getContext('2d');
  c.fillStyle = '#04070b'; c.fillRect(0, 0, W, H);
  c.fillStyle = color || '#cfeaff';
  const s = scale - (gap ? 1 : 0);
  for (let y = 0; y < 64; y++) {
    let x = 0;
    while (x < 128) {
      if (!g.b[y * 128 + x]) { x++; continue; }
      let x2 = x; while (x2 < 128 && g.b[y * 128 + x2]) x2++;
      if (gap) { for (let k = x; k < x2; k++) c.fillRect(k * scale, y * scale, s, s); }
      else c.fillRect(x * scale, y * scale, (x2 - x) * scale, scale);
      x = x2;
    }
  }
}

/* settle a rig on a face and draw it once (static thumbnails) */
function renderSettled(face, pack, mood, cy, sc, glasses) {
  const r = makeRig(), g = new Fb();
  rigSetFace(r, face, pack, mood);
  if (glasses) r.glT = 1;
  r.glyph = r.glyphT; r.blush = r.blushT;
  for (let i = 0; i < 100; i++) rigTick(r, .033);
  r.t = 0.2;
  g.clear(); drawFace(g, r, pack, cy === undefined ? 32 : cy, sc === undefined ? 1 : sc);
  return g;
}

if (typeof module !== 'undefined') module.exports = {
  EXPR, PACKS, MOODS, makeRig, rigSetFace, rigTick, rigBlink, rigImpulse, rigLookAt, rigCloseEyes, Fb, drawFace, renderSettled
};
