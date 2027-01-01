// How much does placement matter? Takes boards from played games and compares win rates, on fresh fights, of:
// the formation as it is, three random moves, the best of the six formations, three moves found by local search, and both together.
// usage: placement DATA.TXT RATE.BIN WEIGHTS.F32|- HID K BOARDS SEED STAGE ROUND     (weights from train/net.py `ORDER`; "-" uses scripted players)
#include "../engine/wasm.cpp"
#include <cstdio>
#include <fstream>
#include <sstream>
static std::string slurp(const std::string &p) { std::ifstream f(p, std::ios::binary); std::stringstream s; s << f.rdbuf(); return s.str(); }
// Win rate against the listed boards. The same seed gives the same fights, so small differences can be seen.
static float win(const Game &g, const Player &p, const std::vector<Team> &foes, int reps, uint64_t seed) {
  Team me = g.teamOf(p); float w = 0; int n = 0; for (int k = 0; k < reps; k++) for (const Team &t : foes) { Combat c(*S, seed + n++ * 7919); c.addTeam(me, 0); c.addTeam(t, 1); int x = c.run().winner; w += x == 0 ? 1.f : x < 0 ? 0.5f : 0.f; } return n ? w / n : 0;
}
struct Step { int role, from, to; };
// Greedy search over the game's own move actions, with more fights for the more promising moves.
static void improve(Game &g, int s, const std::vector<Team> &foes, uint64_t seed, std::vector<Step> *log = nullptr) {
  for (int step = 0; step < MAX_MOVES; step++) {
    struct C { float v; int u, h; }; std::vector<C> c; const Player &p = g.P[s]; int8_t at[MAX_OWN]; g.cellsOf(p, at); for (int u = 0; u < p.no; u++) if (at[u] >= 0) for (int h = 0; h < NHEX; h++) if (h != at[u]) c.push_back({0, u, h});
    auto rate = [&](int reps, uint64_t sd, size_t keep) { for (C &x : c) { Player q = p; g.moveTo(q, x.u, x.h); x.v = win(g, q, foes, reps, sd); } std::stable_sort(c.begin(), c.end(), [](const C &a, const C &b) { return a.v > b.v; }); if (c.size() > keep) c.resize(keep); };
    int one = std::max(1, 12 / (int)foes.size()); rate(one, seed + step * 101, 24); rate(one * 4, seed + step * 101 + 50021, 5); rate(one * 14, seed + step * 101 + 90001, 1);
    if (c.empty() || c[0].v <= win(g, p, foes, one * 14, seed + step * 101 + 90001) + 0.01f) return;
    if (log) log->push_back({S->units[p.own[c[0].u].def].role == TANK ? 0 : S->units[p.own[c[0].u].def].range >= 3 ? 2 : 1, at[c[0].u], c[0].h});
    for (int a : {(int)A_MOVE, A_UNIT0 + c[0].u, A_HEX0 + c[0].h}) { if (!g.legal(s, a)) { printf("illegal move\n"); exit(1); } g.act(s, a); }
  }
}
int main(int argc, char **v) {
  if (argc < 10) return 2; std::string txt = slurp(v[1]), rt = slurp(v[2]), mb = v[3][0] == '-' ? "" : slurp(v[3]); int boards = atoi(v[6]), seed = atoi(v[7]), st = atoi(v[8]), rd = atoi(v[9]);
  std::vector<float> zero; const float *w = (const float *)mb.data(); if (mb.empty()) { zero.assign(4000000, 0); w = zero.data(); } w_init(txt.data(), (int)txt.size(), (const float *)rt.data(), w, atoi(v[4]), atoi(v[5]));
  const int V = 5; const char *name[V] = {"formation as it is", "three random moves", "best formation", "three searched moves", "best formation + three moves"}; std::vector<float> R[2][V]; std::vector<Step> log; std::vector<Team> other;
  for (int q = 0, done = 0; done < boards && q < boards * 4; q++) {
    Game g(S, (uint64_t)(seed + q) * 7919 + 13); Rng r(seed + q); auto stop = [&](const Game &x) { return x.stage > st || (x.stage == st && x.round >= rd); };
    if (!mb.empty()) play(g, r, -1, nullptr, stop); else while (!g.over && !stop(g)) for (int s = 0; s < SEATS; s++) { bool fin = false; while (g.P[s].alive && !g.P[s].ended && !fin) fin = g.act(s, bot(g, s, 2 + s % 3, r)); if (fin) { g.resolve(); break; } }
    if (g.over || g.stage != st || g.round != rd) continue; std::vector<Team> mine[SEATS], all; for (int s = 0; s < SEATS; s++) if (g.P[s].alive) { all.push_back(g.teamOf(g.P[s])); for (int j = 0; j < SEATS; j++) if (g.likely(s, j)) mine[s].push_back(g.teamOf(g.P[j])); }
    if (!other.empty()) for (int s = q % 4; s < SEATS && done < boards; s += 4) {
      if (!g.P[s].alive || mine[s].empty()) continue; done++; g.P[s].phase = PH_PLAN; g.P[s].nw = 0; uint64_t sd = (uint64_t)(seed + q) * 1000003 + s; Game x[V] = {g, g, g, g, g};
      for (int k = 0; k < MAX_MOVES; k++) for (int z = 0; z < 3; z++) { uint8_t m[N_ACT]; x[1].maskOf(s, m); int a = A_MOVE; if (z) do a = r.below(N_ACT); while (!m[a]); x[1].act(s, a); }
      int bf = g.P[s].form; float bv = -1; for (int f = 0; f < NFORM; f++) { Player p = g.P[s]; if (f != p.form) g.setForm(p, f); float y = win(g, p, mine[s], 16, sd + 7); if (y > bv) { bv = y; bf = f; } } for (int z : {2, 4}) if (bf != g.P[s].form) x[z].setForm(x[z].P[s], bf);
      improve(x[3], s, mine[s], sd + 77, &log); improve(x[4], s, mine[s], sd + 99);
      for (int z = 0; z < V; z++) { R[0][z].push_back(win(x[z], x[z].P[s], mine[s], 240 / (int)mine[s].size(), sd + 1000000007)); R[1][z].push_back(win(x[z], x[z].P[s], other, 240 / (int)other.size(), sd + 2000000011)); }
    }
    other = all;
  }
  const char *who[2] = {"likely next opponents", "boards from another game"};
  for (int k = 0; k < 2; k++) for (int z = 0; z < V; z++) { const auto &a = R[k][z], &b = R[k][0]; double n = a.size(), m = 0, d = 0, dd = 0; for (size_t i = 0; i < a.size(); i++) { m += a[i]; double e = a[i] - b[i]; d += e; dd += e * e; } m /= n; d /= n; printf("%-26s %-30s boards %.0f  win rate %.4f  gain %+.4f  se %.4f\n", who[k], name[z], n, m, d, std::sqrt(std::max(0., dd / n - d * d) / n)); }
  for (const Step &z : log) printf("step %s row %d col %d -> row %d col %d\n", z.role == 0 ? "tank" : z.role == 1 ? "melee" : "ranged", z.from / 7, z.from % 7, z.to / 7, z.to % 7);
}
