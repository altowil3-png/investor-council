// What a player sees, as numbers for the network, plus scripted opponents.
#pragma once
#include "game.hpp"

namespace tft {

inline int nU(const FullSet &S) { return (int)S.units.size(); }
inline int nT(const FullSet &S) { return (int)S.traits.size(); }
constexpr int G_GLOBAL = 48, SLOT_F = 4;
inline int obsDim(const FullSet &S) { return G_GLOBAL + 4 * nU(S) + 2 * nT(S); }

inline void observe(const Game &g, int s, float *o, int32_t *ids, float *sf) {
  const FullSet &S = *g.S; const Player &p = g.P[s];
  int U = nU(S), T = nT(S);
  std::memset(o, 0, sizeof(float) * obsDim(S));
  int k = 0; auto put = [&](float v) { o[k++] = v; };
  for (int i = 1; i <= 7; i++) put(std::min(g.stage, 7) == i);
  put(g.round / 7.f); put(g.pvp()); put(p.level / 10.f);
  int need = p.level < S.R.maxLevel ? S.R.xpNeed[p.level] : 1;
  put((float)p.xp / need); put((need - p.xp) / 80.f);
  put(p.gold / 50.f); put(std::min(5, p.gold / 10) / 5.f); put((p.gold % 10) / 10.f);
  put(p.hp / 100.f); put(std::max(0, p.streak) / 6.f); put(std::max(0, -p.streak) / 6.f);
  put(g.alive / 8.f); put(p.acts / 30.f); put(p.rolls / 15.f); put(p.ni / 8.f); put(p.bench() / 9.f);
  put(p.strength / 30.f); put(p.lastDmg / 20.f); put(p.lastWin);
  float ms = 0; int rank = 0, c = 0; int ord[SEATS], m = 0;
  for (int i = 0; i < SEATS; i++) if (i != s && g.P[i].alive) { ms += g.P[i].strength; rank += g.P[i].hp > p.hp; c++; ord[m++] = i; }
  put(c ? ms / c / 30.f : 0); put(c ? (p.strength - ms / c) / 10.f : 0); put(rank / 7.f);
  std::sort(ord, ord + m, [&](int a, int b) { return g.P[a].hp != g.P[b].hp ? g.P[a].hp > g.P[b].hp : a < b; });
  for (int i = 0; i < 6; i++) { if (i < m) { put(g.P[ord[i]].hp / 100.f); put(g.P[ord[i]].level / 10.f); put(g.P[ord[i]].strength / 30.f); } else k += 3; }
  k = G_GLOBAL;
  float *own = o + k, *brd = own + U, *star = brd + U, *left = star + U, *tc = left + U, *tt = tc + T;
  int cnt[MAX_TRAITS] = {0};
  for (int i = 0; i < p.no; i++) {
    const Own &w = p.own[i];
    bool first = true; for (int j = 0; j < i; j++) first &= !(p.own[j].def == w.def && p.own[j].board);
    own[w.def] += gold3(w.star) / 9.f; brd[w.def] = std::max(brd[w.def], (float)w.board); star[w.def] = std::max(star[w.def], w.star / 3.f);
    if (w.board && first) for (int t : S.units[w.def].traits) cnt[t] += S.traits[t].byStars ? w.star : 1;
  }
  for (int i = 0; i < U; i++) { int cst = S.units[i].cost; left[i] = cst <= 5 ? (float)g.pool[i] / S.R.copies[cst - 1] : 0; }
  for (int t = 0; t < T; t++) { int q = Combat::tierOf(S.traits[t], cnt[t]); tc[t] = cnt[t] / 8.f; tt[t] = (q + 1) / 4.f; }
  for (int i = 0; i < SHOP; i++) {
    int d = p.shop[i]; ids[i] = d + 1; float *f = sf + i * SLOT_F;
    f[0] = d >= 0 ? S.units[d].cost / 5.f : 0; f[1] = d >= 0 ? g.copies(p, d, 1) / 2.f : 0; f[2] = d >= 0 ? g.copies(p, d, 2) / 2.f : 0; f[3] = d >= 0 && p.gold - S.units[d].cost >= 50;
  }
  for (int i = 0; i < MAX_OWN; i++) {
    bool h = i < p.no; ids[SHOP + i] = h ? p.own[i].def + 1 : 0; float *f = sf + (SHOP + i) * SLOT_F;
    f[0] = h ? p.own[i].star / 3.f : 0; f[1] = h ? p.own[i].board : 0; f[2] = h ? (p.own[i].it[0] >= 0) + (p.own[i].it[1] >= 0) + (p.own[i].it[2] >= 0) : 0; f[3] = h ? g.copies(p, p.own[i].def, p.own[i].star) / 2.f : 0;
  }
}

// Scripted opponents used as fixed yardsticks.
// 1 random, 2 spends everything every round, 3 saves to 50 and levels on the standard curve, 4 slow-rolls for upgrades.
inline int bot(Game &g, int s, int kind, Rng &r) {
  const FullSet &S = *g.S; Player &p = g.P[s];
  if (kind == 1) { int a; do a = r.below(A_SELL0); while (!g.legal(s, a)); return p.acts > 8 ? (int)A_END : a; }
  int best = -1; float bv = 0;
  for (int i = 0; i < SHOP; i++) {
    if (!g.legal(s, A_BUY0 + i)) continue;
    int d = p.shop[i], c1 = g.copies(p, d, 1), c2 = g.copies(p, d, 2);
    float v = c1 == 2 ? 10 : c1 == 1 ? 4 : c2 ? 3 : 0;
    Player q = p; q.gold = 0; g.gain(q, d); g.arrange(q);
    v += 2.5f * (q.strength - p.strength);
    bool poor = kind != 2 && g.stage >= 3 && p.hp > 40 && p.gold - S.units[d].cost < 50 && p.gold >= 50;
    if (v < (poor ? 3.f : 1.f)) continue;
    if (v > bv) { bv = v; best = A_BUY0 + i; }
  }
  if (best >= 0) return best;
  if (p.bench() >= 7) { int k = -1; float lo = 1e9; for (int i = 0; i < p.no; i++) if (!p.own[i].board) { float v = S.unitR[p.own[i].def][p.own[i].star - 1] + g.copies(p, p.own[i].def, 1); if (v < lo) { lo = v; k = i; } } if (k >= 0) return A_SELL0 + k; }
  if (kind == 2) { if (g.legal(s, A_XP) && p.acts % 2 == 0) return A_XP; return g.legal(s, A_ROLL) ? A_ROLL : A_END; }
  static const int want[8][8] = {{0}, {1, 1, 1, 1, 2, 2, 3, 3}, {4, 4, 4, 4, 5, 5, 5, 5}, {5, 5, 6, 6, 6, 6, 6, 6}, {7, 7, 8, 8, 8, 8, 8, 8}, {8, 8, 8, 8, 8, 9, 9, 9}, {9, 9, 9, 9, 9, 9, 9, 10}, {9, 9, 9, 9, 10, 10, 10, 10}};
  int w = want[std::min(g.stage, 7)][g.round]; if (kind == 4) w = std::min(w, g.stage >= 5 ? 8 : 6);
  bool weak = p.hp < 35;
  int floor = g.stage <= 2 ? 10 : weak ? 0 : kind == 3 && g.stage == 4 && p.level >= 8 ? 10 : 50;
  if (p.level < w && g.legal(s, A_XP) && p.gold - 4 >= (weak ? 0 : g.stage <= 3 ? 10 : 0)) return A_XP;
  if (g.stage >= 3 && p.gold - 2 >= floor && g.legal(s, A_ROLL)) return A_ROLL;
  return A_END;
}

}  // namespace tft
