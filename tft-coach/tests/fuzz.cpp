// Random fights and games under the address and undefined-behaviour sanitizers.
#include "../engine/observe.hpp"
#include <cstdio>
#include <cstdlib>
using namespace tft;
int main(int argc, char **argv) {
  FullSet S; S.load(argv[1]); uint64_t seed = argc > 2 ? atoll(argv[2]) : 1; int nf = argc > 3 ? atoi(argv[3]) : 20000, ng = argc > 4 ? atoi(argv[4]) : 30; Rng r(seed); int U = nU(S), I = (int)S.items.size(); long wins = 0;
  for (int k = 0; k < nf; k++) {
    Combat c(S, seed + k);
    for (int s = 0; s < 2; s++) { Team t; t.stage = 2 + r.below(5); t.level = 4 + r.below(7); t.hp = 1 + r.below(100); int n = 1 + r.below(12); for (int i = 0; i < n; i++) { Placed &u = t.u[t.n++]; u.def = r.below(U); u.star = 1 + r.below(3); for (int &q : u.items) q = r.below(3) ? r.below(I) : -1; } Game::place(S, t, r.below(NFORM)); int m = r.below(4); while (m--) for (const AugOp &o : S.augs[r.below((int)S.augs.size())].ops) { if (o.kind == K_STAT) t.mod(CM_STAT, (int)o.v[0], o.v[1], o.v[2], o.v[3]); if (o.kind == K_TALLY && (int)o.v[0] != CO_IDOL) t.mod(CM_STAT, (int)o.v[0], o.v[1], o.v[2] * 5); if (o.kind == K_TALLY && (int)o.v[0] == CO_IDOL) t.mod(CM_FX, FX_IDOLGROW, o.v[1], o.v[2] * 5); if (o.kind == K_GROW) t.mod(CM_GROW, (int)o.v[0], o.v[1], o.v[2], o.v[3]); if (o.kind == K_FX) t.mod(CM_FX, (int)o.v[0], o.v[1], o.v[2], o.v[3]); } if (r.below(8) == 0) t.prism = 0xffffffff; if (r.below(8) == 0) t.dummy = 4000; for (auto &q : t.boost) q = r.below(3); c.addTeam(t, s); }
    Result x = c.run(); wins += x.winner == 0; for (int i = 0; i < c.n; i++) if (!(x.dealt[i] >= 0 && x.dealt[i] < 1e10f)) { printf("bad damage %f by %s in fight %d\n", x.dealt[i], c.u[i].d->id.c_str(), k); return 1; }
  }
  std::vector<float> o(obsDim(S)), tf(NTOK * TOK_F); std::vector<int32_t> ids(N_IDS); long acts = 0;
  for (int k = 0; k < ng; k++) { Game g(&S, seed * 977 + k); while (!g.over) for (int s = 0; s < SEATS; s++) { bool fin = false; while (g.P[s].alive && !g.P[s].ended && !fin) { uint8_t m[N_ACT]; g.maskOf(s, m); observe(g, s, o.data(), ids.data(), tf.data()); int a; if (m[A_END] && r.below(12) == 0) a = A_END; else do a = r.below(N_ACT); while (!m[a]); fin = g.act(s, a); acts++; } if (fin) { g.resolve(); break; } } }
  printf("ok: %d fights (%.3f won by side 0), %d games, %ld actions\n", nf, (double)wins / nf, ng, acts);
}
