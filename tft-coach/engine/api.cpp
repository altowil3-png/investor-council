// C interface used from Python through ctypes.
#include "mind.hpp"
#include <memory>
using namespace tft;

// Replaces a seat with a described position; used by the coach.
static void setSeat(Game &g, int seat, int hp, int gold, int level, int xp, int streak, const int32_t *un, int n, const int32_t *inv, int ni, const int32_t *shop, const int32_t *augs, int na) {
  const FullSet &S = *g.S; Player &p = g.P[seat]; g.clearShop(p); while (p.no) g.drop(p, 0, false);
  p.hp = hp; p.gold = gold; p.level = level; p.xp = xp; p.streak = streak; p.ni = p.acts = p.rolls = 0; p.ended = false; p.alive = true; p.na = 0; p.teamPlus = 0; p.phase = PH_PLAN; p.hold = -1; p.nw = p.mix = p.tool = p.moves = 0;
  for (int i = 0; i < n && p.no < MAX_OWN - 1; i++) { Own &o = p.own[p.no++]; o = Own(); o.def = (int16_t)un[i * 5]; o.star = (int8_t)un[i * 5 + 1]; o.board = 0; for (int k = 0; k < 3; k++) o.it[k] = (int16_t)un[i * 5 + 2 + k]; g.pool[o.def] -= gold3(o.star); int l = S.lockOf[o.def]; if (l >= 0) p.open |= 1ull << l; }
  for (int i = 0; i < ni && p.ni < MAX_INV; i++) p.inv[p.ni++] = (int16_t)inv[i]; for (int i = 0; i < na && p.na < MAX_AUG; i++) { int k = p.na++; p.augs[k] = (int16_t)augs[i]; p.memo[k] = -1; p.tally[k] = 0; for (size_t z = 0; z < S.augs[augs[i]].ops.size() && z < MAX_OPS; z++) p.left[k][z] = (int8_t)std::min(120, S.augs[augs[i]].ops[z].arg); }
  if (shop) for (int i = 0; i < SHOP; i++) { p.shop[i] = (int16_t)shop[i]; if (shop[i] >= 0) g.pool[shop[i]]--; } else g.rollShop(p); g.arrange(p);
}

struct Env { const FullSet *S; std::vector<Game> g; };
static thread_local std::string err;

extern "C" {
const char *tft_error() { return err.c_str(); }
void *tft_load(const char *path) { try { auto *s = new FullSet; s->load(path); return s; } catch (std::exception &e) { err = e.what(); return nullptr; } }
void tft_dims(void *h, int *o) { auto &S = *(FullSet *)h; o[0] = nU(S); o[1] = nT(S); o[2] = (int)S.items.size(); o[3] = S.nComp; o[4] = obsDim(S); o[5] = N_ACT; o[6] = N_IDS; o[7] = TOK_F; o[8] = (int)S.augs.size(); o[9] = NTOK; }
void tft_set_ratings(void *h, const float *u, const float *t, const float *it) {
  auto &S = *(FullSet *)h; int I = (int)S.items.size();
  if (u) for (int i = 0; i < nU(S); i++) for (int k = 0; k < 4; k++) S.unitR[i][k] = u[i * 4 + k];
  if (t) for (int i = 0; i < nT(S); i++) for (size_t k = 0; k < S.traitR[i].size(); k++) S.traitR[i][k] = t[i * 8 + k];
  if (it) for (int i = 0; i < nU(S); i++) for (int k = 0; k < I; k++) S.itemR[i][k] = it[i * I + k];
  S.rateIdeal();
}
// teams: [m][2][16][6] = def, star, cell, item, item, item (def < 0 ends a team). cell < 0 means place automatically.
// meta: [m][2][2] = stage and player level for each side, or null for stage 4 and level = team size.
void tft_fights(void *h, const int32_t *tm, const int32_t *meta, int m, uint64_t seed, int32_t *win, float *surv, float *dealt, float *time) {
  auto &S = *(FullSet *)h;
#pragma omp parallel for schedule(dynamic, 16)
  for (int q = 0; q < m; q++) {
    Combat c(S, seed + (uint64_t)q * 7919 + 1); int nn[2];
    for (int s = 0; s < 2; s++) {
      Team t; t.n = 0; bool autop = false;
      for (int i = 0; i < MAX_SIDE; i++) { const int32_t *r = tm + ((q * 2 + s) * MAX_SIDE + i) * 6; if (r[0] < 0) break; Placed &u = t.u[t.n++]; u.def = r[0]; u.star = r[1]; u.cell = r[2]; autop |= r[2] < 0; for (int k = 0; k < 3; k++) u.items[k] = r[3 + k]; }
      t.level = t.n; if (meta) { t.stage = meta[q * 4 + s * 2]; t.level = meta[q * 4 + s * 2 + 1]; }
      if (autop) Game::place(S, t, (int)(c.rng.next() >> 40 & 1));
      nn[s] = t.n; c.addTeam(t, s);
    }
    Result r = c.run(); win[q] = r.winner;
    if (surv) {  surv[q * 2] = (float)r.alive[0]; surv[q * 2 + 1] = (float)r.alive[1]; }
    if (dealt) for (int i = 0; i < 2 * MAX_SIDE; i++) dealt[q * 2 * MAX_SIDE + i] = 0;
    if (dealt) for (int i = 0; i < nn[0] + nn[1]; i++) dealt[q * 2 * MAX_SIDE + (i < nn[0] ? i : MAX_SIDE + i - nn[0])] = r.dealt[i];
    if (time) time[q] = r.time;
  }
}
// Active tier of every trait for each team, -1 when inactive. out: [m][T]
void tft_tiers(void *h, const int32_t *tm, int m, int32_t *out) {
  auto &S = *(FullSet *)h; int T = nT(S);
  for (int q = 0; q < m; q++) { Team t; for (int i = 0; i < MAX_SIDE; i++) { const int32_t *r = tm + (q * MAX_SIDE + i) * 6; if (r[0] < 0) break; Placed &u = t.u[t.n++]; u.def = r[0]; u.star = r[1]; } int cnt[MAX_TRAITS]; Combat::traitCounts(S, t, cnt); for (int k = 0; k < T; k++) out[q * T + k] = Combat::tierOf(S.traits[k], cnt[k]); }
}
// One recorded fight. frames: [maxf][1 + 32*4] = time, then cell, hp, mana, casting (cell -1 when dead).
int tft_replay(void *h, const int32_t *tm, uint64_t seed, float *fr, int maxf, int32_t *win) {
  auto &S = *(FullSet *)h; Combat c(S, seed); std::vector<Frame> rec; c.rec = &rec; int nn[2];
  for (int s = 0; s < 2; s++) {
    Team t; t.n = 0; bool autop = false;
    for (int i = 0; i < MAX_SIDE; i++) { const int32_t *r = tm + (s * MAX_SIDE + i) * 6; if (r[0] < 0) break; Placed &u = t.u[t.n++]; u.def = r[0]; u.star = r[1]; u.cell = r[2]; autop |= r[2] < 0; for (int k = 0; k < 3; k++) u.items[k] = r[3 + k]; }
    t.level = t.n; if (autop) Game::place(S, t, 0);
    nn[s] = t.n; c.addTeam(t, s);
  }
  *win = c.run().winner; int n = std::min((int)rec.size(), maxf);
  for (int f = 0; f < n; f++) {
    float *o = fr + f * (1 + MAX_UNITS * 4); for (int i = 0; i < 1 + MAX_UNITS * 4; i++) o[i] = -1; o[0] = rec[f].t;
    for (int i = 0; i < rec[f].n; i++) { int k = i < nn[0] ? i : MAX_SIDE + i - nn[0]; float *p = o + 1 + k * 4; auto &u = rec[f].u[i]; p[0] = u.alive ? u.cell : -1; p[1] = u.hp; p[2] = u.mana; p[3] = u.casting; }
  }
  return n;
}
void *env_new(void *h, int n, uint64_t seed) { auto *e = new Env; e->S = (FullSet *)h; for (int i = 0; i < n; i++) e->g.emplace_back(e->S, seed + (uint64_t)i * 104729); return e; }
void env_free(void *e) { delete (Env *)e; }
void env_obs(void *h, float *o, int32_t *ids, float *tf, uint8_t *mask, uint8_t *act) {
  auto &e = *(Env *)h; int D = obsDim(*e.S);
#pragma omp parallel for schedule(static)
  for (int i = 0; i < (int)e.g.size(); i++) for (int s = 0; s < SEATS; s++) {
    int q = i * SEATS + s; Game &g = e.g[i]; bool on = !g.over && g.P[s].alive && !g.P[s].ended; act[q] = on; if (!on) continue;
    if (o) observe(g, s, o + (size_t)q * D, ids + (size_t)q * N_IDS, tf + (size_t)q * NTOK * TOK_F); if (mask) g.maskOf(s, mask + (size_t)q * N_ACT);
  }
}
// A copy of the network for fast self-play. rows index into the observation arrays filled by env_obs.
void *mind_new(const float *w, int U, int I, int G, int D, int H, int K) { auto *m = new Mind; m->load(w, U, I, G, D, H, K); return m; }
void mind_free(void *m) { delete (Mind *)m; }
void mind_act(void *m, int n, const int32_t *rows, const float *o, const int32_t *ids, const float *tf, const uint8_t *mask, uint64_t seed, int32_t *a, float *lp, float *v) {
  const Mind &M = *(Mind *)m;
#pragma omp parallel for schedule(dynamic, 16)
  for (int i = 0; i < n; i++) {
    size_t q = rows[i]; float lg[N_ACT], p[N_ACT], top = -1e9f, t = 0; v[i] = M.infer(o + q * M.D, ids + q * N_IDS, tf + q * NTOK * TOK_F, mask + q * N_ACT, lg); Rng r(seed * 1000003 + q); r.next();
    for (float x : lg) top = std::max(top, x); for (int k = 0; k < N_ACT; k++) t += p[k] = lg[k] < -1e8f ? 0 : std::exp(lg[k] - top); float z = r.uni() * t; int c = -1; for (int k = 0; k < N_ACT; k++) if (p[k] > 0) { c = k; if ((z -= p[k]) < 0) break; }
    a[i] = c; lp[i] = std::log(p[c] / t);
  }
}
// Value of each listed seat (ascending order) for every target trait: out[n][goals].
void env_goal_values(void *h, void *m, int n, const int32_t *seats, float *out) {
  auto &e = *(Env *)h; const Mind &M = *(Mind *)m; int G = Mind::options(*e.S); std::vector<int> st; for (int i = 0; i < n; i++) if (!i || seats[i] / SEATS != seats[i - 1] / SEATS) st.push_back(i); st.push_back(n);
#pragma omp parallel for schedule(dynamic, 1)
  for (int b = 0; b < (int)st.size() - 1; b++) for (int i = st[b]; i < st[b + 1]; i++) { auto v = M.goalValues(e.g[seats[i] / SEATS], seats[i] % SEATS); std::copy(v.begin(), v.end(), out + (size_t)i * G); }
}
// Steps every seat that is still planning. kind[q] > 0 uses a scripted bot. Finished games restart when autoreset is set.
void env_step(void *h, const int32_t *a, const int32_t *kind, float *rew, uint8_t *done, int32_t *place, int autoreset) {
  auto &e = *(Env *)h;
#pragma omp parallel for schedule(dynamic, 2)
  for (int i = 0; i < (int)e.g.size(); i++) {
    Game &g = e.g[i]; bool was[SEATS], fin = false;
    for (int s = 0; s < SEATS; s++) { was[s] = g.P[s].alive; rew[i * SEATS + s] = 0; done[i * SEATS + s] = 0; place[i * SEATS + s] = 0; }
    if (g.over) continue;
    for (int s = 0; s < SEATS && !fin; s++) {
      if (!g.P[s].alive || g.P[s].ended) continue;
      int q = i * SEATS + s, k = kind ? kind[q] : 0;
      if (k > 0) { bool r = false; for (int z = 0; z < 130 && !g.P[s].ended && !r; z++) r = g.act(s, bot(g, s, k, g.rng)); fin = r; }
      else fin = g.act(s, a[q]);
    }
    if (fin) g.resolve();
    for (int s = 0; s < SEATS; s++) { Player &p = g.P[s]; int q = i * SEATS + s; rew[q] = p.rew; p.rew = 0; if (was[s] && !p.alive) { done[q] = 1; place[q] = p.place; } }
    if (g.over && autoreset) g.reset();
  }
}
// Per seat: stage, round, level, gold, hp, streak, xp, alive, rolls, strength*100, over, place
void env_info(void *h, int32_t *o) { auto &e = *(Env *)h; for (int i = 0; i < (int)e.g.size(); i++) for (int s = 0; s < SEATS; s++) { Game &g = e.g[i]; Player &p = g.P[s]; int32_t *r = o + (i * SEATS + s) * 12; int v[12] = {g.stage, g.round, p.level, p.gold, p.hp, p.streak, p.xp, p.alive, p.rolls, (int)(p.strength * 100), g.over, p.place}; for (int k = 0; k < 12; k++) r[k] = v[k]; } }
int env_units(void *h, int game, int seat, int32_t *o) { Player &p = ((Env *)h)->g[game].P[seat]; for (int i = 0; i < p.no; i++) { int32_t *r = o + i * 6; r[0] = p.own[i].def; r[1] = p.own[i].star; r[2] = p.own[i].board; for (int k = 0; k < 3; k++) r[3 + k] = p.own[i].it[k]; } return p.no; }
void env_shop(void *h, int game, int seat, int32_t *o) { Player &p = ((Env *)h)->g[game].P[seat]; for (int i = 0; i < SHOP; i++) o[i] = p.shop[i]; }
void env_copy(void *dst, int di, void *src, int si, uint64_t seed) { Game &d = ((Env *)dst)->g[di]; d = ((Env *)src)->g[si]; if (seed) d.rng = Rng(seed); }
// Fight recording for replays. env_trace turns it on for one game; env_trace_get returns fight k:
// head: i, j, ghost, stage, round, winner, n0, n1; teams: [2][16][6]; frames: [maxf][1 + 32*8].
static std::vector<FightLog> traceLog;
void env_trace(void *h, int game) { traceLog.clear(); ((Env *)h)->g[game].trace = &traceLog; }
int env_trace_count() { return (int)traceLog.size(); }
int env_trace_get(void *h, int k, int32_t *head, int32_t *teams, float *fr, int maxf) {
  const FullSet &S = *((Env *)h)->S; const FightLog &L = traceLog[k]; Combat c(S, L.seed); std::vector<Frame> rec; c.rec = &rec; c.addTeam(L.a, 0); int n0 = c.n; c.addTeam(L.b, 1); int n1 = c.n - n0; Result r = c.run();
  int hv[8] = {L.i, L.j, L.ghost, L.stage, L.round, r.winner, n0, n1}; for (int q = 0; q < 8; q++) head[q] = hv[q];
  for (int s = 0; s < 2; s++) for (int i = 0; i < MAX_SIDE; i++) { int32_t *o = teams + (s * MAX_SIDE + i) * 6; const Team &t = s ? L.b : L.a; o[0] = -1; if (i < t.n) { o[0] = t.u[i].def; o[1] = t.u[i].star; o[2] = t.u[i].cell; for (int q = 0; q < 3; q++) o[3 + q] = t.u[i].items[q]; } }
  int n = std::min((int)rec.size(), maxf);
  for (int f = 0; f < n; f++) { float *o = fr + f * (1 + MAX_UNITS * 8); o[0] = rec[f].t; for (int i = 0; i < MAX_UNITS; i++) { float *q = o + 1 + i * 8; if (i >= rec[f].n) { q[0] = -2; continue; } auto &u = rec[f].u[i]; q[0] = u.alive ? u.cell : -1; q[1] = u.hp; q[2] = u.mana; q[3] = u.casting; q[4] = u.tgt; q[5] = u.shield; q[6] = u.stun; q[7] = u.atk; } }
  return n;
}
int env_inv(void *h, int game, int seat, int32_t *o) { Player &p = ((Env *)h)->g[game].P[seat]; for (int i = 0; i < p.ni; i++) o[i] = p.inv[i]; return p.ni; }
long env_fights(void *h) { long c = 0; for (auto &g : ((Env *)h)->g) c += g.fights; return c; }
// Overwrites one seat with a described position. units: [n][5] = champion, star, three items.
void env_set_seat(void *h, int game, int seat, int hp, int gold, int level, int xp, int streak, const int32_t *un, int n, const int32_t *inv, int ni, const int32_t *shop) { setSeat(((Env *)h)->g[game], seat, hp, gold, level, xp, streak, un, n, inv, ni, shop, nullptr, 0); }
void env_set_goal(void *h, const int32_t *g) { auto &e = *(Env *)h; for (int i = 0; i < (int)e.g.size(); i++) for (int s = 0; s < SEATS; s++) { int v = g[i * SEATS + s]; if (v > -2 && e.g[i].P[s].alive && !e.g[i].over) { e.g[i].setTarget(e.g[i].P[s], v); e.g[i].arrange(e.g[i].P[s]); } } }
// For seats under the saving rule: every action they could have taken without it. flag marks seats where the two differ.
void env_wide(void *h, uint8_t *m, uint8_t *flag) { auto &e = *(Env *)h; for (int i = 0; i < (int)e.g.size(); i++) for (int s = 0; s < SEATS; s++) { const Game &g = e.g[i]; const Player &p = g.P[s]; int k = i * SEATS + s; flag[k] = 0; if (!p.alive || p.ended || !p.saver || p.phase != PH_PLAN || g.stage < 2 || g.stage > 3) continue; uint8_t a[N_ACT]; g.maskOf(s, a); g.maskOf(s, m + (size_t)k * N_ACT, true); flag[k] = std::memcmp(a, m + (size_t)k * N_ACT, N_ACT) != 0; } }
void env_get_goal(void *h, int32_t *g) { auto &e = *(Env *)h; for (int i = 0; i < (int)e.g.size(); i++) for (int s = 0; s < SEATS; s++) g[i * SEATS + s] = e.g[i].code(e.g[i].P[s]); }
void tft_vary(int on) { TUNE_VARY = on; }
void tft_carries(int32_t *o, int n) { for (int i = 0; i < n; i++) o[i] = CARRIES[i].exchange(0); }
void tft_tune(float saver, float goal) { TUNE_SAVER = saver; TUNE_GOAL = goal; }
int tft_goals(void *h, int32_t *o, int32_t *need) { auto &S = *(FullSet *)h; int n = Mind::options(S); for (int i = 0; i < n; i++) { o[i] = Mind::option(S, i); need[i] = o[i] < Game::META0 ? S.goalNeed[o[i]] : 0; } return n; }
int env_augs(void *h, int game, int seat, int32_t *o) { Player &p = ((Env *)h)->g[game].P[seat]; for (int i = 0; i < p.na; i++) o[i] = p.augs[i]; return p.na; }
long long env_open(void *h, int game, int seat) { return (long long)((Env *)h)->g[game].P[seat].open; }
}
