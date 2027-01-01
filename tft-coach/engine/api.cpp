// C interface used from Python through ctypes.
#include "observe.hpp"
#include <memory>
using namespace tft;

struct Env { const FullSet *S; std::vector<Game> g; };
static thread_local std::string err;

extern "C" {
const char *tft_error() { return err.c_str(); }
void *tft_load(const char *path) { try { auto *s = new FullSet; s->load(path); return s; } catch (std::exception &e) { err = e.what(); return nullptr; } }
void tft_dims(void *h, int *o) { auto &S = *(FullSet *)h; o[0] = nU(S); o[1] = nT(S); o[2] = (int)S.items.size(); o[3] = S.nComp; o[4] = obsDim(S); o[5] = N_ACT; o[6] = SHOP + MAX_OWN; o[7] = SLOT_F; }
void tft_set_ratings(void *h, const float *u, const float *t, const float *it) {
  auto &S = *(FullSet *)h; int I = (int)S.items.size();
  if (u) for (int i = 0; i < nU(S); i++) for (int k = 0; k < 4; k++) S.unitR[i][k] = u[i * 4 + k];
  if (t) for (int i = 0; i < nT(S); i++) for (size_t k = 0; k < S.traitR[i].size(); k++) S.traitR[i][k] = t[i * 8 + k];
  if (it) for (int i = 0; i < nU(S); i++) for (int k = 0; k < I; k++) S.itemR[i][k] = it[i * I + k];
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
void env_obs(void *h, float *o, int32_t *ids, float *sf, uint8_t *mask, uint8_t *act) {
  auto &e = *(Env *)h; int D = obsDim(*e.S), K = SHOP + MAX_OWN;
#pragma omp parallel for schedule(static)
  for (int i = 0; i < (int)e.g.size(); i++) for (int s = 0; s < SEATS; s++) {
    int q = i * SEATS + s; Game &g = e.g[i]; bool on = !g.over && g.P[s].alive && !g.P[s].ended; act[q] = on;
    if (!on) continue;
    if (o) observe(g, s, o + (size_t)q * D, ids + q * K, sf + q * K * SLOT_F);
    if (mask) for (int a = 0; a < N_ACT; a++) mask[q * N_ACT + a] = g.legal(s, a);
  }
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
      if (k > 0) { bool r = false; for (int z = 0; z < 80 && !g.P[s].ended && !r; z++) r = g.act(s, bot(g, s, k, g.rng)); fin = r; }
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
// Overwrites one seat with a described position. units: [n][5] = def, star, item, item, item.
void env_set_seat(void *h, int game, int seat, int hp, int gold, int level, int xp, int streak, const int32_t *un, int n, const int32_t *inv, int ni, const int32_t *shop) {
  Game &g = ((Env *)h)->g[game]; Player &p = g.P[seat];
  g.clearShop(p); for (int i = 0; i < p.no; i++) g.pool[p.own[i].def] += gold3(p.own[i].star);
  p.hp = hp; p.gold = gold; p.level = level; p.xp = xp; p.streak = streak; p.no = 0; p.ni = 0; p.acts = 0; p.rolls = 0; p.ended = false; p.alive = true;
  for (int i = 0; i < n && p.no < MAX_OWN - 1; i++) { Own &o = p.own[p.no++]; o.def = (int16_t)un[i * 5]; o.star = (int8_t)un[i * 5 + 1]; o.board = 0; for (int k = 0; k < 3; k++) o.it[k] = (int8_t)un[i * 5 + 2 + k]; g.pool[o.def] = std::max(0, g.pool[o.def] - gold3(o.star)); }
  for (int i = 0; i < ni && p.ni < MAX_INV; i++) p.inv[p.ni++] = (int8_t)inv[i];
  if (shop) for (int i = 0; i < SHOP; i++) { p.shop[i] = (int16_t)shop[i]; if (shop[i] >= 0) g.pool[shop[i]] = std::max(0, g.pool[shop[i]] - 1); } else g.rollShop(p);
  g.arrange(p);
}
}
