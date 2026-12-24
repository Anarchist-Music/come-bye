/* SPDX-License-Identifier: GPL-3.0-or-later
 * COME BYE for VIBE FM. (c) 2026 Anarchist.
 *
 * The mob: 64 sheep in three flocks (rams, ewes, lambs), two dogs, one fox. A dog can work the lot, or shed one flock out. Runs in the audio flow (about 150 times a second), so the sound is the same
 * whether anybody looks or not. The display only reads. */
#pragma once
#include "vibe.h"
#include "vibe_dsp.h"

#define NS 64
#define ND 2
#define NZ 6
#define WW 832.0f
#define WH 440.0f
#define FOOT (WH - 34)                                          /* the lowest anybody stands: the calls are written under it */
static const float ZX[NZ] = { 146, 420, 692, 136, 410, 684 }, ZY[NZ] = { 112, 98, 120, 328, 342, 322 };   /* the six paddocks */

static volatile float k_nerves = 0.45f, k_fleece = 0.5f, k_fox = 0, k_valley = 0.55f, k_bpm = 84, k_far = 0.35f;
static volatile int k_map = 0, k_key = 2;

static volatile int k_who = 7;                                         /* which flocks the dogs work: 1 rams, 2 ewes, 4 lambs */

static float SRATE = 48000;
static vd_noise rng = { 0x5EEDBA1u };
static float rnd01(void) { return 0.5f + 0.5f * vd_noise_next(&rng); }
static float hashf(uint32_t x) { x ^= x >> 15; x *= 0x2C1B3C6Du; x ^= x >> 12; x *= 0x297A2D39u; x ^= x >> 15; return (x >> 8) * (1.0f / 16777216.0f); }
static float ease(float x) { x = vd_clamp(x, 0, 1); return x * x * (3 - 2 * x); }

typedef struct { float x, y, vx, vy, hx, hy, turn, alarm, crowd, c, sp, gait, walked; int z, face, graze, over; } sheep;    /* over: has just crossed a fence, from paddock over - 1 */
static sheep S[NS];
enum { D_LIE, D_GO, D_FLANK, D_WALK, D_BACK, D_DRIVE, D_HOME };
typedef struct { float x, y, vx, vy, tx, ty, ang, sp, gait, bark; int mode, dir, face, down, who, to; float cx, cy, mr; } dog;   /* who it works, where to, and where they are */
static dog Dg[ND];
static struct { float x, y, vx, vy, gait; int on, face; } fox;
static float Cx, Cy, Mr = 200, G, Gz[NZ], Speed, feed[16], burst, bx, by;
#define NF_ 3
static const float FN[NF_] = { 4, 36, 24 };
static float Fx[NF_], Fy[NF_], Gf[NF_][NZ], Ga[NF_]; static int Hf[NF_];   /* the flocks: where, how much of each is singing where, and in all, and its home */
static int drive_to, resting = 1;                                      /* resting: nobody has called a dog yet, or that'll do */

static int size_of(int i) { return i < 4 ? 2 : i < 40 ? 1 : 0; }      /* ram, ewe, lamb */
static int flock_of(int i) { return i < 4 ? 0 : i < 40 ? 1 : 2; }
static int works(const dog *d, int i) { return d->who >> flock_of(i) & 1; }
static void mob_init(void) {
  for (int i = 0; i < NS; i++) {
    sheep *s = &S[i]; float a = hashf(i * 7 + 1), b = hashf(i * 13 + 5);
    s->x = 40 + (WW - 80) * ((i % 11) + 0.15f + 0.7f * a) / 11; s->y = 46 + (WH - 92) * ((i / 11) + 0.15f + 0.7f * b) / 6;
    float t = hashf(i + 99); s->hx = vd_sin(t); s->hy = vd_sin(t + 0.25f); s->face = s->hx < 0; s->turn = 1 + 5 * a; s->graze = 1;
    s->z = 0; float bd = 1e9f; for (int z = 0; z < NZ; z++) { float dx = s->x - ZX[z], dy = s->y - ZY[z], d = dx * dx + dy * dy; if (d < bd) { bd = d; s->z = z; } }
  }
  for (int d = 0; d < ND; d++) { Dg[d].x = Dg[d].tx = 360 + 110 * d; Dg[d].y = Dg[d].ty = FOOT; Dg[d].mode = D_LIE; Dg[d].down = 1; Dg[d].face = d; Dg[d].who = 7; Dg[d].cx = WW / 2; Dg[d].cy = WH / 2; Dg[d].mr = 200; }
}
static float len(float x, float y) { return vd_sqrt(x * x + y * y) + 1e-4f; }

/* where a dog should stand to bring them to a place: behind the straggler, or behind the lot */
static void work(int k, float gx, float gy, float t) {
  dog *d = &Dg[k]; int far = 0; float fd = 0, n = 0, Cx = d->cx, Cy = d->cy;
  for (int i = 0; i < NS; i++) if (works(d, i)) { n += 1; float e = len(S[i].x - Cx, S[i].y - Cy) + (k ? 0.4f * (S[i].x - Cx) : -0.4f * (S[i].x - Cx)); if (e > fd) { fd = e; far = i; } }
  float px, py, tight = 46 + 9 * vd_sqrt(n);
  if (d->mode == D_BACK && fd < tight + 18) { d->mode = D_LIE; return; }   /* nobody left behind */
  if (fd > tight + 30 || d->mode == D_BACK) { float ux = S[far].x - Cx, uy = S[far].y - Cy, l = len(ux, uy); px = S[far].x + ux / l * 52; py = S[far].y + uy / l * 52; }
  else {
    float ux = Cx - gx, uy = Cy - gy, l = len(ux, uy);
    if (l < 34) { d->down = 1; d->tx = d->x; d->ty = d->y; return; }    /* there: lie down and hold them with the eye */
    float sway = (k ? 1 : -1) * 0.55f + 0.25f * vd_sin(t * 0.22f + k * 0.5f), c = 1 - sway * sway * 0.5f; ux /= l; uy /= l;
    float r = d->mr + 26; px = Cx + (ux * c - uy * sway) * r; py = Cy + (uy * c + ux * sway) * r;
  }
  d->down = 0; d->tx = vd_clamp(px, 10, WW - 10); d->ty = vd_clamp(py, 46, FOOT);
}
/* never through the middle of them: round the outside, the short way */
static void steer(dog *d, float dt, float top) {
  float tx = d->tx, ty = d->ty, dx = tx - d->x, dy = ty - d->y, l = len(dx, dy);
  if (d->mode != D_GO && d->mode != D_WALK && l > 40) {
    float ux = dx / l, uy = dy / l, ax = d->cx - d->x, ay = d->cy - d->y, al = ax * ux + ay * uy, off = ax * uy - ay * ux, keep = d->mr + 18;
    if (al > 0 && al < l && vd_absf(off) < keep) { float side = off > 0 ? 1 : -1, m = 1 - vd_absf(off) / keep; dx = ux * (1 - m) - uy * side * (0.4f + m); dy = uy * (1 - m) + ux * side * (0.4f + m); float q = len(dx, dy); dx = dx / q * l; dy = dy / q * l; }
  }
  float want = d->down ? 0 : vd_minf(top, l * 5), k = vd_minf(1, dt * 7);
  d->vx += (dx / l * want - d->vx) * k; d->vy += (dy / l * want - d->vy) * k;
  d->x = vd_clamp(d->x + d->vx * dt, 6, WW - 6); d->y = vd_clamp(d->y + d->vy * dt, 46, FOOT);
  d->sp = len(d->vx, d->vy); d->gait += d->sp * dt / 62; if (vd_absf(d->vx) > 12) d->face = d->vx < 0;
  d->bark *= 1 - vd_minf(1, dt * 6);
}
static void fox_go(void) { if (fox.on) return; int l = rnd01() < 0.5f; fox.on = 1; fox.x = l ? -30 : WW + 30; fox.y = 40 + rnd01() * (WH - 80); fox.vx = l ? 1 : -1; fox.vy = 0; }

static void mob_tick(float dt, float t) {
  /* the lot of them */
  float sx = 0, sy = 0; for (int i = 0; i < NS; i++) { sx += S[i].x; sy += S[i].y; } Cx = sx / NS; Cy = sy / NS;
  float rr = 0; for (int i = 0; i < NS; i++) { float dx = S[i].x - Cx, dy = S[i].y - Cy; rr += dx * dx + dy * dy; } Mr += (vd_sqrt(rr / NS) * 1.25f + 14 - Mr) * vd_minf(1, dt * 4);
  for (int f = 0; f < NF_; f++) Fx[f] = Fy[f] = 0;
  for (int i = 0; i < NS; i++) { int f = flock_of(i); Fx[f] += S[i].x / FN[f]; Fy[f] += S[i].y / FN[f]; }
  for (int k = 0; k < ND; k++) {                                      /* the ones each dog is working */
    dog *d = &Dg[k]; float n = 0, x = 0, y = 0, q = 0; for (int f = 0; f < NF_; f++) if (d->who >> f & 1) { n += FN[f]; x += Fx[f] * FN[f]; y += Fy[f] * FN[f]; }
    if (n < 1) continue; x /= n; y /= n; for (int i = 0; i < NS; i++) if (works(d, i)) { float dx = S[i].x - x, dy = S[i].y - y; q += dx * dx + dy * dy; }
    d->cx = x; d->cy = y; d->mr += (vd_sqrt(q / n) * 1.25f + 14 - d->mr) * vd_minf(1, dt * 4);
  }
  /* dogs */
  for (int k = 0; k < ND; k++) {
    dog *d = &Dg[k]; float top = 330;
    switch (d->mode) {
      case D_LIE: d->down = 1; break;
      case D_GO: d->down = 0; top = 420; break;
      case D_FLANK: { d->down = 0; float r = vd_minf(d->mr, 190) + 14 + 130 * k_far; d->ang += d->dir * dt * (0.20f + 0.10f * vd_absf(d->sp) / 330); d->tx = vd_clamp(d->cx + vd_sin(d->ang) * r, 8, WW - 8); d->ty = vd_clamp(d->cy - vd_sin(d->ang + 0.25f) * r, 46, FOOT); top = 400; break; }
      case D_WALK: d->down = 0; d->tx = d->cx; d->ty = d->cy; top = 78; break;
      case D_BACK: work(k, d->cx, d->cy, t); break;
      case D_DRIVE: work(k, ZX[d->to], ZY[d->to], t); break;
      case D_HOME: d->down = 0; d->tx = 360 + 110 * k; d->ty = FOOT; if (len(d->tx - d->x, d->ty - d->y) < 8) d->down = 1; break;
    }
    steer(d, dt, top);
  }
  if (fox.on) {
    float ty = Cy - fox.y, dir = fox.vx < 0 ? -1.0f : 1.0f; fox.vx = dir * 285; fox.vy += (vd_clamp(ty * 1.4f, -120, 120) - fox.vy) * vd_minf(1, dt * 3);
    fox.x += fox.vx * dt; fox.y += fox.vy * dt; fox.gait += 290 * dt / 58; fox.face = dir < 0; if (fox.x < -40 || fox.x > WW + 40) fox.on = 0;
  }
  burst *= 1 - vd_minf(1, dt * 3.2f);
  /* sheep */
  float gz[NZ] = { 0 }, gf[NF_][NZ] = { { 0 } }, all = 0, spd = 0, eye = 0;
  for (int k = 0; k < ND; k++) if (Dg[k].mode != D_HOME && !resting) eye = 1;
  for (int i = 0; i < NS; i++) {
    sheep *s = &S[i]; int me = flock_of(i); float crowd = 0, px = 0, py = 0, hx = Fx[me], hy = Fy[me], most = 0;
    for (int j = 0; j < NS; j++) if (j != i) {
      float dx = s->x - S[j].x, dy = (s->y - S[j].y) * 1.45f, q = dx * dx + dy * dy;
      if (q < 4900) { float d = vd_sqrt(q) + 0.01f; crowd += (1 - d / 70) * (me == 0 && j < 4 ? 3.2f : 1); if (d < 25) { float p = (25 - d) / d * (flock_of(j) == me ? 1 : 0.3f);   /* strangers slip past each other */
         px += dx * p; py += dy * p; } }
    }
    s->crowd += (crowd - s->crowd) * vd_minf(1, dt * 6);
    s->c += (ease((s->crowd - 1.3f) / 4.6f) - s->c) * vd_minf(1, dt * 5);
    float ax = 0, ay = 0, fear = 0, wild = 0;
    for (int k = 0; k < ND; k++) { if (Dg[k].mode == D_HOME || !works(&Dg[k], i)) continue; float dx = s->x - Dg[k].x, dy = s->y - Dg[k].y, d = len(dx, dy), R = 128; if (d < R) { float f = Dg[k].down ? 0.5f * vd_maxf(0, 1 - d / 58) : 1 - d / R; ax += dx / d * f; ay += dy / d * f; fear += f; if (f > most) { most = f; hx = Dg[k].cx; hy = Dg[k].cy; } } }
    if (fox.on) { float dx = s->x - fox.x, dy = s->y - fox.y, d = len(dx, dy), R = 175; if (d < R) { float f = 1.5f * (1 - d / R); ax += dx / d * f; ay += dy / d * f; fear += f; wild += f; } }
    if (burst > 0.02f) { float dx = s->x - bx, dy = s->y - by, d = len(dx, dy), R = 300; if (d < R) { float f = 2.4f * burst * (1 - d / R); ax += dx / d * f; ay += dy / d * f; fear += f; wild += f; } }
    s->alarm = vd_maxf(s->alarm * (1 - dt * 0.55f), vd_minf(fear * 1.6f, 1)); if (wild > 0.1f) s->alarm *= 0.3f;
    float dx = ax * 210, dy = ay * 210, lx = hx - s->x, ly = hy - s->y, l = len(lx, ly);
    if (l > 12) { float p = 96 * s->alarm * vd_minf(1, l / 90); dx += lx / l * p; dy += ly / l * p; }
    if (k_who >> me & 1) for (int k = 0; k < 16; k++) if (feed[k] > 0) { float fx = (k & 3) * (WW - 150) / 3 + 75 - s->x, fy = (k >> 2) * (WH - 140) / 3 + 66 - s->y, d = len(fx, fy), p = (70 + 90 * feed[k]) * vd_minf(1, d / 50) / (1 + d * 0.0015f); dx += fx / d * p; dy += fy / d * p; }
    /* left alone they wander off; under the eye of a dog they stand */
    float idle = 1 - vd_minf(1, s->alarm * 2.5f), hold = eye * vd_minf(1, s->c * 1.7f); s->turn -= dt;
    if (s->turn < 0) { float a = rnd01(); s->hx = vd_sin(a); s->hy = vd_sin(a + 0.25f); s->turn = 1.2f + rnd01() * 4; s->graze = rnd01() < 0.55f; }
    float g = (s->graze ? 3 : 10 + 16 * k_nerves) * idle * (1 - 0.94f * hold);
    dx += s->hx * g; dy += s->hy * g * 0.7f;
    { float p = (2 + 13 * k_nerves) * idle * (1 - hold) * vd_minf(1, s->crowd * 0.4f); dx -= lx / l * p; dy -= ly / l * p; if (eye && l > 60) { float w = 9 * idle * hold; dx += lx / l * w; dy += ly / l * w; } }   /* a dog's eye holds them, and draws the edges in */
    float v = len(dx, dy), mx = 150 + 60 * vd_minf(1, wild); if (v > mx) { dx *= mx / v; dy *= mx / v; }
    float k = vd_minf(1, dt * 7); s->vx += (dx - s->vx) * k; s->vy += (dy - s->vy) * k;
    float ox = s->x, oy = s->y; s->x += s->vx * dt + px * vd_minf(0.5f, dt * 5); s->y += s->vy * dt + py * vd_minf(0.5f, dt * 5) * 0.7f;
    s->x = vd_clamp(s->x, 22, WW - 22); s->y = vd_clamp(s->y, 36, FOOT);
    float st = len(s->x - ox, s->y - oy); s->sp += (vd_minf(st / dt / 150, 1.3f) - s->sp) * vd_minf(1, dt * 8); s->walked += st; s->gait += st / 30;
    if (vd_absf(s->vx) > 5) s->face = s->vx < 0;
    float bd = 1e9f; int bz = s->z; for (int z = 0; z < NZ; z++) { float qx = s->x - ZX[z], qy = s->y - ZY[z], d = qx * qx + qy * qy; if (z == s->z) d *= 0.86f; if (d < bd) { bd = d; bz = z; } } if (bz != s->z) { s->over = s->z + 1; s->z = bz; }
    gz[s->z] += s->c; gf[me][s->z] += s->c; all += s->c; spd += s->sp;
  }
  float k = vd_minf(1, dt * 3.5f); for (int z = 0; z < NZ; z++) Gz[z] += (gz[z] / NS - Gz[z]) * k;
  for (int f = 0; f < NF_; f++) { float a = 0; for (int z = 0; z < NZ; z++) { Gf[f][z] += (gf[f][z] / FN[f] - Gf[f][z]) * k; a += gf[f][z] / FN[f]; if (Gf[f][z] > Gf[f][Hf[f]] + 0.08f) Hf[f] = z; } Ga[f] += (a - Ga[f]) * k; }
  G += (all / NS - G) * k; Speed += (spd / NS - Speed) * vd_minf(1, dt * 6);
}
