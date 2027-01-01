// Plays full games with a trained network and reports what it does, or what happens when seat 0 is made to follow a habit.
// usage: study DATA_DIR RATE.BIN MIND.BIN HID K GAMES SEED RULE   (prints one JSON object)
#include "wasm.cpp"
#include <cstdio>
#include <fstream>
#include <map>
#include <sstream>
static std::string slurp(const std::string &p) { std::ifstream f(p, std::ios::binary); std::stringstream s; s << f.rdbuf(); return s.str(); }
static float half(uint16_t h) { int s = h >> 15, e = h >> 10 & 31, m = h & 1023; float v = e ? std::ldexp(1 + m / 1024.f, e - 15) : std::ldexp(m / 1024.f, -14); return s ? -v : v; }
struct Acc { double n = 0, place = 0, top4 = 0; void add(int p) { n++; place += p; top4 += p <= 4; } };
struct Row { double n = 0, level = 0, gold = 0, hp = 0, rolls = 0; };
int main(int argc, char **v) {
  if (argc < 9) return 2; std::string txt = slurp(v[1]), rt = slurp(v[2]), mb = slurp(v[3]), rule = v[8]; int hid = atoi(v[4]), K = atoi(v[5]), games = atoi(v[6]), seed = atoi(v[7]);
  std::vector<float> w(mb.size() / 2); for (size_t i = 0; i < w.size(); i++) w[i] = half(((const uint16_t *)mb.data())[i]); w_init(txt.data(), (int)txt.size(), (const float *)rt.data(), w.data(), hid, K);
  std::map<std::string, std::map<int, Acc>> A; std::map<int, Row> R[3]; std::map<int, double> offered; double hero = 0, hero2 = 0, htop = 0, hwin = 0, changed = 0, goals = 0; int U = (int)S->units.size();
  auto ids = [&](const char *k, int i, int pl) { A[k][i].add(pl); };
  for (int q = 0; q < games; q++) {
    Game g(S, (uint64_t)(seed + q) * 7919 + 13); Rng r(seed + q); struct Snap { int seat, key, level, gold, hp, rolls; }; std::vector<Snap> snaps; int g21[SEATS];
    while (!g.over) {
      int key = g.stage * 10 + g.round;
      if (goalRound(g)) for (int s = 0; s < SEATS; s++) if (g.P[s].alive && !g.P[s].ended) { Player &p = g.P[s]; int was = g.code(p); if (s == 0 && rule == "randgoal") { g.setTarget(p, Mind::option(*S, r.below(Mind::options(*S)))); g.arrange(p); } else if (s == 0 && rule == "stay" && key > 21) continue; else if (rule == "dealt" && p.goal >= 0) { if (key == 21) g21[s] = g.code(p); else if (key == 41) { goals++; changed += g.code(p) != g21[s]; } continue; } else net.chooseGoal(g, s, r, 0.06f); if (key == 21) g21[s] = g.code(p); else if (key == 41) { goals++; changed += g.code(p) != g21[s]; } (void)was; }
      for (int s = 0; s < SEATS; s++) {
        bool fin = false; while (g.P[s].alive && !g.P[s].ended && !fin) {
          Player &p = g.P[s]; float lg[N_ACT]; net.run(g, s, lg); int a = -1;
          if (s == 0 && rule != "base") {
            auto no = [&](int x) { lg[x] = -1e9f; }; auto anyOf = [&](int lo, int n) { int c[32], m = 0; for (int i = 0; i < n; i++) if (g.legal(s, lo + i)) c[m++] = lo + i; return m ? c[r.below(m)] : -1; };
            if (rule == "noroll32" && key < 32) no(A_ROLL); if (rule == "noroll41" && key < 41) no(A_ROLL); if (rule == "noroll") no(A_ROLL); if (rule == "noxp") no(A_XP);
            if (rule == "save50" && key >= 31 && p.gold < 54) { no(A_ROLL); no(A_XP); } if (rule == "econ" && key >= 21 && key < 41 && p.hp > 35) { if (p.gold < 54) { no(A_ROLL); if (key % 10 != 1 && key % 10 != 5) no(A_XP); } for (int i = 0; i < SHOP; i++) if (p.shop[i] >= 0) { int c = S->units[p.shop[i]].cost, own = 0; for (int z = 0; z < p.no; z++) own += p.own[z].def == p.shop[i]; if (p.gold >= 10 && (p.gold - c) / 10 < p.gold / 10 && !own) no(A_BUY0 + i); } }
            if (rule == "holditems" && key < 41) for (int i = 0; i < NCAND; i++) no(A_ITEM0 + i); if (rule == "noform") for (int i = 0; i < NFORM; i++) no(A_FORM0 + i); if (rule == "nomove") no(A_MOVE);
            if (p.phase == PH_AUG && rule == "randaug") a = anyOf(A_AUG0, NAUG); if (p.phase == PH_CAR && rule == "randcar") a = anyOf(A_CAR0, NCAR); if (p.phase == PH_GIVE && rule == "randgive") a = anyOf(A_UNIT0, MAX_OWN);
            if (p.phase == PH_PLAN && key >= 21 && rule == "rush" && g.legal(s, A_XP)) a = A_XP; if (a < 0) a = net.sample(lg, r, 1.3f);
            if (rule == "randmake" && a >= A_ITEM0 && a < A_AUG0) a = anyOf(A_ITEM0, NCAND); if (rule == "spend" && key >= 21 && p.phase == PH_PLAN && a == A_END && g.legal(s, A_ROLL) && p.acts < 90) a = A_ROLL;
          } else a = net.sample(lg, r, 1.3f);
          if (p.phase == PH_AUG && a >= A_AUG0 && a < A_AUGR0) for (int i = 0; i < NAUG; i++) if (p.offer[i] >= 0) offered[p.offer[i]]++;
          if (p.phase == PH_PLAN && a == A_END) snaps.push_back({s, key, p.level, p.gold, p.hp, p.rolls}); fin = g.act(s, a);
        }
        if (fin) { g.resolve(); break; }
      }
    }
    for (auto &z : snaps) { int pl = g.P[z.seat].place; for (int b : {0, pl <= 2 ? 1 : pl >= 6 ? 2 : -1}) if (b >= 0) { Row &x = R[b][z.key]; x.n++; x.level += z.level; x.gold += z.gold; x.hp += z.hp; x.rolls += z.rolls; } }
    for (int s = 0; s < SEATS; s++) { int c = g.carryOf(g.P[s]), k = 0, t = 0, st = 0; if (c < 0) continue; for (int z = 0; z < SEATS; z++) { k += g.carryOf(g.P[z]) == c; t += g.code(g.P[z]) == g.code(g.P[s]); } for (int i = 0; i < g.P[s].no; i++) if (g.P[s].own[i].def == c) st = std::max(st, (int)g.P[s].own[i].star); ids("same_carry", k, g.P[s].place); ids("same_goal", t, g.P[s].place); ids("carry_star", k * 10 + st, g.P[s].place); }
    int h = g.P[0].place; hero += h; hero2 += h * h; htop += h <= 4; hwin += h == 1;
    for (int s = 0; s < SEATS; s++) {
      const Player &p = g.P[s]; int pl = p.place, cnt[MAX_TRAITS]; g.countTraits(p, nullptr, cnt); ids("goal", g.code(p), pl); if (p.goal >= 0 && g.followed(p, cnt) >= (p.meta >= 0 ? 0.7f : 1.f)) ids("reached", g.code(p), pl); ids("level", p.level, pl); ids("event", g.event, pl); ids("form", p.form, pl); for (int i = 0; i < p.na; i++) ids("aug", p.augs[i], pl);
      int best = -1, bv = -1, un = 0; for (int i = 0; i < p.no; i++) if (p.own[i].board) { const Own &o = p.own[i]; ids("unit", o.def * 10 + o.star, pl); int k = 0; for (int it : o.it) k += it >= 0; if (S->lockOf[o.def] >= 0) { ids("locked", o.def, pl); un++; } if (S->units[o.def].role != TANK && k * 100 + o.star * 10 + S->units[o.def].cost > bv) { bv = k * 100 + o.star * 10 + S->units[o.def].cost; best = i; } for (int it : o.it) if (it >= 0) ids("item", o.def * 1000 + it, pl); }
      ids("unlocks", std::min(5, un), pl); if (best >= 0) ids("carry", p.own[best].def, pl); for (size_t t = 0; t < S->traits.size(); t++) { int k = Combat::tierOf(S->traits[t], cnt[t]); if (k >= 0) ids("trait", (int)t * 10 + k, pl); }
    }
  }
  double n = games, m = hero / n; printf("{\"rule\":\"%s\",\"games\":%d,\"place\":%.3f,\"se\":%.3f,\"top4\":%.3f,\"win\":%.3f,\"switched\":%.3f,\"units\":%d,\"rounds\":{", rule.c_str(), games, m, std::sqrt(std::max(0., hero2 / n - m * m) / n), htop / n, hwin / n, goals ? changed / goals : 0, U);
  const char *B[3] = {"all", "top", "bottom"}; for (int b = 0; b < 3; b++) { printf("%s\"%s\":{", b ? "," : "", B[b]); bool f = true; for (auto &[k, x] : R[b]) { printf("%s\"%d-%d\":[%.0f,%.2f,%.1f,%.1f,%.2f]", f ? "" : ",", k / 10, k % 10, x.n, x.level / x.n, x.gold / x.n, x.hp / x.n, x.rolls / x.n); f = false; } printf("}"); }
  printf("},\"offered\":{"); bool f = true; for (auto &[k, x] : offered) { printf("%s\"%d\":%.0f", f ? "" : ",", k, x); f = false; } printf("}"); for (auto &[k, t] : A) { printf(",\"%s\":{", k.c_str()); f = true; for (auto &[i, x] : t) { printf("%s\"%d\":[%.0f,%.3f,%.3f]", f ? "" : ",", i, x.n, x.place / x.n, x.top4 / x.n); f = false; } printf("}"); } printf("}\n");
}
