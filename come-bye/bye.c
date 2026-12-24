/* SPDX-License-Identifier: GPL-3.0-or-later
 * COME BYE for VIBE FM. (c) 2026 Anarchist.
 *
 * A sheepdog trial you play. 64 sheep, 64 voices: scattered they are a haze, gathered they are one chord, and which chord
 * depends on the paddock they stand in. Shed a flock out and it plays its part from a paddock of its own; run them over a
 * fence and it strums; hold some keys and tap a paddock, and that chord is its chord from now on. Work the dogs with a finger, with the knobs, with the calls a shepherd uses, or
 * whistle: up is COME BYE (clockwise), down is AWAY (the other way), a long level one is WALK UP, a pip is LIE DOWN.
 *
 * Two flows: the control flow sends commands through a ring; the mob and the sound live in the audio flow. */
#include "bye_dsp.h"
#include "bye_art.h"

VIBE_PARALLEL_AUDIO
VIBE_JOBS(2)

enum { C_GO, C_LET, C_CALL, C_FLANK, C_FEED, C_TO, C_KEY, C_KEYUP, C_PLAY, C_STOP, C_BARK, C_EAR, C_CHORDS, C_AWAKE, C_KEEP };
typedef struct { uint8_t c, a; float v, w; } cmd;
static cmd Q[128]; static volatile uint32_t qw, qr;
static void send(int c, int a, float v, float w) { if (qw - qr >= 128) return; Q[qw & 127] = (cmd){ (uint8_t)c, (uint8_t)a, v, w }; VIBE_RELEASE(); qw = qw + 1; }
static volatile int s_play, s_step, s_ear, s_in, s_tone, s_word, s_wordn, s_to, s_home, s_arr; static volatile float s_whz, s_ring[NS], s_awake, s_tw[7], s_twp[7]; static volatile int s_own, s_barks; static volatile float s_kick, s_snap, s_snip;

/* ---- the calls ---------------------------------------------------------------------------------------------------------- */
enum { W_NONE, W_COME, W_AWAY, W_WALK, W_LIE, W_BACK, W_DO, W_BARK, W_FEED, W_KEPT, W_WAS, NW };
static const char *const WORD[NW] = { "", "COME BYE", "AWAY", "WALK UP", "LIE DOWN", "LOOK BACK", "THAT'LL DO", "SPEAK", "TUCKER", "KEPT", "AS IT WAS" };
static void say(int w) { s_word = w; s_wordn = s_wordn + 1; }
static int playing, stepn, rolls; static float step_left, clock_t; static int armed[NZ]; static uint8_t midi_on[5]; static int nmidi, kept; static uint8_t m_bass, m_arp, m_str[8], m_drum[4]; static int nstr;   /* kept: flocks you have put somewhere yourself */
static void midi_off(void) { for (int i = 0; i < nmidi; i++) vibe_midi_send(0x80, midi_on[i], 0); nmidi = 0; vibe_gate_out(0); }
static void part_off(uint8_t *n, int ch) { if (*n) vibe_midi_send((uint8_t)(0x80 | ch), *n, 0); *n = 0; }   /* the chord goes out on channel 1, the bass on 2, the arpeggio on 3, the fences on 4 */
static void part_on(uint8_t *n, int ch, float note, float v) { part_off(n, ch); *n = (uint8_t)(note + 0.5f); vibe_midi_send((uint8_t)(0x90 | ch), *n, (uint8_t)(1 + 126 * vd_clamp(v, 0, 1))); }
static void arrive(int z) {                                           /* the mob is home: bells, and the chord goes out to whatever is plugged in */
  const chord *c = &CH[z]; int root = c->root; rolls = 8; s_arr = s_arr + 1; midi_off();
  for (int i = 0; i < c->n && i < 5; i++) { midi_on[nmidi] = (uint8_t)(48 + (root % 12) + c->t[i]); vibe_midi_send(0x90, midi_on[nmidi], 84); nmidi++; }
  vibe_cv_out((root % 12) / 12.0f + 1); vibe_gate_out(1);
}
static float chord_note(int z, float r) { return nheld ? nearest(r, hpc, hpn, 0) : nearest(r, CH[z].t, CH[z].n, CH[z].root); }
static void drive(int who, int to) { drive_to = to; s_to = to; for (int k = 0; k < ND; k++) { Dg[k].mode = D_DRIVE; Dg[k].down = 0; Dg[k].who = who; Dg[k].to = to; } }
/* whoever crossed a fence since the last step: a string each, from low to high, six at the most and all in one chord (the rest wait their turn) */
static float now_bpm = 84;                                            /* the tempo in charge: the DAW's if there is one, or the knob's */
static int step_at; static void fences(float ac) {
  struct { float note, v, x; } q[8]; int n = 0; for (int i = 0; i < nstr; i++) part_off(&m_str[i], 3); nstr = 0;
  int into[NZ] = { 0 }, zb = 0; for (int i = 0; i < NS; i++) if (S[i].over) { into[S[i].z]++; if (into[S[i].z] > into[zb]) zb = S[i].z; }
  for (int i = 0; i < NS && n < 6; i++) if (S[i].over && S[i].z == zb) {
    const sheep *s = &S[i]; int a = s->over - 1, b = s->z, row = a / 3 == b / 3, f = flock_of(i); float pos = vd_clamp(row ? 1 - (s->y - 40) / (FOOT - 40) : s->x / WW, 0, 1);
    float r_ = (f == 0 ? 45 : f == 1 ? 57 : 67) + 21 * pos, note = chord_note(b, r_); S[i].over = 0;
    for (int g = 0; g < 6; g++) { int same = 0; for (int j = 0; j < n; j++) same |= vd_absf(q[j].note - note) < 0.5f; if (!same) break; r_ += 3; note = chord_note(b, r_); }
    int e = row ? a / 3 * 2 + ((a % 3 + b % 3) >> 1) : 4 + b % 3; s_tw[e] = 1; s_twp[e] = pos;
    int j = n++; while (j > 0 && q[j - 1].note > note) { q[j] = q[j - 1]; j--; } q[j].note = note; q[j].v = (0.42f + 0.5f * vd_minf(1, s->sp)) * ac; q[j].x = s->x / WW;
  }
  float vol = k_vol[3] * k_vol[3] * 2.04f, gap = vd_minf(0.024f, 15 / now_bpm / (n + 1)) * SRATE;
  for (int i = 0; i < n; i++) { pluck(q[i].note, q[i].v * vol * 0.62f * awake / vd_sqrt(1 + 0.22f * n), q[i].x, step_at + (int)(i * gap)); if (i < 8) { part_on(&m_str[i], 3, q[i].note, q[i].v); nstr = i + 1; } }
}
/* the shearing shed: each flock that comes in brings its bit of the beat. The rams stamp, the ewes shut the gate, the lambs are for the shears */
static int at; static float swung(int s) { return at + (s & 1) * ( SWING[k_map] - 0.5f) * 2 * 60 / now_bpm / 4 * SRATE; }   /* at: where in the block the step falls */
static void drum(int kind, float v, float pan, int wait, int note) { hit(kind, v, pan, wait); part_on(&m_drum[kind], 9, (float)note, v); }
static void kit(int st) {
  int s = st & 31, lvl = k_beat, bar = st >> 4, fill = lvl > 1 && (bar & 7) == 7 && (s & 15) > 11, w = (int)swung(s); float v;
  for (int i = 0; i < ND_; i++) part_off(&m_drum[i], 9);
  v = level(KICK[k_map][s], lvl); if (v > 0 && art[0] > 0.3f) { drum(D_STAMP, v, 0.5f, w, 36); s_kick = v; duck = 0.34f * v; }
  v = level(GATE[k_map][s], lvl); if (fill) v = 0.35f + 0.18f * (s & 3); if (v > 0 && art[1] > 0.3f) { drum(D_GATE, v, 0.46f, w, 38); if (v > 0.4f) s_snap = v; }
  v = level(SHEAR[k_map][s], lvl); if (v > 0 && art[2] > 0.3f) { drum(D_SHEARS, v * (0.86f + 0.14f * rnd01()), 0.62f, w, 42); if (v > 0.5f) s_snip = v; }
  v = level(POST[k_map][s], lvl); if (v > 0 && lvl > 1 && Ga[1] > 0.3f) drum(D_POST, v, 0.3f, w, 76);
}
static int home_zone(void) { return Hf[1]; }                          /* the ewes have the chord: where they are is home */
static void next_step(void) {
  int s = stepn & 15, bar = stepn >> 4;
  if (playing && !(stepn & 63)) { int who = 7 & ~kept; if (who) { drive(who, MAP[k_map].way[(bar >> 2) & 7]); say(bar & 4 ? W_AWAY : W_COME); } }
  if (playing && (stepn & 63) == 40 && bar > 7 && (bar >> 2 & 1) && !kept) drive(4, MAP[k_map].way[((bar >> 2) + 1) & 7]);   /* now and then the lambs run ahead to the next one */
  if (awake < 0.05f) for (int i = 0; i < NS; i++) S[i].over = 0;
  if (awake > 0.05f) { if (k_beat) kit(stepn);
    float run = vd_minf(1, Speed * 1.9f), ac = (s & 3) == 0 ? 1 : (s & 1) == 0 ? 0.55f : 0.34f;
    step_at = at; fences(0.72f + 0.28f * ac);
    char b = BASS[k_map][stepn & 31]; const chord *cb = &CH[Hf[0]];
    if (b != '.' && art[0] > 0.12f) { benv = b == '1' ? 1 : 0.86f; bshift = b == '8' ? 12 : b == '5' && !nheld && has(cb, 7) ? 7 : 0; part_on(&m_bass, 1, (nheld ? heldn[0] : want[Hf[0]][0]) + 12 + bshift, 0.7f * benv); }
    char x = ARP[k_map][s];
    if (x != '.' && art[2] > 0.12f) { arp_list(Hf[2]); float note = arp_next(AWAYS[k_map]), v = x == 'x' ? 1 : 0.62f; for (int i = 40; i < NS; i++) if (vd_absf((nheld ? heldn[i] : want[S[i].z][i]) - note) < 0.5f) pul[i] = v; part_on(&m_arp, 2, note, 0.8f * v); }
    if (run > 0.06f && rnd01() < 0.25f + run * (s & 1 ? 0.75f : 1.1f)) hoof((k_beat ? 0.45f : 1) * (0.10f + 0.50f * run) * ac * (0.7f + 0.3f * rnd01()) * awake, 0.5f + (Cx / WW - 0.5f) * 0.6f + 0.25f * (rnd01() - 0.5f));
    for (int j = 0; j < 7; j++) { int i = 5 + j * 9; if (S[i].walked > 24) { bell(chord_note(S[i].z, 76 + 2.6f * j), (0.022f + 0.045f * vd_minf(1, S[i].sp)) * (ac * 0.4f + 0.6f) * awake, S[i].x / WW); S[i].walked = 0; s_ring[i] = 1; } }
    if (!(s & 1)) for (int j = 0; j < 2; j++) { int i = (int)(rnd01() * 63.99f); float p = 0.03f + 0.10f * k_nerves * (1 - S[i].c) + 0.10f * S[i].sp * k_nerves; if (rnd01() < p) { baa(i, 0.55f + 0.5f * rnd01()); s_ring[i] = 0.6f; } }
    if (playing && !(s & 3) && rnd01() < 0.11f * run) { int k = rnd01() < 0.5f; woof(k); }
    if (rnd01() < k_fox * k_fox * 0.06f + (k_fox > 0.92f ? 0.2f : 0)) fox_go();
  }
  if (rolls > 0) { rolls--; int j = 7 - rolls, z = home_zone(); bell(chord_note(z, 69 + 4.1f * j), 0.075f * awake, 0.15f + 0.1f * j); }
  s_step = s; stepn++;
}

/* ---- listening for a whistle: a clean tone in IN 1 between 400 Hz and 4 kHz ----------------------------------------------- */
static int ear, calling; static float eh, el, eenv, elast, ph0, psum, psq, etone, ef0, edur, esteady, efs, equiet; static int en, ehi;
static void call_on(int k, int w) { dog *d = &Dg[k]; awake_to = 1; resting = 0; d->down = 0; d->who = k_who; if (k_who != 7 && w != W_LIE) kept |= k_who;
  if (w == W_COME || w == W_AWAY) { d->ang = vd_absf(d->x - d->cx) + vd_absf(d->y - d->cy) < 1 ? 0 : d->ang; float dx = d->x - d->cx, dy = d->cy - d->y, l = len(dx, dy); /* the angle it stands at: sin = dx, cos = dy */ float bd = 9, ba = 0; for (int i = 0; i < 64; i++) { float e = vd_absf(vd_sin(i / 64.0f) - dx / l) + vd_absf(vd_sin(i / 64.0f + 0.25f) - dy / l); if (e < bd) { bd = e; ba = i / 64.0f; } } d->ang = ba; d->mode = D_FLANK; d->dir = w == W_COME ? 1 : -1; }
  else if (w == W_WALK) d->mode = D_WALK; else if (w == W_LIE) d->mode = D_LIE; else if (w == W_BACK) d->mode = D_BACK; }
static volatile int k_dog;
static void whistled(int w) { if (calling == w) return; calling = w; if (w == W_LIE) for (int k = 0; k < ND; k++) call_on(k, w); else call_on(k_dog, w); say(w); }
static void hear(const float *in, int n) {
  s_in = in != 0; if (!in || !ear) { s_tone = 0; return; }
  float hk = 1 - 3.0f / (3 + SRATE / 500 * 0.5f), lk = vd_minf(1, 6.28f * 4200 / SRATE);
  for (int i = 0; i < n; i++) {
    float x = in[i], h = hk * (eh + x - elast); elast = x; eh = h; el += (h - el) * vd_minf(1, lk); float a = vd_absf(el); eenv += (a - eenv) * (a > eenv ? 0.02f : 0.0008f); edur += 1;
    int up = ehi ? el > -0.25f * eenv : el > 0.25f * eenv;            /* a crossing, with some give in it */
    if (up && !ehi) { float per = edur - ph0; ph0 = edur; if (per > SRATE / 4200 && per < SRATE / 380) { psum += per; psq += per * per; en++; } else en -= 2; }
    ehi = up;
  }
  static int acc; acc += n; if (acc < SRATE * 0.022f) return; float dt = acc / SRATE; acc = 0;
  float mean = en > 5 ? psum / en : 0, var = en > 5 ? psq / en - mean * mean : 1; static int run_; int tone = eenv > 0.008f && en > 12 && mean < SRATE / 750 && var < mean * mean * (etone > 0 ? 0.03f : 0.0035f) + (etone > 0 ? 0.8f : 0.25f); run_ = tone ? run_ + 1 : 0; tone = run_ >= (etone > 0 ? 1 : 2);   /* clean, high and steady: a whistle, not talk */
  edur = 0; ph0 = 0; psum = psq = 0; en = 0;
  if (tone) {
    float f = vd_log2(SRATE / mean); if (!etone) { ef0 = f; efs = f; esteady = 0; } efs += (f - efs) * 0.6f; etone += dt; equiet = 0; s_whz = efs; s_tone = 1;
    float up = efs - ef0; if (etone > 0.13f) { if (up > 0.16f) whistled(W_COME); else if (up < -0.16f) whistled(W_AWAY); else if (etone > 0.42f && !calling) whistled(W_WALK); }
  } else if (etone > 0) { equiet += dt; if (equiet > 0.10f) { if (etone < 0.24f && etone > 0.035f && !calling) whistled(W_LIE); else if (calling == W_COME || calling == W_AWAY || calling == W_WALK) { Dg[k_dog].mode = D_LIE; } etone = 0; calling = 0; s_tone = 0; } }
}

/* ---- the audio flow ------------------------------------------------------------------------------------------------------ */
static void take(const cmd *c) {
  switch (c->c) {
    case C_GO: resting = 0; Dg[c->a].who = k_who; if (k_who != 7) kept |= k_who; Dg[c->a].mode = D_GO; Dg[c->a].tx = c->v; Dg[c->a].ty = c->w; awake_to = 1; break;
    case C_LET: if (Dg[c->a].mode == D_GO) Dg[c->a].mode = D_LIE; break;
    case C_CALL: if (c->v > 0.5f) { if (c->a == W_LIE) { playing = 0; for (int k = 0; k < ND; k++) call_on(k, W_LIE); } else call_on(k_dog, c->a); say(c->a); } else if (Dg[k_dog].mode == D_FLANK || Dg[k_dog].mode == D_WALK) Dg[k_dog].mode = D_LIE; break;
    case C_FLANK: { dog *d = &Dg[c->a]; if (d->mode != D_FLANK) call_on(c->a, W_COME); d->dir = 0; d->ang += c->v; break; }
    case C_FEED: feed[c->a & 15] = c->v; if (c->v > 0) { awake_to = 1; say(W_FEED); } break;
    case C_TO: resting = 0; awake_to = 1; drive(k_who, c->a); if (k_who != 7) kept |= k_who; else if (playing) stepn = (stepn & ~63) | (stepn & 15) | 16; break;
    case C_KEY: if (!down[c->a]) { down[c->a] = 1; held_make(); } awake_to = 1; break;
    case C_KEYUP: if (down[c->a]) { down[c->a] = 0; held_make(); } break;
    case C_PLAY: resting = 0; playing = 1; stepn = 0; step_left = 0; awake_to = 1; break;
    case C_KEEP: own[k_map][c->a] = c->v > 0.5f ? held_bits() : 0; chords_make(); s_own = s_own + 1; say(c->v > 0.5f ? W_KEPT : W_WAS); break;
    case C_STOP: playing = 0; kept = 0; part_off(&m_bass, 1); part_off(&m_arp, 2); for (int i = 0; i < ND_; i++) part_off(&m_drum[i], 9); for (int i = 0; i < nstr; i++) part_off(&m_str[i], 3); nstr = 0; awake_to = 0; rolls = 0; for (int i = 0; i < 16; i++) feed[i] = 0; for (int i = 0; i < 128; i++) down[i] = 0; held_make(); for (int k = 0; k < ND; k++) { Dg[k].mode = D_HOME; Dg[k].down = 0; } resting = 1; midi_off(); say(W_DO); break;
    case C_BARK: s_barks = s_barks + 1; woof(c->a); burst = 1; bx = Dg[c->a].x; by = Dg[c->a].y; { float dx = Cx - bx, dy = Cy - by, l = len(dx, dy); if (l < 260) { bx = Cx - dx / l * 30; by = Cy - dy / l * 30; } } awake_to = 1; say(W_BARK); break;
    case C_EAR: ear = c->a; etone = 0; calling = 0; s_ear = ear; break;
    case C_CHORDS: chords_make(); break;
    case C_AWAKE: awake_to = c->v; break;
  }
}
void vibe_on_job(int k, int n) { flock(k + 1, n); }
void vibe_on_audio(const float *in, float *l, float *r, int n) {
  static float tl[VIBE_MAX_BLOCK], tr[VIBE_MAX_BLOCK], sub, subf = 36, subg, dc[2]; static vd_svf fo[6]; static float left; static int hostplay;
  while (qr != qw) { VIBE_ACQUIRE(); cmd c = Q[qr & 127]; qr = qr + 1; take(&c); }
  const vibe_transport_info *ti = vibe_transport(); float bpm = ti->has && ti->bpm > 0 ? ti->bpm : k_bpm; now_bpm = bpm;
  if (ti->has && ti->playing != hostplay) { hostplay = ti->playing; cmd c = { (uint8_t)(hostplay ? C_PLAY : C_STOP), 0, 0, 0 }; take(&c); }
  hear(in, n);
  awake += (awake_to - awake) * vd_minf(1, n / SRATE * (awake_to > awake ? 2.2f : 3.4f)); if (awake_to == 0 && awake < 0.0004f) awake = 0; s_awake = awake;
  float tick = SRATE / 150; left += n; int nt = 0; while (left >= tick && nt < 4) { left -= tick; nt++; mob_tick(1 / 150.0f, clock_t); clock_t += 1 / 150.0f; }
  if (k_who == 7) kept = 0;
  benv *= 1 - n / SRATE / 0.40f; for (int i = 40; i < NS; i++) pul[i] *= 1 - n / SRATE / 0.17f;
  if (nt) voices_aim(clock_t);
  step_left -= n; if (step_left <= 0) { at = (int)vd_clamp(n + step_left, 0, n - 1); next_step(); step_left += 60 / bpm / 4 * SRATE; if (step_left < 0) step_left = 0; }
  for (int z = 0; z < NZ; z++) { if (Gf[1][z] > 0.66f && !armed[z] && awake_to > 0) { armed[z] = 1; arrive(z); } if (Gf[1][z] < 0.42f) armed[z] = 0; }
  vibe_jobs_begin(0x3, n); flock(0, n); vibe_jobs_wait();
  float swell = 0.105f * (0.92f + 0.06f * G * G); int hz = home_zone(); float root = (nheld ? heldn[0] : want[Hf[0]][0]) + bshift * art[0]; while (root > 45) root -= 12; while (root < 27) root += 12;
  subf += (vd_mtof(root) - subf) * vd_minf(1, n / SRATE * 40); float sg = art[0] * (0.05f + 0.19f * benv) * awake * k_vol[0] * k_vol[0] * 2.04f;
  static vd_svf_c fc[3]; static float fsr; if (fsr != SRATE) { fsr = SRATE; vd_svf_set(&fc[0], 620, 3.2f, SRATE); vd_svf_set(&fc[1], 1080, 4.0f, SRATE); vd_svf_set(&fc[2], 2750, 3.5f, SRATE); }
  for (int i = 0; i < n; i++) {
    float a = (jl[0][i] + jl[1][i] + jl[2][i]) * swell, b = (jr[0][i] + jr[1][i] + jr[2][i]) * swell;
    float fa = vd_svf_tick(&fo[0], &fc[0], a).bp * 0.30f + vd_svf_tick(&fo[1], &fc[1], a).bp * 0.17f + vd_svf_tick(&fo[2], &fc[2], a).bp * 0.12f, fb = vd_svf_tick(&fo[3], &fc[0], b).bp * 0.30f + vd_svf_tick(&fo[4], &fc[1], b).bp * 0.17f + vd_svf_tick(&fo[5], &fc[2], b).bp * 0.12f;
    float ba = (wl[0][i] + wl[1][i] + wl[2][i]) * 0.30f, bb = (wr[0][i] + wr[1][i] + wr[2][i]) * 0.30f;
    subg += (sg - subg) * 0.0016f * 48000 / SRATE; sub += subf / SRATE; if (sub >= 1) sub -= 1; float s = vd_sin(sub) * subg;
    l[i] = a * 0.62f + fa + ba; r[i] = b * 0.62f + fb + bb; tl[i] = l[i]; tr[i] = r[i]; l[i] += s; r[i] += s;
  }
  static float xl[VIBE_MAX_BLOCK], xr[VIBE_MAX_BLOCK]; for (int i = 0; i < n; i++) xl[i] = xr[i] = 0;
  bits(xl, xr, n); strings(xl, xr, n); duck *= 1 - n / SRATE / 0.11f; float dk = 1 - duck * k_drums; for (int i = 0; i < n; i++) { l[i] = l[i] * dk + xl[i]; r[i] = r[i] * dk + xr[i]; tl[i] += xl[i] * 0.8f; tr[i] += xr[i] * 0.8f; }
  shed(l, r, tl, tr, n);
  valley(l, r, tl, tr, n, k_valley);
  for (int i = 0; i < n; i++) { dc[0] += (l[i] - dc[0]) * 0.0008f; dc[1] += (r[i] - dc[1]) * 0.0008f; l[i] = vd_tanh((l[i] - dc[0]) * 1.12f) * 0.92f; r[i] = vd_tanh((r[i] - dc[1]) * 1.12f) * 0.92f; }
  s_play = playing; s_home = hz;
}

/* ---- the hands ------------------------------------------------------------------------------------------------------------ */
static const char *const KEYN[12] = { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" }; static const char *MAPN[NMAP];
enum { P_NERVES, P_FLEECE, P_FOX, P_VALLEY, P_MAP, P_KEY, P_BPM, P_FAR, P_WHO, P_RAMS, P_EWES, P_LAMBS, P_FENCE, P_BEAT, P_DRUMS, P_N };
static const char *const BEATN[4] = { "NONE", "SOFT", "STEADY", "STOMP" };
static const char *const WHO[4] = { "ALL", "RAMS", "EWES", "LAMBS" }; static const uint8_t WHOM[4] = { 7, 1, 2, 4 };
static vibe_param PL[P_N] = {
  { "nerves", "Nerves", 0, 1, 0.45f, "", 0, 0 }, { "fleece", "Fleece (wool to shorn)", 0, 1, 0.5f, "", 0, 0 }, { "fox", "The fox", 0, 1, 0, "", 0, 0 }, { "valley", "The valley", 0, 1, 0.55f, "", 0, 0 },
  { "map", "The country", 0, NMAP - 1, 0, "", NMAP, MAPN }, { "key", "Key", 0, 11, 2, "", 12, KEYN }, { "tempo", "Tempo", 50, 160, 84, "BPM", 0, 0 }, { "far", "How wide the dog casts", 0, 1, 0.35f, "", 0, 0 },
  { "shed", "Who the dogs work", 0, 3, 0, "", 4, WHO }, { "rams", "Rams (the bass)", 0, 1, 0.7f, "", 0, 0 }, { "ewes", "Ewes (the chord)", 0, 1, 0.7f, "", 0, 0 }, { "lambs", "Lambs (the arpeggio)", 0, 1, 0.7f, "", 0, 0 }, { "fences", "Fences (the harp)", 0, 1, 0.7f, "", 0, 0 },
  { "beat", "Beat (the shearing shed)", 0, 3, 2, "", 4, BEATN }, { "drums", "Drums", 0, 1, 0.7f, "", 0, 0 } };
static int help, shift, toast, toastp, writing, lat, ownn, barkn, wordt, wordn, ear_on; static uint32_t frame;
static void put(int i, float v) {
  v = vd_clamp(v, PL[i].min, PL[i].max);
  switch (i) { case P_NERVES: k_nerves = v; break; case P_FLEECE: k_fleece = v; break; case P_FOX: k_fox = v; break; case P_VALLEY: k_valley = v; break; case P_BPM: k_bpm = v; break; case P_FAR: k_far = v; break; case P_WHO: k_who = WHOM[(int)(v + 0.5f)]; break; case P_RAMS: case P_EWES: case P_LAMBS: case P_FENCE: k_vol[i - P_RAMS] = v; break; case P_BEAT: k_beat = (int)(v + 0.5f); break; case P_DRUMS: k_drums = v; break;
    case P_MAP: k_map = (int)(v + 0.5f); send(C_CHORDS, 0, 0, 0); break; case P_KEY: k_key = (int)(v + 0.5f); send(C_CHORDS, 0, 0, 0); break; }
}
static void turn(int i, float by) { float v = vd_clamp(vibe_param_get(i) + by, PL[i].min, PL[i].max); vibe_param_set(i, v); put(i, v); }
static int whole(float *a, float by) { *a += by; int n = (int)*a; *a -= n; return n; }
static struct { uint32_t magic; float v[P_N]; uint32_t own[NMAP][NZ]; } keep;
#define KEEP1 0x31455942u                                             /* v0.1: eight settings and no chords */
#define KEEP2 0x32455942u                                             /* v0.2: thirteen, and the chords after them */
#define KEEP 0x33455942u
static void save(void) { keep.magic = KEEP; for (int i = 0; i < P_N; i++) keep.v[i] = vibe_param_get(i); for (int m = 0; m < NMAP; m++) for (int z = 0; z < NZ; z++) keep.own[m][z] = own[m][z]; vibe_store_write("bye.cb", &keep, sizeof keep); }
static void load(void) {
  int got = vibe_store_read("bye.cb", &keep, sizeof keep), n = got == (int)sizeof keep && keep.magic == KEEP ? P_N : got == 36 && keep.magic == KEEP1 ? 8 : got == 200 && keep.magic == KEEP2 ? 13 : 0;
  for (int i = 0; i < n; i++) if (i != P_WHO && keep.v[i] >= PL[i].min && keep.v[i] <= PL[i].max) { vibe_param_set(i, keep.v[i]); put(i, keep.v[i]); }
  if (n >= 13) { const uint32_t *k = (const uint32_t *)(const void *)&keep + 1 + n; for (int m = 0; m < NMAP; m++) for (int z = 0; z < NZ; z++) { uint32_t o = k[m * NZ + z]; own[m][z] = o & OWN_ON && o & 0xFFF && (o >> 12 & 15) < 12 ? o & 0x1FFFF : 0; } chords_make(); }
}
#define SKH 100                                                       /* the keys on the glass: how high, on the stage and on the display */
#define DKH 74
static uint16_t stage[SW * SH];
static void wires_make(void);
static void art_first(void) { cuts_make(); wires_make(); wash_init(); tone_make(); }
void vibe_on_init(float sr) {
  SRATE = sr; for (int i = 0; i < NMAP; i++) MAPN[i] = MAP[i].name;
  mob_init(); voices_init(); chords_make(); mob_tick(1 / 150.0f, 0); voices_aim(0);
  vibe_params(PL, P_N); vibe_notes(VIBE_NOTES); vibe_keys_octave(2); vibe_play_keys(0); vibe_editor_accent(0xD92C78);
  for (int i = 0; i < P_N; i++) put(i, PL[i].def);
  load();
  art_first(); vibe_stage(stage, SW, SH, 0xF6EEDF, VIBE_STAGE_REPLACES);
}
static int stage_on;
static int fing[4] = { -1, -1, -1, -1 }, fbut[4] = { -1, -1, -1, -1 };
static const struct { const char *name; int id; } BAR[10] = { { "PLAY", VB_PLAY }, { "COME BYE", VB_F1 }, { "AWAY", VB_F2 }, { "BEAT", 102 }, { "LIE DOWN", VB_F4 }, { "SPEAK", VB_ENTER }, { "SHED", 100 }, { "CHORDS", 101 }, { "WHISTLE", VB_REC }, { "THAT'LL DO", VB_STOP } };
static void next_who(void) { int i = ((int)(vibe_param_get(P_WHO) + 0.5f) + 1) & 3; vibe_param_set(P_WHO, (float)i); put(P_WHO, (float)i); }
static void unlatch(void) { for (int i = 0; i < 24; i++) if (lat >> i & 1) send(C_KEYUP, 48 + i, 0, 0); lat = 0; }
static void press(int id, int on) {
  if (id >= 100) { if (on && id == 100) next_who(); if (on && id == 102) { float v = (float)((k_beat + 1) & 3); vibe_param_set(P_BEAT, v); put(P_BEAT, v); } if (on && id == 101) { writing = !writing; unlatch(); } return; }
  vibe_event e = { 0 }; e.type = VIBE_EV_BUTTON; e.id = id; e.down = on; vibe_on_event(&e); }
static int sticker(int z, int big, int top, float k, int w, int *x, int *y, int *h) {   /* where a paddock's chord is written: the same for eye and finger */
  *h = big ? 28 : 18; *x = (int)(ZX[z] * k) - w / 2; *y = (int)((ZY[z] + (z < 3 ? -88 : 38)) * k) + top; if (*y < top + 3) *y = top + 3; return w;
}
/* two octaves on the glass, to write a chord with: which key is under the finger */
static int is_black(int n) { return 0x54A >> (n % 12) & 1; }
static int glass(float x, float y) {                                  /* x 0..1 along, y 0..1 down */
  static const uint8_t WK[7] = { 0, 2, 4, 5, 7, 9, 11 }; float u = vd_clamp(x, 0, 0.9999f) * 14; int k = (int)u;
  if (y < 0.58f) { int e = (int)(u + 0.5f), n = e > 0 && e < 14 ? WK[(e - 1) % 7] + 12 * ((e - 1) / 7) + 1 : 0; if (n && is_black(n) && vd_absf(u - e) < 0.34f) return n; }
  return WK[k % 7] + 12 * (k / 7);
}
static void tap_key(int n) { lat ^= 1 << n; send(lat >> n & 1 ? C_KEY : C_KEYUP, 48 + n, 0.8f, 0); }
static void keep_at(int z) { send(C_KEEP, z, nheld ? 1 : 0, 0); if (lat) unlatch(); }
static int near_zone(float x, float y) { float b = 1e9f; int z = 0; for (int j = 0; j < NZ; j++) { float d = len(x - ZX[j], y - ZY[j]); if (d < b) { b = d; z = j; } } return z; }
static int on_sticker(float x, float y) { for (int z = 0; z < NZ; z++) { float sy = ZY[z] + (z < 3 ? -88 : 38) + 12; if (sy < 17) sy = 17; if (vd_absf(x - ZX[z]) < 52 && vd_absf(y - sy) < 20) return z; } return -1; }
static void point(int p, int id, float x, float y) {                  /* a finger: the nearest dog comes to it */
  if (p > 3) return;
  if (id == 0 && writing) { keep_at(near_zone(x, y)); return; }
  if (id == 0) { int z = on_sticker(x, y); if (z >= 0 && nheld) { keep_at(z); return; } if (z >= 0) { send(C_TO, z, 0, 0); return; } }   /* a tap on a chord: take them there */
  if (id == 0) { int k; float a = len(Dg[0].x - x, Dg[0].y - y), b = len(Dg[1].x - x, Dg[1].y - y); k = b < a; for (int i = 0; i < 4; i++) if (i != p && fing[i] == k) k = 1 - k; fing[p] = k; k_dog = k; }
  if (fing[p] < 0) return;
  if (id == 2) { send(C_LET, fing[p], 0, 0); fing[p] = -1; } else send(C_GO, fing[p], vd_clamp(x, 6, WW - 6), vd_clamp(y, 12, WH - 4));
}
static void run(void) { if (s_play) send(C_STOP, 0, 0, 0); else send(C_PLAY, 0, 0, 0); }
void vibe_on_event(const vibe_event *e) {
  static float am, ak; static int touching;
  switch (e->type) {
    case VIBE_EV_PAD: if (e->id < 16) send(C_FEED, e->id, e->down ? 0.4f + 0.6f * e->value : 0, 0); break;
    case VIBE_EV_NOTE: send(e->down ? C_KEY : C_KEYUP, e->id & 127, e->value, 0); break;
    case VIBE_EV_PARAM: if (e->id < P_N) put(e->id, e->value); break;
    case VIBE_EV_PEDAL: if (e->id == VIBE_PEDAL_EXPR) { vibe_param_set(P_FOX, e->value); put(P_FOX, e->value); } else if (e->down) send(C_CALL, W_LIE, 1, 0); break;
    case VIBE_EV_SAVE: save(); break;
    case VIBE_EV_ENCODER:
      switch (e->id) {
        case VE_1: case VE_2: case VE_3: case VE_4: toastp = shift; turn((shift ? P_RAMS : 0) + e->id - VE_1, e->value * 0.02f); toast = 70; break;
        case VE_A: if (shift) { turn(P_DRUMS, e->value * 0.02f); break; } send(C_FLANK, k_dog, e->value * 0.025f, 0); break;
        case VE_B: if (shift) turn(P_BPM, e->value); else turn(P_FAR, e->value * 0.03f); break;
        case VE_DATA: { int n = whole(shift ? &ak : &am, e->value); if (n) { int i = shift ? P_KEY : P_MAP, m = shift ? 12 : NMAP; float v = (float)((((int)(vibe_param_get(i) + 0.5f) + n) % m + m) % m); vibe_param_set(i, v); put(i, v); } break; }
      } break;
    case VIBE_EV_TOUCH: { int y = VIBE_TOUCH_Y(e), x = VIBE_TOUCH_X(e); if (e->id == VIBE_TOUCH_DOWN) { touching = y >= DTOP && y < DTOP + DH; if (writing && y >= DTOP + DH - DKH) { touching = 0; if (y < DTOP + DH) tap_key(glass(x / (float)DW, (y - DTOP - DH + DKH) / (float)DKH)); } } if (touching) point(0, e->id, x * PD.k, (y - DTOP) * PD.k); break; }
    case VIBE_EV_STAGE: { int y = VIBE_STAGE_Y(e), x = VIBE_STAGE_X(e); if (e->id <= VIBE_STAGE_UP) { int p = e->midi[0] & 3; if (e->id == VIBE_STAGE_DOWN && y < STOP) break; if (e->id == VIBE_STAGE_DOWN && y >= SH - SBAR) { int b = x * 10 / SW; fbut[p] = b < 0 ? 0 : b > 9 ? 9 : b; press(BAR[fbut[p]].id, 1); break; }
      if (e->id == VIBE_STAGE_DOWN && writing && y >= SH - SBAR - SKH) { tap_key(glass(x / (float)SW, (y - SH + SBAR + SKH) / (float)SKH)); break; } if (fbut[p] >= 0) { if (e->id == VIBE_STAGE_UP) { press(BAR[fbut[p]].id, 0); fbut[p] = -1; } break; } point(e->midi[0], e->id, (float)x, (float)(y - STOP)); } else if (e->id == VIBE_STAGE_WHEEL) send(C_FLANK, k_dog, e->value * 0.03f, 0); else stage_on = e->id == VIBE_STAGE_SHOWN; break; }
    case VIBE_EV_BUTTON:
      if (e->id == VB_SHIFT) { shift = e->down; break; }
      if (shift && e->id <= VB_F4) { if (e->down) { vibe_param_set(P_WHO, (float)e->id); put(P_WHO, (float)e->id); } break; }
      if (e->id <= VB_F3) { send(C_CALL, W_COME + e->id, e->down, 0); break; }
      if (!e->down) break;
      if (e->id == VB_F4) send(C_CALL, W_LIE, 1, 0); else if (e->id == VB_F5) { if (shift) press(102, 1); else send(C_CALL, W_BACK, 1, 0); } else if (e->id == VB_F6) press(shift ? 101 : 100, 1); else if (e->id == VB_STOP) { unlatch(); send(C_STOP, 0, 0, 0); }
      else if (e->id >= VB_K1 && e->id <= VB_K6) { int z = e->id - VB_K1; if (shift) send(C_KEEP, z, 0, 0); else if (nheld) keep_at(z); else send(C_TO, z, 0, 0); }
      else if (e->id == VB_PLAY) run();
      else if (e->id == VB_REC) { ear_on = !ear_on; if (ear_on) { vibe_request(VIBE_REQ_AUDIO_INPUT); vibe_input_mode(0, VIBE_IN_MIC); } send(C_EAR, ear_on, 0, 0); }
      else if (e->id == VB_OCT_DOWN || e->id == VB_LEFT) k_dog = 0; else if (e->id == VB_OCT_UP || e->id == VB_RIGHT) k_dog = 1;
      else if (e->id == VB_ENTER || e->id == VB_DATA_PUSH) send(C_BARK, k_dog, 0, 0);
      else if (e->id == VB_HOME) help = !help; else if (e->id == VB_RETURN) { help = 0; writing = 0; unlatch(); }
      break;
  }
}

/* ---- the picture ------------------------------------------------------------------------------------------------------------ */
static const char *const HELP[] = { "FINGER / MOUSE", "send a dog", "K1 - K6 / A CHORD", "take them there", "F1 / F2 (hold)", "go round them", "F3 (hold)", "walk up to them", "F4 / PEDAL", "lie down, hold", "F5", "fetch a stray",
  "F6", "shed: which flock", "SHIFT + F1 - F4", "pick the flock", "ENTER / DATA", "bark: scatter!", "PADS", "rattle tucker", "- / +", "NIP or TUCK",
  "KEYS", "your own chord", "KEYS + K1 - K6", "that is its chord", "SHIFT + K1 - K6", "as it was", "SHIFT + F6", "keys on the glass", "SHIFT + F5", "beat: how much", "PLAY", "the dogs drive", "STOP", "that'll do", "REC", "whistle at them",
  "KNOB 1 - 4 (SHIFT)", "feel (levels)", "A / B (SHIFT)", "cast (drums, BPM)", "DATA (SHIFT)", "country (key)" };
static void chord_name(int z, char *o) {
  chord c = chord_of(k_map, z); int n = 0; const char *a = KEYN[c.root]; while (*a) o[n++] = *a++;
  if (c.q >= 0) { a = QU[c.q].name; while (*a) o[n++] = *a++; } else { for (int i = 1; i < c.n && i < 4; i++) { o[n++] = ' '; a = KEYN[(c.root + c.t[i]) % 12]; while (*a) o[n++] = *a++; } if (c.n > 4) o[n++] = '+'; }
  o[n] = 0;
}
static float lit(int z) { float a = Gz[z]; for (int f = 0; f < NF_; f++) a = vd_maxf(a, Gf[f][z] * (f == 1 ? 0.86f : 0.58f)); return a; }   /* how much of a song there is in this paddock */
static int split(void) { return Hf[0] != Hf[1] || Hf[1] != Hf[2]; }
static float ring[NS];
static void ringline(float x, float y, float r, uint32_t c) { float px = x + r, py = y; for (int i = 1; i <= 20; i++) { float qx = x + r * vd_sin(i / 20.0f + 0.25f), qy = y + r * 0.62f * vd_sin(i / 20.0f); vg_line(px, py, qx, qy, 1.4f, c); px = qx; py = qy; } }
/* the fences: seven wires, found once by walking along between two paddocks */
static const uint8_t FE[7][2] = { { 0, 1 }, { 1, 2 }, { 3, 4 }, { 4, 5 }, { 0, 3 }, { 1, 4 }, { 2, 5 } }; static float FL_[7][4], tw[7];
static void wires_make(void) {
  for (int e = 0; e < 7; e++) { int a = FE[e][0], b = FE[e][1]; float mx = (ZX[a] + ZX[b]) / 2, my = (ZY[a] + ZY[b]) / 2, dx = ZY[a] - ZY[b], dy = ZX[b] - ZX[a], l = len(dx, dy); dx /= l; dy /= l;
    for (int s = 0; s < 2; s++) { float t = 0, g = s ? 1 : -1; for (;; t += 2) { float x = mx + dx * t * g, y = my + dy * t * g; if (x < 2 || x > WW - 2 || y < 2 || y > WH - 2 || t > 500) break; int z = near_zone(x + 0.01f * dy, y - 0.01f * dx); if (z != a && z != b) break; } FL_[e][s * 2] = mx + dx * t * g; FL_[e][s * 2 + 1] = my + dy * t * g; } }
}
static void wires(float k, int top) {
  for (int e = 0; e < 7; e++) if (tw[e] > 0.03f) {
    float ax = FL_[e][0], ay = FL_[e][1], dx = FL_[e][2] - ax, dy = FL_[e][3] - ay, l = len(dx, dy), nx = -dy / l, ny = dx / l, px = ax * k, py = ay * k + top;
    for (int i = 1; i <= 28; i++) { float u = i / 28.0f, o = tw[e] * (9 * vd_sin(u * 0.5f) * vd_sin(frame * 0.31f + e * 0.2f) + 4 * vd_sin(u * 1.5f) * vd_sin(frame * 0.43f)), x = (ax + dx * u + nx * o) * k, y = (ay + dy * u + ny * o) * k + top; vg_line(px, py, x, y, 1.0f + 1.3f * tw[e], vg_mix(PAPER, INKC, vd_minf(1, 0.25f + tw[e] * 1.1f))); px = x; py = y; }
  }
}
static void paddock(const pic *p, uint16_t *fb, int top, int big) {
  uint8_t ord[NS]; for (int i = 0; i < NS; i++) { int j = i; float y = S[i].y; while (j > 0 && S[ord[j - 1]].y > y) { ord[j] = ord[j - 1]; j--; } ord[j] = (uint8_t)i; }
  { uint32_t *m = (uint32_t *)(void *)p->mask; for (int i = 0; i < p->w * p->h / 4; i++) m[i] = 0; }
  const cut (*C)[NF] = (const cut (*)[NF])CUT[!big];
  for (int q = 0; q < NS; q++) { const sheep *s = &S[ord[q]]; int f = s->sp > 0.10f ? (int)(s->gait * 8) & 7 : s->graze && s->alarm < 0.1f ? 8 : 9; cut_mask(p, &C[size_of(ord[q])][f], s->x, s->y, s->face, k_who >> flock_of(ord[q]) & 1 ? 256 : 176); }
  compose(p, fb, top);
  float k = 1 / p->k; wires(k, top);
  for (int i = 0; i < 16; i++) if (feed[i] > 0) { float x = ((i & 3) * (WW - 150) / 3 + 75) * k, y = ((i >> 2) * (WH - 140) / 3 + 66) * k + top; for (int j = 0; j < 3; j++) ringline(x, y, ((frame * 2 + j * 14) % 42 + 6) * k, pig((i >> 2) > 1 ? 3 + (i & 3) * 3 / 4 : (i & 3) * 3 / 4)); }
  for (int i = 0; i < NS; i++) if (ring[i] > 0.05f) ringline(S[i].x * k, (S[i].y - 16) * k + top, (24 - 16 * ring[i]) * k + 3, vg_mix(PAPER, INKC, ring[i] * 0.42f));
  if (fox.on) cut_tile(p, fb, top, &C[A_FOX][(int)(fox.gait * 8) & 7], fox.x, fox.y, fox.face, 1);
  for (int d = 0; d < ND; d++) { const dog *g = &Dg[d]; int f = g->sp > 26 ? (int)(g->gait * 8) & 7 : g->down ? 8 : 9; cut_tile(p, fb, top, &C[A_DOG][f], g->x, g->y, g->face, 0);
    float x = g->x * k, y = g->y * k + top; if (d == k_dog) vg_tri(x - 5, y - 44 * k - 8, x + 5, y - 44 * k - 8, x, y - 44 * k - 1, night() ? LIVE : 0x7FA800);
    if (g->bark > 0.1f) for (int j = 0; j < 3; j++) { float s = g->face ? -1 : 1, a = (j - 1) * 0.07f, r0 = 34 * k, r1 = (44 + 16 * (1 - g->bark)) * k; vg_line(x + s * r0 * vd_sin(0.25f + a), y - 24 * k + r0 * vd_sin(a), x + s * r1 * vd_sin(0.25f + a), y - 24 * k + r1 * vd_sin(a), 2.5f, INKC); } }
  /* a sticker on each paddock that sings: its chord */
  for (int z = 0; z < NZ; z++) { char t[16]; chord_name(z, t); int fo = big ? VG_BIG : VG_BOLD, w = vg_text_width(t, fo) + (big ? 18 : 10), h, x, y; sticker(z, big, top, k, w, &x, &y, &h);
    int on = bloom[z] > 0.3f && lit(z) > 0.2f && !nheld; uint32_t mark = pig(z); if (on || bloom[z] > 0.25f) vg_rect_a(x, y, w, h, PAPER, on ? 0.94f : 0.62f); vg_text(t, x + w / 2, y + (big ? 3 : 1), fo, on ? INKC : own[k_map][z] ? mark : SOFT, VG_CENTER);
    if (on || own[k_map][z]) { int bw2 = w - (big ? 18 : 10), yy = y + h - (big ? 4 : 3); for (int i = 0; i < bw2; i++) { float q = i / (float)bw2, th = (big ? 2.6f : 1.6f) * (0.55f + 0.45f * vd_sin(0.5f * q)) + 0.7f * vd_sin(q * 1.7f + z * 0.3f); vg_rect(x + w / 2 - bw2 / 2 + i, yy - (int)(0.8f * vd_sin(q * 0.9f + z * 0.2f)), 1, th < 1 ? 1 : (int)(th + 0.5f), on ? mark : vg_mix(PAPER, mark, 0.6f)); } }   /* a stroke of its own paint under it */
    if (on && split()) { static const char *const PN[NF_] = { "BASS", "CHORD", "ARP" }; int n = 0, wd = 0; for (int f = 0; f < NF_; f++) if (Hf[f] == z && Gf[f][z] > 0.4f) { wd += vg_text_width(PN[f], VG_BOLD) + 8; n++; } int px = x + w / 2 - wd / 2, py = z < 3 ? y + h + 2 : y - 19; if (n) vg_rect_a(px - 2, py, wd + 4, 17, PAPER, 0.94f); for (int f = 0; f < NF_; f++) if (Hf[f] == z && Gf[f][z] > 0.4f) px += vg_text(PN[f], px + 4, py + 1, VG_BOLD, f == 0 ? pig(0) : f == 1 ? INKC : pig(1), VG_LEFT) + 8; } }
}
static void keyboard(int y, int w, int h) {                           /* the keys on the glass, while you write */
  static const uint8_t WK[7] = { 0, 2, 4, 5, 7, 9, 11 }; uint32_t wh_ = night() ? 0xEDE6D8 : 0xFFFDF6, bk = night() ? 0x0C0F1C : 0x262238, on_ = 0xF0C24A; vg_rect(0, y, w, h, bk);
  for (int k = 0; k < 14; k++) { int n = WK[k % 7] + 12 * (k / 7), x0 = k * w / 14 + 1, x1 = (k + 1) * w / 14 - 1, on = down[48 + n]; vg_rect(x0, y + 2, x1 - x0, h - 4, on ? on_ : wh_); vg_text(KEYN[n % 12], (x0 + x1) / 2, y + h - 20, VG_BOLD, bk, VG_CENTER); }
  for (int e = 1; e < 14; e++) { int n = WK[(e - 1) % 7] + 12 * ((e - 1) / 7) + 1; if (!is_black(n)) continue; int c = e * w / 14, b = w / 14 / 3; vg_rect(c - b, y, b * 2, h * 58 / 100, bk); if (down[48 + n]) vg_rect(c - b + 2, y + 2, b * 2 - 4, h * 58 / 100 - 4, on_); }
  const char *t = nheld ? "NOW TAP A PADDOCK: THAT IS ITS CHORD" : "TAP NOTES. A PADDOCK ALONE: AS IT WAS"; int f = h > 80 ? VG_BIG : VG_BOLD, tw_ = vg_text_width(t, f); vg_rect_a(w / 2 - tw_ / 2 - 10, y - (h > 80 ? 32 : 22), tw_ + 20, h > 80 ? 30 : 20, PAPER, 0.92f); vg_text(t, w / 2, y - (h > 80 ? 29 : 20), f, INKC, VG_CENTER);
}
static void shout(int w, int h, int top, int big) {                   /* the call, across the paddock, for a moment */
  if (wordt <= 0 || !s_word) return; int f = big ? VG_BIG | VG_X2 : VG_BIG | VG_X2, tw = vg_text_width(WORD[s_word], f), y = top + h - (big ? 88 : 54) - (writing ? big ? SKH + 34 : DKH + 20 : 0), x = w / 2; vg_rect_a(x - tw / 2 - 16, y - 4, tw + 32, big ? 54 : 50, PAPER, vd_minf(1, wordt / 10.0f) * 0.86f); if (wordt > 4) vg_text(WORD[s_word], x, y, f, INKC, VG_CENTER);
}
static void live(void) {                                              /* once a frame, whoever draws */
  static float held; int hz = s_home; frame++;                        /* hold them still and the spray creeps over the whole wall */
  held = Gz[hz] > 0.84f && Speed < 0.16f && s_awake > 0.5f ? vd_minf(1, held + 0.0038f) : held * 0.955f;
  for (int z = 0; z < NZ; z++) { float t = vd_clamp((lit(z) - 0.10f) * 1.28f, 0, 1) * vd_minf(1, 0.15f + s_awake), q = vd_clamp(held * 1.9f - len(ZX[z] - ZX[hz], ZY[z] - ZY[hz]) * 0.0021f, 0, 1); if (z != hz && q > t) t = q; t = t < 0.02f ? 0 : t; bloom[z] += (t - bloom[z]) * 0.14f; }
  for (int i = 0; i < NS; i++) { if (s_ring[i] > 0) { ring[i] = s_ring[i]; s_ring[i] = 0; } ring[i] *= 0.90f; }
  pal = k_map; PAPER = PAL[pal].paper; INKC = PAL[pal].ink; SOFT = PAL[pal].soft;
  for (int i = 0; i < NS; i++) { float a = S[i].c * s_awake; if (a > 0.05f) drop(S[i].x, S[i].y - 14, 26, 0.050f * a, pig(S[i].z), 0); }   /* a sheep that sings bleeds its colour */
  for (int d = 0; d < ND; d++) if (Dg[d].sp > 30) stir(Dg[d].x, Dg[d].y - 10, 34, Dg[d].vx * 0.42f, Dg[d].vy * 0.42f);
  if (fox.on) drop(fox.x, fox.y - 12, 22, 0.35f, 0xD23A20, 0);
  if (s_kick > 0) { thump = s_kick; for (int f = 0; f < NF_; f++) if (Ga[f] > 0.4f) drop(Fx[f], Fy[f], 150, 0.0001f, pig(Hf[f]), 34 * s_kick); s_kick = 0; }
  if (s_snap > 0) { static uint32_t q = 1; for (int i = 0; i < 5; i++) { q = q * 1664525u + 1013904223u; float a = (q >> 8 & 0xFFFF) / 65536.0f, l = 60 + 150 * hashf(q); drop(Fx[1] + l * vd_sin(a), Fy[1] + l * 0.8f * vd_sin(a + 0.25f), 11 + 13 * hashf(q + 7), 0.9f * s_snap, pig((Hf[1] + 2 + (i & 1)) % NZ), 6); } s_snap = 0; }
  if (s_snip > 0) { static uint32_t q = 9; q = q * 1664525u + 1013904223u; float a = (q >> 8 & 0xFFFF) / 65536.0f, l = 30 + 110 * hashf(q); drop(Fx[2] + l * vd_sin(a), Fy[2] + l * 0.7f * vd_sin(a + 0.25f), 15, -0.55f * s_snip, 0, 10); s_snip = 0; }   /* clean water */
  if (s_barks != barkn) { barkn = s_barks; drop(bx, by, 260, -0.30f, 0, 190); }
  for (int e = 0; e < 7; e++) { if (s_tw[e] > 0) { float u = e < 4 ? 1 - s_twp[e] : s_twp[e]; int up = e < 4 ? FL_[e][1] < FL_[e][3] : FL_[e][0] < FL_[e][2]; if (!up) u = 1 - u; drop(FL_[e][0] + (FL_[e][2] - FL_[e][0]) * u, FL_[e][1] + (FL_[e][3] - FL_[e][1]) * u, 30, 0.55f, pig((FE[e][1] + 3) % NZ), 26); tw[e] = 1; s_tw[e] = 0; } tw[e] *= 0.93f; }
  if (ownn != s_own) { ownn = s_own; save(); }
  wash_step(frame * (1 / 30.0f));
  if (wordn != s_wordn) { wordn = s_wordn; wordt = 34; } if (wordt > 0) wordt--; if (toast > 0) toast--;
}
static uint32_t live_ink(void) { return night() ? LIVE : 0x7FA800; }   /* lime is for what is live; on paper, a deeper one */
static void header(int w, int h, int big) {
  vg_rect(0, 0, w, h, PAPER); int f = big ? VG_BIG : VG_BOLD, y = big ? 3 : 4; int x = 10 + vg_text("COME BYE", 10, y, f, INKC, VG_LEFT) + 12; x += vg_text(MAP[k_map].name, x, y, f, pig(0), VG_LEFT) + 12;
  char t[16]; if (nheld) vg_text("YOUR CHORD", w - 10, y, f, pig(4), VG_RIGHT); else if (lit(s_home) > 0.3f) { chord_name(s_home, t); vg_text(t, w - 10, y, f, pig(s_home), VG_RIGHT); } else vg_text(s_awake > 0.1f ? "ALL OVER THE SHOP" : "PRESS PLAY", w - 10, y, f, SOFT, VG_RIGHT);
  if (k_who != 7) { static const char *const SW_[4] = { "", "RAMS ONLY", "EWES ONLY", "LAMBS ONLY" }; vg_text(SW_[(int)(vibe_param_get(P_WHO) + 0.5f) & 3], x, y, f, pig(1), VG_LEFT); }
  if (s_ear) { static float tr[40]; static int ti; tr[ti++ % 40] = s_tone ? vd_clamp((s_whz - 9) / 3, 0, 1) : -1; int x0 = w / 2 + (big ? 20 : 34), n = big ? 40 : 24, st = big ? 4 : 3; vg_circle(x0 - 10, h / 2.0f, 4, s_in ? live_ink() : 0xB3122B); for (int i = 0; i < n; i++) { float v = tr[(ti + 40 - n + i) % 40]; if (v >= 0) vg_rect(x0 + i * st, (int)(h - 5 - v * (h - 10)), st, 3, live_ink()); else vg_rect(x0 + i * st, h - 5, st, 1, SOFT); } if (!s_in) vg_text("NO MIC YET", x0, y, f, 0xB3122B, VG_LEFT); }
}
static void knobs(int w, int y, int h) {
  static const char *const N[2][4] = { { "NERVES", "FLEECE", "FOX", "VALLEY" }, { "RAMS", "EWES", "LAMBS", "FENCES" } }; int g = toastp; vg_rect_a(0, y, w, h, PAPER, 0.88f);
  for (int i = 0; i < 4; i++) { int x = i * w / 4 + 10, bw_ = w / 4 - 20; float v = vibe_param_get(i + (g ? P_RAMS : 0)); vg_text(N[g][i], x, y + 4, VG_BOLD, INKC, VG_LEFT); vg_rect(x, y + h - 10, bw_, 5, vg_mix(PAPER, INKC, 0.18f)); vg_rect(x, y + h - 10, (int)(bw_ * v), 5, pig(i)); }
}
#define zcol pig
void vibe_on_draw(uint16_t *fb) {
  static const char *const CAP[6] = { "COME BYE", "AWAY", "WALK UP", "LIE DOWN", "LOOK BACK", "SHED" }, *const CAPS[6] = { "ALL", "RAMS", "EWES", "LAMBS", "BEAT", "CHORDS" }; const char *const *cap = shift ? CAPS : CAP; int who = (int)(vibe_param_get(P_WHO) + 0.5f) & 3;
  live();
  for (int i = 0; i < 6; i++) { vibe_label(VB_F1 + i, i == 5 && !shift && who ? WHO[who] : cap[i]); vibe_led_button(VB_K1 + i, zcol(i), 0.12f + 0.88f * bloom[i]); }
  vibe_led_button(VB_PLAY, LIVE, s_play); vibe_led_button(VB_REC, LIVE, s_ear);
  for (int i = 0; i < 16; i++) { float x = (i & 3) * (WW - 150) / 3 + 75, y = (i >> 2) * (WH - 140) / 3 + 66, n = 0, bd = 1e9f; int z = 0; for (int j = 0; j < NS; j++) { float dx = S[j].x - x, dy = S[j].y - y; if (dx * dx + dy * dy < 9000) n += 1; } for (int j = 0; j < NZ; j++) { float d = len(x - ZX[j], y - ZY[j]); if (d < bd) { bd = d; z = j; } } vibe_led_pad(i, feed[i] > 0 ? 0xFFD23F : zcol(z), feed[i] > 0 ? 1 : vd_minf(1, 0.05f + n / 26)); }
  for (int i = 0; i < 4; i++) vibe_led_ring(VE_1 + i, vibe_param_get(i + (shift ? P_RAMS : 0)), 0); vibe_led_ring(VE_B, k_far, 0);
  if (help) { vg_clear(PAPER); vg_controls("COME BYE", HELP, sizeof HELP / sizeof HELP[0] / 2); return; }
  if (!pic_make(&PD, &made[1], 9)) { vg_clear(PAPER); vg_text("MIXING THE PAINT", 240, 150, VG_BIG, INKC, VG_CENTER); vg_rect(140, 184, 200 * made[1] / DH, 4, pig(0)); return; }
  paddock(&PD, fb, DTOP, 0); header(DW, DTOP, 0); vg_rect(0, DTOP + DH, DW, 320 - DTOP - DH, PAPER);
  if (writing) keyboard(DTOP + DH - DKH, DW, DKH);
  for (int i = 0; i < 6; i++) { int hot = shift ? i < 4 ? i == who : i == 5 ? writing : k_beat > 0 : (i == 5 && who) || (i == 0 && Dg[k_dog].mode == D_FLANK && Dg[k_dog].dir > 0) || (i == 1 && Dg[k_dog].mode == D_FLANK && Dg[k_dog].dir < 0) || (i == 2 && Dg[k_dog].mode == D_WALK) || (i == 3 && Dg[k_dog].mode == D_LIE) || (i == 4 && Dg[k_dog].mode == D_BACK); vg_rect(i * 80 + 2, 284, 76, 32, hot ? INKC : vg_mix(PAPER, INKC, 0.10f)); vg_text(i == 5 && !shift && who ? WHO[who] : cap[i], i * 80 + 40, 292, VG_BOLD, hot ? PAPER : INKC, VG_CENTER); }
  if (toast) knobs(DW, DTOP + DH - 38, 38); else shout(DW, DH, DTOP, 0);
}
void vibe_on_stage(uint16_t *fb, int w, int h) {
  (void)w; (void)h;
  if (!pic_make(&PS, &made[0], 8)) { vg_clear(PAPER); vg_text("MIXING THE PAINT", SW / 2, 200, VG_BIG | VG_X2, INKC, VG_CENTER); vg_rect(SW / 2 - 200, 270, 400 * made[0] / 440, 5, pig(0)); return; }
  paddock(&PS, fb, STOP, 1); header(SW, STOP, 1); if (toast) knobs(SW, SH - SBAR - 46, 46); else shout(SW, 440, STOP, 1); if (writing) keyboard(SH - SBAR - SKH, SW, SKH);
  vg_rect(0, SH - SBAR, SW, SBAR, PAPER); const dog *d = &Dg[k_dog];
  int who = (int)(vibe_param_get(P_WHO) + 0.5f) & 3;
  for (int i = 0; i < 10; i++) { int x0 = i * SW / 10 + 2, x1 = (i + 1) * SW / 10 - 2, hot = i == 0 ? s_play : i == 1 ? d->mode == D_FLANK && d->dir > 0 : i == 2 ? d->mode == D_FLANK && d->dir < 0 : i == 3 ? k_beat > 0 : i == 4 ? d->mode == D_LIE && !s_play && s_awake > 0.1f : i == 5 ? d->bark > 0.1f : i == 6 ? who != 0 : i == 7 ? writing : i == 8 ? s_ear : 0, live_ = i == 0 || i == 6 || i == 8; vg_rect(x0, SH - SBAR + 3, x1 - x0, SBAR - 6, hot ? (live_ ? LIVE : INKC) : vg_mix(PAPER, INKC, 0.10f)); vg_text(i == 6 && who ? WHO[who] : i == 3 ? (const char *[4]){ "NO BEAT", "SOFT", "STEADY", "STOMP" }[k_beat & 3] : BAR[i].name, (x0 + x1) / 2, SH - SBAR + 12, VG_MED, hot && !live_ ? PAPER : hot ? 0x1E2036 : INKC, VG_CENTER); }
}
