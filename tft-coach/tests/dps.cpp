// Damage per second of every champion (two stars, no items, no traits) against three training dummies.
// The published calculator assumes: no starting mana, mana locked only while the cast runs, dummies that
// stand still with 20 resistances, and abilities that hit as many of the three as their shape allows.
// usage: dps SET [raw]    raw leaves out the corrections in data/fit19.json
//                       and adds a column without the fighters' attack speed, which the calculator may not count
//        dps SET items    what each finished item adds
//        dps SET tank     raw damage absorbed before dying to a steady 600 per second
#include "../engine/observe.hpp"
#include <cstdio>
using namespace tft;
static const int SHAPE[3][3] = {{23, 24, 25}, {24, 18, 11}, {24, 23, 18}};      // side by side, one behind the other, a clump
static float HEALTH = 1800;      // for damage based on health; the dummies never die
static float damage(const FullSet &S, int u, int dummy, int item, int seeds, float *casts, int stage = 4) {
  float best = 0; static const float len[5] = {20, 22.5f, 25, 27.5f, 29.9f};      // several lengths, so one cast more or less does not decide
  for (const auto &cells : SHAPE) {
    double tot = 0, cs = 0;
    for (float T : len) for (int k = 0; k < seeds; k++) {
      Combat c(S, k + 1); Team a, b; a.n = 1; b.n = 3; a.stage = b.stage = stage; a.u[0].def = u; a.u[0].star = 2; a.u[0].items[0] = item; a.u[0].cell = S.units[u].range > 2 ? 10 : 24;
      for (int i = 0; i < 3; i++) { b.u[i].def = dummy; b.u[i].star = 1; b.u[i].cell = cells[i]; }
      c.addTeam(a, 0); c.addTeam(b, 1); c.limit = T; c.horn = false; for (int i = 1; i < c.n; i++) if (c.u[i].d->id == "dummy") { U &y = c.u[i]; y.maxhp = HEALTH; if (item < 0) { y.procs[0] = P_MITTENS; y.np = 1; } }      // burn only counts when an item brings it
      Result r = c.run(); tot += r.dealt[0] / T; cs += r.casts[0];
    }
    tot /= 5 * seeds; if (tot > best) { best = (float)tot; if (casts) *casts = (float)(cs / 5 / seeds); }
  }
  return best;
}
int main(int argc, char **argv) {
  FullSet S; S.load(argv[1]); std::string mode = argc > 2 ? argv[2] : ""; if (argc > 3) HEALTH = atof(argv[3]);
  for (auto &t : S.traits) for (auto &q : t.tiers) { bool solo = t.tiers.size() == 1 && t.tiers[0].need == 1; if (!solo) q.need = 99; }
  for (auto &u : S.units) { u.mana0 = 0; if (u.lock <= 1) u.lock = std::max(0.05f, u.anim); if (mode == "raw") u.fit = 0; }
  UnitDef d; d.id = "dummy"; d.role = TANK; d.hp = 1e7f; d.ad = 0; for (float &a : d.aa) a = 0; d.armor = d.mr = mode == "tank" ? 0 : 20; d.mana = 0; d.as = 0.01f; d.crit = 0; d.range = 15; S.units.push_back(d); S.ideal.push_back({0, 1, 2}); int dm = (int)S.units.size() - 1;
  for (int it = -1; it < (int)S.items.size(); it++) {
    if (it >= 0 && (mode.empty() || mode == "raw" || S.items[it].kind != IK_FULL)) continue;
    static std::vector<float> base(dm);
    for (int u = 0; u < dm; u++) {
      if (mode == "tank") {
        if (S.units[u].role != TANK) continue; double tot = 0; const int N = 6;
        for (int k = 0; k < N; k++) { Combat c(S, k + 1); Team a, b; a.stage = b.stage = 4; a.n = b.n = 1; a.u[0].def = u; a.u[0].star = 2; a.u[0].items[0] = it; a.u[0].cell = 24; b.u[0].def = dm; b.u[0].star = 1; b.u[0].cell = 24; c.addTeam(a, 0); c.addTeam(b, 1); c.limit = 60; c.drip = 600; c.run(); tot += c.taken0; }
        printf("%s %s %.0f\n", S.units[u].id.c_str(), it < 0 ? "-" : S.items[it].id.c_str(), tot / N); continue;
      }
      float casts = 0, v = damage(S, u, dm, it, it < 0 ? 8 : 3, &casts);
      if (mode == "items") { if (it < 0) base[u] = v; else printf("%s %s %.1f %.1f\n", S.units[u].id.c_str(), S.items[it].id.c_str(), base[u], v - base[u]); } else if (mode == "raw") printf("%s %.1f %.2f %.1f\n", S.units[u].id.c_str(), v, casts, damage(S, u, dm, it, 8, nullptr, 0)); else printf("%s %.1f %.2f\n", S.units[u].id.c_str(), v, casts);
    }
  }
}
