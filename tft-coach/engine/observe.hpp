// What a player sees, as numbers for the network, plus scripted opponents.
#pragma once
#include "game.hpp"

namespace tft {

inline int nU(const FullSet &S) { return (int)S.units.size(); }
inline int nT(const FullSet &S) { return (int)S.traits.size(); }
constexpr int G_GLOBAL = 84 + N_EVENTS + 1, NTOK = SHOP + MAX_OWN + NCAND + NAUG + NCAR, TOK_F = 13, N_IDS = NTOK * 3 + MAX_AUG, PK_OBS = 15;      // PK_OBS: the choose-one block
constexpr int PLACE_F = 8 + 2 * NHEX + 18;      // placement block, after it: the move in progress, own board by hex, and where likely opponents stand
inline int placeAt(const FullSet &S) { return G_GLOBAL + 4 * nU(S) + 3 * nT(S) + 2 + S.nComp + 2 * (int)S.locks.size() + 6 + nT(S) + NFORM + PK_OBS; }      // where that block starts
inline int obsDim(const FullSet &S) { return placeAt(S) + PLACE_F; }

// Tokens in order: shop slots, owned units, items that could be placed, offered augments, carousel picks.
// Each has three ids (champion, item, augment; 0 = none) and a few facts. The last ids are the augments already taken.
// Placement: own board by hex, then the players the next fight can be against, seen from this side (boards face each other turned half a circle).
inline void observePlaces(const Game &g, int s, const int8_t *at, float *o) {
  const FullSet &S = *g.S; const Player &p = g.P[s]; auto held = [](const int16_t *it) { return (it[0] >= 0) + (it[1] >= 0) + (it[2] >= 0); };
  o[0] = (MAX_MOVES - p.moves) / (float)MAX_MOVES; o[1] = p.phase == PH_MOVE; o[2] = p.phase == PH_HEX;
  if (p.phase == PH_HEX) { const Own &w = p.own[p.mover]; const UnitDef &d = S.units[w.def]; o[3] = at[p.mover] / 7 / 3.f; o[4] = at[p.mover] % 7 / 6.f; o[5] = d.role == TANK; o[6] = d.range >= 3; o[7] = held(w.it) / 3.f; }
  float *tank = o + 8, *other = tank + NHEX, *e = other + NHEX; for (int i = 0; i < p.no; i++) if (at[i] >= 0) { const Own &w = p.own[i]; if (S.units[w.def].role == TANK) tank[at[i]] = w.star / 3.f; else other[at[i]] = (1 + held(w.it)) / 4.f; }
  // e: main carry by column (7), its row, its items; front two rows by column (7), mean row of tanks; most items on any of these carries
  int n = 0; for (int j = 0; j < SEATS; j++) n += g.likely(s, j); if (!n) return;
  for (int j = 0; j < SEATS; j++) if (g.likely(s, j)) {
    const Player &q = g.P[j]; int8_t a[MAX_OWN]; g.cellsOf(q, a); int c = -1, cv = -1, tanks = 0, rows = 0;
    for (int i = 0; i < q.no; i++) if (a[i] >= 0) { const Own &w = q.own[i]; const UnitDef &d = S.units[w.def]; if (d.role == TANK) { tanks++; rows += a[i] / 7; } else { int v = held(w.it) * 100 + w.star * 10 + d.cost; if (v > cv) { cv = v; c = i; } } if (a[i] >= 14) e[9 + 6 - a[i] % 7] += 0.5f / n; }
    if (c >= 0) { float h = held(q.own[c].it) / 3.f; e[6 - a[c] % 7] += 1.f / n; e[7] += a[c] / 7 / 3.f / n; e[8] += h / n; e[17] = std::max(e[17], h); } if (tanks) e[16] += rows / 3.f / tanks / n;
  }
}
inline void observe(const Game &g, int s, float *o, int32_t *ids, float *tf) {
  const FullSet &S = *g.S; const Player &p = g.P[s]; int U = nU(S), T = nT(S), L = (int)S.locks.size();
  std::memset(o, 0, sizeof(float) * obsDim(S)); std::memset(ids, 0, sizeof(int32_t) * N_IDS); std::memset(tf, 0, sizeof(float) * NTOK * TOK_F);
  int k = 0; auto put = [&](float v) { o[k++] = v; };
  for (int i = 1; i <= 7; i++) put(std::min(g.stage, 7) == i);
  put(g.round / 7.f); put(g.pvp()); put(p.level / 10.f); int need = p.level < S.R.maxLevel ? g.need(p) : 1; put(std::min(1.f, (float)p.xp / need)); put(std::max(0, need - p.xp) / 80.f);
  put(std::min(3.f, p.gold / 50.f)); put(std::min(p.cap, p.gold / 10) / 5.f); put((p.gold % 10) / 10.f); put(p.hp / 100.f); put(std::min(1.5f, std::max(0, p.streak) / 6.f)); put(std::min(1.5f, std::max(0, -p.streak) / 6.f));
  put(g.alive / 8.f); put(std::min(2.f, p.acts / 40.f)); put(std::min(2.f, p.rolls / 15.f)); put(p.ni / 8.f); put(p.bench() / 9.f); put(p.strength / 30.f); put(p.lastDmg / 20.f); put(p.lastWin);
  float ms = 0; int rank = 0, c = 0, ord[SEATS], m = 0; for (int i = 0; i < SEATS; i++) if (i != s && g.P[i].alive) { ms += g.P[i].strength; rank += g.P[i].hp > p.hp; c++; ord[m++] = i; }
  put(c ? ms / c / 30.f : 0); put(c ? (p.strength - ms / c) / 10.f : 0); put(rank / 7.f);
  std::sort(ord, ord + m, [&](int a, int b) { return g.P[a].hp != g.P[b].hp ? g.P[a].hp > g.P[b].hp : a < b; });
  for (int i = 0; i < 6; i++) { if (i < m) { put(g.P[ord[i]].hp / 100.f); put(g.P[ord[i]].level / 10.f); put(g.P[ord[i]].strength / 30.f); } else k += 3; }
  for (int i = 0; i < 4; i++) put(p.phase == i); for (int i = 0; i < NFORM; i++) put(p.form == i);
  put(std::min(2.f, p.freeRolls / 10.f)); put(p.teamPlus / 2.f); put(p.cap > 5); put(p.noInterest); put(p.freeChance > 0); put(p.doubleLoss); put(p.solo / 5.f); put(p.skip / 3.f); put(p.egg / 11.f); put(p.cheatNeed > 0 && p.cheatKind == A_ROLL ? 1.f - p.cheatCount / (float)p.cheatNeed : 0); put(p.cheatNeed > 0 && p.cheatKind == A_BUY0 ? 1.f - p.cheatCount / (float)p.cheatNeed : 0); put(p.cheatNeed > 0 && p.cheatKind == A_XP ? 1.f - p.cheatCount / (float)p.cheatNeed : 0);
  put(p.permHP / 200.f); put(p.permADAP * 5); put(std::min(2.f, p.hype / 300.f)); put(std::min(2.f, p.bling / 200.f)); put(p.fame / 175.f); put(p.no3); put(p.three1); put(p.noSell); put(p.na / 4.f); put(p.nextTier);
  for (int i = 0; i < N_EVENTS; i++) put(g.event == i); put(p.insp / 20.f);
  k = G_GLOBAL; float *own = o + k, *brd = own + U, *star = brd + U, *left = star + U, *tc = left + U, *tt = tc + T, *gl = tt + T, *cp = gl + T + 2, *lk = cp + S.nComp; int cnt[MAX_TRAITS]; g.countTraits(p, nullptr, cnt);
  for (int i = 0; i < p.no; i++) { const Own &w = p.own[i]; own[w.def] += gold3(w.star) / 9.f; brd[w.def] = std::max(brd[w.def], (float)w.board); star[w.def] = std::max(star[w.def], w.star / 3.f); }
  for (int i = 0; i < U; i++) left[i] = std::max(0.f, (float)g.pool[i] / S.R.copies[std::min(S.units[i].cost, 5) - 1]);
  for (int t = 0; t < T; t++) { int q = cnt[t] ? Combat::tierOf(S.traits[t], cnt[t]) : -1; tc[t] = cnt[t] / 8.f; tt[t] = (q + 1) / 4.f; }
  if (p.goal >= 0) { gl[p.goal] = 1; gl[T] = p.meta >= 0 ? g.followed(p, cnt) : (float)cnt[p.goal] / S.goalNeed[p.goal]; } else gl[T + 1] = 1;
  for (int i = 0; i < p.ni; i++) if (p.inv[i] < S.nComp) cp[p.inv[i]] += 0.5f;
  for (int i = 0; i < L; i++) { bool op = p.open >> i & 1; lk[i] = op ? 0 : g.progress(p, S.locks[i]); lk[L + i] = op; }
  float *ex = lk + 2 * L; ex[0] = p.shopLock; ex[1] = std::min(3, p.removers) / 3.f; ex[2] = std::min(3, p.reforgers) / 3.f; ex[3] = p.tool == 1; ex[4] = p.tool == 2;      // tools in hand
  for (int i = 0; i < SEATS; i++) if (i != s && g.P[i].alive) { int oc[MAX_TRAITS]; g.countTraits(g.P[i], nullptr, oc); for (int t : S.goals) if (oc[t] * 5 >= S.goalNeed[t] * 3) ex[6 + t] += 1 / 7.f; ex[6 + T + g.P[i].form] += 1 / 7.f; }      // scouting: teams and formations of the others
  if (p.goal >= 0) ex[5] = ex[6 + p.goal];
  float *pk = ex + 6 + T + NFORM; if (p.phase == PH_PICK) { pk[0] = 1; pk[p.picking < OF_CASH ? 1 : p.picking == OF_CASH ? 2 : 3] = 1; } pk[4] = std::min(4, (int)p.nw) / 4.f; pk[5 + p.mix] = 1;      // open offer, offers in line, mixer setting
  pk[10] = p.scroll == 1; pk[11] = p.scroll == 2; pk[12] = std::min(1.f, p.beast / 999); pk[13] = p.blingRounds % 4 / 4.f; pk[14] = std::min(1.f, p.bling / 1000);
  int8_t at[MAX_OWN]; g.cellsOf(p, at); observePlaces(g, s, at, o + placeAt(S));
  auto fits = [&](int d) { return g.fits(p, d); }; auto has = [&](int d) { for (int i = 0; i < p.no; i++) if (p.own[i].def == d) return true; return false; };
  int q = 0; auto tok = [&](int u, int it, int a) { ids[q * 3] = u + 1; ids[q * 3 + 1] = it + 1; ids[q * 3 + 2] = a + 1; return tf + q * TOK_F; };
  auto unitFacts = [&](float *f, int d) { f[0] = S.units[d].cost / 5.f; f[1] = g.copies(p, d, 1) / 2.f; f[2] = g.copies(p, d, 2) / 2.f; f[4] = fits(d); f[5] = !has(d); f[6] = S.unitR[d][0]; f[7] = S.lockOf[d] >= 0; };
  for (int i = 0; i < SHOP; i++, q++) { int d = p.phase == PH_PLAN ? p.shop[i] : -1; if (d >= 0 && p.barred(d)) d = -1; float *f = tok(d, -1, -1); if (d >= 0) { unitFacts(f, d); f[3] = p.gold - S.units[d].cost >= 50; } }
  for (int i = 0; i < MAX_OWN; i++, q++) { bool h = i < p.no; const Own &w = p.own[i]; float *f = tok(h ? w.def : -1, p.hold, -1); if (!h) { ids[q * 3 + 1] = 0; continue; } int its = (w.it[0] >= 0) + (w.it[1] >= 0) + (w.it[2] >= 0); f[0] = w.star / 3.f; f[1] = w.board; f[2] = its / 3.f; f[3] = g.copies(p, w.def, w.star) / 2.f; f[4] = fits(w.def); f[5] = S.units[w.def].cost / 5.f; f[6] = S.unitR[w.def][w.star - 1]; if (p.hold >= 0) { f[7] = g.canHold(w, p.hold); f[8] = S.itemR[w.def][p.hold]; } f[9] = S.units[w.def].role == TANK;
    if (at[i] >= 0) { f[10] = at[i] / 7 / 3.f; f[11] = at[i] % 7 / 6.f; f[12] = p.phase == PH_MOVE || (p.phase == PH_HEX && i == p.mover); } }      // where it stands; can be picked to move, or is being moved
  Cand cd[NCAND]; int nc = p.phase == PH_PLAN && p.ni ? g.cands(p, cd) : 0; if (p.phase == PH_PICK && p.picking < OF_CASH) for (; nc < p.np; nc++) cd[nc] = {p.pick[nc], 0, -1};      // while choosing, these slots show the offered items
  for (int i = 0; i < NCAND; i++, q++) { float *f = tok(-1, i < nc ? cd[i].item : -1, -1); if (i >= nc) continue; const ItemDef &d = S.items[cd[i].item]; f[0] = d.kind == IK_FULL; f[1] = d.kind == IK_EMBLEM; f[2] = d.kind == IK_RADIANT; f[3] = d.kind == IK_ARTIFACT; f[4] = d.trait >= 0 && d.trait == p.goal; f[5] = d.trait >= 0 ? cnt[d.trait] / 6.f : 0; float b = -1; for (int j = 0; j < p.no; j++) if (p.own[j].board && g.canHold(p.own[j], cd[i].item)) b = std::max(b, S.itemR[p.own[j].def][cd[i].item]); f[6] = d.kind == IK_COMP ? g.compWorth(p, cd[i].item) : b; f[7] = d.fit == 2; f[8] = cd[i].b < 0; f[9] = 1; }
  for (int i = 0; i < NAUG; i++, q++) { int a = p.phase == PH_AUG ? p.offer[i] : -1; float *f = tok(-1, -1, a); if (a < 0) continue; f[0] = S.augs[a].tier / 2.f; f[1] = p.offerRolled >> i & 1; for (const AugOp &w : S.augs[a].ops) { if ((w.kind == K_EMBLEM || w.kind == K_TUNIT) && (int)w.v[0] == p.goal && p.goal >= 0) f[2] = 1; if (w.kind == K_UNIT && fits((int)w.v[0])) f[2] = 1; if (w.kind == K_GOLD && w.when == W_NOW) f[3] += w.v[0] / 20.f; if (w.kind == K_STAT || w.kind == K_GROW || w.kind == K_FX) f[4] = 1; if (w.kind == K_XP || w.kind == K_ROLL) f[5] = 1; if (w.kind == K_ITEM || w.kind == K_COMP || w.kind == K_RADIANT) f[6] = 1; } f[9] = 1; }
  for (int i = 0; i < NCAR; i++, q++) { bool h = p.phase == PH_CAR; float *f = tok(h ? g.carUnit[i] : -1, h ? g.carItem[i] : -1, -1); if (h && g.carUnit[i] >= 0) unitFacts(f, g.carUnit[i]); f[9] = h; }
  for (int i = 0; i < p.na; i++) ids[NTOK * 3 + i] = p.augs[i] + 1;
}

// What the game used to choose by itself; only scripted players still use it.
inline int oldPick(const Game &g, const Player &p) {
  if (p.picking == OF_CASH) return p.bling >= 300 || p.hp <= 40 || g.stage >= 5 ? 0 : 1; if (p.picking == OF_SCROLL) return p.level >= 8 && p.hp >= 60 && p.streak > 0;      // the Beast pays only from a winning position
  int b = 0; float bs = -1e9f; for (int i = 0; i < p.np; i++) { float v = p.picking == OF_COMP || p.picking == OF_COPY ? g.compWorth(p, p.pick[i]) + 0.01f * i : g.itemWorth(p, p.pick[i]); if (v > bs) { bs = v; b = i; } } return b;
}

// Scripted opponents used as fixed yardsticks.
// 1 random, 2 spends everything every round, 3 saves to 50 and levels on the standard curve, 4 slow-rolls for upgrades.
inline int bot(Game &g, int s, int kind, Rng &r) {
  const FullSet &S = *g.S; Player &p = g.P[s]; p.bot = true; if (p.goal >= 0) { g.setTarget(p, -1); g.arrange(p); } uint8_t lm[N_ACT]; g.maskOf(s, lm);
  if (p.phase == PH_PICK) return A_PICK0 + oldPick(g, p); if (p.phase == PH_AUG) return A_AUG0 + r.below(NAUG); if (p.phase == PH_GIVE) { for (int i = 0; i < MAX_OWN; i++) if (lm[A_UNIT0 + i]) return A_UNIT0 + i; return A_END; }
  if (p.phase == PH_CAR) { int b = 0; float bv = -1; for (int i = 0; i < NCAR; i++) { float v = S.units[g.carUnit[i]].cost * 0.3f + g.copies(p, g.carUnit[i], 1) + r.uni() * 0.3f; if (v > bv) { bv = v; b = i; } } return A_CAR0 + b; }
  if (kind == 1) { int a; do a = r.below(A_UNIT0); while (!lm[a]); return p.acts > 8 ? (int)A_END : a; }
  int best = -1; float bv = 0;
  for (int i = 0; i < SHOP; i++) {
    if (!lm[A_BUY0 + i]) continue; int d = p.shop[i], c1 = g.copies(p, d, 1), c2 = g.copies(p, d, 2); float v = c1 == 2 ? 10 : c1 == 1 ? 4 : c2 ? 3 : 0;
    Player q = p; Own w; w.def = (int16_t)d; w.star = 1; w.board = 0; w.it[0] = w.it[1] = w.it[2] = -1; if (q.no < MAX_OWN - 1) q.own[q.no++] = w; g.arrange(q); v += 2.5f * (q.strength - p.strength);
    bool poor = kind != 2 && g.stage >= 3 && p.hp > 40 && p.gold - S.units[d].cost < 50 && p.gold >= 50; if (v < (poor ? 3.f : 1.f)) continue; if (v > bv) { bv = v; best = A_BUY0 + i; }
  }
  if (best >= 0) return best;
  if (p.bench() >= 7) { int k = -1; float lo = 1e9; for (int i = 0; i < p.no; i++) if (!p.own[i].board && lm[A_UNIT0 + i]) { float v = S.unitR[p.own[i].def][p.own[i].star - 1] + g.copies(p, p.own[i].def, 1); if (v < lo) { lo = v; k = i; } } if (k >= 0) return A_UNIT0 + k; }
  if (p.freeRolls > 0 && lm[A_ROLL]) return A_ROLL;
  if (kind == 2) { if (lm[A_XP] && p.acts % 2 == 0) return A_XP; return lm[A_ROLL] ? A_ROLL : A_END; }
  static const int want[8][8] = {{0}, {1, 1, 1, 1, 2, 2, 3, 3}, {4, 4, 4, 4, 5, 5, 5, 5}, {5, 5, 6, 6, 6, 6, 6, 6}, {7, 7, 8, 8, 8, 8, 8, 8}, {8, 8, 8, 8, 8, 9, 9, 9}, {9, 9, 9, 9, 9, 9, 9, 10}, {9, 9, 9, 9, 10, 10, 10, 10}};
  int w = want[std::min(g.stage, 7)][g.round]; if (kind == 4) w = std::min(w, g.stage >= 5 ? 8 : 6); bool weak = p.hp < 35; int floor = g.stage <= 2 ? 10 : weak ? 0 : kind == 3 && g.stage == 4 && p.level >= 8 ? 10 : 50;
  if (p.level < w && lm[A_XP] && p.gold - 4 >= (weak ? 0 : g.stage <= 3 ? 10 : 0)) return A_XP; if (g.stage >= 3 && p.gold - 2 >= floor && lm[A_ROLL]) return A_ROLL; return A_END;
}

}  // namespace tft
