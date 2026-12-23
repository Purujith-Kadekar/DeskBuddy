// ============================================================
//  faces_human.inc - the HUMAN face style (included by faces.cpp)
//
//  Eyes with a white sclera, a dark iris that glides with the gaze,
//  a catch-light, real upper/lower lids, eyebrows, cheeks, and a
//  mouth built from corner lifts + an opening + teeth + tongue.
//  Everything is drawn with spans / columns / small integer loops
//  (the ESP32-C3 has no FPU), never per-pixel float maths.
//  The JS twin lives in tools/face_renderer.js (same numbers).
// ============================================================

#include "human_table.inc"        // HUMANS[], EX_VALENCE[], EX_AROUSAL[], HMOUTH_PRESET[]

static const HEye HN_EYE = { 30, 25, 1.0f, 0, 0.16f, 0, 0, 0, 0.62f, 0.4f, 0, 0, 0, 1.5f };
static const HMouth HN_MOUTH = { 7, 0, 1.2f, 1.2f, 0, 0, 0, 0, 0, 0 };

static inline float lerpN(float n, float v, float k) { return n + (v - n) * k; }

// ------------------------------------------------------------
//  targets
// ------------------------------------------------------------
static void humanTargets(FaceRig& r, Expression e, Mood mood, uint8_t variant) {
  if (e >= EX_COUNT) e = EX_NEUTRAL;
  const HumanDef& h = HUMANS[e];
  const MoodDef& m = MOODS[mood];
  const float k = m.express;
  const uint32_t seed = (uint32_t)e * 131u + (uint32_t)variant * 7919u;
  const bool v = variant != 0;
  const float vIris = v ? vspread(seed, 11, 0.07f) : 0.0f;
  const float vBrow = v ? vspread(seed, 12, 1.2f) : 0.0f;
  const float vLid  = v ? vspread(seed, 13, 0.07f) : 0.0f;
  const float vSlp  = v ? vspread(seed, 14, 0.12f) : 0.0f;
  const float vSize = v ? 1.0f + vspread(seed, 15, 0.06f) : 1.0f;
  const float vMW   = v ? vspread(seed, 16, 1.2f) : 0.0f;
  const float vML   = v ? vspread(seed, 17, 0.9f) : 0.0f;
  const float vTilt = v ? vspread(seed, 18, 1.4f) : 0.0f;
  const float vWet  = v ? vspread(seed, 19, 0.2f) : 0.0f;

  for (int s = 0; s < 2; s++) {
    const HEye& in = s ? h.R : h.L;
    float* t = r.tgt[s];
    t[P_W]     = lerpN(HN_EYE.w, in.w, k) * vSize;
    t[P_H]     = lerpN(HN_EYE.h, in.h, k) * vSize;
    t[P_R]     = in.r;
    t[P_DX]    = h.dx;
    t[P_DY]    = in.dy * k + (s ? 0.5f : -0.5f) * vTilt * 0.6f;
    t[P_LID]   = clampf(lerpN(HN_EYE.lid, in.lid, k) + vLid, 0.0f, 0.97f);
    t[P_LIDB]  = clampf(in.lidB * k, 0.0f, 0.7f);
    t[P_SLOPE] = clampf(in.slope * k + vSlp, -1.0f, 1.0f);
    t[P_CHEEK] = clampf(in.cheek * k, 0.0f, 1.0f);
    t[P_SHINE] = clampf(in.wet + vWet, 0.0f, 1.0f);
    t[P_IRIS]  = clampf(lerpN(HN_EYE.iris, in.iris, k) + vIris, 0.25f, 0.95f);
    t[P_BY]    = in.by * k + vBrow;
    t[P_BI]    = in.bi * k + (s ? -vBrow : vBrow) * 0.5f;
    t[P_BO]    = in.bo * k;
    t[P_BARCH] = in.arch;
  }
  // mouth (the host may override it with one of the 17 classic shapes)
  const HMouth* hm = &h.m;
  if (gMouthOv >= 0 && gMouthOv < 17) hm = &HMOUTH_PRESET[gMouthOv];
  float* mt = r.mtgt;
  mt[MP_W]     = lerpN(HN_MOUTH.w, hm->w, k) + vMW;
  mt[MP_O]     = hm->o * k;
  mt[MP_L]     = lerpN(HN_MOUTH.l, hm->l, k) + vML;
  mt[MP_R]     = lerpN(HN_MOUTH.r, hm->r, k) - vML * 0.6f;
  mt[MP_MU]    = hm->mu * k;
  mt[MP_Y]     = hm->y;
  mt[MP_X]     = hm->x;
  mt[MP_TEETH] = hm->teeth;
  mt[MP_TONGUE]= hm->tongue;
  mt[MP_TILT]  = (h.tilt + vTilt) * k;
  mt[MP_WAVE]  = hm->wave;

  r.glyphT = h.glyph;
  r.mouthT = 0;
  r.acc = h.acc;
  r.flags = h.flags;
  r.blushT = (float)h.blush;
  r.tempo = m.tempo;
  r.blinkSpeed = m.blinkSpeed;
  r.breatheAmp = m.bounce;
}

// ------------------------------------------------------------
//  small shapes
// ------------------------------------------------------------
// thick line (vertical thickness)
static void tline(int x0, int y0, int x1, int y1, int th) {
  for (int o = 0; o < th; o++) line(x0, y0 + o, x1, y1 + o);
}
// quadratic curve a -> c (through control b), drawn with short segments
static void tcurve(int ax, int ay, float bx, float by, int cx_, int cy_, int th) {
  int px_ = ax, py_ = ay;
  for (int i = 1; i <= 8; i++) {
    float u = i / 8.0f, iu = 1.0f - u;
    int x = (int)lroundf(iu * iu * ax + 2 * iu * u * bx + u * u * cx_);
    int y = (int)lroundf(iu * iu * ay + 2 * iu * u * by + u * u * cy_);
    tline(px_, py_, x, y, th);
    px_ = x; py_ = y;
  }
}

static void heartShape(int ex, int ey, int iw, int ih, uint8_t color) {   // filled heart in `color`
  int rl = (int)lroundf(iw * 0.27f);
  if (rl < 1) rl = 1;
  int lx = (int)lroundf(ex - iw * 0.235f), rx = (int)lroundf(ex + iw * 0.235f), ly = (int)lroundf(ey - ih * 0.13f);
  G->setDrawColor(color);
  fillEllipse(lx, ly, rl, rl);
  fillEllipse(rx, ly, rl, rl);
  int top = (int)lroundf(ey - ih * 0.10f), tip = (int)lroundf(ey + ih * 0.50f);
  fillTri(ex - (int)lroundf(iw * 0.50f), top, ex + (int)lroundf(iw * 0.50f), top, ex, tip);
  G->setDrawColor(1);
}

static void sparkle(int x, int y, int s) {          // a little 4-point star
  px(x, y);
  for (int i = 1; i <= s; i++) { px(x - i, y); px(x + i, y); px(x, y - i); px(x, y + i); }
}

// dithered cheek patch (a blush that reads as a soft glow on a 1-bit panel)
static void blushPatch(int cx, int cy, int rx, int ry, int level) {
  for (int yy = -ry; yy <= ry; yy++) {
    float t = yy / (ry + 0.5f);
    int hx = (int)floorf((rx + 0.5f) * sqrtf(fmaxf(0.0f, 1.0f - t * t)));
    for (int xx = -hx; xx <= hx; xx++) {
      int X = cx + xx, Y = cy + yy;
      bool on = level >= 2 ? (((X + Y) & 1) == 0) : (((X & 1) == 0) && ((Y & 1) == 0));
      if (on) px(X, Y);
    }
  }
}

// ------------------------------------------------------------
//  one human eye
// ------------------------------------------------------------
struct HumanEyeOut { int ex, ey, x0, x1, y0, y1, browX0, browX1; };

static HumanEyeOut humanEye(int side, const float* p, float exf, float eyf, float w, float h, float sc,
                            float lookX, float lookY, float bl, uint8_t glyph, float tt, float spin,
                            float lidAdd) {
  HumanEyeOut o;
  int iw = (int)lroundf(w), ih = (int)lroundf(h);
  if (iw < 4) iw = 4;
  if (ih < 4) ih = 4;
  int ex = (int)lroundf(exf), ey = (int)lroundf(eyf);
  int x0 = ex - iw / 2, x1 = x0 + iw - 1, y0 = ey - ih / 2, y1 = y0 + ih - 1;
  o.ex = ex; o.ey = ey; o.x0 = x0; o.x1 = x1; o.y0 = y0; o.y1 = y1;
  G->setDrawColor(1);

  // ---- symbol eyes (squeezed ><, happy ^^, dead x) : no sclera ----
  if (glyph == GL_CHEVRON) { drawChevron(side, ex, ey, iw, ih); return o; }
  if (glyph == GL_ARCH)    { drawArch(ex, ey, iw, ih);          return o; }
  if (glyph == GL_HEART) {                                  // love: a beating heart instead of an eye
    float b = 1.0f + 0.10f * fmaxf(0.0f, sinf(tt * 8.0f));
    int hs = (int)lroundf(imin(iw + 2, ih + 4) * b);
    heartShape(ex, ey, hs, hs, 1);
    G->setDrawColor(0);
    px(ex - hs / 4, ey - hs / 5);                           // gloss
    G->setDrawColor(1);
    return o;
  }

  // ---- sclera ----
  const float rr = p[P_R];
  const bool ell = rr >= 0.9f;
  if (ell) fillEllipse(ex, ey, iw / 2, ih / 2);
  else fillRBox(x0, y0, iw, ih, (int)lroundf(rr * imin(iw, ih) / 2.0f));

  if (glyph == GL_X) {                                    // dead: dark X on the white
    int hv = imax(3, imin(iw, ih) / 3);
    G->setDrawColor(0);
    for (int q = 0; q <= 1; q++) {
      line(ex - hv + q, ey - hv, ex + hv + q, ey + hv);
      line(ex - hv + q, ey + hv, ex + hv + q, ey - hv);
    }
    G->setDrawColor(1);
    return o;
  }

  // ---- iris (dark disc on the white) ----
  float irisR = p[P_IRIS] * ih * 0.5f;
  if (irisR > iw * 0.5f - 2.0f) irisR = iw * 0.5f - 2.0f;
  if (irisR < 2.0f) irisR = 2.0f;
  float ax = iw * 0.5f - irisR - 1.0f, ay = ih * 0.5f - irisR - 0.5f;
  if (ax < 0) ax = 0;
  if (ay < 0) ay = 0;
  float gx = clampf(lookX, -1.3f, 1.3f) * ax * 0.78f;
  float gy = clampf(lookY, -1.3f, 1.3f) * ay * 0.78f;
  float rx2 = ax > 0.01f ? gx / ax : 0.0f, ry2 = ay > 0.01f ? gy / ay : 0.0f;
  float n2 = rx2 * rx2 + ry2 * ry2;
  if (n2 > 1.0f) { float inv = 1.0f / sqrtf(n2); gx *= inv; gy *= inv; }
  int icx = (int)lroundf(ex + gx), icy = (int)lroundf(ey + gy);
  int ir = (int)lroundf(irisR);

  if (glyph == GL_SPIRAL) {                              // dizzy: dark spiral on the white
    float R = imin(iw, ih) / 2.0f - 1.0f;
    G->setDrawColor(0);
    int lx = 0, ly = 0;
    for (int i = 0; i <= 30; i++) {
      float u = i / 30.0f, ang = u * 3.0f * 6.2832f + spin, rad = u * R;
      int x = (int)lroundf(ex + cosf(ang) * rad), y = (int)lroundf(ey + sinf(ang) * rad);
      if (i > 0) line(lx, ly, x, y);
      lx = x; ly = y;
    }
    G->setDrawColor(1);
  } else {
    G->setDrawColor(0);
    fillEllipse(icx, icy, ir, ir);
    G->setDrawColor(1);
    // catch-light(s): the thing that makes an eye look alive
    float wet = p[P_SHINE];
    int cr = wet > 0.72f ? 1 : 0;
    int clx = icx - (int)lroundf(irisR * 0.38f), cly = icy - (int)lroundf(irisR * 0.40f);
    if (ir >= 3) {
      if (cr == 1) { fillEllipse(clx, cly, 1, 1); px(clx + (int)lroundf(irisR * 0.85f), cly + (int)lroundf(irisR * 1.05f)); }
      else if (wet > 0.15f) { px(clx, cly); px(clx + 1, cly); px(clx, cly + 1); px(clx + 1, cly + 1); }
      else px(clx, cly);
    }
  }

  // ---- lids (column by column, no heavy maths) ----
  G->setDrawColor(0);
  float lid = clampf(p[P_LID] + lidAdd, 0.0f, 0.98f);
  lid = lid + (0.98f - lid) * bl;                         // a blink = the upper lid sweeping down
  float lidB = p[P_LIDB] + 0.10f * bl;
  float sl = p[P_SLOPE], ck = p[P_CHEEK];
  float rx = iw * 0.5f;
  float archK = ih * 0.10f * (1.0f - lid);
  int ytop = y0 - 3, ybot = y1 + 3;
  int yuc[72];
  bool contour = lid > 0.24f && lid < 0.9f;
  for (int x = x0 - 1; x <= x1 + 1; x++) {
    float u = (x + 0.5f - ex) / rx;
    if (u > 1.0f) u = 1.0f;
    if (u < -1.0f) u = -1.0f;
    float tin = side < 0 ? u : -u;                        // +1 towards the nose
    float u2 = 1.0f - u * u;
    float yu = y0 + ih * lid + ih * 0.45f * sl * tin - archK * u2;
    int Yu = (int)ceilf(yu - 0.5f);
    for (int y = ytop; y < Yu && y <= ybot; y++) px(x, y);
    { int ci = x - (x0 - 1); if (ci >= 0 && ci < 72) yuc[ci] = Yu; }
    float yl = y1 + 1 - ih * lidB - ih * ck * (0.12f + 0.55f * u2);
    int Yl = (int)floorf(yl + 0.5f);
    for (int y = (Yl < ytop ? ytop : Yl); y <= ybot; y++) px(x, y);
  }
  G->setDrawColor(1);
  if (contour) {                                           // the lid's contour (crease) above the edge
    for (int x = x0 + 2; x <= x1 - 2; x++) { int ci = x - (x0 - 1); if (ci >= 0 && ci < 72) px(x, yuc[ci] - 2); }
  }
  // nearly shut (sleep, a blink): show the lash line - a soft arc - instead of a sliver
  if (ih * (1.0f - lid) - ih * (lidB + ck * 0.45f) <= 3.4f) {
    G->setDrawColor(0);
    for (int y = y0 - 2; y <= y1 + 2; y++) span(x0 - 2, x1 + 2, y);
    G->setDrawColor(1);
    int th2 = sc >= 0.75f ? 2 : 1;
    float bow = (side < 0 ? 1.0f : 1.0f) * fmaxf(1.0f, 0.12f * ih);
    for (int x = x0 + 1; x <= x1 - 1; x++) {
      float u = (x + 0.5f - ex) / rx;
      float tin = side < 0 ? u : -u;
      float yy = y0 + ih * 0.5f + ih * 0.12f * sl * tin + bow * (1.0f - u * u);
      for (int q = 0; q < th2; q++) px(x, (int)lroundf(yy) + q);
    }
  }
  return o;
}

// ------------------------------------------------------------
//  mouth
// ------------------------------------------------------------
static void humanMouth(const float* m, int cx, int my, float sc, float t) {
  float hwf = m[MP_W] * sc;
  int hw = (int)lroundf(hwf);
  if (hw < 2) return;
  float O = m[MP_O] * sc, MU = m[MP_MU] * sc;
  float L = m[MP_L] * sc, R = m[MP_R] * sc, wave = m[MP_WAVE] * sc;
  int th = (sc >= 0.8f) ? 2 : 1;
  bool open = O >= (sc >= 0.8f ? 1.4f : 1.0f);
  int prevU = 0, prevL = 0;
  for (int i = -hw; i <= hw; i++) {
    float u = (float)i / hw;
    float u2 = u * u;
    float lift = (L * (1.0f - u) + R * (1.0f + u)) * 0.5f;
    float yu = my - lift * u2;
    if (MU > 0.01f) yu -= MU * sqrtf(fmaxf(0.0f, 1.0f - u2));
    if (wave > 0.01f) yu += wave * sinf(u * 7.5f + t * 7.0f);
    int Yu = (int)lroundf(yu);
    int x = cx + i;
    if (!open) {                                         // closed: one lip line
      for (int k = 0; k < th; k++) px(x, Yu + k);
      if (i > -hw && abs(Yu - prevU) > 1) {              // keep the line connected on steep corners
        int a = prevU < Yu ? prevU : Yu, b = prevU < Yu ? Yu : prevU;
        for (int y = a; y <= b; y++) px(x, y);
      }
      prevU = Yu;
      continue;
    }
    float yl = yu + O * sqrtf(fmaxf(0.0f, 1.0f - u2));
    int Yl = (int)lroundf(yl);
    if (Yl < Yu + 1) Yl = Yu + 1;
    // lips (outline)
    for (int k = 0; k < th; k++) { px(x, Yu + k); px(x, Yl - k); }
    if (i == -hw || i == hw || abs(Yu - prevU) > 1 || abs(Yl - prevL) > 1) {
      for (int y = Yu; y <= Yl; y++) { if (i == -hw || i == hw) px(x, y); }
    }
    // teeth: a bright band under the upper lip
    float teeth = m[MP_TEETH];
    if (teeth > 0.1f) {
      int tb = Yu + th + (int)lroundf(fminf((float)(Yl - Yu - th - 1), 1.0f + 2.2f * teeth * sc));
      for (int y = Yu + th; y <= tb && y < Yl - 1; y++) px(x, y);
    }
    // tongue: a bright blob that rises from the bottom lip
    float tg = m[MP_TONGUE];
    if (tg > 0.1f) {
      float tw = 0.62f;
      if (fabsf(u) < tw) {
        float prof = 1.0f - (u / tw) * (u / tw);
        int th2 = (int)lroundf(prof * (Yl - Yu) * 0.55f * tg);
        for (int y = Yl - th2; y < Yl - th + 1; y++) px(x, y);
      }
    }
    prevU = Yu; prevL = Yl;
  }
}

// ------------------------------------------------------------
//  the whole human face
// ------------------------------------------------------------
static void drawHuman(U8G2& g, const FaceRig& r, int cy, float sc) {
  G = &g;
  g.setDrawColor(1);
  const int cx = FACE_CX;
  uint8_t fl = r.flags;

  float gl = clampf(r.glasses.x, 0.0f, 1.0f);
  float gk = 1.0f - 0.55f * gl;
  float ln = clampf(r.lean.x, 0.0f, 1.15f);
  float lookX = q64(r.lookX.x * gk), lookY = q64(r.lookY.x * gk);
  float sqz = r.squash.x;
  float jig = (fl & F_JIGGLE) ? sinf(r.t * 18.0f) * 1.2f : 0.0f;
  float trem = (fl & F_TREMBLE) ? sinf(r.t * 60.0f) * 0.9f : 0.0f;
  float wob = ((fl & F_WOBBLE) ? sinf(r.t * 8.0f) * 3.0f : 0.0f) + sinf(r.wobblePhase) * r.wobble * 4.0f;
  // a slow, human "idle sway" so the head is never perfectly still
  float sway = sinf(r.t * 0.9f) * 0.7f + sinf(r.t * 0.37f + 1.3f) * 0.5f;
  float offx = q64((trem + wob + sway) * sc);
  float offy = q64((jig + r.breatheY + ln * 3.0f) * sc);
  float bl = r.glyph ? 0.0f : r.blink;
  float tilt = q64(r.mcur[MP_TILT]);

  // layout (full size): eyes centred 5px above the face centre, brows above them, mouth below
  const float eyeCY = q64(cy - 3.0f * sc);

  HumanEyeOut eo[2];
  float eyeH[2], eyeW[2], eyeLid[2];
  float pq[2][EYE_NP];
  for (int s = 0; s < 2; s++) {
    for (int k = 0; k < EYE_NP; k++) pq[s][k] = q64(r.cur[s][k]);
    const float* p = pq[s];
    float w = q64(p[P_W] * sc * (1.0f + (1.0f - sqz) * 0.4f));
    float h = q64(p[P_H] * sc * sqz * (1.0f - 0.08f * ln));
    if (h < 3.0f) h = 3.0f;
    // lids follow the gaze: looking down lowers the upper lid, looking up lifts it
    float lidAdd = q64(lookY > 0 ? 0.10f * lookY : 0.05f * lookY);
    float ex = q64(cx + (s ? p[P_DX] : -p[P_DX]) * sc + lookX * 2.2f * sc + offx);
    float ey = q64(eyeCY + p[P_DY] * sc + lookY * 1.4f * sc + offy + (s ? 0.5f : -0.5f) * tilt * sc);
    eyeW[s] = w; eyeH[s] = h; eyeLid[s] = clampf(p[P_LID] + lidAdd, 0.0f, 0.98f);
    eo[s] = humanEye(s ? 1 : -1, p, ex, ey, w, h, sc, lookX, lookY, bl, r.glyph, r.t, r.spin, lidAdd);
  }

  // ---- brows ----
  {
    int th = sc >= 0.75f ? 2 : 1;
    for (int s = 0; s < 2; s++) {
      const float* p = pq[s];
      int side = s ? 1 : -1;
      float lidDrop = eyeLid[s] * eyeH[s] * 0.20f;
      float baseY = q64(eo[s].ey - eyeH[s] * 0.5f - 4.0f * sc + p[P_BY] * sc + lidDrop);
      float xi = q64(eo[s].ex - side * eyeW[s] * 0.40f + lookX * 1.2f * sc);
      float xo = q64(eo[s].ex + side * eyeW[s] * 0.62f + lookX * 1.2f * sc);
      int yi = (int)lroundf(baseY + p[P_BI] * sc);
      int yo = (int)lroundf(baseY + p[P_BO] * sc + 1.0f * sc);
      float mx = (xi + xo) * 0.5f, my2 = (yi + yo) * 0.5f - p[P_BARCH] * sc * 1.6f;
      if (yi < 1) yi = 1;
      if (yo < 1) yo = 1;
      if (my2 < 2.0f) my2 = 2.0f;
      tcurve((int)lroundf(xi), yi, mx, my2, (int)lroundf(xo), yo, th);
    }
  }

  // ---- blush ----
  if (r.blush > 0.3f) {
    int lvl = r.blush > 1.2f ? 2 : 1;
    for (int s = 0; s < 2; s++) {
      int side = s ? 1 : -1;
      int bx = eo[s].ex + side * (int)lroundf(eyeW[s] * 0.22f);
      int by = eo[s].y1 + (int)lroundf(4.0f * sc);
      blushPatch(bx, by, (int)lroundf(7.0f * sc), imax(1, (int)lroundf(2.4f * sc)), lvl);
    }
  }

  // ---- mouth ----
  {
    float mq[MP_N];
    for (int k = 0; k < MP_N; k++) mq[k] = q64(r.mcur[k]);
    int mx = cx + (int)lroundf((mq[MP_X] + tilt * 0.6f + lookX * 1.6f) * sc + offx);
    int my = (int)lroundf(cy + (21.0f + mq[MP_Y]) * sc + offy + tilt * 0.4f * sc);
    if (gl > 0.5f) { int mn = cy + (int)lroundf(24.0f * sc); if (my < mn) my = mn; }
    if (my > 60) my = 60;
    if (sc >= 0.45f && my < 62) humanMouth(mq, mx, my, sc, r.t);
  }

  // ---- accessories ----
  if (r.acc == AC_HEART) {
    int hs = (int)lroundf(12.0f * sc);
    float b = 1.0f + 0.12f * fmaxf(0.0f, sinf(r.t * 7.0f));
    int hh = (int)lroundf(hs * b);
    heartShape(cx + (int)lroundf(52.0f * sc), (int)lroundf(eyeCY - 15.0f * sc), hh, hh, 1);
  } else if (r.acc == AC_TEAR) {
    for (int s = 0; s < 2; s++) {
      float ph = fmodf(r.t * 0.75f + s * 0.4f, 1.0f);
      if (ph < 0.9f) {
        int tx = eo[s].ex + (s ? 1 : -1) * ((eo[s].x1 - eo[s].x0 + 1) / 2 - 3);
        drop(tx, eo[s].y1 - 1 + (int)(ph * 18.0f * sc));
      }
    }
  } else if (r.acc == AC_SWEAT) {
    float ph = fmodf(r.t * 0.9f, 1.0f);
    drop(eo[1].x1 + 4, eo[1].y0 - 3 + (int)(ph * 14.0f * sc));
  } else if (r.acc == AC_ZZZ) {
    for (int k = 0; k < 2; k++) {
      float ph = fmodf(r.t * 0.4f + k * 0.5f, 1.0f);
      if (ph < 0.85f)
        zglyph(cx + (int)lroundf(30 * sc) + (int)(ph * 12.0f * sc), (int)lroundf(eyeCY - 4 * sc) - (int)(ph * 18.0f * sc), 3 + k);
    }
  } else if (r.acc == AC_SPARKLE) {
    float a = fmodf(r.t * 1.3f, 1.0f), b = fmodf(r.t * 1.3f + 0.5f, 1.0f);
    int sa = a < 0.5f ? 1 + (int)(a * 4.0f) : 1 + (int)((1.0f - a) * 4.0f);
    int sb = b < 0.5f ? 1 + (int)(b * 4.0f) : 1 + (int)((1.0f - b) * 4.0f);
    sparkle(cx + (int)lroundf(52 * sc), (int)lroundf(eyeCY - 14 * sc), sa);
    sparkle(cx - (int)lroundf(53 * sc), (int)lroundf(eyeCY - 4 * sc), sb);
  } else if (r.acc == AC_VEIN) {                         // the anger cross
    int vx = cx + (int)lroundf(52 * sc), vy = (int)lroundf(eyeCY - 15 * sc);
    float pulse = 0.5f + 0.5f * sinf(r.t * 9.0f);
    int a = 2 + (int)(pulse * 1.5f);
    line(vx - a, vy - a, vx - 1, vy - 1); line(vx + 1, vy - 1, vx + a, vy - a);
    line(vx - a, vy + a, vx - 1, vy + 1); line(vx + 1, vy + 1, vx + a, vy + a);
  } else if (r.acc == AC_PUFF) {                         // a sigh drifting out of the mouth
    float ph = fmodf(r.t * 0.5f, 1.0f);
    if (ph < 0.9f) {
      int px0 = cx + 14 + (int)(ph * 14.0f * sc), py0 = cy + (int)lroundf(22 * sc) - (int)(ph * 6.0f * sc);
      int rr2 = 1 + (int)(ph * 2.5f);
      fillEllipse(px0, py0, rr2 + 1, rr2);
      fillEllipse(px0 + 3, py0 - 1, rr2, rr2 > 1 ? rr2 - 1 : 1);
    }
  } else if (r.acc == AC_QMARK) {
    int qx = cx + (int)lroundf(52 * sc), qy = (int)lroundf(eyeCY - 17 * sc);
    G->setDrawColor(1);
    px(qx - 1, qy); px(qx, qy - 1); px(qx + 1, qy - 1); px(qx + 2, qy); px(qx + 2, qy + 1);
    px(qx + 1, qy + 2); px(qx, qy + 3); px(qx, qy + 4); px(qx, qy + 6);
  } else if (r.acc == AC_DOTS) {                         // thinking "..."
    int n = 1 + (int)fmodf(r.t * 2.0f, 3.0f);
    int dx0 = cx + (int)lroundf(46 * sc), dy0 = (int)lroundf(eyeCY - 17 * sc);
    for (int i = 0; i < n; i++) { px(dx0 + i * 4, dy0); px(dx0 + i * 4 + 1, dy0); px(dx0 + i * 4, dy0 + 1); px(dx0 + i * 4 + 1, dy0 + 1); }
  }

  drawGlasses(r.glasses.x, cx, (int)lroundf(eyeCY), sc);
}
