// Browser build: the same simulator plus a small network evaluator, one thread per worker.
#include "observe.hpp"
#include <memory>
using namespace tft;

namespace {
FullSet *S = nullptr;

struct Dense { int in = 0, out = 0; std::vector<float> w, b;      // w stored by input, so zero inputs are skipped
  void load(const float *&p, int i, int o) { in = i; out = o; w.resize((size_t)i * o); b.resize(o); for (int r = 0; r < o; r++) for (int c = 0; c < i; c++) w[(size_t)c * o + r] = *p++; for (float &v : b) v = *p++; }
  void run(const float *x, float *y) const { std::memcpy(y, b.data(), sizeof(float) * out); for (int c = 0; c < in; c++) { float v = x[c]; if (v == 0) continue; const float *k = &w[(size_t)c * out]; for (int r = 0; r < out; r++) y[r] += v * k[r]; } } };
struct Norm { std::vector<float> g, b; void load(const float *&p, int n) { g.assign(p, p + n); p += n; b.assign(p, p + n); p += n; }
  void run(float *x) const { int n = (int)g.size(); float m = 0, v = 0; for (int i = 0; i < n; i++) m += x[i]; m /= n; for (int i = 0; i < n; i++) v += (x[i] - m) * (x[i] - m); v = 1 / std::sqrt(v / n + 1e-5f); for (int i = 0; i < n; i++) { x[i] = (x[i] - m) * v * g[i] + b[i]; if (x[i] < 0) x[i] = 0; } } };
struct Mind {
  int U, D, H, K, E = 32; std::vector<float> emb; Dense a, b, base, key, slot, bias, v0, v1; Norm na, nb;
  void load(const float *p, int u, int d, int h, int k) { U = u; D = d; H = h; K = k; emb.assign(p, p + (U + 1) * E); p += (U + 1) * E; a.load(p, D + 5 * E, H); na.load(p, H); b.load(p, H, H); nb.load(p, H); base.load(p, H, 3); key.load(p, H, 2 * K); slot.load(p, E + SLOT_F, K); bias.load(p, K, 2); v0.load(p, H, 128); v1.load(p, 128, 1); }
  // Fills logits for legal actions; returns the value estimate.
  float run(const Game &g, int s, float *lg) const {
    static std::vector<float> x, h1, h2, q; x.resize(D + 5 * E); h1.resize(H); h2.resize(H); q.resize(2 * K); int32_t ids[SHOP + MAX_OWN]; float sf[(SHOP + MAX_OWN) * SLOT_F];
    observe(g, s, x.data(), ids, sf); for (int i = 0; i < 5; i++) std::memcpy(&x[D + i * E], &emb[(size_t)ids[i] * E], sizeof(float) * E);
    a.run(x.data(), h1.data()); na.run(h1.data()); b.run(h1.data(), h2.data()); nb.run(h2.data()); base.run(h2.data(), lg); key.run(h2.data(), q.data());
    float in[64], sl[128], bb[2];
    for (int i = 0; i < SHOP + MAX_OWN; i++) { int act = i < SHOP ? A_BUY0 + i : A_SELL0 + i - SHOP; if (!g.legal(s, act)) { lg[act] = -1e9f; continue; } std::memcpy(in, &emb[(size_t)ids[i] * E], sizeof(float) * E); std::memcpy(in + E, sf + i * SLOT_F, sizeof(float) * SLOT_F); slot.run(in, sl); float d = 0; const float *k = &q[i < SHOP ? 0 : K]; for (int c = 0; c < K; c++) { if (sl[c] < 0) sl[c] = 0; d += sl[c] * k[c]; } bias.run(sl, bb); lg[act] = d / 8 + bb[i < SHOP ? 0 : 1]; }
    for (int c = 0; c < 3; c++) if (!g.legal(s, c)) lg[c] = -1e9f;
    float y[128], o; v0.run(h2.data(), y); for (float &z : y) if (z < 0) z = 0; v1.run(y, &o); return o;
  }
  int sample(const float *lg, Rng &r, float temp) const { float m = -1e9f, t = 0, p[N_ACT]; for (int i = 0; i < N_ACT; i++) m = std::max(m, lg[i]); for (int i = 0; i < N_ACT; i++) t += p[i] = lg[i] < -1e8f ? 0 : std::exp((lg[i] - m) * temp); float z = r.uni() * t; for (int i = 0; i < N_ACT; i++) { z -= p[i]; if (z < 0 && p[i] > 0) return i; } return A_END; }
};
Mind net;
std::vector<Game> tables;
std::vector<int> out;
std::vector<FightLog> fightLog;
std::vector<float> frames;

struct Plan { int level = 0, floor = -1; };       // floor < 0: never roll
int choose(const Game &g, int s, Rng &r, const Plan *pl) {
  float lg[N_ACT]; net.run(g, s, lg);
  if (!pl) return net.sample(lg, r, 1.3f);
  const Player &p = g.P[s]; if (p.level < pl->level && g.legal(s, A_XP)) return A_XP;
  lg[A_XP] = lg[A_ROLL] = -1e9f; int a = net.sample(lg, r, 1.3f);
  return a == A_END && pl->floor >= 0 && p.gold - 2 >= pl->floor && g.legal(s, A_ROLL) ? (int)A_ROLL : a;
}
// Plays until the game ends, or until `stop` says so at the start of a round.
template <class Stop> void play(Game &g, Rng &r, int hero, const Plan *pl, Stop stop) {
  int st = g.stage, rd = g.round;
  while (!g.over) {
    if (stop(g)) return;
    for (int s = 0; s < SEATS; s++) {
      bool fin = false, mine = s == hero && pl && g.stage == st && g.round == rd; int used = 0;
      while (g.P[s].alive && !g.P[s].ended && !fin) {
        if (mine && used++ < 300) g.P[s].acts = std::min(g.P[s].acts, 40);      // a plan is carried out in full, past the usual action cap
        fin = g.act(s, choose(g, s, r, mine ? pl : nullptr));
      }
      if (fin) { g.resolve(); break; }
    }
  }
}
void push(std::initializer_list<int> v) { out.insert(out.end(), v); }
void dumpSeat(const Game &g, int s) {
  const Player &p = g.P[s]; push({g.stage, g.round, p.hp, p.gold, p.level, p.xp, p.streak, p.ni, p.no, (int)(p.strength * 100)});
  for (int d : p.shop) out.push_back(d);
  for (int i = 0; i < p.ni; i++) out.push_back(p.inv[i]);
  for (int i = 0; i < p.no; i++) push({p.own[i].def, p.own[i].star, p.own[i].board, p.own[i].it[0], p.own[i].it[1], p.own[i].it[2]});
  for (int i = 0; i < SEATS; i++) push({g.P[i].alive ? std::max(0, g.P[i].hp) : 0, g.P[i].level, (int)(g.P[i].strength * 100)});
}
}  // namespace

extern "C" {
__attribute__((export_name("w_alloc"))) void *w_alloc(int n) { return std::malloc(n); }
__attribute__((export_name("w_free"))) void w_free(void *p) { std::free(p); }
__attribute__((export_name("w_out"))) int *w_out() { return out.data(); }
__attribute__((export_name("w_frames"))) float *w_frames() { return frames.data(); }
// rating: U*4 units, T*8 traits, U*I items. weights: as written by web/export_web.py.
__attribute__((export_name("w_init"))) int w_init(const char *txt, int len, const float *rating, const float *weights, int hid, int k) {
  S = new FullSet; std::istringstream f(std::string(txt, len)); S->parse(f); int U = nU(*S), T = nT(*S), I = (int)S->items.size();
  for (int i = 0; i < U; i++) for (int q = 0; q < 4; q++) S->unitR[i][q] = *rating++;
  for (int i = 0; i < T; i++) for (int q = 0; q < 8; q++, rating++) if (q < (int)S->traitR[i].size()) S->traitR[i][q] = *rating;
  for (int i = 0; i < U; i++) for (int q = 0; q < I; q++) S->itemR[i][q] = *rating++;
  net.load(weights, U, obsDim(*S), hid, k); return U * 1000 + T;
}
// Fresh self-play tables, stopped at the start of a round. Returns how many reached it.
__attribute__((export_name("w_tables"))) int w_tables(int stage, int round, int n, int seed) {
  tables.clear(); for (int tries = 0; (int)tables.size() < n && tries < n * 3; tries++) { Game g(S, (uint64_t)seed * 1000003 + tries); Rng r(seed * 77 + tries); play(g, r, -1, nullptr, [&](const Game &q) { return q.stage > stage || (q.stage == stage && q.round >= round); }); if (!g.over && g.stage == stage && g.round == round) tables.push_back(g); }
  return (int)tables.size();
}
__attribute__((export_name("w_state"))) int w_state(int t, int seat) { out.clear(); dumpSeat(tables[t], seat); return (int)out.size(); }
// units: [n][5] = champion, star, three items. shop: 5 champions or -1; shop[0] == -2 draws a random one.
__attribute__((export_name("w_seat"))) void w_seat(int t, int seat, int hp, int gold, int level, int xp, int streak, const int *un, int n, const int *inv, int ni, const int *shop) {
  Game &g = tables[t]; Player &p = g.P[seat]; g.clearShop(p); for (int i = 0; i < p.no; i++) g.pool[p.own[i].def] += gold3(p.own[i].star);
  p.hp = hp; p.gold = gold; p.level = level; p.xp = xp; p.streak = streak; p.no = p.ni = p.acts = p.rolls = 0; p.ended = false; p.alive = true;
  for (int i = 0; i < n && p.no < MAX_OWN - 1; i++) { Own &o = p.own[p.no++]; o.def = (int16_t)un[i * 5]; o.star = (int8_t)un[i * 5 + 1]; o.board = 0; for (int k = 0; k < 3; k++) o.it[k] = (int8_t)un[i * 5 + 2 + k]; g.pool[o.def] = std::max(0, g.pool[o.def] - gold3(o.star)); int l = S->lockOf[o.def]; if (l >= 0) p.open |= 1ull << l; }
  for (int i = 0; i < ni && p.ni < MAX_INV; i++) p.inv[p.ni++] = (int8_t)inv[i];
  if (shop[0] == -2) g.rollShop(p); else for (int i = 0; i < SHOP; i++) { p.shop[i] = (int16_t)shop[i]; if (shop[i] >= 0) g.pool[shop[i]] = std::max(0, g.pool[shop[i]] - 1); }
  g.arrange(p);
}
// Follow a plan this round, then let the network finish. Returns final place.
__attribute__((export_name("w_rollout"))) int w_rollout(int t, int seat, int seed, int level, int floor) {
  static std::unique_ptr<Game> g; if (!g) g.reset(new Game(tables[t])); else *g = tables[t]; g->rng = Rng(seed); Rng r(seed * 31 + 7); Plan pl; pl.level = level; pl.floor = floor;
  play(*g, r, seat, &pl, [&](const Game &q) { return !q.P[seat].alive; }); return g->P[seat].place;
}
// Inputs and outputs of the network for one seat, used to check this build against the trained model.
__attribute__((export_name("w_eval"))) int w_eval(int t, int seat) {
  const Game &g = tables[t]; int D = net.D, K = SHOP + MAX_OWN; frames.assign(D + K * SLOT_F + N_ACT + 1, 0); std::vector<int32_t> ids(K); observe(g, seat, frames.data(), ids.data(), frames.data() + D);
  frames.back() = net.run(g, seat, frames.data() + D + K * SLOT_F); out.assign(ids.begin(), ids.end()); return (int)frames.size();
}
// What the network itself does this round: list of action, champion, star after.
__attribute__((export_name("w_policy"))) int w_policy(int t, int seat, int seed) {
  Game g = tables[t]; Rng r(seed); out.clear(); Player &p = g.P[seat];
  for (int k = 0; k < 60; k++) { float lg[N_ACT]; net.run(g, seat, lg); int a = net.sample(lg, r, 3.f); if (a == A_END) break; int d = a >= A_SELL0 ? p.own[a - A_SELL0].def : a >= A_BUY0 ? p.shop[a - A_BUY0] : -1, st = a >= A_SELL0 ? p.own[a - A_SELL0].star : 0; g.act(seat, a); if (a >= A_BUY0 && a < A_SELL0) for (int i = 0; i < p.no; i++) if (p.own[i].def == d) st = std::max(st, (int)p.own[i].star); push({std::min(a, (int)A_SELL0) >= A_BUY0 && a < A_SELL0 ? 3 : a >= A_SELL0 ? 4 : a, d, a == A_XP ? p.level : st, p.gold}); }
  return (int)out.size() / 4;
}
// Full recorded game. out: per decision [seat, stage, round, action, champion, star, gold, level, hp, xp, streak], then places.
__attribute__((export_name("w_game"))) int w_game(int seed) {
  std::unique_ptr<Game> gp(new Game(S, (uint64_t)seed * 7919 + 13)); Game &g = *gp; fightLog.clear(); g.trace = &fightLog; Rng r(seed); out.clear(); int n = 0;
  while (!g.over) for (int s = 0; s < SEATS; s++) {
    Player &p = g.P[s]; bool fin = false;
    while (p.alive && !p.ended && !fin) {
      int a = choose(g, s, r, nullptr), d = a >= A_SELL0 ? p.own[a - A_SELL0].def : a >= A_BUY0 ? p.shop[a - A_BUY0] : -1, st = a >= A_SELL0 ? p.own[a - A_SELL0].star : 0, gold = p.gold, lv = p.level; int had = 0; for (int i = 0; i < p.no; i++) if (p.own[i].def == d) had = std::max(had, (int)p.own[i].star);
      fin = g.act(s, a); if (a >= A_BUY0 && a < A_SELL0) { for (int i = 0; i < p.no; i++) if (p.own[i].def == d) st = std::max(st, (int)p.own[i].star); if (st > had && had) st += 10; }
      push({s, g.stage, g.round, a == A_END ? 0 : a == A_ROLL ? 1 : a == A_XP ? 2 : a < A_SELL0 ? 3 : 4, d, a == A_XP ? p.level : st, gold, lv, p.hp, p.xp, p.streak}); n++;
    }
    if (fin) { g.resolve(); break; }
  }
  for (int s = 0; s < SEATS; s++) out.push_back(g.P[s].place);
  return n;
}
__attribute__((export_name("w_fights"))) int w_fights() { return (int)fightLog.size(); }
// out: i, j, ghost, stage, round, winner, n0, n1, units in play, frames, then both teams [2][16][6]. Frames: units * 8 floats each.
__attribute__((export_name("w_fight"))) int w_fight(int k) {
  const FightLog &L = fightLog[k]; static std::vector<Frame> rec; rec.clear(); Combat c(*S, L.seed); c.rec = &rec; c.addTeam(L.a, 0); int n0 = c.n; c.addTeam(L.b, 1); int n1 = c.n - n0; Result r = c.run(); int N = rec.back().n; out.clear();
  push({L.i, L.j, L.ghost, L.stage, L.round, r.winner, n0, n1, N, (int)rec.size()});
  for (int s = 0; s < 2; s++) for (int i = 0; i < MAX_SIDE; i++) { const Team &t = s ? L.b : L.a; if (i < t.n) push({t.u[i].def, t.u[i].star, t.u[i].cell, t.u[i].items[0], t.u[i].items[1], t.u[i].items[2]}); else push({-1, 0, 0, 0, 0, 0}); }
  frames.assign(rec.size() * N * 8, -2); for (size_t f = 0; f < rec.size(); f++) for (int i = 0; i < rec[f].n; i++) { float *q = &frames[(f * N + i) * 8]; auto &u = rec[f].u[i]; q[0] = u.alive ? u.cell : -1; q[1] = u.hp; q[2] = u.mana; q[3] = u.casting; q[4] = u.tgt; q[5] = u.shield; q[6] = u.stun; q[7] = u.atk; }
  return (int)rec.size();
}
// Win rate of one lineup against the other seven boards on a table, for a given placement. cells: one per unit.
__attribute__((export_name("w_placement"))) float w_placement(int t, int seat, const int *cells, int reps, int seed) {
  Game &g = tables[t]; Team me = g.teamOf(g.P[seat]); if (cells) for (int i = 0; i < me.n; i++) me.u[i].cell = cells[i]; float w = 0; int n = 0; Rng r(seed);
  for (int k = 0; k < reps; k++) for (int j = 0; j < SEATS; j++) { if (j == seat || !g.P[j].alive) continue; Player q = g.P[j]; q.corner = (int8_t)r.below(2); Combat c(*S, r.next()); c.addTeam(me, 0); c.addTeam(g.teamOf(q), 1); Result x = c.run(); w += x.winner == 0 ? 1.f : x.winner < 0 ? 0.5f : 0.f; n++; }
  return n ? w / n : 0;
}
__attribute__((export_name("w_team"))) int w_team(int t, int seat) { Team m = tables[t].teamOf(tables[t].P[seat]); out.clear(); for (int i = 0; i < m.n; i++) push({m.u[i].def, m.u[i].star, m.u[i].cell, m.u[i].items[0], m.u[i].items[1], m.u[i].items[2]}); return m.n; }
}
