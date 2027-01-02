// How much each augment adds to a finished real comp: share of fights won against all the others, same seeds with and without it.
// Augments that change no fight are skipped after one pass. Run by compaug.py. usage: SET RATE MIND BOARDS COMP STAGE REPS FROM TO
#include "../../engine/wasm.cpp"
#include <cstdio>
#include <fstream>
#include <sstream>
static std::string slurp(const std::string &p) { std::ifstream f(p, std::ios::binary); std::stringstream s; s << f.rdbuf(); return s.str(); }
int main(int, char **v) {
  std::string txt = slurp(v[1]), rt = slurp(v[2]); std::vector<float> w(735194, 0.f); w_init(txt.data(), (int)txt.size(), (const float *)rt.data(), w.data(), 320, 64);
  std::ifstream f(v[4]); int n; f >> n; std::vector<std::vector<int>> B(n); for (auto &b : B) { int m; f >> m; b.resize(m * 5); for (int &x : b) f >> x; }
  int me = atoi(v[5]), stage = atoi(v[6]), reps = atoi(v[7]), lo = atoi(v[8]), hi = atoi(v[9]);
  double base = 0, H0 = 0; for (int a = -1; a < hi; a++) { if (a >= 0 && a < lo) continue; double W = 0, N = 0, D = 0, Hh = 0;
    Game g(S, 5); g.stage = stage; g.round = 1; auto put = [&](int s, const std::vector<int> &b, int aug) { Player &p = g.P[s]; while (p.no) g.drop(p, 0, false); p.na = 0; p.ni = 0; p.alive = true; p.level = std::min(10, std::max(7, (int)b.size() / 5)); p.gold = 20; p.hp = 60; if (aug >= 0) { p.na = 1; p.augs[0] = (int16_t)aug; p.memo[0] = -1; p.tally[0] = 0; for (size_t z = 0; z < S->augs[aug].ops.size() && z < MAX_OPS; z++) p.left[0][z] = (int8_t)std::min(120, S->augs[aug].ops[z].arg); }
      for (size_t i = 0; i < b.size() / 5; i++) { Own &o = p.own[p.no++]; o = Own(); o.def = (int16_t)b[i * 5]; o.star = (int8_t)b[i * 5 + 1]; for (int k = 0; k < 3; k++) o.it[k] = (int16_t)b[i * 5 + 2 + k]; } g.arrange(p); return g.teamOf(p); };
    Team t = put(0, B[me], a);
    bool same = false; for (int pass = 0; pass < 2 && !same; pass++) { for (int o = 0; o < n; o++) if (o != me) { Team e = put(1, B[o], -1); for (int r = pass; r < (pass ? reps : 1); r++) { Combat c(*S, 1000003ull * o + r * 7919 + 17); c.addTeam(t, 0); c.addTeam(e, 1); Result z = c.run(); Hh += z.time + z.hpfrac[0] * 3 + z.hpfrac[1] * 7 + z.winner; W += z.winner == 0; D += z.winner < 0; N++; } } if (!pass) { if (a < 0) H0 = Hh; else same = Hh == H0; } }
    if (a < 0) base = (W + D / 2) / N;    printf("%d %.4f %.0f %d\n", a, same ? base : (W + D / 2) / N, same ? 0. : N, t.n); fflush(stdout); }
}
