/* SPDX-License-Identifier: GPL-3.0-or-later
 * COME BYE for VIBE FM. (c) 2026 Anarchist.
 *
 * The sound: every sheep is a voice. On its own it sings somewhere near its note; in company it slides onto the chord of
 * the paddock it stands in. Three flocks, three parts: the rams walk a bass line, the ewes hold the chord, the lambs run
 * an arpeggio, each from the paddock they are in. A fence is a harp: every sheep over it plucks a string, on the beat. */
#pragma once
#include "bye_mob.h"

/* ---- the country: six chords to a map -------------------------------------------------------------------------------- */
#define NMAP 6
enum { Q_M, Q_m, Q_maj9, Q_m9, Q_add9, Q_m7, Q_m11, Q_69, Q_lyd, Q_sus, Q_5, Q_mM7, Q_dim, Q_maj7, Q_7, Q_9, Q_6, Q_m6, Q_tri, Q_aug, Q_s4, Q_s2, Q_m7b5, Q_madd9, Q_7s, Q_one, NQ };
static const struct { const char *name; int8_t n, t[6]; } QU[NQ] = {
  { "", 3, { 0, 4, 7 } }, { "m", 3, { 0, 3, 7 } }, { "maj9", 5, { 0, 4, 7, 11, 2 } }, { "m9", 5, { 0, 3, 7, 10, 2 } }, { "add9", 4, { 0, 4, 7, 2 } },
  { "m7", 4, { 0, 3, 7, 10 } }, { "m11", 6, { 0, 3, 7, 10, 2, 5 } }, { "6/9", 5, { 0, 4, 7, 9, 2 } }, { "maj7#11", 5, { 0, 4, 7, 11, 6 } },
  { "sus", 4, { 0, 5, 7, 2 } }, { "5", 2, { 0, 7 } }, { "mM7", 4, { 0, 3, 7, 11 } }, { "dim7", 4, { 0, 3, 6, 9 } },
  { "maj7", 4, { 0, 4, 7, 11 } }, { "7", 4, { 0, 4, 7, 10 } }, { "9", 5, { 0, 4, 7, 10, 2 } }, { "6", 4, { 0, 4, 7, 9 } }, { "m6", 4, { 0, 3, 7, 9 } }, { "dim", 3, { 0, 3, 6 } }, { "aug", 3, { 0, 4, 8 } }, { "sus4", 3, { 0, 5, 7 } }, { "sus2", 3, { 0, 2, 7 } }, { "m7b5", 4, { 0, 3, 6, 10 } }, { "madd9", 4, { 0, 3, 7, 2 } }, { "7sus", 4, { 0, 5, 7, 10 } }, { "", 1, { 0 } } };
static const struct { const char *name; int8_t root[NZ], q[NZ], way[8]; } MAP[NMAP] = {
  { "FIRST LIGHT",  { 0, 8, 3, 5, 10, 7 },  { Q_m9, Q_maj9, Q_maj9, Q_m9, Q_add9, Q_m11 },    { 0, 1, 2, 4, 3, 1, 5, 4 } },
  { "GOLDEN HOUR",  { 0, 5, 9, 2, 7, 4 },   { Q_maj9, Q_lyd, Q_m9, Q_m9, Q_sus, Q_m7 },       { 0, 1, 2, 4, 3, 4, 1, 0 } },
  { "LONG PADDOCK", { 0, 5, 10, 3, 7, 2 },  { Q_m11, Q_69, Q_maj9, Q_maj9, Q_m7, Q_m7 },      { 0, 1, 0, 1, 2, 4, 3, 1 } },
  { "THUNDERHEAD",  { 0, 1, 8, 6, 3, 11 },  { Q_mM7, Q_lyd, Q_maj9, Q_dim, Q_lyd, Q_dim },    { 0, 1, 2, 5, 0, 3, 4, 1 } },
  { "HYMN",         { 0, 5, 9, 7, 2, 10 },  { Q_M, Q_M, Q_m, Q_M, Q_m, Q_M },                 { 0, 1, 2, 1, 0, 3, 5, 1 } },
  { "SALT LAKE",    { 0, 10, 5, 3, 8, 7 },  { Q_sus, Q_add9, Q_sus, Q_add9, Q_5, Q_sus },     { 0, 1, 2, 1, 3, 4, 5, 2 } } };
/* your own chords, one for any paddock of any country: twelve bits of notes and the lowest, counted from the key */
static volatile uint32_t own[NMAP][NZ];
#define OWN_ON 0x10000u
typedef struct { int root, n, q; int8_t t[12]; } chord;               /* q: which of QU, or -1 */
static chord chord_of(int m, int z) {
  chord c; uint32_t o = own[m][z]; int key = k_key;
  if (o & OWN_ON) {
    c.root = (int)(o >> 12 & 15); c.n = 0; c.q = -1; uint32_t rel = 0;
    for (int i = 0; i < 12; i++) if (o >> ((c.root + i) % 12) & 1) { c.t[c.n++] = (int8_t)i; rel |= 1u << i; }
    for (int q = 0; q < NQ; q++) { uint32_t b = 0; for (int i = 0; i < QU[q].n; i++) b |= 1u << QU[q].t[i]; if (b == rel) { c.q = q; break; } }
  } else { c.q = MAP[m].q[z]; c.root = MAP[m].root[z]; c.n = QU[c.q].n; for (int i = 0; i < c.n; i++) c.t[i] = QU[c.q].t[i]; }
  c.root = (c.root + key) % 12; return c;
}
static int has(const chord *c, int t) { for (int i = 0; i < c->n; i++) if (c->t[i] == t) return 1; return 0; }
static chord CH[NZ];                                                  /* the country as it stands: the audio flow's copy */
static float reg[NS], want[NZ][NS], heldn[NS]; static int nheld; static uint8_t down[128];
static float nearest(float r, const int8_t *t, int n, int root) {     /* the chord's note nearest to where this one sings */
  float best = r, bd = 99; for (int i = 0; i < n; i++) { int pc = (root + t[i]) % 12; float o = (float)(int)((r - pc) / 12 + 0.5f), m = pc + 12 * o, d = vd_absf(m - r); if (d < bd) { bd = d; best = m; } } return best;
}
static void chords_make(void) {
  for (int z = 0; z < NZ; z++) { CH[z] = chord_of(k_map, z); const chord *c = &CH[z]; int8_t low[2] = { 0, (int8_t)(has(c, 7) ? 7 : 0) };
    for (int i = 0; i < NS; i++) { float r = reg[i]; want[z][i] = r < 47 ? nearest(r, low, r < 40 ? 1 : 2, c->root) : nearest(r, c->t, c->n, c->root); } }
}
static int8_t hpc[12]; static int hpn;
static uint32_t held_bits(void) { uint32_t o = 0; int low = -1; for (int k = 0; k < 128; k++) if (down[k]) { int pc = (k + 120 - k_key) % 12; if (low < 0) low = pc; o |= 1u << pc; } return low < 0 ? 0 : o | (uint32_t)low << 12 | OWN_ON; }
static void held_make(void) {                                         /* the keys: whatever is held is the chord, everywhere */
  int8_t *pc = hpc; int n = 0, low = -1; nheld = 0;
  for (int k = 0; k < 128; k++) if (down[k]) { nheld++; if (low < 0) low = k % 12; int s = 0; for (int j = 0; j < n; j++) s |= pc[j] == k % 12; if (!s) pc[n++] = (int8_t)(k % 12); }
  hpn = n; if (n) for (int i = 0; i < NS; i++) { int8_t lo = (int8_t)low; heldn[i] = reg[i] < 47 ? nearest(reg[i], &lo, 1, 0) : nearest(reg[i], pc, n, 0); }
}

/* ---- the voices ------------------------------------------------------------------------------------------------------- */
typedef struct { float ph, inc, a, l1, l2, g, gl, gr, note, r1, r2, seed, vib, baa, baat, baal, amt; vd_svf f1, f2; } voice;
static volatile float k_vol[4] = { 0.7f, 0.7f, 0.7f, 0.7f };             /* rams, ewes, lambs, fences */
static float art[NF_], benv, bshift, pul[NS];                          /* how much each flock plays its part; the bass and the arpeggio */
static voice V[NS]; static float awake, awake_to;
static float jl[3][VIBE_MAX_BLOCK], jr[3][VIBE_MAX_BLOCK], wl[3][VIBE_MAX_BLOCK], wr[3][VIBE_MAX_BLOCK];
static void voices_init(void) {
  for (int i = 0; i < NS; i++) {
    voice *v = &V[i]; int z = size_of(i); float u = hashf(i * 31 + 3);
    reg[i] = z == 2 ? 33 + 3.5f * i : z == 1 ? 48 + 27.0f * (i - 4) / 35 : 72 + 20.0f * (i - 40) / 23;
    v->seed = u; v->ph = hashf(i + 500); v->r1 = 0.03f + 0.08f * hashf(i + 600); v->r2 = 0.11f + 0.14f * hashf(i + 700); v->vib = 4.4f + 1.8f * hashf(i + 800); v->note = reg[i];
    v->inc = vd_mtof(reg[i]) / SRATE; v->gl = v->gr = 0.7f;
  }
}
static void baa(int i, float loud) { voice *v = &V[i]; if (v->baat > 0) return; int z = size_of(i); v->baal = (z == 0 ? 0.34f : 0.52f) + 0.2f * rnd01(); v->baat = v->baal; v->amt = loud; }
/* what each sheep should be singing now: after every step of the mob */
static float tnote[NS], tamp[NS], tcut[NS], tatt[NS];
static void voices_aim(float t) {
  float W = 2.5f + 8.5f * k_nerves, vol[NF_]; for (int f = 0; f < NF_; f++) { vol[f] = k_vol[f] * k_vol[f] * 2.04f; art[f] = ease((Gf[f][Hf[f]] - 0.38f) * 2.6f); }
  for (int i = 0; i < NS; i++) {
    voice *v = &V[i]; const sheep *s = &S[i]; float lone = 1 - s->c, w = 0.62f * (2 * v->seed - 1) + 0.38f * vd_sin(t * v->r1 + v->seed);
    float tgt = nheld ? heldn[i] : want[s->z][i];
    int f = flock_of(i); if (!f) tgt += bshift * art[0]; tnote[i] = tgt + W * vd_pow(lone + 1e-4f, 1.25f) * w * (size_of(i) == 2 ? 0.5f : 1) + (hashf(i + 900) - 0.5f) * 0.13f + 0.09f * vd_sin(t * v->vib + v->seed) * s->c;
    static const float LV[3] = { 0.62f, 0.86f, 1.55f };
    float breath = 0.78f + 0.22f * vd_sin(t * v->r2 + v->seed * 3);
    tamp[i] = (0.34f + 0.66f * s->c + 0.12f * s->sp) * LV[size_of(i)] * breath * (0.7f + 0.3f * s->y / WH) * vol[f];
    float part = f == 0 ? 0.22f + 1.05f * benv : f == 2 ? 0.13f + 4.2f * pul[i] : 1; tamp[i] *= 1 + art[f] * (part - 1); tatt[i] = 7 + (f == 1 ? 0 : 75 * art[f]);
    tcut[i] = (1.3f + 1.5f * s->c + 2.2f * G * G + 1.7f * s->sp) * (0.45f + 2.4f * k_fleece * k_fleece) * (f == 1 ? 1 : 1 + art[f] * (f ? 1.1f * pul[i] : 0.9f * benv - 0.2f));
    float x = vd_clamp(0.5f + (s->x / WW - 0.5f) * 0.62f + (hashf(i + 1100) - 0.5f) * (size_of(i) == 2 ? 0.15f : 0.2f + 0.65f * s->c), 0, 1); v->gl = vd_sin(0.25f + 0.25f * x); v->gr = vd_sin(0.25f * x);
  }
}
static void flock(int k, int n) {                                     /* a third of them: a job for one core */
  float *L = jl[k], *R = jr[k], *A = wl[k], *B = wr[k]; for (int i = 0; i < n; i++) L[i] = R[i] = A[i] = B[i] = 0;
  float dt = n / SRATE, inv = 1.0f / n;
  for (int q = k; q < NS; q += 3) {
    voice *v = &V[q]; float gt = 0.13f + 0.09f * size_of(q); if (q < 4) gt *= 1 - 0.85f * art[0];
    v->note += (tnote[q] - v->note) * vd_minf(1, dt / gt);
    float f = vd_mtof(v->note), i1 = f / SRATE, di = (i1 - v->inc) * inv, a1 = v->a + (tamp[q] * awake - v->a) * vd_minf(1, dt * tatt[q]), da = (a1 - v->a) * inv;
    float fc = vd_minf(f * tcut[q] + 90, SRATE * 0.2f), g1 = 1 - vd_exp2(-fc / SRATE * 9.06f), dg = (g1 - v->g) * inv;
    float ph = v->ph, inc = v->inc, a = v->a, g = v->g, l1 = v->l1, l2 = v->l2, gl = v->gl, gr = v->gr;
    if (v->baat > 0) {                                                /* baa: the same note, through a mouth that opens and a throat that shakes */
      float u = 1 - v->baat / v->baal, open = u < 0.18f ? u / 0.18f : 1 - 0.35f * (u - 0.18f), hs = size_of(q) == 2 ? 0.82f : size_of(q) == 1 ? 1 : 1.24f;
      vd_svf_c c1, c2; vd_svf_set(&c1, (430 + 430 * open) * hs, 6, SRATE); vd_svf_set(&c2, (1650 - 260 * open) * hs, 8, SRATE);
      float e = vd_minf(1, u * 14) * vd_minf(1, (1 - u) * 5) * v->amt * awake, sh = v->baat * (9.5f + 3 * v->seed), bend = 1 - 0.05f * u;
      for (int i = 0; i < n; i++) {
        inc += di; ph += inc * bend; if (ph >= 1) ph -= 1; a += da; g += dg;
        float s = vd_saw(ph, inc); l1 += (s - l1) * g; l2 += (l1 - l2) * g;
        sh -= (9.5f + 3 * v->seed) / SRATE; float am = 0.62f + 0.38f * vd_sin(sh < 0 ? sh + 1 : sh - (int)sh);
        float m = (vd_svf_tick(&v->f1, &c1, s).bp * 0.30f + vd_svf_tick(&v->f2, &c2, s).bp * 0.17f) * e * am, o = l2 * a;
        L[i] += o * gl; R[i] += o * gr; A[i] += m * gl; B[i] += m * gr;
      }
      v->baat -= dt;
    } else for (int i = 0; i < n; i++) {
      inc += di; ph += inc; if (ph >= 1) ph -= 1; a += da; g += dg;
      float s = 2 * ph - 1; if (ph < inc) { float x = ph / inc; s -= x + x - x * x - 1; } else if (ph > 1 - inc) { float x = (ph - 1) / inc; s -= x * x + x + x + 1; }
      l1 += (s - l1) * g; l2 += (l1 - l2) * g; float o = l2 * a; L[i] += o * gl; R[i] += o * gr;
    }
    v->ph = ph; v->inc = i1; v->a = a1; v->g = g1; v->l1 = l1 + 1e-18f; v->l2 = l2;
  }
}

/* ---- the fences: twenty strings, a delay line each, tuned with an all-pass ---------------------------------------------- */
#define NP 20
#define PLN 4096
static float pls[NP][PLN]; static struct { float g, b, c, ax, ay, x1, e, ed, ph, w, se, sd, gl, gr; int n, i, wait, on; } P[NP]; static vd_noise pn = { 991 };
static void pluck(float note, float v, float pan, int wait) {
  int k = 0; for (int j = 1; j < NP; j++) if ((P[j].on ? P[j].e : 0) < (P[k].on ? P[k].e : 0)) k = j;
  float f = vd_mtof(note), per = SRATE / f, b = 0.30f; int n = (int)(per - b - 0.4f); if (n < 4 || n > PLN - 2) return; float fr_ = per - b - n;
  float t60 = 2.6f * vd_exp2((57 - note) / 26); if (t60 > 3.4f) t60 = 3.4f; if (t60 < 0.5f) t60 = 0.5f;
  P[k].n = n; P[k].i = 0; P[k].b = b; P[k].c = (1 - fr_) / (1 + fr_); P[k].g = vd_exp2(-9.966f * per / SRATE / t60); P[k].ax = P[k].ay = P[k].x1 = 0;
  /* the finger: noise, softened by how gently, from a point a seventh along */
  float lp = 0, lp2 = 0, a = vd_minf(0.9f, (0.16f + 0.42f * v) * 48000 / SRATE * vd_minf(1.5f, 0.7f + f / 900)), m = 0; for (int i = 0; i < n; i++) { lp += (vd_noise_next(&pn) - lp) * a; lp2 += (lp - lp2) * a; pls[k][i] = lp2; m += lp2; }
  m /= n; int q = n / 7 + 1; float pk = 1e-3f; for (int i = n - 1; i >= 0; i--) { float x = pls[k][i] - m - (i >= q ? pls[k][i - q] - m : 0); pls[k][i] = x; if (vd_absf(x) > pk) pk = vd_absf(x); }
  for (int i = 0; i < n; i++) pls[k][i] *= v / pk;
  P[k].e = v; P[k].ed = vd_exp2(-9.966f / SRATE / t60); P[k].ph = 0; P[k].w = f / SRATE; P[k].se = v * 0.62f; P[k].sd = vd_exp2(-9.966f / SRATE / (t60 * 0.62f));
  P[k].gl = vd_sin(0.25f + 0.25f * pan); P[k].gr = vd_sin(0.25f * pan); P[k].wait = wait; P[k].on = 1;
}
static void strings(float *l, float *r, int n) {
  for (int k = 0; k < NP; k++) if (P[k].on) {
    int i0 = 0; if (P[k].wait > 0) { i0 = P[k].wait < n ? P[k].wait : n; P[k].wait -= i0; }
    float *d = pls[k], x1 = P[k].x1, ax = P[k].ax, ay = P[k].ay, g = P[k].g, b = P[k].b, c = P[k].c, ph = P[k].ph, w = P[k].w, se = P[k].se, sd = P[k].sd, gl = P[k].gl, gr = P[k].gr; int j = P[k].i, N = P[k].n;
    for (int i = i0; i < n; i++) {
      float x = d[j], y = (x * (1 - b) + x1 * b) * g; x1 = x; float z = c * (y - ay) + ax; ax = y; ay = z; d[j] = z + 1e-20f; if (++j >= N) j = 0;
      ph += w; if (ph >= 1) ph -= 1; se *= sd; float o = x * 0.62f + vd_sin(ph) * se; l[i] += o * gl; r[i] += o * gr;
    }
    P[k].x1 = x1; P[k].ax = ax; P[k].ay = ay; P[k].ph = ph; P[k].se = se; P[k].i = j; for (int i = i0; i < n; i += 16) P[k].e *= 1 - (1 - P[k].ed) * 16; if (P[k].e < 2e-5f) P[k].on = 0;
  }
}

/* ---- what the rams and the lambs play: a bass line and an arpeggio to each country, two bars of sixteenths --------------- */
static const char *const BASS[NMAP] = {                               /* 1 the root, 5 the fifth, 8 the octave */
  "1.....1.....5...1.....1...8.5...", "1..1....5..1....1..1....8..5.1..", "1.......1...5...1.......8.5.1...", "1..1..1...1.8...1..1..1.5...8.5.", "1.......5.......1.....1.5...8...", "1..8..1.....5...1..8..1...5.1..." };
static const char *const ARP[NMAP] = { "x.oxo.x.oxo.x.o.", "x.x.o.x.x.o.x.o.", "x..o..x..o..x.o.", "xoxoxooxoxoxxoox", "x.o.x.o.x.o.x.o.", "x..ox..ox..ox.o." };
static const uint8_t AWAYS[NMAP] = { 2, 0, 3, 2, 0, 1 };              /* up, down, up and down, in threes */
static float arpl[24]; static int arpn, arpc;
static void arp_list(int z) { arpn = 0; for (int i = 40; i < NS; i++) { float w = nheld ? heldn[i] : want[z][i]; if (!arpn || w > arpl[arpn - 1] + 0.5f) arpl[arpn++] = w; } }
static float arp_next(int way) {
  int n = arpn, c = arpc++, k; if (n < 2) return arpl[0];
  if (way == 1) k = n - 1 - c % n; else if (way == 2) { int p = 2 * n - 2, q = c % p; k = q < n ? q : p - q; } else if (way == 3) { int q = c / 3 + c % 3 * 1; k = q % n; } else k = c % n;
  return arpl[k];
}

/* ---- the shearing shed: a stamp on the boards, the gate, the shears, a knock on a post ------------------------------------ */
enum { D_STAMP, D_GATE, D_SHEARS, D_POST, ND_ };
static volatile int k_beat = 2; static volatile float k_drums = 0.7f; static float duck;
/* thirty-two sixteenths to a country: 9 hard, 6 middling, 3 a ghost; capitals S only from STEADY up, x only at STOMP */
static const char *const KICK[NMAP] = { "9.....S...9.....9.....S..x9...S.", "9..S......9.....9..S......9..x..", "9.........S.....9......x..S.....", "9..9..x...9..x..9..9....S.9...x.", "9.......9.......9.......9.....S.", "9..S..9...S.....9..S..9.....x.S." };
static const char *const GATE[NMAP] = { "....9..3....9.......9..3.3..9..x", "....9.......9..3....9.......9.x.", "........9...............9.....3.", "....9..x....9..3....9..x.x..9.33", "....6.......6.......6.......6..3", "....9..3.x..9.......9..3....9.x." };
static const char *const SHEAR[NMAP] = { "6.3S6.3x6.3S6.336.3S6.3x6.3S6x33", "6.S36.S36.S36.S36.S36.S36.S36.33", "6...3...6...3.S.6...3...6...3.S3", "6S3S6S3S6S3S6S3S6S3S6S3S6S3S6333", "6...6...6...6...6...6...6...6.3.", "..6S..6S..6S..6S..6S..6S..6S.36S" };
static const char *const POST[NMAP] = { "...3..6...3.........3..6...3..6.", "......6..3............6..3..6...", "...6.....3..6......6.....3......", "..6..3..6..3..6...6..3..6..3.6..", "................6..............", "...6..6...3..6.....6..6...3..6.." };
static const float SWING[NMAP] = { 0.56f, 0.60f, 0.55f, 0.50f, 0.50f, 0.54f };
static float level(char c, int lvl) { if (c == '9') return lvl == 1 ? 0.72f : 1; if (c == '6') return lvl == 1 ? 0.46f : 0.66f; if (c == '3') return lvl == 1 ? 0.20f : 0.32f; if (c == 'S') return lvl > 1 ? 0.52f : 0; if (c == 'x') return lvl > 2 ? 0.42f : 0; return 0; }
static struct { float t, v, ph, ph2, gl, gr, k; int wait, on; vd_svf a, b; } Dm[8]; static int dmw; static vd_noise dn = { 4242 };
static void hit(int kind, float v, float pan, int wait) { int k = kind * 2 + (dmw++ & 1); Dm[k].t = 0; Dm[k].v = v; Dm[k].ph = Dm[k].ph2 = 0; Dm[k].k = 0; Dm[k].wait = wait; Dm[k].on = 1; Dm[k].a = Dm[k].b = (vd_svf){ 0, 0 }; Dm[k].gl = vd_sin(0.25f + 0.25f * pan) * 1.414f; Dm[k].gr = vd_sin(0.25f * pan) * 1.414f; }
static void shed(float *l, float *r, float *sl, float *sr, int n) {
  float vol = k_drums * k_drums * 2.04f * awake, st = 1 / SRATE;
  for (int k = 0; k < 8; k++) if (Dm[k].on) {
    int kind = k >> 1, i0 = 0; if (Dm[k].wait > 0) { i0 = Dm[k].wait < n ? Dm[k].wait : n; Dm[k].wait -= i0; } if (i0 >= n) continue;
    float t = Dm[k].t, v = Dm[k].v, a = vol * v, T = kind == D_STAMP ? 0.5f : kind == D_GATE ? 0.34f : kind == D_SHEARS ? 0.16f : 0.14f, gl = Dm[k].gl, gr = Dm[k].gr, send = kind == D_STAMP ? 0.05f : kind == D_GATE ? 0.42f : kind == D_SHEARS ? 0.14f : 0.5f;
    float m = (n - i0) * st, e0, e1, f0, f1, w0 = 0, w1 = 0; vd_svf_c c1, c2;
    /* envelopes and pitch once a block, straight lines between */
    #define ENV(x, tau) vd_exp2(-(x) * 1.4427f / (tau))
    if (kind == D_STAMP) { e0 = ENV(t, 0.13f); e1 = ENV(t + m, 0.13f); f0 = ENV(t, 0.006f); f1 = ENV(t + m, 0.006f); w0 = (49 + 92 * ENV(t, 0.024f) + 70 * ENV(t, 0.006f)) * st; w1 = (49 + 92 * ENV(t + m, 0.024f) + 70 * ENV(t + m, 0.006f)) * st; vd_svf_set(&c1, 1500, 1.2f, SRATE); vd_svf_set(&c2, 240, 2.5f, SRATE); }
    else if (kind == D_GATE) { e0 = ENV(t, 0.055f + 0.02f * v); e1 = ENV(t + m, 0.055f + 0.02f * v); f0 = ENV(t, 0.030f); f1 = ENV(t + m, 0.030f); w0 = w1 = 196 * st; vd_svf_set(&c1, 1850, 1.1f, SRATE); vd_svf_set(&c2, 4300, 0.9f, SRATE); }
    else if (kind == D_SHEARS) { float u = t > 0.021f ? t - 0.021f : t, u1 = u + m; e0 = ENV(u, 0.011f + 0.012f * v); e1 = ENV(u1, 0.011f + 0.012f * v); f0 = ENV(t, 0.030f); f1 = ENV(t + m, 0.030f); vd_svf_set(&c1, 6900, 3.0f, SRATE); vd_svf_set(&c2, vd_minf(10400, SRATE * 0.42f), 4.0f, SRATE); }
    else { e0 = ENV(t, 0.024f); e1 = ENV(t + m, 0.024f); f0 = ENV(t, 0.004f); f1 = ENV(t + m, 0.004f); w0 = w1 = 742 * st; vd_svf_set(&c1, 2400, 1.5f, SRATE); vd_svf_set(&c2, 1180, 6, SRATE); }
    float inv = 1.0f / (n - i0), de = (e1 - e0) * inv, df = (f1 - f0) * inv, dw = (w1 - w0) * inv, ph = Dm[k].ph, ph2 = Dm[k].ph2, atk = Dm[k].k;
    for (int i = i0; i < n; i++) {
      float x = vd_noise_next(&dn), s; e0 += de; f0 += df; w0 += dw; ph += w0; if (ph >= 1) ph -= 1; atk += (1 - atk) * 0.05f * 48000 * st;
      float A = vd_svf_tick(&Dm[k].a, &c1, x).bp, B_ = vd_svf_tick(&Dm[k].b, &c2, x).bp;
      if (kind == D_STAMP) s = vd_tanh(vd_sin(ph) * e0 * 1.5f) * 0.56f + (A * 0.30f + B_ * 0.5f) * f0;
      else if (kind == D_GATE) { ph2 += 331 * st; if (ph2 >= 1) ph2 -= 1; s = (A * 0.84f + B_ * 0.46f) * e0 + (vd_sin(ph) * 0.46f + vd_sin(ph2) * 0.26f) * f0; }
      else if (kind == D_SHEARS) s = (A * 0.13f + B_ * 0.10f) * e0;
      else { ph2 += 1204 * st; if (ph2 >= 1) ph2 -= 1; s = (vd_sin(ph) * 0.32f + vd_sin(ph2) * 0.15f) * e0 + A * 0.28f * f0; }
      s *= a * atk; l[i] += s * gl; r[i] += s * gr; sl[i] += s * gl * send; sr[i] += s * gr * send;
    }
    Dm[k].ph = ph; Dm[k].ph2 = ph2; Dm[k].k = atk; Dm[k].t = t + m; if (Dm[k].t > T + 0.25f) Dm[k].on = 0;
  }
}

/* ---- bells, hooves, a bark --------------------------------------------------------------------------------------------- */
#define NB 12
static struct { float p[3], w[3], e[3], d[3], gl, gr; } B[NB]; static int bw;
static void bell(float note, float v, float pan) {
  static const float R[3] = { 1, 2.76f, 5.18f }, T[3] = { 1.9f, 0.7f, 0.16f }, A[3] = { 1, 0.32f, 0.22f }; float f = vd_mtof(note); int b = bw++ % NB;
  for (int j = 0; j < 3; j++) { float w = f * R[j]; B[b].p[j] = 0; B[b].w[j] = w / SRATE; B[b].e[j] = w > SRATE * 0.42f ? 0 : v * A[j]; B[b].d[j] = 1 - 1 / (T[j] * vd_sqrt(880 / f) * 0.32f * SRATE); }
  B[b].gl = vd_sin(0.25f + 0.25f * pan); B[b].gr = vd_sin(0.25f * pan);
}
static struct { float e, d, pan, tone, ph, k; } H[4]; static int hw; static vd_noise hn = { 77 };
static void hoof(float v, float pan) { int h = hw++ & 3; H[h].e = v; H[h].d = 1 - 1 / ((0.018f + 0.02f * rnd01()) * SRATE); H[h].pan = pan; H[h].tone = (62 + 38 * rnd01()) / SRATE; H[h].ph = 0; }
static struct { float t, ph, gl, gr, f; vd_svf a, b; vd_noise n; } Bk[ND];
static void woof(int k) { Bk[k].t = 0.0001f; Bk[k].gr = vd_sin(0.25f * Dg[k].x / WW); Bk[k].gl = vd_sin(0.25f + 0.25f * Dg[k].x / WW); Bk[k].f = k ? 205 : 290; Dg[k].bark = 1; if (!Bk[k].n.s) Bk[k].n.s = 5 + k; }
static void bits(float *l, float *r, int n) {
  for (int b = 0; b < NB; b++) if (B[b].e[0] > 1e-5f) for (int i = 0; i < n; i++) { float s = 0; for (int j = 0; j < 3; j++) { B[b].p[j] += B[b].w[j]; if (B[b].p[j] >= 1) B[b].p[j] -= 1; s += vd_sin(B[b].p[j]) * B[b].e[j]; B[b].e[j] *= B[b].d[j]; } l[i] += s * B[b].gl; r[i] += s * B[b].gr; }
  for (int h = 0; h < 4; h++) if (H[h].e > 1e-5f) for (int i = 0; i < n; i++) { H[h].k += (vd_noise_next(&hn) - H[h].k) * 0.09f; H[h].ph += H[h].tone; if (H[h].ph >= 1) H[h].ph -= 1; float s = (H[h].k * 0.8f + vd_sin(H[h].ph) * 0.9f) * H[h].e; H[h].e *= H[h].d; l[i] += s * (1 - H[h].pan); r[i] += s * H[h].pan; }
  for (int k = 0; k < ND; k++) if (Bk[k].t > 0) for (int i = 0; i < n; i++) {
    float t = Bk[k].t += 1 / SRATE; if (t > 0.16f) { Bk[k].t = 0; break; }
    float f = Bk[k].f * (1 + 0.9f * vd_exp2(-t * 60)) * (1 - 1.6f * t), dt = f / SRATE; Bk[k].ph += dt; if (Bk[k].ph >= 1) Bk[k].ph -= 1;
    float x = vd_saw(Bk[k].ph, dt) + 0.7f * vd_noise_next(&Bk[k].n), e = vd_minf(1, t * 300) * vd_exp2(-t * 26);
    float s = vd_tanh((vd_svf_run(&Bk[k].a, x, 780 - 1500 * t, 3, SRATE).bp + 0.7f * vd_svf_run(&Bk[k].b, x, 1500, 4, SRATE).bp * 0.6f) * 1.6f) * e * 0.32f; l[i] += s * Bk[k].gl; r[i] += s * Bk[k].gr;
  }
}

/* ---- the valley: eight long lines, mixed by a Hadamard matrix --------------------------------------------------------- */
#define VL 16384
static float vl[8][VL], vlp[8], vhp[8]; static int vw; static float vlfo;
static void valley(float *l, float *r, const float *sl, const float *sr, int n, float amt) {
  static const float MS[8] = { 41.3f, 47.9f, 56.3f, 63.1f, 71.9f, 83.7f, 97.1f, 109.3f };
  float rt = 1.4f + 6.5f * amt * amt, g[8], D[8], damp = 0.52f - 0.18f * amt, wet = amt * 0.62f;
  for (int j = 0; j < 8; j++) { float ms = MS[j] * (SRATE > 100000 ? 0.5f : 1); D[j] = ms * 0.001f * SRATE; g[j] = vd_exp2(-9.966f * ms * 0.001f / rt); }
  for (int i = 0; i < n; i++) {
    vlfo += 0.21f / SRATE; if (vlfo >= 1) vlfo -= 1; float m = vd_sin(vlfo) * 9, o[8];
    for (int j = 0; j < 8; j++) {
      float d = D[j] + (j & 1 ? m : -m) * (j < 4 ? 1 : 0.6f); int di = (int)d; float fr = d - di, a = vl[j][(vw - di) & (VL - 1)], b = vl[j][(vw - di - 1) & (VL - 1)], x = a + (b - a) * fr;
      vlp[j] += (x - vlp[j]) * damp; vhp[j] += (vlp[j] - vhp[j]) * 0.006f; o[j] = (vlp[j] - vhp[j]) * g[j];
    }
    l[i] += wet * (o[0] + o[2] - o[4] + o[6]); r[i] += wet * (o[1] + o[3] - o[5] + o[7]);
    for (int s = 1; s < 8; s <<= 1) for (int j = 0; j < 8; j++) if (!(j & s)) { float a = o[j], b = o[j | s]; o[j] = a + b; o[j | s] = a - b; }
    for (int j = 0; j < 8; j++) vl[j][vw] = o[j] * 0.35355f + ((j & 1) ? sr[i] : sl[i]) * 0.36f * (j < 4 ? 1 : -1) + 1e-18f;
    vw = (vw + 1) & (VL - 1);
  }
}
