// Browser build: the same simulator plus a small network evaluator, one thread per worker.
#include "mind.hpp"
#include <memory>
using namespace tft;

namespace {
FullSet *S = nullptr;

Mind net;
std::vector<Game> tables;
std::vector<int> out;
std::vector<FightLog> fightLog;
std::vector<float> frames;

struct Plan { int level = 0, floor = -2; std::vector<int> force; };       // floor -2: no restriction, -1: never roll; force: first actions, in order
int choose(const Game &g, int s, Rng &r, const Plan *pl) {
  float lg[N_ACT]; net.run(g, s, lg); const Player &p = g.P[s];
  if (!pl || pl->floor < -1 || p.phase != PH_PLAN) return net.sample(lg, r, 1.3f);
  if (p.level < pl->level && g.legal(s, A_XP)) return A_XP;
  lg[A_XP] = lg[A_ROLL] = -1e9f; int a = net.sample(lg, r, 1.3f);
  return a == A_END && pl->floor >= 0 && (p.gold - 2 >= pl->floor || p.freeRolls > 0) && g.legal(s, A_ROLL) ? (int)A_ROLL : a;
}
bool goalRound(const Game &g) { return g.round == 1 && g.stage >= 2 && g.stage <= 4; }
// For a game to watch: every seat takes its own favourite among the targets nobody else holds, leaving out the ones just watched and others built on the same trait.
bool watched(int c, const int *skip, int ns) { auto base = [](int k) { return k >= Game::META0 ? S->metas[k - Game::META0].main : k; }; for (int i = 0; i < ns; i++) if (skip[i] >= 0 && skip[i] < Game::META0 + (int)S->metas.size() && base(skip[i]) == base(c)) return true; return false; }
void dealGoals(Game &g, Rng &r, const int *skip, int ns) {
  int ord[SEATS]; for (int i = 0; i < SEATS; i++) { int j = r.below(i + 1); ord[i] = ord[j]; ord[j] = i; }
  if (g.stage == 2) for (Player &p : g.P) g.setTarget(p, -1);
  for (int s : ord) {
    Player &p = g.P[s]; if (!p.alive || p.ended) continue; auto v = net.goalValues(g, s); float top = -1e9f, t = 0;
    for (size_t i = 0; i < v.size(); i++) { int c = Mind::option(*S, (int)i); bool out = watched(c, skip, ns); for (int z = 0; z < SEATS; z++) out |= z != s && g.P[z].alive && g.code(g.P[z]) == c; if (out) v[i] = -1e9f; else if (g.stage > 2 && c == g.code(p)) v[i] += Mind::STICK; top = std::max(top, v[i]); }
    if (top < -1e8f) continue; for (float &x : v) t += x = x < -1e8f ? 0 : std::exp((x - top) / 0.06f); float z = r.uni() * t; int pick = -1; for (size_t i = 0; i < v.size(); i++) if (v[i] > 0) { pick = (int)i; if ((z -= v[i]) < 0) break; }
    g.setTarget(p, Mind::option(*S, pick)); g.arrange(p);
  }
}
// Plays until the game ends, or until `stop` says so at the start of a round.
template <class Stop> void play(Game &g, Rng &r, int hero, const Plan *pl, Stop stop, bool keepGoal = false) {
  int st = g.stage, rd = g.round;
  while (!g.over) {
    if (stop(g)) return; bool first = g.stage == st && g.round == rd;
    if (goalRound(g)) for (int s = 0; s < SEATS; s++) if (g.P[s].alive && !g.P[s].ended && !(s == hero && first && keepGoal)) net.chooseGoal(g, s, r, 0.06f);
    for (int s = 0; s < SEATS; s++) {
      bool fin = false, mine = s == hero && pl && first; int used = 0;
      while (g.P[s].alive && !g.P[s].ended && !fin) {
        if (mine && pl->level) g.P[s].bot = g.P[s].level < pl->level;         // the person may level even where the target says to stay
        if (mine && used < 300) g.P[s].acts = std::min(g.P[s].acts, 60);      // a plan is carried out in full, past the usual action cap
        int a = mine && used < (int)pl->force.size() ? pl->force[used] : choose(g, s, r, mine ? pl : nullptr); used++; fin = g.act(s, a);
      }
      if (mine) g.P[s].bot = false; if (fin) { g.resolve(); break; }
    }
  }
}
void push(std::initializer_list<int> v) { out.insert(out.end(), v); }
void dumpSeat(const Game &g, int s) {
  const Player &p = g.P[s]; push({g.stage, g.round, p.hp, p.gold, p.level, p.xp, p.streak, p.ni, p.no, (int)(p.strength * 100), p.phase, g.code(p), p.freeRolls, g.slots(p), p.na, g.need(p), g.event, p.form});
  for (int d : p.shop) out.push_back(d); for (int i = 0; i < NAUG; i++) out.push_back(p.phase == PH_AUG ? p.offer[i] : -1); for (int i = 0; i < p.na; i++) out.push_back(p.augs[i]);
  for (int i = 0; i < p.ni; i++) out.push_back(p.inv[i]); for (int i = 0; i < p.no; i++) push({p.own[i].def, p.own[i].star, p.own[i].board, p.own[i].it[0], p.own[i].it[1], p.own[i].it[2]});
  for (int i = 0; i < SEATS; i++) push({g.P[i].alive ? std::max(0, g.P[i].hp) : 0, g.P[i].level, (int)(g.P[i].strength * 100)});
  for (int i = 0; i < NCAR; i++) push({p.phase == PH_CAR ? g.carUnit[i] : -1, p.phase == PH_CAR ? g.carItem[i] : -1});
  Cand c[NCAND]; int k = p.phase == PH_PLAN && p.ni ? g.cands(p, c) : 0; out.push_back(k); for (int i = 0; i < k; i++) out.push_back(c[i].item); for (size_t i = 0; i < g.S->locks.size(); i++) out.push_back(p.open >> i & 1 ? 100 : (int)(100 * std::min(0.99f, g.progress(p, g.S->locks[i]))));
}
// One readable step: kind (1 roll, 2 level, 3 buy, 4 sell, 5 make item, 6 give it to, 7 augment, 8 reroll augment, 9 carousel, 10 formation, 11 lock, 12 remover, 13 reforger, 14 take an offered item, 15 mixer setting, 16 True Damage: 0 cash out or 1 keep rising, with the Bling, 17 scroll: 1 Prayer or 2 Beast, 20 move a champion to a hex), subject, detail.
void describe(const Game &g, int s, int a, int *d) {
  const Player &p = g.P[s]; d[1] = d[2] = -1; if (p.phase == PH_MOVE || a == A_MOVE) { d[0] = 0; return; } if (a >= A_HEX0 && a <= A_HEXN) { d[0] = 20; d[1] = p.own[p.mover].def; d[2] = a - A_HEX0; return; }      // picking the champion is half a step, told together with its hex
  d[0] = a == A_END ? 0 : a == A_ROLL ? 1 : a == A_XP ? 2 : a < A_UNIT0 ? 3 : a < A_ITEM0 ? (p.phase == PH_GIVE ? 6 : 4) : a < A_AUG0 ? 5 : a < A_AUGR0 ? 7 : a < A_CAR0 ? 8 : a < A_FORM0 ? 9 : a < A_LOCK ? 10 : a == A_LOCK ? 11 : a < A_PICK0 ? 0 : p.phase != PH_PICK ? 15 : p.picking < OF_CASH ? 14 : p.picking == OF_CASH ? 16 : 17; d[1] = d[2] = -1; if (a >= A_PICK0) { int i = a - A_PICK0; d[1] = d[0] == 14 ? p.pick[i] : d[0] == 17 ? i + 1 : i; if (d[0] == 16) d[2] = (int)p.bling; } if (d[0] == 6 && p.tool) { d[0] = 11 + p.tool; d[1] = p.own[a - A_UNIT0].def; d[2] = p.own[a - A_UNIT0].star; }
  if (d[0] == 3) d[1] = p.shop[a - A_BUY0]; if (d[0] == 4 || d[0] == 6) { d[1] = p.own[a - A_UNIT0].def; d[2] = p.own[a - A_UNIT0].star; } if (d[0] == 5) { Cand c[NCAND]; int k = g.cands(p, c); if (a - A_ITEM0 < k) d[1] = c[a - A_ITEM0].item; } if (d[0] == 7) d[1] = p.offer[a - A_AUG0]; if (d[0] == 8) d[1] = a - A_AUGR0; if (d[0] == 9) { d[1] = g.carUnit[a - A_CAR0]; d[2] = g.carItem[a - A_CAR0]; } if (d[0] == 10) d[1] = a - A_FORM0;
}
int starOf(const Player &p, int def) { int st = 0; for (int i = 0; i < p.no; i++) if (p.own[i].def == def) st = std::max(st, (int)p.own[i].star); return st; }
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
  S->rateIdeal(); net.load(weights, U, I, (int)S->augs.size(), obsDim(*S), hid, k); return U * 1000 + T;
}
// Fresh self-play tables, stopped at the start of a round. Returns how many reached it.
__attribute__((export_name("w_tables"))) int w_tables(int stage, int round, int n, int seed) {
  tables.clear(); for (int tries = 0; (int)tables.size() < n && tries < n * 3; tries++) { Game g(S, (uint64_t)seed * 1000003 + tries); Rng r(seed * 77 + tries); play(g, r, -1, nullptr, [&](const Game &q) { return q.stage > stage || (q.stage == stage && q.round >= round); }); if (!g.over && g.stage == stage && g.round == round) tables.push_back(g); }
  return (int)tables.size();
}
__attribute__((export_name("w_state"))) int w_state(int t, int seat) { out.clear(); dumpSeat(tables[t], seat); return (int)out.size(); }
// units: [n][5] = champion, star, three items. shop: 5 champions or -1; shop[0] == -2 draws a random one. goal -2: let the network pick.
__attribute__((export_name("w_seat"))) void w_seat(int t, int seat, int hp, int gold, int level, int xp, int streak, int goal, const int *un, int n, const int *inv, int ni, const int *shop, const int *augs, int na) {
  Game &g = tables[t]; Player &p = g.P[seat]; g.clearShop(p); while (p.no) g.drop(p, 0, false);
  p.hp = hp; p.gold = gold; p.level = level; p.xp = xp; p.streak = streak; p.ni = p.acts = p.rolls = p.na = p.teamPlus = p.freeRolls = 0; p.ended = false; p.alive = true; p.phase = PH_PLAN; p.hold = -1; p.nw = p.mix = p.tool = p.moves = 0;
  for (int i = 0; i < na && p.na < MAX_AUG; i++) { int k = p.na++; p.augs[k] = (int16_t)augs[i]; p.memo[k] = -1; p.tally[k] = 0; const auto &ops = S->augs[augs[i]].ops; for (size_t z = 0; z < ops.size() && z < MAX_OPS; z++) { p.left[k][z] = (int8_t)std::min(120, ops[z].arg); if (ops[z].kind == K_TEAMSIZE || ops[z].kind == K_CAP || ops[z].kind == K_NOINTEREST || ops[z].kind == K_XPBONUS || ops[z].kind == K_XPCOST) g.reward(p, ops[z]); } }
  for (int i = 0; i < n && p.no < MAX_OWN - 1; i++) { Own &o = p.own[p.no++]; o = Own(); o.def = (int16_t)un[i * 5]; o.star = (int8_t)un[i * 5 + 1]; o.board = 0; for (int k = 0; k < 3; k++) o.it[k] = (int16_t)un[i * 5 + 2 + k]; g.pool[o.def] -= gold3(o.star); int l = S->lockOf[o.def]; if (l >= 0) p.open |= 1ull << l; }
  for (int i = 0; i < ni && p.ni < MAX_INV; i++) p.inv[p.ni++] = (int16_t)inv[i];
  if (shop[0] == -2) g.rollShop(p); else for (int i = 0; i < SHOP; i++) { p.shop[i] = (int16_t)shop[i]; if (shop[i] >= 0) g.pool[shop[i]]--; }
  Rng r(t + 5); g.arrange(p); if (goal == -2) net.chooseGoal(g, seat, r, 0); else { g.setTarget(p, goal); g.arrange(p); }
}
// How promising each target trait looks: pairs of trait and value times 1000.
__attribute__((export_name("w_goals"))) int w_goals(int t, int seat) { auto v = net.goalValues(tables[t], seat); out.clear(); for (size_t i = 0; i < v.size(); i++) push({Mind::option(*S, (int)i), (int)(v[i] * 1000)}); return (int)v.size(); }
// Follow a plan this round (and optionally a target trait or fixed first actions), then let the network finish. Returns final place.
__attribute__((export_name("w_rollout"))) int w_rollout(int t, int seat, int seed, int level, int floor, int goal, const int *force, int nf) {
  static std::unique_ptr<Game> g; if (!g) g.reset(new Game(tables[t])); else *g = tables[t]; g->rng = Rng(seed); Rng r(seed * 31 + 7); Plan pl; pl.level = level; pl.floor = floor; pl.force.assign(force, force + nf); if (goal > -2) { g->setTarget(g->P[seat], goal); g->arrange(g->P[seat]); }
  play(*g, r, seat, &pl, [&](const Game &q) { return !q.P[seat].alive; }, true); return g->P[seat].place;
}
// Inputs and outputs of the network for one seat, used to check this build against the trained model.
__attribute__((export_name("w_eval"))) int w_eval(int t, int seat) { float lg[N_ACT]; std::vector<int32_t> ids; float v = net.run(tables[t], seat, lg, &frames, &ids); frames.insert(frames.end(), lg, lg + N_ACT); frames.push_back(v); out.assign(ids.begin(), ids.end()); return (int)frames.size(); }
// What the network itself does this round: steps of [kind, subject, detail, gold].
__attribute__((export_name("w_policy"))) int w_policy(int t, int seat, int seed) {
  Game g = tables[t]; Rng r(seed); out.clear(); Player &p = g.P[seat];
  for (int k = 0; k < 90; k++) { float lg[N_ACT]; net.run(g, seat, lg); int a = net.sample(lg, r, 3.f), d[3]; if (a == A_END) break; describe(g, seat, a, d); int had = starOf(p, d[1]); if (d[0] == 9) { push({9, d[1], d[2], p.gold}); break; } g.act(seat, a); if (d[0] == 3) { int st = starOf(p, d[1]); d[2] = st > had && had ? st + 10 : st; } if (d[0] == 2) d[2] = p.level; if (d[0]) push({d[0], d[1], d[2], p.gold}); }
  return (int)out.size() / 4;
}
// Full recorded game. skip: targets watched lately, kept out of this game. out: per decision [seat, stage, round, kind, subject, detail, gold, level, hp, xp, streak, goal], then places and the event.
__attribute__((export_name("w_game"))) int w_game(int seed, const int *skip, int ns) {
  std::unique_ptr<Game> gp(new Game(S, (uint64_t)seed * 7919 + 13)); Game &g = *gp; fightLog.clear(); g.trace = &fightLog; Rng r(seed); out.clear(); int n = 0; for (Player &p : g.P) if (p.goal >= 0 && watched(g.code(p), skip, ns)) g.setTarget(p, -1);
  while (!g.over) {
    if (goalRound(g)) dealGoals(g, r, skip, ns);
    for (int s = 0; s < SEATS; s++) {
      Player &p = g.P[s]; bool fin = false;
      while (p.alive && !p.ended && !fin) { int a = choose(g, s, r, nullptr), d[3], gold = p.gold, lv = p.level; describe(g, s, a, d); int had = d[0] == 3 ? starOf(p, d[1]) : 0; fin = g.act(s, a); if (d[0] == 3) { int st = starOf(p, d[1]); d[2] = st > had && had ? st + 10 : st; } if (d[0] == 2) d[2] = p.level; push({s, g.stage, g.round, d[0], d[1], d[2], gold, lv, p.hp, p.xp, p.streak, g.code(p)}); n++; }
      if (fin) { g.resolve(); break; }
    }
  }
  for (int s = 0; s < SEATS; s++) out.push_back(g.P[s].place); out.push_back(g.event); return n;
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
  for (int k = 0; k < reps; k++) for (int j = 0; j < SEATS; j++) { if (j == seat || !g.P[j].alive) continue; Player q = g.P[j]; g.setForm(q, r.below(2)); Combat c(*S, r.next()); c.addTeam(me, 0); c.addTeam(g.teamOf(q), 1); Result x = c.run(); w += x.winner == 0 ? 1.f : x.winner < 0 ? 0.5f : 0.f; n++; }
  return n ? w / n : 0;
}
__attribute__((export_name("w_team"))) int w_team(int t, int seat) { Team m = tables[t].teamOf(tables[t].P[seat]); out.clear(); for (int i = 0; i < m.n; i++) push({m.u[i].def, m.u[i].star, m.u[i].cell, m.u[i].items[0], m.u[i].items[1], m.u[i].items[2]}); return m.n; }
}
