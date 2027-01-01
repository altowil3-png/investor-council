// Checks that game systems do what they say, one by one.
#include "../engine/observe.hpp"
#include <cstdio>
#include <memory>
using namespace tft;
static int bad = 0;
#define CHECK(c, ...) do { if (!(c)) { bad++; printf("FAIL %s:%d  ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
struct H { FullSet S; int unit(const char *n) { for (size_t i = 0; i < S.units.size(); i++) if (S.units[i].id == n) return (int)i; printf("no unit %s\n", n); exit(1); } int item(const char *n) { for (size_t i = 0; i < S.items.size(); i++) if (S.items[i].id == n) return (int)i; printf("no item %s\n", n); exit(1); } int aug(const char *n) { for (size_t i = 0; i < S.augs.size(); i++) if (S.augs[i].id == n) return (int)i; printf("no augment %s\n", n); exit(1); } int trait(const char *n) { for (size_t i = 0; i < S.traits.size(); i++) if (S.traits[i].id == n) return (int)i; printf("no trait %s\n", n); exit(1); } };
static void clear(Game &g, Player &p) { while (p.no) g.drop(p, 0, false); p.ni = 0; p.gold = 0; }
static void add(Game &g, Player &p, int d, int star = 1, std::initializer_list<int> it = {}) { g.grant(p, d, star); Own &o = p.own[p.no - 1]; int k = 0; for (int q : it) o.it[k++] = (int16_t)q; }
static int inv(const Player &p, int it) { int c = 0; for (int i = 0; i < p.ni; i++) c += p.inv[i] == it; return c; }

int main(int argc, char **argv) {
  H h; h.S.load(argv[1]); FullSet &S = h.S; std::unique_ptr<Game> gp(new Game(&S, 5)); Game &g = *gp; Player &p = g.P[0];
  auto fresh = [&](int level = 8, int stage = 4, int round = 1) -> Player & { g = Game(&S, 5 + level * 31 + stage); g.stage = stage; g.round = round; Player &q = g.P[0]; clear(g, q); q.level = level; q.xp = 0; q.goal = -1; q.phase = PH_PLAN; q.streak = 0; return q; };
  // Emblems, crowns, item placement.
  fresh(); add(g, p, h.unit("DA_Ashe19"), 1, {h.item("Emblem_KDA")}); g.arrange(p); int cnt[MAX_TRAITS]; g.countTraits(p, nullptr, cnt); CHECK(cnt[h.trait("DA_KDA19")] == 1, "emblem gives its trait");
  CHECK(!g.canHold(Own{(int16_t)h.unit("DA_Neeko19"), 1, 1, {-1, -1, -1}}, h.item("Emblem_KDA")), "a K/DA champion cannot hold the K/DA emblem");
  fresh(); int sl = g.slots(p); g.addInv(p, 8); g.addInv(p, 8); Cand c[NCAND]; int n = g.cands(p, c); CHECK(n == 1 && S.items[c[0].item].kind == IK_CROWN, "two spatulas make a crown"); add(g, p, 0); add(g, p, 1); g.act(0, A_ITEM0); CHECK(g.slots(p) == sl + 1 && p.ni == 0, "crown adds a team slot: %d -> %d", sl, g.slots(p));
  fresh(); add(g, p, h.unit("DA_Ashe19")); add(g, p, h.unit("DA_Braum19")); g.arrange(p); g.addInv(p, 0); g.addInv(p, 7); g.act(0, A_ITEM0); CHECK(p.phase == PH_GIVE && p.hold == h.item("InfinityEdge"), "sword and glove make Infinity Edge"); g.act(0, A_UNIT0); CHECK(p.own[0].it[0] == h.item("InfinityEdge") && p.ni == 0 && p.phase == PH_PLAN, "the chosen unit holds it");
  g.drop(p, 0, true); CHECK(inv(p, h.item("InfinityEdge")) == 1, "selling returns the item");
  // Three copies combine, and items carry over.
  fresh(); int a = h.unit("DA_Ashe19"); add(g, p, a, 1, {h.item("Deathblade")}); add(g, p, a); add(g, p, a); CHECK(p.no == 1 && p.own[0].star == 2 && p.own[0].it[0] == h.item("Deathblade"), "three copies become two stars");
  // Money augments.
  auto take = [&](const char *id) { g.takeAug(p, h.aug(id)); };
  fresh(); take("DA_HedgeFund"); CHECK(p.gold == 22 && p.cap == 10, "Hedge Fund"); p.gold = 100; g.stage = 3; g.round = 2; g.income(p); CHECK(p.gold == 100 + 5 + 10, "interest up to 10: %d", p.gold);
  fresh(); take("DA_LevelUp"); CHECK(p.xp == 8, "Level Up gives 8 now"); p.gold = 4; p.xp = 0; g.act(0, A_XP); CHECK(p.xp == 6 && p.gold == 0, "buying gives 6: %d", p.xp);
  fresh(); take("DA_Hustler"); p.gold = 50; g.income(p); CHECK(p.gold == 55, "Hustler earns no interest: %d", p.gold);
  fresh(); take("DA_RollingForDays"); CHECK(p.freeRolls == 10, "ten free rolls"); p.gold = 0; g.act(0, A_ROLL); CHECK(p.freeRolls == 9 && p.gold == 0, "free roll costs nothing");
  fresh(); take("DA_ForgeAFriend"); p.gold = 5; int one = S.byCost[0][0]; while (g.locked(p, one)) one = S.byCost[0][rand() % S.byCost[0].size()]; g.clearShop(p); p.shop[0] = (int16_t)one; g.pool[one]--; g.act(0, A_BUY0); CHECK(p.no == 1 && p.own[0].star == 3, "next one-cost is three stars");
  fresh(); take("DA_BandOfThievesII"); int tg = h.item("ThiefsGloves"); CHECK(inv(p, tg) == 2, "two gloves now"); for (int i = 0; i < 4; i++) g.fire(p, W_COMBAT); CHECK(inv(p, tg) == 2, "not yet"); g.fire(p, W_COMBAT); CHECK(inv(p, tg) == 3, "third after five fights: %d", inv(p, tg)); for (int i = 0; i < 9; i++) g.fire(p, W_COMBAT); CHECK(inv(p, tg) == 3, "only once");
  fresh(); take("DA_MoneyMonsoon"); int g0 = p.gold; g.fire(p, W_ROUND); g.fire(p, W_ROUND); CHECK(g0 == 7 && p.gold == 21, "Money Monsoon every round: %d", p.gold);
  fresh(5); take("DA_EpicRolldown"); p.xp = 0; g.addXp(p, S.R.xpNeed[5] + S.R.xpNeed[6]); CHECK(p.freeRolls == 0, "nothing at 7"); g.addXp(p, S.R.xpNeed[7]); CHECK(p.freeRolls == 20, "twenty rolls at level 8: %d", p.freeRolls);
  fresh(); take("DA_19_KDACrown"); CHECK(inv(p, h.item("Emblem_KDA")) == 1 && inv(p, 1) == 1 && p.no == 2, "crown augment gives emblem, rod and two champions");
  fresh(); take("DA_TimeSkip"); g.round = 1; for (int i = 0; i < 3; i++) g.roundRules(p); CHECK(p.level > 8 || p.xp == 32, "32 XP after three rounds: level %d xp %d", p.level, p.xp);
  fresh(); take("DA_SoloLeveling"); add(g, p, a); add(g, p, h.unit("DA_Braum19")); g.arrange(p); CHECK(g.slots(p) == 1 && p.own[0].board + p.own[1].board == 1, "team of one");
  // Unlock quests.
  fresh(6); CHECK(g.locked(p, h.unit("DA_Kobuko19")), "Kobuko starts locked"); add(g, p, h.unit("DA_Ziggs19"), 2, {h.item("JeweledGauntlet")}); g.arrange(p); g.unlocks(p); CHECK(!g.locked(p, h.unit("DA_Kobuko19")), "two-star Ziggs with an item unlocks Kobuko");
  fresh(7); CHECK(g.locked(p, h.unit("DA_Kayle19")), "Kayle locked"); for (const char *u : {"DA_Olaf19", "DA_Gnar19", "DA_Karthus19"}) add(g, p, h.unit(u)); g.arrange(p); g.unlocks(p); CHECK(g.locked(p, h.unit("DA_Kayle19")), "three is not enough"); add(g, p, h.unit("DA_Yunara19")); g.arrange(p); g.unlocks(p); CHECK(!g.locked(p, h.unit("DA_Kayle19")), "four Pentakill or Swiftstriker at level 7");
  fresh(7); p.gold = 84; g.unlocks(p); CHECK(g.locked(p, h.unit("DA_Pyke19")), "84 gold is not enough"); p.gold = 85; g.unlocks(p); CHECK(!g.locked(p, h.unit("DA_Pyke19")), "85 gold unlocks Pyke");
  // Carousel: the player with the least health chooses first.
  fresh(5, 3, 4); for (int s = 0; s < SEATS; s++) { clear(g, g.P[s]); g.P[s].hp = 90 - s; } for (int i = 0; i < NCAR; i++) { g.carUnit[i] = (int16_t)S.byCost[1][i]; g.carItem[i] = (int16_t)(i % 8); } for (int s = 0; s < SEATS; s++) g.carPick[s] = 0; g.carousel(); CHECK(g.P[7].no == 1 && g.P[7].own[0].def == S.byCost[1][0], "lowest health gets the contested champion"); int got = 0; for (int s = 0; s < SEATS; s++) got += g.P[s].no == 1 && g.P[s].ni == 1; CHECK(got == 8, "everyone gets a champion and an item: %d", got);
  // Formations never stack units and keep tanks ahead of ranged carries.
  for (int f = 0; f < NFORM; f++) for (int k = 0; k < 200; k++) { Rng r(k + f * 999); Team t; int m = 1 + r.below(11); for (int i = 0; i < m; i++) { Placed &u = t.u[t.n++]; u.def = r.below((int)S.units.size()); } Game::place(S, t, f); uint32_t used = 0; for (int i = 0; i < m; i++) { CHECK(t.u[i].cell >= 0 && t.u[i].cell < 28 && !(used >> t.u[i].cell & 1), "formation %d", f); used |= 1u << t.u[i].cell; } }
  { fresh(); p.level = 8; p.xp = 0; add(g, p, h.unit("DA_Bard19"), 2); for (const char *q : {"DA_Braum19", "DA_Nasus19", "DA_Garen19"}) add(g, p, h.unit(q), 2); g.arrange(p); Team a = g.teamOf(p); Combat c(S, 3); c.addTeam(a, 0); c.addTeam(a, 1); Result r = c.run(); int b = 0; for (int i = 0; i < a.n; i++) if (a.u[i].def == h.unit("DA_Bard19")) b = i; int x0 = p.xp; g.settle(p, a, r, 0, 0, false, a); CHECK(p.xp - x0 == r.casts[b], "Bard's horn: %d casts gave %d experience", r.casts[b], p.xp - x0); }
  { fresh(); p.level = 9; p.hp = 90; p.streak = 3; for (const char *q : {"DA_Wukong19", "DA_Xayah19", "DA_Janna19", "DA_LeeSin19"}) add(g, p, h.unit(q), 2); g.arrange(p); Team a = g.teamOf(p), e; Combat c(S, 3); e.n = 1; e.u[0].def = h.unit("DA_Braum19"); e.u[0].cell = 24; c.addTeam(a, 0); c.addTeam(e, 1); Result r = c.run(); g.settle(p, a, r, 0, 0, false, e); CHECK(p.scroll == 2 && r.winner == 0, "four Gu Feng while winning take the Beast"); a = g.teamOf(p); int on = 0; for (int i = 0; i < a.n; i++) on += a.u[i].beast; CHECK(on == 1, "one champion carries the scroll"); p.streak = -1; r.winner = 1; g.settle(p, a, r, 0, 0, false, e); CHECK(p.hp <= 0, "two losses in a row feed the Beast");
    fresh(); p.level = 9; p.hp = 30; p.streak = -2; for (const char *q : {"DA_Wukong19", "DA_Xayah19", "DA_Janna19", "DA_LeeSin19"}) add(g, p, h.unit(q), 2); g.arrange(p); a = g.teamOf(p); r.winner = 1; g.settle(p, a, r, 0, 0, false, e); a = g.teamOf(p); int its = 0; for (int i = 0; i < a.n; i++) for (int q : a.u[i].items) its += q >= 0; CHECK(p.scroll == 1 && its == 1, "the Prayer scroll equips one item, got %d", its); }
  { fresh(); p.level = 9; add(g, p, h.unit("DA_Smeech19"), 1); g.arrange(p); Team a = g.teamOf(p); Result r{}; r.casts[0] = 2; int n0 = p.ni; g.settle(p, a, r, 0, 0, false, a); CHECK(p.ni == n0 + 1 && S.items[p.inv[p.ni - 1]].trait >= 0, "Smeech hands out an emblem"); }
  { fresh(); add(g, p, h.unit("DA_Ashe19")); g.arrange(p); CHECK(g.legal(0, A_FORM0 + 2), "formation can change"); g.act(0, A_FORM0 + 2); CHECK(p.form == 2 && !g.legal(0, A_FORM0 + 1), "only once a round"); }
  { fresh(); p.saver = true; p.gold = 31; for (auto &q : p.shop) q = -1; p.shop[0] = (int16_t)h.unit("DA_Ashe19"); add(g, p, h.unit("DA_Braum19")); g.arrange(p); int st0 = g.stage; g.stage = 3; CHECK(!g.legal(0, A_ROLL) && !g.legal(0, A_BUY0), "a saver keeps its interest"); g.stage = 4; CHECK(g.legal(0, A_ROLL) && g.legal(0, A_BUY0), "and is free to spend from stage 4"); g.stage = st0; }
  // Every augment, taken at 2-1 and played to the end of a game with random choices.
  for (size_t q = 0; q < S.augs.size(); q++) { Game t(&S, 9000 + q); Rng r(q + 1); bool took = false; while (!t.over) for (int s = 0; s < SEATS; s++) { bool fin = false; if (!took && t.stage == 2 && s == 0) { took = true; t.takeAug(t.P[0], (int)q); } while (t.P[s].alive && !t.P[s].ended && !fin) { uint8_t m[N_ACT]; t.maskOf(s, m); int a; if (m[A_END] && r.below(6) == 0) a = A_END; else do a = r.below(N_ACT); while (!m[a]); fin = t.act(s, a); CHECK(t.P[s].gold >= 0 && t.P[s].no < MAX_OWN && t.P[s].ni <= MAX_INV, "%s broke the books: gold %d", S.augs[q].id.c_str(), t.P[s].gold); } if (fin) { t.resolve(); break; } } CHECK(took, "never reached stage 2"); }
  // Every combat augment should help its owner in an otherwise even fight.
  int weak = 0, tested = 0; std::vector<std::pair<float, std::string>> L;
  for (size_t q = 0; q < S.augs.size(); q++) {
    bool fight = false; for (const AugOp &o : S.augs[q].ops) fight |= o.kind == K_STAT || o.kind == K_GROW || o.kind == K_FX; if (!fight) continue; tested++; float w = 0; const int N = 240;
    for (int k = 0; k < N; k++) {
      Rng r(k * 31 + 7); Team t; t.stage = 4; t.level = 8; std::vector<int> pick; for (const AugOp &o : S.augs[q].ops) if (o.kind == K_UNIT) pick.push_back((int)o.v[0]);
      for (const AugOp &o : S.augs[q].ops) if (o.kind == K_STAT && o.v[0] >= 100 && o.v[0] < 200) for (size_t u = 0; u < S.units.size() && pick.size() < 5; u++) { const auto &tr = S.units[u].traits; if (S.units[u].cost < 6 && std::find(tr.begin(), tr.end(), (int)o.v[0] - 100) != tr.end() && std::find(pick.begin(), pick.end(), (int)u) == pick.end()) pick.push_back((int)u); }
      while (pick.size() < 8) { int u = r.below((int)S.units.size()); if (S.units[u].cost < 6) pick.push_back(u); } for (int i = 0; i < 8; i++) { Placed &u = t.u[t.n++]; u.def = pick[i]; u.star = 2; } t.u[r.below(8)].items[0] = S.fullItems[r.below((int)S.fullItems.size())]; for (const AugOp &o : S.augs[q].ops) if (o.kind == K_ITEM && o.v[0] >= 0) t.u[1].items[0] = (int)o.v[0]; Game::place(S, t, r.below(2));
      Team v = t; for (const AugOp &o : S.augs[q].ops) { if (o.kind == K_STAT) t.mod(CM_STAT, (int)o.v[0], o.v[1], o.v[2], o.v[3]); if (o.kind == K_GROW) t.mod(CM_GROW, (int)o.v[0], o.v[1], o.v[2], o.v[3]); if (o.kind == K_FX) t.mod(CM_FX, (int)o.v[0], o.v[1], o.v[2], o.v[3]); }
      Combat b(S, k + 1); if (k & 1) { b.addTeam(t, 0); b.addTeam(v, 1); } else { b.addTeam(v, 0); b.addTeam(t, 1); } Result x = b.run(); w += x.winner == (k & 1 ? 0 : 1) ? 1.f : x.winner < 0 ? 0.5f : 0.f;
    }
    w /= N; L.push_back({w, S.augs[q].id}); if (w < 0.47f) weak++;
  }
  std::sort(L.begin(), L.end()); printf("combat augments tested %d, not helping %d\nlowest:", tested, weak); for (int i = 0; i < 14; i++) printf(" %s %.2f", L[i].second.c_str() + 3, L[i].first); printf("\nhighest:"); for (size_t i = L.size() - 10; i < L.size(); i++) printf(" %s %.2f", L[i].second.c_str() + 3, L[i].first); printf("\n%s\n", bad ? "SOME CHECKS FAILED" : "all checks passed"); return bad > 0;
}
