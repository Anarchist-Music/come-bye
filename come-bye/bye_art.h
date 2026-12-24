/* SPDX-License-Identifier: GPL-3.0-or-later
 * COME BYE for VIBE FM. (c) 2026 Anarchist.
 *
 * The picture: unmoving plaid, in watercolour. Six painted tartans lie under the paper, pinned to the screen; a sheep is
 * only a window on them, so the cloth stands still while they run. Where they sing the paint runs out of them, wet, until
 * the paddock is full of it, and there they are bare paper. The dogs stir it, the drums splash it. All made from numbers. */
#pragma once
#include "vibe_gfx.h"
#include "bye_mob.h"

#define INK 0x0B0A12
#define BONE 0xF3E9D2
#define LIVE 0xC6F135
static float fl(float x) { int i = (int)x; return (float)(i - (x < i)); }
static float fr(float x) { return x - fl(x); }
static float h2(int x, int y) { return hashf((uint32_t)x * 0x9E3779B1u ^ (uint32_t)y * 0x85EBCA77u); }
static float vnoise(float x, float y) { int i = (int)fl(x), j = (int)fl(y); float u = x - i, v = y - j; u = u * u * (3 - 2 * u); v = v * v * (3 - 2 * v); float a = h2(i, j), b = h2(i + 1, j), c = h2(i, j + 1), d = h2(i + 1, j + 1); return a + (b - a) * u + (c - a) * v + (a - b - c + d) * u * v; }
static float seg(float px, float py, float ax, float ay, float bx_, float by_) { float dx = bx_ - ax, dy = by_ - ay, t = ((px - ax) * dx + (py - ay) * dy) / (dx * dx + dy * dy + 1e-6f); t = vd_clamp(t, 0, 1); dx = px - ax - dx * t; dy = py - ay - dy * t; return vd_sqrt(dx * dx + dy * dy); }
static float taper(float px, float py, float ax, float ay, float ra, float bx_, float by_, float rb) { float dx = bx_ - ax, dy = by_ - ay, t = ((px - ax) * dx + (py - ay) * dy) / (dx * dx + dy * dy + 1e-6f); t = vd_clamp(t, 0, 1); dx = px - ax - dx * t; dy = py - ay - dy * t; return vd_sqrt(dx * dx + dy * dy) - ra - (rb - ra) * t; }

/* ---- the paints: a paper, an ink and six pigments to each country ------------------------------------------------------- */
#define NPAL 6
static const struct { uint32_t paper, ink, soft, p[NZ]; } PAL[NPAL] = {
  { 0xF6EEDF, 0x1E2036, 0x8C8698, { 0xC23A56, 0x1C7F8C, 0x74408F, 0xD98A1E, 0x2E4AA0, 0xDE6240 } },   /* first light */
  { 0xFAF0D9, 0x33201C, 0xA08E78, { 0xC9741A, 0x9C3530, 0xD4A01C, 0x74752A, 0xB4512A, 0x3F6E6A } },   /* golden hour */
  { 0xF3F0E0, 0x1F2A24, 0x8A9084, { 0x5A7E38, 0x23786E, 0xB08A24, 0x37689A, 0x7E9438, 0x9C5534 } },   /* long paddock */
  { 0x141829, 0xECE4D2, 0x6C7390, { 0x7CA6EA, 0xB68CF2, 0x52CCD6, 0xF08AB0, 0x8CC0A6, 0xF2C06C } },   /* thunderhead: light on night */
  { 0xF1EFEE, 0x1D1E34, 0x8B8A9C, { 0x2A4A9C, 0x9A2A4A, 0xC4942A, 0x357566, 0x5A3A8C, 0x4678AE } },   /* hymn */
  { 0xF8F1EC, 0x3A3448, 0xA39AA6, { 0xDC6E86, 0x4C9E9E, 0xE49A64, 0x7C8CC4, 0xBE80AA, 0x5E96BC } } };  /* salt lake */
static int pal; static uint32_t PAPER = 0xF6EEDF, INKC = 0x1E2036, SOFT = 0x8C8698;
static uint32_t pig(int z) { return PAL[pal].p[z]; }
static int night(void) { return pal == 3; }
static uint32_t spread(uint32_t c) { uint32_t a = VIBE_HEX(c); return (a | a << 16) & 0x07E0F81F; }
static inline uint32_t mixs(uint32_t a, uint32_t b, uint32_t t) { return (a + ((b - a) * t >> 5)) & 0x07E0F81F; }   /* both spread, t 0..32 */

/* ---- the wash: water and pigment on a coarse net, moved by whatever happens; the paper makes the detail ------------------ */
#define GW 105
#define GH 56
#define GS 8.0f
static float Wt[GH][GW], Wc[3][GH][GW], Ux[GH][GW], Uy[GH][GW], tmp[4][GH][GW]; static uint8_t gz_[GH][GW]; static float gd[GH][GW], thump;
static void drop(float x, float y, float r, float amt, uint32_t col, float push) {   /* a loaded brush set down; amt < 0: clean water */
  float cr = (col >> 16) / 255.0f, cg = (col >> 8 & 255) / 255.0f, cb = (col & 255) / 255.0f; int x0 = (int)((x - r) / GS) , x1 = (int)((x + r) / GS) + 1, y0 = (int)((y - r) / GS), y1 = (int)((y + r) / GS) + 1;
  if (x0 < 0) x0 = 0; if (y0 < 0) y0 = 0; if (x1 >= GW) x1 = GW - 1; if (y1 >= GH) y1 = GH - 1;
  for (int j = y0; j <= y1; j++) for (int i = x0; i <= x1; i++) {
    float dx = i * GS - x, dy = j * GS - y, q = 1 - (dx * dx + dy * dy) / (r * r); if (q <= 0) continue; q *= q;
    if (amt < 0) { float k = 1 + amt * q; Wt[j][i] *= k; for (int c = 0; c < 3; c++) Wc[c][j][i] *= k; }
    else { float a = amt * q * vd_maxf(0, 1 - Wt[j][i] / 1.55f); Wt[j][i] += a; Wc[0][j][i] += a * cr; Wc[1][j][i] += a * cg; Wc[2][j][i] += a * cb; }
    if (push != 0) { Ux[j][i] += dx / r * push * q; Uy[j][i] += dy / r * push * q; }
  }
}
static void stir(float x, float y, float r, float vx, float vy) {
  int x0 = (int)((x - r) / GS), x1 = (int)((x + r) / GS) + 1, y0 = (int)((y - r) / GS), y1 = (int)((y + r) / GS) + 1; if (x0 < 0) x0 = 0; if (y0 < 0) y0 = 0; if (x1 >= GW) x1 = GW - 1; if (y1 >= GH) y1 = GH - 1;
  for (int j = y0; j <= y1; j++) for (int i = x0; i <= x1; i++) { float dx = i * GS - x, dy = j * GS - y, q = 1 - (dx * dx + dy * dy) / (r * r); if (q > 0) { q *= 0.30f; Ux[j][i] += (vx - Ux[j][i]) * q; Uy[j][i] += (vy - Uy[j][i]) * q; } }
}
static float bloom[NZ];
static void wash_init(void) { for (int j = 0; j < GH; j++) for (int i = 0; i < GW; i++) { float b = 1e9f; for (int z = 0; z < NZ; z++) { float d = len(i * GS - ZX[z], j * GS - ZY[z]); if (d < b) { b = d; gz_[j][i] = (uint8_t)z; } } gd[j][i] = b / 210 + 0.30f * (vnoise(i * 0.22f, j * 0.22f) - 0.5f); } }
static void wash_step(float t) {
  const float dt = 1 / 30.0f;
  for (int j = 0; j < GH; j++) for (int i = 0; i < GW; i++) {         /* it runs downhill from where it is wettest, and drifts */
    int a = i ? i - 1 : 0, b = i < GW - 1 ? i + 1 : i, c = j ? j - 1 : 0, d = j < GH - 1 ? j + 1 : j;
    float cu = vd_sin(i * 0.021f + t * 0.017f) * vd_sin(j * 0.033f - t * 0.013f + 0.2f), cv = vd_sin(j * 0.027f + t * 0.015f + 0.4f) * vd_sin(i * 0.024f + t * 0.011f);
    Ux[j][i] = Ux[j][i] * 0.90f + (Wt[j][a] - Wt[j][b]) * 7.0f + cu * 1.0f; Uy[j][i] = Uy[j][i] * 0.90f + (Wt[c][i] - Wt[d][i]) * 7.0f + cv * 1.0f;
  }
  for (int j = 0; j < GH; j++) for (int i = 0; i < GW; i++) {
    float x = vd_clamp(i - Ux[j][i] * dt / GS, 0, GW - 1.001f), y = vd_clamp(j - Uy[j][i] * dt / GS, 0, GH - 1.001f); int a = (int)x, b = (int)y; float u = x - a, v = y - b, k0 = (1 - u) * (1 - v), k1 = u * (1 - v), k2 = (1 - u) * v, k3 = u * v;
    tmp[0][j][i] = Wt[b][a] * k0 + Wt[b][a + 1] * k1 + Wt[b + 1][a] * k2 + Wt[b + 1][a + 1] * k3;
    for (int c = 0; c < 3; c++) tmp[c + 1][j][i] = Wc[c][b][a] * k0 + Wc[c][b][a + 1] * k1 + Wc[c][b + 1][a] * k2 + Wc[c][b + 1][a + 1] * k3;
  }
  for (int c = 0; c < 4; c++) { float (*o)[GW] = c ? Wc[c - 1] : Wt, (*s)[GW] = tmp[c];
    for (int j = 0; j < GH; j++) for (int i = 0; i < GW; i++) { int a = i ? i - 1 : 0, b = i < GW - 1 ? i + 1 : i, e = j ? j - 1 : 0, d = j < GH - 1 ? j + 1 : j; o[j][i] = (s[j][i] * 0.90f + (s[j][a] + s[j][b] + s[e][i] + s[d][i]) * 0.025f) * 0.988f; } }
  for (int j = 0; j < GH; j++) for (int i = 0; i < GW; i++) { int z = gz_[j][i]; float q = bloom[z] * 1.12f - gd[j][i]; if (q > 0 && Wt[j][i] < 1.0f) { float a = vd_minf(0.045f, q * 0.10f) * (1 - Wt[j][i]); uint32_t c = pig(z); Wt[j][i] += a; Wc[0][j][i] += a * (c >> 16) / 255.0f; Wc[1][j][i] += a * (c >> 8 & 255) / 255.0f; Wc[2][j][i] += a * (c & 255) / 255.0f; } }
  thump *= 0.86f;
}

/* ---- the drawing underneath: painted tartans, one to a paddock, and a pencil line for the fence -------------------------- */
static const struct { float ang, sett; } CLAN[NZ] = { { 0.012f, 104 }, { 0.118f, 122 }, { -0.016f, 92 }, { 0.108f, 112 }, { 0.010f, 128 }, { 0.132f, 98 } };
static float soft(float a, float b, float x) { return ease((x - a) / (b - a)); }
static float bump(float s, float a, float b, float e) { return soft(a - e, a + e, s) * (1 - soft(b - e, b + e, s)); }
typedef struct { float base, a, b; } dye;                             /* how much of each paint */
static dye stripe(float t, float along, int seed) {                   /* one direction of the cloth: strokes of a wet brush, a little unsteady, dry in places */
  float w = vnoise(along * 0.022f, seed * 7.3f) - 0.5f, s = fr(t) * 100 + w * 4.5f; if (s < 0) s += 100; if (s > 50) s = 100 - s;
  float dry = vnoise(along * 0.035f + 40, fr(t) * 46 + seed), load = 0.72f + 0.5f * vnoise(along * 0.010f, fl(t) * 3 + seed * 5);
  dye d; d.base = (0.30f * bump(s, 4, 13, 1.6f) + 0.92f * bump(s, 17, 29, 1.4f) + 0.46f * bump(s, 32.5f, 42, 1.8f)) * load * (0.80f + 0.35f * dry);
  d.a = 0.95f * bump(s, 13.6f, 15.6f, 0.7f) * (0.55f + 0.75f * dry) + 0.8f * bump(s, 44.4f, 46.6f, 0.7f) * (0.5f + 0.8f * dry); d.b = 0.95f * (1 - soft(0.8f, 2.4f, s)) * (0.5f + 0.8f * dry); return d;
}

/* ---- two pictures: the stage's and the display's ------------------------------------------------------------------------ */
#define SW 832
#define SH 480
#define SBAR 40                                                       /* the stage's calls, along the bottom */
#define STOP 28                                                       /* the stage's header */
#define DW 480
#define DTOP 22
#define DH 254
typedef struct { int w, h; float k; uint8_t *pat; int8_t *gr; uint8_t *mask; } pic;   /* pat: which paint (2 bits) and how much (6); gr: the tooth of the paper */
static uint8_t patS[SW * 440], maskS[SW * 440], patD[DW * DH], maskD[DW * DH]; static int8_t grS[SW * 440], grD[DW * DH];
static pic PS = { SW, 440, 1.0f, patS, grS, maskS }, PD = { DW, DH, WW / DW, patD, grD, maskD };
static int made[2];                                                   /* rows made so far: a few at a time, so nothing waits */
static int pic_make(pic *p, int *row, int rows) {
  for (; rows-- > 0 && *row < p->h; ++*row) {
    int y = *row; float wy = (y + 0.5f) * p->k;
    for (int x = 0; x < p->w; x++) {
      float wx = (x + 0.5f) * p->k, jx = wx + 11 * (vnoise(wx * 0.022f, wy * 0.022f) - 0.5f), jy = wy + 11 * (vnoise(wx * 0.022f + 50, wy * 0.022f) - 0.5f), b1 = 1e9f, b2 = 1e9f; int z = 0;
      for (int j = 0; j < NZ; j++) { float d = len(jx - ZX[j], jy - ZY[j]); if (d < b1) { b2 = b1; b1 = d; z = j; } else if (d < b2) b2 = d; }
      float edge = b2 - b1, u = wx - ZX[z], v = wy - ZY[z], ca = vd_sin(CLAN[z].ang + 0.25f), sa = vd_sin(CLAN[z].ang), a = u * ca + v * sa, b = v * ca - u * sa;
      dye m = stripe(a / CLAN[z].sett, b, z), n = stripe(b / CLAN[z].sett + 0.13f, a, z + 9);
      float over = 0.5f + 0.5f * vd_sin((wx + wy) / 9.0f), kb = 0.16f + m.base * (0.62f + 0.24f * over) + n.base * (0.86f - 0.24f * over) - 0.30f * m.base * n.base, ka = vd_maxf(m.a, n.a), kk = vd_maxf(m.b, n.b);
      float fine = h2(x, y), g1 = vnoise(wx * 0.42f, wy * 0.42f), g2 = vnoise(wx * 0.11f + 9, wy * 0.11f), g3 = vnoise(wx * 0.030f, wy * 0.030f + 30);
      float d = kb, gran = 0.84f + 0.20f * g1 + 0.12f * fine; int which = 0; if (ka > 0.34f && ka > kb * 0.5f) { which = 1; d = 0.35f + ka * 0.75f; } if (kk > 0.34f) { which = 2; d = 0.40f + kk * 0.70f; }
      d = d * gran * (0.82f + 0.36f * g3);
      { float line = 1.0f + 0.5f * p->k, br = vnoise(wx * 0.16f, wy * 0.16f); if (edge < line * 2 && br > 0.24f) { which = 3; d = (edge < line ? 0.62f : 0.26f) * (0.55f + 0.7f * g1); } else if (edge < 11) d *= 0.25f + 0.75f * edge / 11; }   /* the fence, in pencil; the paint keeps off it */
      if (which == 0 && h2(x >> 1, y + 700) > 0.9993f) { which = 3; d = 0.2f; }   /* a fleck in the paper */
      int i = y * p->w + x; p->pat[i] = (uint8_t)(which << 6 | (int)(63 * vd_clamp(d, 0, 1))); p->gr[i] = (int8_t)vd_clamp(54 * (g3 - 0.5f) + 15 * (g2 - 0.5f) + 3.5f * (g1 - 0.5f) + 2 * (fine - 0.5f), -120, 120);
    }
  }
  return *row >= p->h;
}

/* ---- who is cut out: shapes made once from bones, eight steps to a run -------------------------------------------------- */
enum { A_LAMB, A_EWE, A_RAM, A_DOG, A_FOX, NA };
#define NF 10                                                         /* 0-7 running, 8 head down / lying, 9 standing */
#define CWD 112
#define CHT 70
typedef struct { uint8_t f[CWD * CHT], r[CWD * CHT]; } cut;
static cut CUT[2][NA][NF];
static float woolly(int kind, int f, float x, float y) {              /* a sheep, 1 long, looking right, feet at y 0 */
  float s = kind == A_LAMB ? 0.86f : 1, up = f < 8 ? 0.022f * vd_absf(vd_sin(f / 8.0f)) : 0, d = 9, e; y += up;
  static const float C[7][3] = { { -.33f, -.50f, .20f }, { -.19f, -.64f, .19f }, { 0, -.66f, .20f }, { .18f, -.62f, .19f }, { .28f, -.48f, .19f }, { .06f, -.44f, .23f }, { -.16f, -.42f, .22f } };
  for (int i = 0; i < 7; i++) { e = len(x - C[i][0], y - C[i][1]) - C[i][2] * s; if (e < d) d = e; }
  float lr = kind == A_LAMB ? 0.036f : 0.042f, y0 = y - up; static const float LX[4] = { -.27f, -.20f, .17f, .25f }, LP[4] = { 0, .5f, .55f, .05f };
  for (int i = 0; i < 4; i++) { float a = f < 8 ? vd_sin(f / 8.0f + LP[i] + (i > 1 ? 0.12f : 0)) : 0, lift = f < 8 ? vd_maxf(0, vd_sin(f / 8.0f + LP[i] + 0.25f)) * 0.09f : 0; e = taper(x, y0, LX[i], -.32f, lr * 1.25f, LX[i] + 0.13f * a, -lr - lift, lr); if (e < d) d = e; }
  int g = f == 8; float hx = g ? .47f : .43f, hy = g ? -.36f : -.66f, nx = g ? .57f : .66f, ny = g ? -.10f : -.55f;
  e = taper(x, y, .30f, -.54f, .13f, hx, hy, .095f); if (e < d) d = e; e = taper(x, y, hx, hy, .098f, nx, ny, .058f); if (e < d) d = e;
  e = taper(x, y, hx - .03f, hy - .05f, .035f, hx - .16f, hy - (g ? .06f : -.02f), .026f); if (e < d) d = e;
  if (kind == A_RAM) { static const float T[6][2] = { { 0, -.10f }, { -.13f, -.13f }, { -.21f, -.02f }, { -.17f, .11f }, { -.05f, .13f }, { .02f, .06f } }; for (int i = 0; i < 5; i++) { e = taper(x, y, hx + T[i][0], hy + T[i][1], .050f - .006f * i, hx + T[i + 1][0], hy + T[i + 1][1], .045f - .006f * i); if (e < d) d = e; } }
  return d;
}
static float hound(int kind, int f, float x, float y) {               /* a dog or a fox, 1 long without the tail */
  int fx = kind == A_FOX, lie = f == 8, run = f < 8; float t = f / 8.0f, st = run ? vd_sin(t) : 0, d = 9, e, b = fx ? 0.86f : 1;
  float by_ = lie ? -.16f : -.44f - (run ? .035f * vd_sin(t + .2f) : 0), hipx = -.33f - .035f * st, shx = .23f + .035f * st, hipy = by_ + (run ? .03f * st : 0), shy = by_ - (run ? .03f * st : 0) - (lie ? .03f : 0);
  e = taper(x, y, hipx, hipy, .118f * b, 0, by_ - .015f, .098f * b); if (e < d) d = e; e = taper(x, y, 0, by_ - .015f, .100f * b, shx, shy, .148f * b); if (e < d) d = e;
  float hx = shx + (lie ? .27f : .24f), hy = shy - (lie ? .02f : run ? .10f : .20f), nx = hx + .20f, ny = hy + (lie ? .035f : .045f);
  e = taper(x, y, shx + .02f, shy - .03f, .118f * b, hx, hy, .082f); if (e < d) d = e; e = taper(x, y, hx, hy, .088f, nx, ny, fx ? .026f : .040f); if (e < d) d = e;
  float ey = fx ? .17f : .12f; e = taper(x, y, hx - .03f, hy - .05f, .040f, hx - .09f, hy - ey, .012f); if (e < d) d = e; e = taper(x, y, hx + .03f, hy - .05f, .036f, hx + .015f, hy - ey - .01f, .010f); if (e < d) d = e;
  float tw = run ? .06f * vd_sin(t + .3f) : 0, tx = hipx - .08f, ty = hipy - .03f;
  if (fx) { e = taper(x, y, tx, ty, .045f, tx - .20f, ty + .02f + tw, .095f); if (e < d) d = e; e = taper(x, y, tx - .20f, ty + .02f + tw, .095f, tx - .42f, ty - .02f + tw * 1.8f, .022f); if (e < d) d = e; }
  else { e = taper(x, y, tx, ty, .045f, tx - .18f, ty + .07f + tw, .055f); if (e < d) d = e; e = taper(x, y, tx - .18f, ty + .07f + tw, .055f, tx - .34f, ty + .02f + tw * 1.8f, .018f); if (e < d) d = e; }
  if (lie) { e = taper(x, y, shx, shy + .06f, .06f, shx + .30f, -.035f, .032f); if (e < d) d = e; e = taper(x, y, hipx, hipy + .02f, .11f, hipx + .17f, -.035f, .035f); if (e < d) d = e; return d; }
  for (int i = 0; i < 4; i++) {                                       /* a gallop: the back pair, then the front pair */
    int fr_ = i > 1; float ph = t + (i & 1 ? .07f : 0) + (fr_ ? .45f : 0), a = run ? vd_sin(ph) : (i & 1 ? .12f : -.08f), up = run ? vd_maxf(0, vd_sin(ph + .25f)) : 0, bx0 = fr_ ? shx : hipx, by0 = fr_ ? shy : hipy;
    float kx = bx0 + a * .17f + (fr_ ? .02f : -.05f), ky = by0 + .23f - up * .06f, gx = bx0 + a * .36f + (fr_ ? 0 : -.01f), gy = -.028f - up * .14f;
    e = taper(x, y, bx0, by0 + .04f, .078f * b, kx, ky, .044f); if (e < d) d = e; e = taper(x, y, kx, ky, .042f, gx, gy, .026f); if (e < d) d = e;
  }
  return d;
}
static const float LONG[NA] = { 27, 37, 45, 62, 58 };                 /* how long they are, in the world */
static void cuts_make(void) {
  for (int s = 0; s < 2; s++) for (int a = 0; a < NA; a++) for (int f = 0; f < NF; f++) {
    float L = LONG[a] / (s ? PD.k : 1); cut *c = &CUT[s][a][f]; int hw = (int)(L * (a >= A_DOG ? 0.95f : 0.78f)) + 4, up = (int)(L * 1.02f) + 4; if (hw > CWD / 2) hw = CWD / 2; if (up > CHT - 6) up = CHT - 6;
    for (int y = CHT - 5 - up; y < CHT; y++) for (int x = CWD / 2 - hw; x < CWD / 2 + hw; x++) {
      if (y < 0) continue; float px = (x + 0.5f - CWD / 2) / L, py = (y + 0.5f - (CHT - 5)) / L, d = (a < A_DOG ? woolly(a, f, px, py) : hound(a, f, px, py)) * L;
      c->f[y * CWD + x] = (uint8_t)(255 * vd_clamp(0.5f - d, 0, 1)); c->r[y * CWD + x] = (uint8_t)(255 * vd_clamp((a < A_DOG ? (s ? 1.35f : 1.8f) : (s ? 1.8f : 2.8f)) - d, 0, 1));
    }
  }
}
static void cut_box(const pic *p, float wx, float wy, int *x0, int *y0) { *x0 = (int)(wx / p->k) - CWD / 2; *y0 = (int)(wy / p->k) - (CHT - 5); }
static void cut_mask(const pic *p, const cut *c, float wx, float wy, int flip, int lv) {     /* a hole in the dark, with a dark rim to tell them apart */
  int x0, y0; cut_box(p, wx, wy, &x0, &y0);
  for (int y = 0; y < CHT; y++) { int Y = y0 + y; if (Y < 0 || Y >= p->h) continue; uint8_t *m = p->mask + Y * p->w; const uint8_t *f = c->f + y * CWD, *r = c->r + y * CWD;
    for (int x = 0; x < CWD; x++) { int q = flip ? CWD - 1 - x : x; if (!r[q]) continue; int X = x0 + x; if (X < 0 || X >= p->w) continue; int v = m[X] * (255 - r[q]) >> 8, h = f[q] * lv >> 8; m[X] = (uint8_t)(h > v ? h : v); } }
}
static inline uint16_t mix16(uint32_t a, uint32_t b, uint32_t t) { a = (a | a << 16) & 0x07E0F81F; b = (b | b << 16) & 0x07E0F81F; a = (a + ((b - a) * t >> 5)) & 0x07E0F81F; return (uint16_t)(a | a >> 16); }   /* t 0..32 */
static void cut_tile(const pic *p, uint16_t *fb, int top, const cut *c, float wx, float wy, int flip, int fx) {   /* dogs: houndstooth, the fox: his own red check */
  int x0, y0; cut_box(p, wx, wy, &x0, &y0); float k = p->k; uint32_t lt = night() ? 0x2A2F48 : 0xFBF6EA, dk = INKC, edge = VIBE_HEX(PAPER); (void)fx;
  for (int y = 0; y < CHT; y++) { int Y = y0 + y; if (Y < 0 || Y >= p->h) continue; uint16_t *o = fb + (top + Y) * p->w; const uint8_t *f = c->f + y * CWD, *r = c->r + y * CWD;
    for (int x = 0; x < CWD; x++) { int q = flip ? CWD - 1 - x : x; if (!r[q]) continue; int X = x0 + x; if (X < 0 || X >= p->w) continue;
      int u = (int)(X * k * (fx ? 0.62f : 0.70f)), v = (int)(Y * k * (fx ? 0.62f : 0.70f)); uint32_t t;
      if (fx) { int a = (u >> 2) & 1, b = (v >> 2) & 1; t = a && b ? 0xF6B45A : a || b ? 0xE0602A : 0xC43A22; }
      else { int a = u & 3, b = v & 3, A = a >> 1, B_ = b >> 1; t = A && B_ ? lt : !A && !B_ ? dk : ((a + b) & 3) < 2 ? lt : dk; if (q > CWD / 2 + CWD / 9) t = dk; }   /* the tooth of the hound, and an ink face */
      uint32_t d = mix16(o[X], edge, r[q] >> 3); o[X] = mix16(d, VIBE_HEX(t), (f[q] + 4) >> 3); } }
}
/* paper, paint, and the windows in one on the other */
static uint8_t TONE[256];                                             /* how wet -> how dark: a pale skirt, the hard edge where it stopped, the wash inside, a tide mark or two */
static void tone_make(void) { for (int i = 0; i < 256; i++) { float x = i; float t = 4 + 28 * soft(31, 38, x) + 30 * bump(x, 34, 40, 4) + 6 * bump(x, 40, 56, 8) - 5 * bump(x, 66, 96, 14) + 9 * bump(x, 108, 114, 4) + 20 * soft(96, 240, x); TONE[i] = (uint8_t)vd_clamp(t, 0, 64); } }
static uint32_t hueN[3][GH][GW];
static void hues(void) {                                              /* the paint in each cell: what has run there, or the paddock's own */
  uint32_t A[NZ], B_[NZ]; for (int z = 0; z < NZ; z++) { A[z] = spread(pig((z + 2) % NZ)); B_[z] = spread(night() ? vg_mix(pig(z), 0xFFFFFF, 0.45f) : vg_mix(pig(z), INKC, 0.62f)); }
  for (int j = 0; j < GH; j++) for (int i = 0; i < GW; i++) {
    int z = gz_[j][i]; uint32_t c = pig(z); float w = 0.03f, q = 255 / (Wt[j][i] + w); int R = (int)((Wc[0][j][i] + w * (c >> 16) / 255.0f) * q), G_ = (int)((Wc[1][j][i] + w * (c >> 8 & 255) / 255.0f) * q), B = (int)((Wc[2][j][i] + w * (c & 255) / 255.0f) * q);
    R = R > 255 ? 255 : R; G_ = G_ > 255 ? 255 : G_; B = B > 255 ? 255 : B; uint32_t h = spread((uint32_t)(R << 16 | G_ << 8 | B)); hueN[0][j][i] = h; hueN[1][j][i] = mixs(A[z], h, 7); hueN[2][j][i] = mixs(B_[z], h, 8);
  }
}
static void compose(const pic *p, uint16_t *fb, int top) {
  static uint32_t hx[4][SW / 2 + 2]; static int wrow[GW + 1]; uint32_t paper = spread(PAPER), inks = spread(INKC); float inv = p->k / GS; int step = (int)(inv * 65536), lift = (int)(thump * 20 * 256);
  hues(); for (int x = 0; x <= p->w / 2; x++) hx[3][x] = inks;
  for (int y = 0; y < p->h; y++) {
    float fy = vd_minf((y + 0.5f) * inv, GH - 1.001f); int j = (int)fy; float v = fy - j;
    for (int i = 0; i < GW; i++) wrow[i] = (int)((Wt[j][i] * (1 - v) + Wt[j + 1][i] * v) * 165 * 256) + lift; wrow[GW] = wrow[GW - 1];
    if (!(y & 1)) for (int c = 0; c < 3; c++) { uint32_t nr[GW + 1], t = (uint32_t)(v * 32); for (int i = 0; i < GW; i++) nr[i] = mixs(hueN[c][j][i], hueN[c][j + 1][i], t); nr[GW] = nr[GW - 1]; int q = step / 2; for (int x = 0; x < p->w / 2; x++, q += step * 2) { int i = q >> 16; hx[c][x] = mixs(nr[i], nr[i + 1], (uint32_t)(q >> 11 & 31)); } }
    uint16_t *o = fb + (top + y) * p->w; const uint8_t *pt = p->pat + y * p->w, *m = p->mask + y * p->w; const int8_t *g = p->gr + y * p->w; int q = step / 2, last = -1, wv = 0, dw = 0;
    for (int x = 0; x < p->w; x++, q += step) {
      int i = q >> 16; if (i != last) { last = i; dw = (wrow[i + 1] - wrow[i]) * (step >> 8) >> 8; wv = wrow[i] + ((wrow[i + 1] - wrow[i]) * (q >> 8 & 255) >> 8); } else wv += dw;
      int w = (wv >> 8) + g[x]; w = w < 0 ? 0 : w > 255 ? 255 : w; uint32_t c = pt[x]; int d = c & 63, t, wh = c >> 6;
      if (wh == 3) t = d >> 1; else t = TONE[w] * (d + 10) >> 7;
      if (m[x]) { int h = m[x] >> 3, k = w < 34 ? 0 : w > 66 ? 32 : w - 34; t = (t * (32 - h) + ((((d + 26) * 24 >> 6) * (32 - k) + (wh == 3 ? 0 : 1 + (d >> 5)) * k) >> 5) * h) >> 5; }
      t = t > 32 ? 32 : t; uint32_t r = mixs(paper, hx[wh][x >> 1], (uint32_t)t); o[x] = (uint16_t)(r | r >> 16);
    }
  }
}
