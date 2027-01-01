// Eight-player game: economy, shared pool, shop, items, rounds, and combat.
#pragma once
#include "combat.hpp"
#include <fstream>
#include <sstream>
#include <stdexcept>

namespace tft {

constexpr int SEATS = 8, MAX_OWN = 20, MAX_INV = 16, SHOP = 5;
enum Act { A_END, A_ROLL, A_XP, A_BUY0, A_SELL0 = A_BUY0 + SHOP, N_ACT = A_SELL0 + MAX_OWN };
constexpr int MAX_ACTS = 100;      // per round, per player

struct Rules {
  float odds[11][5];
  int copies[5];
  int xpNeed[11];
  int baseDmg[9];
  int streak[8];                  // gold by streak length, capped at index 7
  int maxLevel = 10;
};

// Condition that puts a champion into a player's shop pool.
// kind 0: unique fielded units of traits a/b, 1: their summed star levels, 2: combats fielding unit a (counter b),
// 3: gold held after combat, 4: unit a at two stars holding an item, 5: nothing but the level, 6: unit a or b at two stars.
struct Lock { int unit, level, kind, need, a, b; };

struct FullSet : SetData {
  Rules R;
  std::vector<Lock> locks;
  std::vector<int> byCost[5];
  std::vector<std::array<float, 4>> unitR;            // strength rating by star
  std::vector<std::vector<float>> traitR;             // strength rating by trait tier
  std::vector<std::vector<float>> itemR;              // [unit][item]
  int nComp = 0;
  std::vector<int> lockOf;
  std::vector<std::vector<int>> craft;                // [comp][comp] -> item

#ifndef __wasm__
  void load(const std::string &path) {
    std::ifstream f(path);
    if (!f) fail("cannot open " + path);
    parse(f);
  }
#endif
  void parse(std::istream &f) {
    std::string k;
    while (f >> k) {
      if (k == "ODDS") { for (int l = 1; l <= 10; l++) for (int c = 0; c < 5; c++) f >> R.odds[l][c]; }
      else if (k == "COPIES") { for (int &c : R.copies) f >> c; }
      else if (k == "XP") { for (int l = 1; l <= 10; l++) f >> R.xpNeed[l]; }
      else if (k == "DMG") { for (int s = 1; s <= 8; s++) f >> R.baseDmg[s]; }
      else if (k == "STREAK") { for (int &s : R.streak) f >> s; }
      else if (k == "TRAIT") {
        TraitDef t; int nt; f >> t.id >> t.byStars >> nt;
        for (int i = 0; i < nt; i++) {
          TraitTier tt{}; int a, b, c, s; float v; std::string nm;
          f >> tt.need >> a; while (a--) { f >> s >> v; tt.self[s] += v; }
          f >> b; while (b--) { f >> s >> v; tt.team[s] += v; }
          f >> c; while (c--) { f >> nm >> v; tt.par[nm] = v; }
          t.tiers.push_back(tt);
        }
        traits.push_back(t);
      } else if (k == "UNIT") {
        UnitDef u; int nt, nf, np;
        f >> u.id >> u.cost >> u.role >> u.range >> u.hp >> u.ad >> u.as >> u.armor >> u.mr >> u.mana0 >> u.mana >> u.crit >> u.critdmg >> u.cast >> u.jump;
        for (float &v : u.aa) f >> v;
        f >> nt; while (nt--) { int t; f >> t; u.traits.push_back(t); }
        f >> nf; while (nf--) { Fx x; f >> x.type >> x.target >> x.shape >> x.radius >> x.count; for (float &v : x.v) f >> v; f >> x.scale >> x.dmg >> x.dur >> x.stat >> x.falloff; u.fx.push_back(x); }
        f >> np; while (np--) { std::string nm; std::array<float, 4> v; f >> nm; for (float &q : v) f >> q; u.par[nm] = v; }
        if (u.cost >= 1 && u.cost <= 5) byCost[u.cost - 1].push_back((int)units.size());
        units.push_back(u);
      } else if (k == "ITEM") {
        ItemDef t; int ns; f >> t.id >> t.comp[0] >> t.comp[1] >> t.proc; for (float &v : t.pv) f >> v; f >> t.fit >> ns;
        while (ns--) { int s; float v; f >> s >> v; t.st[s] += v; }
        if (t.comp[0] < 0) nComp = (int)items.size() + 1;
        items.push_back(t);
      } else if (k == "LOCK") {
        Lock l; f >> l.unit >> l.level >> l.kind >> l.need >> l.a >> l.b; locks.push_back(l);
      } else fail("bad token " + k);
      if (!f) fail("bad data near " + k);
    }
    if (traits.size() > MAX_TRAITS) fail("too many traits");
    craft.assign(nComp, std::vector<int>(nComp, -1));
    for (size_t i = nComp; i < items.size(); i++) { int a = items[i].comp[0], b = items[i].comp[1]; craft[a][b] = craft[b][a] = (int)i; }
    lockOf.assign(units.size(), -1); for (size_t i = 0; i < locks.size(); i++) lockOf[locks[i].unit] = (int)i;
    bind(); defaults();
  }

  // Starting guesses; replaced by ratings fitted from simulated fights.
  void defaults() {
    unitR.clear(); traitR.clear(); itemR.clear();
    for (auto &u : units) { float b = 0.7f + 0.3f * u.cost; unitR.push_back({b, b * 2.2f, b * 5.f, b * 11.f}); }
    for (auto &t : traits) { std::vector<float> v; for (size_t i = 0; i < t.tiers.size(); i++) v.push_back(0.35f * t.tiers[i].need); traitR.push_back(v); }
    for (auto &u : units) {
      std::vector<float> v;
      for (auto &it : items) {
        bool tank = u.role == TANK, ap = u.role == CASTER, mel = u.role == FIGHTER || u.role == REAPER;
        float s = it.comp[0] < 0 ? 0.1f : it.fit == 2 ? (tank ? 1 : 0.2f) : it.fit == 3 ? (mel ? 1 : tank ? 0.5f : 0.3f) : it.fit == 1 ? (ap ? 1 : 0.3f) : (ap || tank ? 0.2f : 1);
        v.push_back(s * 0.8f);
      }
      itemR.push_back(v);
    }
  }
};

struct Own { int16_t def; int8_t star, board; int8_t it[3]; };
struct Player {
  int hp, gold, level, xp, streak, place, no, ni, acts, lastOpp, lastOpp2, rolls, lastDmg, lastWin;
  bool alive, ended; int8_t corner;
  float strength, rew; uint64_t open; int fieldCount[4];
  Own own[MAX_OWN]; int8_t inv[MAX_INV]; int16_t shop[SHOP];
  int bench() const { int b = 0; for (int i = 0; i < no; i++) b += !own[i].board; return b; }
};

inline int gold3(int star) { return star == 1 ? 1 : star == 2 ? 3 : star == 3 ? 9 : 27; }

struct FightLog { Team a, b; uint64_t seed; int i, j, ghost, stage, round; };

class Game {
 public:
  std::vector<FightLog> *trace = nullptr;
  const FullSet *S; Rng rng; Player P[SEATS]; int pool[128]; int stage, round, alive; bool over;
  long fights = 0;
  Game(const FullSet *s, uint64_t seed) : S(s), rng(seed) { reset(); }

  void reset() {
    stage = 1; round = 2; alive = SEATS; over = false;
    for (size_t i = 0; i < S->units.size(); i++) { int c = S->units[i].cost; pool[i] = c >= 1 && c <= 5 ? S->R.copies[c - 1] : 0; }
    for (Player &p : P) {
      std::memset((void *)&p, 0, sizeof p);
      p.hp = 100; p.level = 1; p.alive = true; p.lastOpp = p.lastOpp2 = -1; p.corner = (int8_t)rng.below(2);
      for (auto &s : p.shop) s = -1;
      int d = drawUnit(0, p); if (d >= 0) gain(p, d);
      giveComp(p);
    }
    beginRound();
  }

  // ------------------------------------------------------------- pool & shop
  bool locked(const Player &p, int unit) const { int l = S->lockOf[unit]; return l >= 0 && !(p.open >> l & 1); }
  int drawUnit(int tier, const Player &p) {
    int tot = 0; for (int i : S->byCost[tier]) if (!locked(p, i)) tot += pool[i];
    if (!tot) return -1;
    int k = rng.below(tot);
    for (int i : S->byCost[tier]) { if (locked(p, i)) continue; k -= pool[i]; if (k < 0) { pool[i]--; return i; } }
    return -1;
  }
  void unlocks(Player &p) {        // checked after every combat
    for (size_t l = 0; l < S->locks.size(); l++) {
      if (p.open >> l & 1) continue;
      const Lock &k = S->locks[l]; if (p.level < k.level) { continue; }
      int have = 0;
      if (k.kind <= 1) for (int i = 0; i < p.no; i++) {
        if (!p.own[i].board) continue;
        const auto &tr = S->units[p.own[i].def].traits; bool in = false; for (int t : tr) in |= t == k.a || t == k.b;
        bool dup = false; for (int j = 0; j < i; j++) dup |= p.own[j].board && p.own[j].def == p.own[i].def;
        if (in && !dup) have += k.kind ? p.own[i].star : 1;
      }
      if (k.kind == 2) { bool on = false; for (int i = 0; i < p.no; i++) on |= p.own[i].board && p.own[i].def == k.a; have = p.fieldCount[k.b] += on; }
      if (k.kind == 3) have = p.gold;
      if (k.kind == 4) for (int i = 0; i < p.no; i++) have |= p.own[i].def == k.a && p.own[i].star >= 2 && p.own[i].it[0] >= 0;
      if (k.kind == 6) for (int i = 0; i < p.no; i++) have |= (p.own[i].def == k.a || p.own[i].def == k.b) && p.own[i].star >= 2;
      if (k.kind == 5 || have >= k.need) p.open |= 1ull << l;
    }
  }
  void clearShop(Player &p) { for (auto &s : p.shop) { if (s >= 0) pool[s]++; s = -1; } }
  void rollShop(Player &p) {
    clearShop(p);
    for (auto &s : p.shop) {
      float r = rng.uni() * 100; int t = 0;
      for (; t < 4; t++) { r -= S->R.odds[p.level][t]; if (r < 0) break; }
      while (t > 0 && S->R.odds[p.level][t] <= 0) t--;
      s = (int16_t)drawUnit(t, p); for (int z = t - 1; s < 0 && z >= 0; z--) s = (int16_t)drawUnit(z, p);
    }
  }
  int copies(const Player &p, int def, int star) const { int c = 0; for (int i = 0; i < p.no; i++) c += p.own[i].def == def && p.own[i].star == star; return c; }
  void gain(Player &p, int def) {
    Own o; o.def = (int16_t)def; o.star = 1; o.board = 0; o.it[0] = o.it[1] = o.it[2] = -1;
    for (int st = 1; st < 3 && copies(p, def, st) >= 2; st++) {       // merge three into one
      int k = 0;
      for (int i = 0; i < p.no && k < 2;) {
        if (p.own[i].def == def && p.own[i].star == st) {
          for (int8_t q : p.own[i].it) if (q >= 0) addItemTo(p, o, q);
          o.board |= p.own[i].board;
          p.own[i] = p.own[--p.no]; k++;
        } else i++;
      }
      o.star = (int8_t)(st + 1);
    }
    if (p.no < MAX_OWN) p.own[p.no++] = o;
  }
  void addItemTo(Player &p, Own &o, int8_t q) { for (auto &s : o.it) if (s < 0) { s = q; return; } if (p.ni < MAX_INV) p.inv[p.ni++] = q; }
  void giveComp(Player &p) { if (p.ni < MAX_INV) p.inv[p.ni++] = (int8_t)rng.below(S->nComp); }
  int sellValue(const Own &o) const { int c = S->units[o.def].cost; int v = c * gold3(o.star); return o.star > 1 && c > 1 ? v - 1 : v; }

  // ------------------------------------------------------------- legality
  bool legal(int s, int a) const {
    const Player &p = P[s];
    if (!p.alive || p.ended) return false;
    if (a == A_END) return true;
    if (p.acts >= MAX_ACTS) return false;
    if (a == A_ROLL) return p.gold >= 2;
    if (a == A_XP) return p.gold >= 4 && p.level < S->R.maxLevel;
    if (a < A_SELL0) {
      int d = p.shop[a - A_BUY0];
      if (d < 0 || p.gold < S->units[d].cost) return false;
      return p.no < std::min(MAX_OWN - 1, 9 + p.level) || copies(p, d, 1) >= 2;
    }
    return a - A_SELL0 < p.no && p.no > 1;
  }
  void addXp(Player &p, int x) {
    p.xp += x;
    while (p.level < S->R.maxLevel && p.xp >= S->R.xpNeed[p.level]) { p.xp -= S->R.xpNeed[p.level]; p.level++; }
  }

  // Applies one action. Returns true when the whole table finished planning and combat ran.
  bool act(int s, int a) {
    Player &p = P[s];
    if (!legal(s, a)) a = A_END;
    p.acts++;
    if (a != A_END) p.rew -= 0.0003f;      // discourages buying and selling the same unit back and forth
    if (a == A_END) p.ended = true;
    else if (a == A_ROLL) { p.gold -= 2; p.rolls++; rollShop(p); }
    else if (a == A_XP) { p.gold -= 4; addXp(p, 4); }
    else if (a < A_SELL0) { int16_t &d = p.shop[a - A_BUY0]; p.gold -= S->units[d].cost; gain(p, d); d = -1; }
    else {
      Own o = p.own[a - A_SELL0];
      p.gold += sellValue(o); pool[o.def] += gold3(o.star);
      for (int8_t q : o.it) if (q >= 0 && p.ni < MAX_INV) p.inv[p.ni++] = q;
      for (int i = a - A_SELL0; i + 1 < p.no; i++) p.own[i] = p.own[i + 1];
      p.no--;
    }
    if (a >= A_XP) arrange(p);
    for (const Player &q : P) if (q.alive && !q.ended) return false;
    return true;
  }

  // ------------------------------------------------------------- board
  float boardStrength(const Player &p, const bool *on) const {
    int cnt[MAX_TRAITS] = {0}; float v = 0;
    for (int i = 0; i < p.no; i++) {
      if (!on[i]) continue;
      const Own &o = p.own[i];
      v += S->unitR[o.def][o.star - 1];
      for (int8_t q : o.it) if (q >= 0) v += S->itemR[o.def][q] * (1 + 0.5f * (o.star - 1));
      bool dup = false; for (int j = 0; j < i; j++) dup |= on[j] && p.own[j].def == o.def;
      if (!dup) for (int t : S->units[o.def].traits) cnt[t] += S->traits[t].byStars ? o.star : 1;
      else v -= 0.3f;
    }
    for (size_t t = 0; t < S->traits.size(); t++) { int k = Combat::tierOf(S->traits[t], cnt[t]); if (k >= 0) v += S->traitR[t][k]; }
    return v;
  }
  void arrange(Player &p) {        // strongest legal lineup, by greedy start plus swaps
    bool on[MAX_OWN] = {false}; int idx[MAX_OWN];
    for (int i = 0; i < p.no; i++) idx[i] = i;
    auto rate = [&](int i) { const Own &o = p.own[i]; float v = S->unitR[o.def][o.star - 1]; for (int8_t q : o.it) if (q >= 0) v += 0.8f; return v; };
    std::sort(idx, idx + p.no, [&](int a, int b) { float x = rate(a), y = rate(b); return x != y ? x > y : a < b; });
    int m = std::min(p.no, p.level);
    for (int i = 0; i < m; i++) on[idx[i]] = true;
    float best = boardStrength(p, on);
    if (p.no > m) for (int pass = 0; pass < 3; pass++) {
      bool any = false;
      for (int i = 0; i < p.no; i++) if (on[i]) for (int j = 0; j < p.no; j++) if (!on[j]) {
        on[i] = false; on[j] = true; float v = boardStrength(p, on);
        if (v > best + 1e-4f) { best = v; any = true; break; }
        on[i] = true; on[j] = false;
      }
      if (!any) break;
    }
    for (int i = 0; i < p.no; i++) p.own[i].board = on[i];
    p.strength = best;
  }
  void equip(Player &p) {          // craft and place items by fitted value
    bool force = stage >= 4 || p.hp < 50;
    while (p.ni > 0) {
      float best = force ? -1e9f : 0.25f; int bu = -1, bi = -1, a = -1, b = -1;
      for (int u = 0; u < p.no; u++) {
        const Own &o = p.own[u];
        if (!o.board || o.it[2] >= 0) continue;
        int have = (o.it[0] >= 0) + (o.it[1] >= 0);
        if (have && S->items[o.it[0]].proc == P_THIEF) continue;       // fills all three slots
        float w = S->unitR[o.def][o.star - 1] * 0.3f + 0.4f * have;     // stack items on the carry
        auto consider = [&](int it, int x, int y) {
          for (int8_t q : o.it) if (q == it) return;
          if (have && S->items[it].proc == P_THIEF) return;
          float v = S->itemR[o.def][it] * (1 + w);
          if (v > best) { best = v; bu = u; bi = it; a = x; b = y; }
        };
        for (int x = 0; x < p.ni; x++) {
          if (p.inv[x] >= S->nComp) { consider(p.inv[x], x, -1); continue; }
          for (int y = x + 1; y < p.ni; y++) if (p.inv[y] < S->nComp) { int it = S->craft[p.inv[x]][p.inv[y]]; if (it >= 0) consider(it, x, y); }
        }
      }
      if (bu < 0) break;
      for (auto &q : p.own[bu].it) if (q < 0) { q = (int8_t)bi; break; }
      if (b >= 0) p.inv[b] = p.inv[--p.ni];
      p.inv[a] = p.inv[--p.ni];
    }
  }
  static void place(const SetData &S, Team &t, int corner) {
    // Tanks and brawlers in front, ranged in back with the strongest carry in a corner.
    static const int F[7] = {3, 2, 4, 1, 5, 0, 6}, B[7] = {0, 1, 2, 3, 4, 5, 6};
    int nf = 0, nb = 0, nm = 0; bool used[28] = {false};
    int ord[MAX_SIDE]; for (int i = 0; i < t.n; i++) ord[i] = i;
    auto items = [&](int i) { int c = 0; for (int q : t.u[i].items) c += q >= 0; return c * 10 + t.u[i].star * 3 + S.units[t.u[i].def].cost; };
    std::sort(ord, ord + t.n, [&](int a, int b) { int x = items(a), y = items(b); return x != y ? x > y : a < b; });
    for (int q = 0; q < t.n; q++) {
      Placed &u = t.u[ord[q]]; const UnitDef &d = S.units[u.def]; int c;
      if (d.range >= 3 && nb < 7) c = B[nb++];
      else if (d.role == TANK && nf < 7) c = 21 + F[nf++];
      else if (d.range <= 2 && d.role != TANK && nm < 7) c = 14 + F[nm++];
      else { c = 0; while (used[corner ? c / 7 * 7 + 6 - c % 7 : c]) c++; }
      u.cell = corner ? c / 7 * 7 + 6 - c % 7 : c;
      while (used[u.cell]) u.cell = (u.cell + 1) % 28;
      used[u.cell] = true;
    }
  }
  Team teamOf(const Player &p) const {
    Team t; t.n = 0; t.stage = stage; t.level = p.level;
    for (int i = 0; i < p.no && t.n < MAX_SIDE; i++) if (p.own[i].board) {
      Placed &u = t.u[t.n++]; u.def = p.own[i].def; u.star = p.own[i].star; for (int k = 0; k < 3; k++) u.items[k] = p.own[i].it[k];
    }
    place(*S, t, p.corner);
    return t;
  }

  // ------------------------------------------------------------- rounds
  bool pvp() const { return stage >= 2 && round != 4 && round != 7; }
  void income(Player &p) {
    int base = stage == 1 ? (round <= 3 ? 2 : 3) : (stage == 2 && round == 1 ? 4 : 5);
    int interest = std::min(5, p.gold / 10);
    p.gold += base + interest;
    if (stage > 1) p.gold += S->R.streak[std::min(7, std::abs(p.streak))];
  }
  void beginRound() {
    for (Player &p : P) {
      if (!p.alive) continue;
      income(p); if (!(stage == 1 && round == 2)) addXp(p, 2);
    }
    if (stage >= 2 && round == 4) {       // carousel: income plus one component, no planning
      for (Player &p : P) if (p.alive) giveComp(p);
      round = 5; beginRound(); return;
    }
    for (Player &p : P) if (p.alive) { p.ended = false; p.acts = 0; p.rolls = 0; rollShop(p); arrange(p); }
  }
  void fight(int i, int j, bool ghost) {   // ghost: j is a copy and takes no result
    uint64_t seed = rng.next(); Combat c(*S, seed); Team ta = teamOf(P[i]), tb = teamOf(P[j]);
    if (trace) trace->push_back({ta, tb, seed, i, j, ghost, stage, round});
    c.addTeam(ta, 0); c.addTeam(tb, 1);
    Result r = c.run(); fights++;
    int base = S->R.baseDmg[std::min(stage, 8)];
    auto settle = [&](Player &p, bool win, int enemy) {
      int dmg = win ? 0 : base + enemy;
      p.hp -= dmg; p.lastDmg = dmg; p.lastWin = win;
      p.streak = win ? (p.streak > 0 ? p.streak + 1 : 1) : (p.streak < 0 ? p.streak - 1 : -1);
      if (win) p.gold++;
      p.rew += (win ? 0.01f : -0.01f) - 0.002f * dmg;
    };
    settle(P[i], r.winner == 0, r.alive[1]);
    P[i].lastOpp2 = P[i].lastOpp; P[i].lastOpp = j;
    if (!ghost) { settle(P[j], r.winner == 1, r.alive[0]); P[j].lastOpp2 = P[j].lastOpp; P[j].lastOpp = i; }
  }
  void resolve() {
    for (Player &p : P) if (p.alive) { arrange(p); equip(p); arrange(p); }
    if (pvp()) {
      int q[SEATS], m = 0; for (int i = 0; i < SEATS; i++) if (P[i].alive) q[m++] = i;
      for (int tries = 0; tries < 8; tries++) {
        for (int i = m - 1; i > 0; i--) std::swap(q[i], q[rng.below(i + 1)]);
        bool ok = true; for (int i = 0; i + 1 < m; i += 2) ok &= P[q[i]].lastOpp != q[i + 1] && P[q[i + 1]].lastOpp != q[i];
        if (ok) break;
      }
      for (int i = 0; i + 1 < m; i += 2) fight(q[i], q[i + 1], false);
      if (m & 1) fight(q[m - 1], q[rng.below(m - 1)], true);
    } else {
      for (Player &p : P) if (p.alive) {
        int c = stage == 1 ? 1 : stage >= 4 ? 3 : 2; while (c--) giveComp(p);
        p.gold += stage == 1 ? 1 + rng.below(2) : 2 + rng.below(3);
      }
    }
    for (Player &p : P) if (p.alive) unlocks(p);
    // Eliminations: lower remaining health finishes lower.
    int dead[SEATS], nd = 0;
    for (int i = 0; i < SEATS; i++) if (P[i].alive && P[i].hp <= 0) dead[nd++] = i;
    std::sort(dead, dead + nd, [&](int a, int b) { return P[a].hp != P[b].hp ? P[a].hp < P[b].hp : a < b; });
    for (int k = 0; k < nd; k++) finish(P[dead[k]], alive--);
    if (alive <= 1) { for (Player &p : P) if (p.alive) finish(p, 1); over = true; return; }
    if (stage == 1 ? round == 4 : round == 7) { stage++; round = 1; } else round++;
    beginRound();
  }
  void finish(Player &p, int place) {
    p.alive = false; p.ended = true; p.place = place; p.rew += (4.5f - place) / 3.5f;
    clearShop(p);
    for (int i = 0; i < p.no; i++) pool[p.own[i].def] += gold3(p.own[i].star);
  }
};

}  // namespace tft
