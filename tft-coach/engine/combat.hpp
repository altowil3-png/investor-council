// Hex auto-battle: movement, targeting, attacks, mana, statuses, items, traits.
// Champion abilities live in champs.inc, included inside the class.
#pragma once
#include "defs.hpp"

namespace tft {

struct Result { int winner; int alive[2]; float time; float dealt[MAX_UNITS], taken[MAX_UNITS], healed[MAX_UNITS]; int casts[MAX_UNITS]; float hpfrac[2]; };
struct Frame { float t; int n; struct { int8_t cell, alive; float hp, mana; int8_t casting, tgt, shield, stun, atk; } u[MAX_UNITS]; };

enum HitFlag { F_AB = 1, F_ATK = 2, F_BOUNCE = 4, F_DOT = 8 };
enum OverKind { O_HIT, O_HEAL, O_ZONE, O_SPLITZONE, O_AURA, O_MANA };
enum OverMode { M_FIXED, M_CURRENT, M_SPREAD };

struct Over {            // anything that repeats: channels, zones, damage and heal over time
  int8_t kind, mode, dmg, flags; int8_t cell, radius; int16_t src, tgt; int left;
  float v, next, interval, pct, pen;
};

struct U {
  const UnitDef *d; int side, star, cell, cost; bool alive, summon, bias, revived, spot;
  float hp, maxhp, aa, ad, adm, ap, apm, as0, asb, armor, mr, crit, critdmg, prec;
  float mana, manamax, regen, dr, amp, vamp, hpow, manaatk, flatdr, shred0;
  int range, tgt, items, natk, casts, role;
  float shield, shieldT, stun, castT, busy, atkT, moveT, age, untT, immT;
  float burnT, woundT, sunder, sunderT, shred, shredT, slow, slowT, weak, weakT, capT, vuln, vulnT, vampMiss, asMiss, captDA;
  float venom, venomR; int venomSrc, discs, nail;
  float mul, c[6], healedTot, recv;
  struct { int stat; float v, t; } buf[10]; int nb;
  int procs[3]; const float *pv[3]; float ps[3]; int np;
  uint32_t tr;            // scripted traits this unit holds
  float dealt, taken, healed;
};

class Combat {
 public:
  const SetData &S; Rng rng; U u[MAX_UNITS]; int n = 0; uint64_t occ = 0; float t = 0;
  std::vector<Frame> *rec = nullptr;
  const float *T[2][N_TS]; int tcount[2][N_TS]; int stage[2], level[2], ghouls[2]; float dmgSum[2]; int idol[2];
  Over ov[160]; int no = 0; UnitDef sdef[4];
  Combat(const SetData &s, uint64_t seed) : S(s), rng(seed) {
    std::memset((void *)T, 0, sizeof T); std::memset(tcount, 0, sizeof tcount);
    for (int k = 0; k < 2; k++) { stage[k] = 4; level[k] = 8; ghouls[k] = 0; dmgSum[k] = 0; idol[k] = -1; }
  }

  static void traitCounts(const SetData &S, const Team &tm, int *cnt) {
    for (size_t i = 0; i < S.traits.size(); i++) cnt[i] = 0;
    for (int i = 0; i < tm.n; i++) {
      bool dup = false; int best = tm.u[i].star;
      for (int j = 0; j < tm.n; j++) if (j != i && tm.u[j].def == tm.u[i].def) { if (j < i) dup = true; best = std::max(best, tm.u[j].star); }
      if (dup) continue;
      for (int tr : S.units[tm.u[i].def].traits) cnt[tr] += S.traits[tr].byStars ? best : 1;
    }
  }
  static int tierOf(const TraitDef &T, int c) { int k = -1; for (size_t i = 0; i < T.tiers.size(); i++) if (c >= T.tiers[i].need) k = (int)i; return k; }

  void addTeam(const Team &tm, int side) {
    int cnt[MAX_TRAITS], first = n; stage[side] = tm.stage; level[side] = tm.level;
    traitCounts(S, tm, cnt); noteTeam(tm, side); int activeTraits = 0;
    for (size_t k = 0; k < S.traits.size(); k++) {
      int ti = tierOf(S.traits[k], cnt[k]); if (ti < 0) continue;
      if (S.traits[k].tiers[0].need > 1 || S.traits[k].tiers.size() > 1) activeTraits++;
      if (S.traits[k].script) { T[side][S.traits[k].script] = S.traits[k].tiers[ti].p; tcount[side][S.traits[k].script] = cnt[k]; }
    }
    for (int i = 0; i < tm.n && n < MAX_UNITS; i++) {
      const Placed &p = tm.u[i]; const UnitDef &d = S.units[p.def]; float st[N_STATS] = {0};
      for (size_t k = 0; k < S.traits.size(); k++) {
        int ti = tierOf(S.traits[k], cnt[k]); if (ti < 0) continue;
        bool has = std::find(d.traits.begin(), d.traits.end(), (int)k) != d.traits.end();
        const TraitTier &tt = S.traits[k].tiers[ti];
        for (int s = 0; s < N_STATS; s++) st[s] += tt.team[s] + (has ? tt.self[s] : 0.f);
      }
      U &x = u[n]; std::memset((void *)&x, 0, sizeof x);
      for (int tr : d.traits) if (S.traits[tr].script) x.tr |= 1u << S.traits[tr].script;
      int its[3] = {p.items[0], p.items[1], p.items[2]};
      for (int k = 0; k < 3; k++) if (its[k] >= 0 && S.items[its[k]].proc == P_THIEF) {   // two random finished items
        applyItem(x, st, its[k]);
        its[0] = S.fullItems[rng.below((int)S.fullItems.size())]; its[1] = S.fullItems[rng.below((int)S.fullItems.size())]; its[2] = -1; break;
      }
      for (int k = 0; k < 3; k++) if (its[k] >= 0) { applyItem(x, st, its[k]); x.items++; }
      static const float HPM[4] = {1.f, 1.8f, 3.24f, 4.68f};
      int s0 = std::min(std::max(p.star, 1), 4) - 1;
      x.d = &d; x.side = side; x.star = s0; x.alive = true; x.cost = d.cost; x.role = d.role; x.tgt = -1; x.venomSrc = -1; x.mul = 1;
      x.cell = side == 0 ? p.cell : CELLS - 1 - p.cell;
      if (occ >> x.cell & 1) x.cell = freeNear(x.cell);
      teamBonuses(x, st, side, activeTraits, p);
      x.maxhp = (d.hp * HPM[s0] + st[S_HP]) * (1 + st[S_HP_PCT]);
      if (d.script == SETT) x.maxhp *= d.p[0][s0];
      x.hp = x.maxhp; x.aa = d.aa[s0]; x.ad = st[S_AD]; x.adm = 1 + st[S_AD_MULT]; x.ap = st[S_AP]; x.apm = 1 + st[S_AP_MULT];
      x.as0 = d.as; x.asb = st[S_AS]; x.armor = d.armor + st[S_ARMOR]; x.mr = d.mr + st[S_MR];
      x.crit = d.crit + st[S_CRIT]; x.critdmg = d.critdmg + st[S_CRITDMG]; x.prec = st[S_PRECISION];
      if (x.prec > 1) x.critdmg += 0.1f * (x.prec - 1);
      x.manamax = d.mana * (x.tr >> TS_KDA & 1 && T[side][TS_KDA] ? 1 - T[side][TS_KDA][0] * kdaBoost(side) : 1.f);
      x.mana = std::min(d.mana0 + st[S_MANA0], x.manamax);
      x.regen = st[S_REGEN] + (d.role == CASTER ? 2.f : 0.f);
      x.dr = st[S_DR]; x.amp = st[S_AMP]; x.vamp = st[S_VAMP]; x.hpow = st[S_HEALPOWER];
      if (d.role == FIGHTER) x.asb += std::min(0.30f, 0.05f * tm.stage);
      x.range = d.range + (int)st[S_RANGE];
      static const float MPA[6] = {5, 10, 10, 10, 7, 10};
      x.manaatk = MPA[d.role] + st[S_MANA_ATK];
      x.atkT = 0.2f * rng.uni();
      occ |= 1ull << x.cell; n++;
    }
    pickSpecial(side, first);
  }

  Result run() {
    for (int i = 0, m = n; i < m; i++) if (u[i].alive) begin(i);
    float nextFrame = 0;
    while (t < MAX_TIME) {
      if (rec && t >= nextFrame) { snap(); nextFrame += 0.2f; }
      int m = n, off = rng.below(m);
      for (int k = 0; k < m; k++) { int i = (k + off) % m; if (u[i].alive) step(i); }
      runOvers(); t += DT;
      int a[2] = {0, 0}; for (int i = 0; i < n; i++) if (u[i].alive) a[u[i].side]++;
      if (!a[0] || !a[1]) break;
    }
    if (rec) snap();
    Result r; std::memset(&r, 0, sizeof r); float mh[2] = {0, 0}, h[2] = {0, 0};
    for (int i = 0; i < n; i++) {
      mh[u[i].side] += u[i].maxhp;
      if (u[i].alive) { if (!u[i].summon) r.alive[u[i].side]++; h[u[i].side] += u[i].hp; }
      r.dealt[i] = u[i].dealt; r.taken[i] = u[i].taken; r.casts[i] = u[i].casts; r.healed[i] = u[i].healed;
    }
    int live[2] = {0, 0}; for (int i = 0; i < n; i++) if (u[i].alive) live[u[i].side]++;
    for (int s = 0; s < 2; s++) r.hpfrac[s] = mh[s] > 0 ? h[s] / mh[s] : 0;
    r.time = t; r.winner = (live[0] && live[1]) || (!live[0] && !live[1]) ? -1 : (live[0] ? 0 : 1);
    return r;
  }

 private:
  // ------------------------------------------------------------ setup
  void applyItem(U &x, float *st, int it) {
    const ItemDef &d = S.items[it];
    for (int s = 0; s < N_STATS; s++) st[s] += d.st[s];
    if (d.proc != P_NONE && x.np < 3) { x.procs[x.np] = d.proc; x.pv[x.np] = d.pv; x.np++; }
  }
  float kdaBoost(int s) const { return tcount[s][TS_KDA] >= 10 ? T[s][TS_KDA][5] : 1.f; }
  bool has(const U &x, int ts) const { return T[x.side][ts] && (x.tr >> ts & 1); }
  void teamBonuses(U &x, float *st, int side, int active, const Placed &p) {
    if (const float *v = T[side][TS_HEARTSTEEL]) {
      float own = has1(x, TS_HEARTSTEEL) ? 1 + v[8] : 1.f;
      static const int who[7] = {ALUNE, APHELIOS, EZREAL, KSANTE, KAYN, SETT, YONE}; static const int stat[7] = {S_AP, S_AS, S_CRIT, S_ARMOR, S_AD, S_HP, S_VAMP};
      for (int q = 0; q < 7; q++) if (fielded[side] >> q & 1) { st[stat[q]] += v[1 + q] * own; if (who[q] == KSANTE) st[S_MR] += v[1 + q] * own; }
    }
    if (const float *v = T[side][TS_GUFENG]) if (has1(x, TS_GUFENG)) { float l = (float)level[side]; st[S_AD] += 0.01f * v[0] * l; st[S_AP] += 0.01f * v[0] * l; st[S_ARMOR] += v[0] * l; st[S_MR] += v[0] * l; st[S_HP_PCT] += v[1] * l; }
    if (const float *v = T[side][TS_JAZZ]) { float k = active * (1 + (has1(x, TS_JAZZ) && tcount[side][TS_JAZZ] >= 4 ? v[2] : 0.f)); st[S_HP_PCT] += v[0] * k; st[S_AMP] += v[1] * k; }
    if (const float *v = T[side][TS_HYPERPOP]) if (has1(x, TS_HYPERPOP)) { float hype = (float)std::max(0, stage[side] - 1); st[S_HP] += v[0] + v[2] * hype; st[S_AS] += v[1] + v[3] * hype; }
    if (const float *v = T[side][TS_CHOREO]) { float k = has1(x, TS_CHOREO) ? 2.f : 1.f; if (p.cell >= 14) { x.shield += v[0] * k; x.shieldT = 20; } else st[S_AMP] += v[1] * k; }
    if (const float *v = T[side][TS_FRONTMAN]) if (has1(x, TS_FRONTMAN)) st[S_HP_PCT] += v[0];
    if (const float *v = T[side][TS_BEACH]) if (has1(x, TS_BEACH)) st[S_AS] += v[0];
  }
  bool has1(const U &x, int ts) const { return x.tr >> ts & 1; }

 public:
  uint32_t fielded[2] = {0, 0};      // which Heartsteel members are on the board
  void noteTeam(const Team &tm, int side) {
    static const int who[7] = {ALUNE, APHELIOS, EZREAL, KSANTE, KAYN, SETT, YONE};
    for (int i = 0; i < tm.n; i++) for (int q = 0; q < 7; q++) if (S.units[tm.u[i].def].script == who[q]) fielded[side] |= 1u << q;
  }

 private:
  int bestOf(int side, int first, uint32_t need, bool carry, const bool *skip = nullptr) {
    int b = -1; float bs = -1;
    for (int i = first; i < n; i++) {
      if (u[i].side != side || (skip && skip[i]) || (need && !(u[i].tr & need))) continue;
      float s = u[i].items * 10.f + u[i].cost * (1 + u[i].star) - (carry && u[i].role == TANK ? 30 : 0);
      if (s > bs) { bs = s; b = i; }
    }
    return b;
  }
  void pickSpecial(int side, int first) {
    bool skip[MAX_UNITS] = {false};
    if (const float *v = T[side][TS_HEARTSTEEL]) for (int k = 0; k < (int)v[0]; k++) { int b = bestOf(side, first, 1u << TS_HEARTSTEEL, false, skip); if (b >= 0) { u[b].bias = true; skip[b] = true; } }
    std::memset(skip, 0, sizeof skip);
    if (const float *v = T[side][TS_HITMAKER]) for (int k = 0; k < (int)v[0]; k++) { int b = bestOf(side, first, 1u << TS_HITMAKER, false, skip); if (b >= 0) { u[b].ad += v[1]; skip[b] = true; } }
    if (T[side][TS_MANAGER]) { int b = bestOf(side, first, 0, true); if (b >= 0) u[b].spot = true; }
    if (const float *v = T[side][TS_IONIC]) if (v[5] >= 2) for (int i = first; i < n; i++) if (has1(u[i], TS_IONIC)) { bool ap = magicUser(u[i]); (ap ? u[i].ap : u[i].ad) += ap ? v[4] : v[3]; }
    if (const float *v = T[side][TS_PENTAKILL]) ghouls[side] = (int)v[1];
    if (T[side][TS_ROCK]) {          // idol numbers are not in the data files; estimated
      int c = tcount[side][TS_ROCK]; float h = (c >= 7 ? 2600.f : c >= 5 ? 1500.f : c >= 4 ? 1100.f : 800.f) * (0.6f + 0.15f * stage[side]);
      int cell = side == 0 ? 24 : CELLS - 1 - 24; idol[side] = summon(side, cell, h, 60, 0.6f, 1, 50, true);
    }
  }
  static bool magicUser(const U &x) { return x.d->script && apUser(x.d->script); }
  static bool apUser(int s) {
    switch (s) { case KATARINA: case NEEKO: case ZIGGS: case ZOE: case JAX: case KARTHUS: case LULU: case LUX: case RENATA: case SERAPHINE: case BARD: case EVELYNN: case MALZAHAR: case SYNDRA: case AHRI: case ALUNE: case AURORA: case KAYLE: case LOCKE: case MEL: case YUUMI: case AKALI_TD: case GWEN: case JANNA: case MORDEKAISER: case NIDALEE: case NUNU: case RAKAN: case SONA: case TALIYAH: case TEEMO: case TWISTEDFATE: case VLADIMIR: case ELISE: case ANNIE: case SWAIN: case AMUMU: return true; default: return false; }
  }
  int summon(int side, int cell, float hp, float ad, float as, int range, float res, bool tank) {
    if (n >= MAX_UNITS) return -1;
    int k = tank ? 0 : 1; UnitDef &d = sdef[k]; d.role = tank ? TANK : FIGHTER; d.script = 0; d.mana = 0; d.cast = 0.5f;
    U &x = u[n]; std::memset((void *)&x, 0, sizeof x);
    x.d = &d; x.side = side; x.alive = x.summon = true; x.cell = (occ >> cell & 1) ? freeNear(cell) : cell; x.hp = x.maxhp = hp; x.aa = ad; x.adm = x.apm = x.mul = 1;
    x.as0 = as; x.armor = x.mr = res; x.crit = 0.25f; x.critdmg = 1.4f; x.range = range; x.tgt = x.venomSrc = -1; x.role = d.role;
    occ |= 1ull << x.cell; return n++;
  }

  // ------------------------------------------------------------ helpers
  void snap() {
    Frame f; f.t = t; f.n = n;
    for (int i = 0; i < n; i++) f.u[i] = {(int8_t)u[i].cell, (int8_t)u[i].alive, std::max(0.f, u[i].hp / u[i].maxhp), u[i].manamax > 0 ? u[i].mana / u[i].manamax : 0, (int8_t)(u[i].castT > 0 || u[i].busy > 0), (int8_t)u[i].tgt, (int8_t)(u[i].shield > 0), (int8_t)(u[i].stun > 0), (int8_t)(u[i].natk & 63)};
    rec->push_back(f);
  }
  int freeNear(int c) { for (int r = 1; r < 14; r++) { uint64_t m = hex().within[c][r] & ~occ & ALL; if (m) return nth(m); } return c; }
  void moveTo(U &x, int c) { occ &= ~(1ull << x.cell); x.cell = c; occ |= 1ull << c; }
  int nth(uint64_t m) { int k = rng.below(__builtin_popcountll(m)); while (k--) m &= m - 1; return __builtin_ctzll(m); }
  int dist(int i, int j) const { return hex().dist[u[i].cell][u[j].cell]; }
  float buff(const U &x, int s) const { float v = 0; for (int i = 0; i < x.nb; i++) if (x.buf[i].stat == s) v += x.buf[i].v; return v; }
  void addBuff(U &x, int s, float v, float dur) {
    if (x.nb == 10) { int k = 0; for (int i = 1; i < 10; i++) if (x.buf[i].t < x.buf[k].t) k = i; x.buf[k] = {s, v, dur}; return; }
    x.buf[x.nb++] = {s, v, dur};
  }
  float AD(const U &x) const { return (1 + x.ad + buff(x, S_AD)) * x.adm; }
  float AP(const U &x) const { return (1 + x.ap + buff(x, S_AP)) * x.apm; }
  float A(const U &x, float v) const { return v * AD(x) * x.mul; }
  float M(const U &x, float v) const { return v * AP(x) * x.mul; }
  float missing(const U &x) const { return std::min(1.f, std::max(0.f, 1 - x.hp / x.maxhp)); }
  float AS(const U &x) const {
    float b = x.asb + buff(x, S_AS);
    if (const float *v = T[x.side][TS_SLAYER]) if (has1(x, TS_SLAYER)) b += v[0] * missing(x);
    float as = x.as0 * (1 + b) * (x.slowT > 0 ? 1 - x.slow : 1.f) * (t > OVERTIME ? 2.f : 1.f);
    return std::min(6.f, std::max(0.2f, as));
  }
  bool proc(const U &x, int p, int *k) const { for (int i = 0; i < x.np; i++) if (x.procs[i] == p) { *k = i; return true; } return false; }
  void gainMana(U &x, float v) { int k; if (x.manamax <= 0 || x.castT > 0 || x.busy > 0) return; if (proc(x, P_HELM, &k)) v *= 1 + x.pv[k][0]; x.mana = std::min(x.manamax, x.mana + v); }
  void shield(int i, float v, float dur) { U &x = u[i]; if (!x.alive) return; v *= 1 + x.hpow; x.shield += v; x.shieldT = std::max(x.shieldT, dur); x.recv += v; }
  void heal(int i, float v) {
    U &x = u[i]; if (!x.alive || v <= 0) return;
    v *= (1 + x.hpow) * (x.woundT > 0 ? 0.67f : 1.f) * (t > OVERTIME ? 0.34f : 1.f);
    float g = std::min(x.maxhp - x.hp, v); x.hp += g; x.healed += g; x.recv += v;
  }
  void gainHp(U &x, float v) { x.maxhp += v; x.hp += v; }
  void stun(int i, float d) { U &x = u[i]; if (!x.alive || x.immT > 0 || d <= 0) return; x.stun = std::max(x.stun, d * (t > OVERTIME ? 0.34f : 1.f)); }
  void captivate(int i, int j, float d) { if (T[u[i].side][TS_CLASSICAL]) u[j].capT = std::max(u[j].capT, d); }
  void sunder(U &b, float v, float d) { b.sunder = std::max(b.sunderT > 0 ? b.sunder : 0.f, v); b.sunderT = std::max(b.sunderT, d); }
  void shredMR(U &b, float v, float d) { b.shred = std::max(b.shredT > 0 ? b.shred : 0.f, v); b.shredT = std::max(b.shredT, d); }
  void slowIt(U &b, float v, float d) { b.slow = std::max(b.slowT > 0 ? b.slow : 0.f, v); b.slowT = std::max(b.slowT, d); }
  void weaken(U &b, float v, float d) { b.weak = v; b.weakT = std::max(b.weakT, d); }
  void burn(U &b, float d) { b.burnT = std::max(b.burnT, d); b.woundT = std::max(b.woundT, d); }
  void venomAdd(int i, int j, float v, float dur) { U &b = u[j]; if (!b.alive) return; b.venom += v; b.venomR = std::max(b.venomR, 1.f) ; b.venomR = dur; b.venomSrc = i; }
  float enc(const U &x) const { return has(x, TS_ENCORE) ? T[x.side][TS_ENCORE][0] : 0.f; }
  bool edm(const U &x) const { return has(x, TS_EDM); }

  int nearest(int i, bool attackable = true) {
    int b = -1; float bs = 1e9f;
    for (int j = 0; j < n; j++) { if (!u[j].alive || u[j].side == u[i].side || (attackable && u[j].untT > 0)) continue; float s = dist(i, j) + 0.01f * rng.uni(); if (s < bs) { bs = s; b = j; } }
    return b;
  }
  int prim(int i) { int q = u[i].tgt; if (q >= 0 && u[q].alive) return q; q = nearest(i); return q >= 0 ? q : nearest(i, false); }
  int farthest(int i, int maxr = 99) { int b = -1; float bs = -1; for (int j = 0; j < n; j++) { if (!u[j].alive || u[j].side == u[i].side) continue; int d = dist(i, j); if (d > maxr) continue; float s = d + 0.01f * rng.uni(); if (s > bs) { bs = s; b = j; } } return b; }
  int topDamage(int side) { int b = -1; float bs = -1; for (int j = 0; j < n; j++) if (u[j].alive && u[j].side == side && u[j].dealt > bs) { bs = u[j].dealt; b = j; } return b; }
  int lowestAlly(int i, bool other = false) { int b = -1; float f = 2; for (int j = 0; j < n; j++) if (u[j].alive && u[j].side == u[i].side && !(other && j == i)) { float q = u[j].hp / u[j].maxhp; if (q < f) { f = q; b = j; } } return b; }
  int nearestN(int i, int cell, int k, int *out, int side, int skip = -1) {     // k closest units of a side to a cell
    int c = 0; float key[MAX_UNITS];
    for (int j = 0; j < n; j++) { if (!u[j].alive || u[j].side != side || j == skip) continue; out[c] = j; key[c++] = hex().dist[cell][u[j].cell] + 0.01f * rng.uni(); }
    (void)i;
    for (int a = 0; a < c && a < k; a++) { int m = a; for (int b = a + 1; b < c; b++) if (key[b] < key[m]) m = b; std::swap(key[a], key[m]); std::swap(out[a], out[m]); }
    return std::min(c, k);
  }
  int inRange(int cell, int r, int side, int *out, int skip = -1) { int c = 0; for (int j = 0; j < n; j++) if (u[j].alive && u[j].side == side && j != skip && hex().dist[cell][u[j].cell] <= r) out[c++] = j; return c; }
  void aoe(int i, int cell, int r, float v, int type, int skip = -1, int fl = F_AB) { int o[MAX_UNITS], c = inRange(cell, r, 1 - u[i].side, o, skip); for (int q = 0; q < c; q++) hit(i, o[q], v, type, fl); }
  int lineOf(int i, int tg, float len, int *out, float half = 0.6f) {      // primary first, then others along the ray
    int c = 0; const Hex &H = hex(); out[c++] = tg;
    float dx = H.x[u[tg].cell] - H.x[u[i].cell], dy = H.y[u[tg].cell] - H.y[u[i].cell], l = std::sqrt(dx * dx + dy * dy) + 1e-6f; dx /= l; dy /= l;
    for (int k = 0; k < n; k++) {
      if (k == tg || !u[k].alive || u[k].side == u[i].side) continue;
      float ex = H.x[u[k].cell] - H.x[u[i].cell], ey = H.y[u[k].cell] - H.y[u[i].cell], al = ex * dx + ey * dy, pe = std::fabs(ex * dy - ey * dx);
      if (al > 0 && al <= len + 0.5f && pe <= half) out[c++] = k;
    }
    return c;
  }
  int coneOf(int i, int tg, float len, int *out) {
    int c = 0; const Hex &H = hex(); out[c++] = tg;
    float dx = H.x[u[tg].cell] - H.x[u[i].cell], dy = H.y[u[tg].cell] - H.y[u[i].cell], l = std::sqrt(dx * dx + dy * dy) + 1e-6f; dx /= l; dy /= l;
    for (int k = 0; k < n; k++) {
      if (k == tg || !u[k].alive || u[k].side == u[i].side) continue;
      float ex = H.x[u[k].cell] - H.x[u[i].cell], ey = H.y[u[k].cell] - H.y[u[i].cell], al = ex * dx + ey * dy, pe = std::fabs(ex * dy - ey * dx);
      if (al > 0 && al <= len + 0.3f && pe <= 0.6f * al + 0.3f) out[c++] = k;
    }
    return c;
  }
  void dashTo(int i, int j) { U &x = u[i]; if (dist(i, j) <= 1) { x.tgt = j; return; } uint64_t m = hex().neigh[u[j].cell] & ~occ; if (m) { int best = -1, bd = 99; uint64_t w = m; while (w) { int c = __builtin_ctzll(w); w &= w - 1; int d = hex().dist[c][x.cell]; if (d < bd) { bd = d; best = c; } } moveTo(x, best); } x.tgt = j; }
  int countAlive(int side) const { int c = 0; for (int i = 0; i < n; i++) c += u[i].alive && u[i].side == side; return c; }
  Over &over(int kind, int src, int tgt, float v, float interval, int times, int dmg = MAGIC, int fl = F_AB) {
    static thread_local Over spare; if (no >= 160) return spare;
    Over &o = ov[no++]; std::memset((void *)&o, 0, sizeof o);
    o.kind = (int8_t)kind; o.mode = M_FIXED; o.src = (int16_t)src; o.tgt = (int16_t)tgt; o.cell = -1; o.v = v; o.interval = interval; o.next = t + interval; o.left = times; o.dmg = (int8_t)dmg; o.flags = (int8_t)fl; o.pct = 1; o.radius = 1; return o;
  }
  // A volley of equal hits over `dur` seconds, a share on the main target and the rest spread nearby.
  void volley(int i, int tg, int hits, float v, int type, float dur, float share, int radius, float pen = 0) {
    Over &o = over(O_HIT, i, tg, v, dur / hits, hits, type); o.mode = share < 1 ? M_SPREAD : M_CURRENT; o.pct = share; o.radius = (int8_t)radius; o.pen = pen; o.next = t; u[i].busy = std::max(u[i].busy, dur);
  }
  void runOvers() {
    for (int q = 0; q < no;) {
      Over &o = ov[q]; bool drop = false; int guard = 0;
      while (!drop && o.left > 0 && t + 1e-4f >= o.next && guard++ < 8) {
        o.left--; o.next += o.interval; U &s = u[o.src]; int out[MAX_UNITS], c;
        bool channel = o.mode != M_FIXED;
        if (channel && !s.alive) { drop = true; break; }
        switch (o.kind) {
          case O_HIT: {
            int j = o.tgt;
            if (j < 0 || !u[j].alive) { if (o.mode == M_FIXED) { drop = true; break; } j = prim(o.src); o.tgt = (int16_t)j; if (j < 0) { drop = true; break; } }
            if (o.mode == M_SPREAD && rng.uni() > o.pct) { c = inRange(u[j].cell, o.radius, 1 - s.side, out, j); if (c) j = out[rng.below(c)]; }
            s.shred0 = o.pen; hit(o.src, j, o.v, o.dmg, o.flags); s.shred0 = 0; break; }
          case O_HEAL: if (u[o.tgt].alive) heal(o.tgt, o.v); else drop = true; break;
          case O_MANA: if (u[o.tgt].alive) gainMana(u[o.tgt], o.v); break;
          case O_AURA: if (!s.alive) { drop = true; break; } aoe(o.src, s.cell, o.radius, o.v, o.dmg, -1, o.flags); break;
          case O_ZONE: aoe(o.src, o.cell, o.radius, o.v, o.dmg, -1, o.flags); break;
          case O_SPLITZONE: c = inRange(o.cell, o.radius, 1 - s.side, out); for (int k = 0; k < c; k++) hit(o.src, out[k], o.v / c, o.dmg, o.flags); break;
        }
      }
      if (drop || o.left <= 0) ov[q] = ov[--no]; else q++;
    }
  }

  // ------------------------------------------------------------ damage
  void die(int i, int by) {
    U &x = u[i];
    if (x.d->script == OLAF && !x.revived) { x.revived = true; x.hp = x.maxhp; x.asb += x.d->p[2][x.star]; x.stun = 0; return; }
    x.alive = false; occ &= ~(1ull << x.cell);
    if (const float *v = T[1 - x.side][TS_CLASSICAL]) if (x.capT > 0 && v[3] > 0) { int b = -1; float f = 2; for (int j = 0; j < n; j++) if (u[j].alive && u[j].side != x.side && has1(u[j], TS_CLASSICAL) && u[j].hp / u[j].maxhp < f) { f = u[j].hp / u[j].maxhp; b = j; } if (b >= 0) heal(b, v[3] * u[b].maxhp); }
    onDeath(i, by);
  }
  float hit(int ai, int bi, float v, int type, int fl) {
    U &a = u[ai], &b = u[bi]; if (!b.alive || v <= 0) return 0;
    int k; bool crit = false;
    if (!(fl & (F_BOUNCE | F_DOT)) && ((fl & F_ATK) || a.prec > 0) && rng.uni() < a.crit + buff(a, S_CRIT)) { crit = true; v *= a.critdmg + std::max(0.f, a.crit - 1) * 0.5f; }
    float raw = v, amp = a.amp + buff(a, S_AMP) + a.captDA - (a.weakT > 0 ? a.weak : 0);
    if (proc(a, P_GSLAYER, &k) && b.role == TANK) amp += a.pv[k][0];
    if (proc(a, P_STRIKER, &k)) { if (crit) { a.ps[k] = std::min(a.pv[k][1], a.ps[k] + 1); a.c[5] = 5; } amp += a.c[5] > 0 ? a.ps[k] * a.pv[k][0] : 0; }
    if (a.capT > 0 && T[b.side][TS_CLASSICAL]) amp -= T[b.side][TS_CLASSICAL][0];
    if (b.vulnT > 0) amp += b.vuln;
    v *= std::max(0.1f, 1 + amp); float pre = v;
    if (type == PHYS) { float r = std::max(0.f, (b.armor + buff(b, S_ARMOR)) * (1 - std::min(0.95f, (b.sunderT > 0 ? b.sunder : 0) + a.shred0))); v *= 100 / (100 + r); }
    else if (type == MAGIC) { float r = std::max(0.f, (b.mr + buff(b, S_MR)) * (1 - std::min(0.95f, (b.shredT > 0 ? b.shred : 0) + a.shred0))); v *= 100 / (100 + r); }
    if (type != TRUE_DMG) {
      float keep = (1 - std::min(0.9f, b.dr)) * (1 - std::min(0.9f, buff(b, S_DR)));
      if (const float *j = T[b.side][TS_JUGG]) if (has1(b, TS_JUGG)) keep *= 1 - (j[0] + (j[1] - j[0]) * missing(b));
      if (proc(b, P_STEADFAST, &k)) keep *= 1 - (b.hp > 0.5f * b.maxhp ? b.pv[k][0] : b.pv[k][1]);
      if (b.role == REAPER && b.tgt != ai) keep *= 0.85f;
      if ((fl & F_AB) && T[b.side][TS_RNB]) keep *= 1 - T[b.side][TS_RNB][0];
      if ((fl & F_ATK) && proc(b, P_BRAMBLE, &k)) keep *= 0.95f;
      v = std::max(0.f, v * keep - b.flatdr);
      if (b.d->script == EVELYNN && enshrouded(b)) v *= 1 - b.d->p[2][b.star];
    }
    if (const float *q = T[a.side][TS_TRUEDMG]) if (has1(a, TS_TRUEDMG)) v *= 1 + q[0];
    if (b.d->script == MEL && tcount[b.side][TS_RNB] >= 2) for (int j = 0; j < n; j++) if (u[j].alive && u[j].side == b.side && u[j].d->script == RELL) { float s = v * T[b.side][TS_RNB][1]; v -= s; u[j].hp = std::max(1.f, u[j].hp - s); break; }
    a.dealt += v; b.taken += v; dmgSum[a.side] += v;
    float rem = v; if (b.shield > 0) { float s = std::min(b.shield, rem); b.shield -= s; rem -= s; } b.hp -= rem;
    float vamp = a.vamp + buff(a, S_VAMP); if (const float *q = T[a.side][TS_SLAYER]) if (has1(a, TS_SLAYER)) vamp += q[1] * missing(a);
    if (proc(a, P_HOJ, &k)) vamp += a.hp > 0.5f * a.maxhp ? a.pv[k][1] : 2 * a.pv[k][1];
    if (vamp > 0 && a.alive) heal(ai, v * vamp);
    if (proc(a, P_GUNBLADE, &k)) { int al = lowestAlly(ai, true); if (al >= 0) heal(al, v * a.pv[k][0]); }
    if (a.d->script == MEL && tcount[a.side][TS_RNB] >= 2) for (int j = 0; j < n; j++) if (u[j].alive && u[j].side == a.side && u[j].d->script == RELL) heal(j, v * T[a.side][TS_RNB][2]);
    if (T[a.side][TS_ROCK] && has1(a, TS_ROCK) && tcount[a.side][TS_ROCK] >= 4 && idol[a.side] >= 0) { heal(idol[a.side], v * T[a.side][TS_ROCK][0]); u[idol[a.side]].c[0] += v; }
    if (b.role == TANK && b.manamax > 0) gainMana(b, std::min(42.5f, 0.01f * pre + 0.03f * v));
    if (T[a.side][TS_COLLAB]) inspire(a); if (T[b.side][TS_COLLAB]) inspire(b);
    for (int q = 0; q < a.np; q++) { const float *pv = a.pv[q]; switch (a.procs[q]) {
      case P_BURN: burn(b, pv[0]); break; case P_VOID: shredMR(b, pv[0], pv[1]); break; case P_LW: sunder(b, pv[0], pv[1]); break; default: break; } }
    damaged(bi, ai, v, fl);
    if (b.hp <= 0 && b.alive) die(bi, ai);
    else if (b.alive && ghouls[a.side] > 0 && !b.summon && b.hp < T[a.side][TS_PENTAKILL][0] * b.maxhp) {
      ghouls[a.side]--; int c = b.cell; b.hp = 0; die(bi, ai);
      if (!b.alive) { float g = 0.6f + 0.2f * stage[a.side]; summon(a.side, c, 450 * g, 45 * g, 0.7f, 1, 20, false); }   // ghoul stats estimated
    }
    if (const float *q = T[a.side][TS_TRICKSHOT]) if (has1(a, TS_TRICKSHOT) && !(fl & (F_BOUNCE | F_DOT))) {
      int from = bi; float w = raw; bool used[MAX_UNITS] = {false}; used[bi] = true;
      for (int z = 0; z < (int)q[0]; z++) { int nx = -1, bd = 99; for (int j = 0; j < n; j++) if (u[j].alive && u[j].side == b.side && !used[j]) { int d = hex().dist[u[from].cell][u[j].cell]; if (d < bd) { bd = d; nx = j; } } if (nx < 0) break; w *= q[1]; used[nx] = true; hit(ai, nx, w, type, (fl & F_AB) | F_BOUNCE); from = nx; }
    }
    return v;
  }
  void inspire(U &x) { if (!has1(x, TS_COLLAB) || x.c[4] < 0) return; const float *v = T[x.side][TS_COLLAB]; if (++x.c[4] >= v[0]) { x.c[4] = -1; x.ad += v[1]; x.ap += v[1]; } }
  void damaged(int bi, int ai, float v, int fl) {       // reactions of the unit that was hit
    U &b = u[bi]; float f = b.hp / b.maxhp;
    for (int q = 0; q < b.np; q++) { const float *pv = b.pv[q]; switch (b.procs[q]) {
      case P_TITANS: titan(b, q); break;
      case P_BT: if (!b.ps[q] && f < pv[1] && b.hp > 0) { b.ps[q] = 1; shield(bi, pv[0] * b.maxhp, 5); b.vamp += pv[2]; } break;
      case P_STERAKS: if (!b.ps[q] && f < pv[1] && b.hp > 0) { b.ps[q] = 1; shield(bi, pv[0] * b.maxhp * 0.6f, pv[2]); } break;   // the shield decays, so count part of it
      case P_PROTECTOR: if (!b.ps[q] && f < pv[1] && b.hp > 0) { b.ps[q] = 1; shield(bi, pv[0] * b.maxhp, 5); gainMana(b, pv[2]); } break;
      case P_EDGE: if (!b.ps[q] && f < pv[0] && b.hp > 0) { b.ps[q] = 1; b.stun = b.burnT = b.woundT = b.sunderT = b.shredT = b.slowT = b.weakT = 0; b.untT = pv[2]; heal(bi, pv[1] * (b.maxhp - b.hp)); for (int j = 0; j < n; j++) if (u[j].tgt == bi && u[j].side != b.side) u[j].tgt = -1; } break;
      case P_BRAMBLE: if ((fl & F_ATK) && t >= b.ps[q]) { b.ps[q] = t + pv[1]; aoe(bi, b.cell, 1, pv[0], MAGIC, -1, F_DOT); } break;
      default: break; } }
    champDamaged(bi, ai, v, fl);
  }
  void titan(U &x, int q) { const float *v = x.pv[q]; if (x.ps[q] >= v[1]) return; x.ps[q]++; x.ad += v[0]; x.ap += v[0]; if (x.ps[q] >= v[1]) { float g = x.maxhp * v[2]; gainHp(x, g); x.immT = 99; } }

  // ------------------------------------------------------------ start of fight
  void begin(int i) {
    U &x = u[i];
    for (int k = 0; k < x.np; k++) { const float *v = x.pv[k]; switch (x.procs[k]) {
      case P_CROWNGUARD: shield(i, v[0] * x.maxhp, v[1]); break; case P_QSS: x.immT = v[0]; break;
      case P_EVENSHROUD: addBuff(x, S_ARMOR, v[1], v[2]); addBuff(x, S_MR, v[1], v[2]); break;
      case P_HOJ: break;
      case P_HELM: if (x.role == TANK || x.role == FIGHTER) { x.armor += v[1]; x.mr += v[1]; } else { x.ad += v[2]; x.ap += v[2]; } break; default: break; } }
    if (x.spot) managerTick(x);
    if (has(x, TS_KDA)) kdaPulse(i);
    if (!x.summon) champBegin(i);
  }
  void managerTick(U &x) { const float *v = T[x.side][TS_MANAGER]; x.ad += v[0]; x.ap += v[0]; gainMana(x, v[1]); }
  void kdaPulse(int i) {
    U &x = u[i]; const float *v = T[x.side][TS_KDA]; int c = tcount[x.side][TS_KDA]; float k = kdaBoost(x.side);
    if (c >= 5) shield(i, v[1] * k * x.maxhp, v[2]);
    if (c >= 7) { addBuff(x, S_AS, v[3] * k, v[4] * 0.5f); addBuff(x, S_AS, v[3] * k * 0.5f, v[4]); }
    bool lead = true; for (int j = 0; j < i; j++) lead &= !(u[j].alive && u[j].side == x.side && has1(u[j], TS_KDA));
    if (lead && c >= 13) for (int j = 0; j < n; j++) if (u[j].side != x.side) stun(j, v[6]);
    if (lead && c >= 15) for (int j = 0; j < n; j++) if (u[j].alive && u[j].side != x.side) over(O_HIT, i, j, v[7] * u[j].maxhp / v[8], 1, (int)v[8], MAGIC, F_DOT);
  }

  // ------------------------------------------------------------ one tick of one unit
  void step(int i) {
    U &x = u[i]; const Hex &H = hex(); auto dec = [](float &v) { if (v > 0) v -= DT; };
    float prev = x.age; x.age += DT; auto every = [&](float p) { return (int)(x.age / p + 1e-3f) != (int)(prev / p + 1e-3f); };
    dec(x.shieldT); if (x.shieldT <= 0) x.shield = 0;
    dec(x.woundT); dec(x.sunderT); dec(x.shredT); dec(x.slowT); dec(x.weakT); dec(x.vulnT); dec(x.untT); dec(x.immT); if (x.c[5] > 0) { x.c[5] -= DT; if (x.c[5] <= 0) { int k; if (proc(x, P_STRIKER, &k)) x.ps[k] = 0; } }
    for (int k = 0; k < x.nb;) { x.buf[k].t -= DT; if (x.buf[k].t <= 0) x.buf[k] = x.buf[--x.nb]; else k++; }
    if (x.capT > 0) { x.capT -= DT; if (const float *v = T[1 - x.side][TS_CLASSICAL]) for (int j = 0; j < n; j++) if (u[j].alive && u[j].side != x.side && has1(u[j], TS_CLASSICAL)) u[j].captDA += v[1] * DT / v[2]; }
    if (x.burnT > 0) { x.burnT -= DT; x.hp -= 0.01f * x.maxhp * DT; if (x.hp <= 0) { die(i, -1); if (!x.alive) return; } }
    if (x.venom > 0.5f && every(0.5f)) { float d = std::min(x.venom, x.venom / std::max(1.f, x.venomR * 0.5f) * 0.5f + 1); x.venom -= d; if (x.venomSrc >= 0) { hit(x.venomSrc, i, d, MAGIC, F_AB | F_DOT); if (!x.alive) return; } }
    bool second = every(1.f); gainMana(x, x.regen * DT);
    traitTick(i, every, second);
    for (int q = 0; q < x.np; q++) { const float *v = x.pv[q]; switch (x.procs[q]) {
      case P_RAGEBLADE: if (second) x.asb += v[0]; break;
      case P_ARCHANGEL: if (every(v[1])) x.ap += v[0]; break;
      case P_VISAGE: if (second) heal(i, v[0] * (x.maxhp - x.hp)); break;
      case P_DCLAW: if (every(2.f)) heal(i, v[0] * x.maxhp); break;
      case P_QSS: if (second) x.asb += v[1]; break;
      case P_SUNFIRE: if (every(v[1])) { int o[MAX_UNITS], c = inRange(x.cell, 2, 1 - x.side, o); int best = -1; for (int k = 0; k < c; k++) if (best < 0 || u[o[k]].burnT < u[best].burnT) best = o[k]; if (best >= 0) burn(u[best], v[0]); } break;
      case P_IONIC: if (second) { int o[MAX_UNITS], c = inRange(x.cell, 2, 1 - x.side, o); for (int k = 0; k < c; k++) shredMR(u[o[k]], v[0], 1.2f); } break;
      case P_EVENSHROUD: if (second) { int o[MAX_UNITS], c = inRange(x.cell, 2, 1 - x.side, o); for (int k = 0; k < c; k++) sunder(u[o[k]], v[0], 1.2f); } break;
      case P_GARGOYLE: if (second) { int c = 0; for (int k = 0; k < n; k++) c += u[k].alive && u[k].side != x.side && u[k].tgt == i; x.armor += (c - x.ps[q]) * v[0]; x.mr += (c - x.ps[q]) * v[0]; x.ps[q] = (float)c; } break;
      case P_HOJ: { float want = x.hp > 0.5f * x.maxhp ? v[0] : 0; x.ad += want - x.ps[q]; x.ap += want - x.ps[q]; x.ps[q] = want; } break;
      default: break; } }
    if (!x.summon) { champTick(i, every, second); if (!x.alive) return; }
    if (x.stun > 0) { x.stun -= DT; return; }
    if (x.moveT > 0) { x.moveT -= DT; if (x.atkT > 0) x.atkT -= DT; return; }
    if (x.castT > 0) { x.castT -= DT; if (x.castT <= 0) { x.castT = 0; cast(i); } return; }
    if (x.busy > 0) { x.busy -= DT; return; }
    if (x.atkT > 0) x.atkT -= DT;
    if (x.d->script == SONA) return;

    if (x.tgt >= 0 && (!u[x.tgt].alive || u[x.tgt].untT > 0 || H.dist[x.cell][u[x.tgt].cell] > x.range)) x.tgt = -1;
    if (x.tgt < 0) {
      int bd = 99, b = -1; float bt = 0;
      for (int j = 0; j < n; j++) {
        if (!u[j].alive || u[j].side == x.side || u[j].untT > 0) continue;
        int d = H.dist[x.cell][u[j].cell]; if (d > x.range) continue;
        float w = rng.uni() + (u[j].role == TANK ? 1.f : 0.f);      // equal distance: tanks draw attention first
        if (d < bd || (d == bd && w > bt)) { bd = d; b = j; bt = w; }
      }
      x.tgt = b; if (b >= 0 && !x.summon) champNewTarget(i);
    }
    if (x.tgt >= 0) {
      if (x.manamax > 0 && x.mana >= x.manamax) { startCast(i); return; }
      if (x.atkT <= 0) { attack(i); if (x.alive) x.atkT += 1.f / AS(x); }
      return;
    }
    // Flood outward from every free cell that can reach an enemy; the first wave to
    // touch a neighbour of this unit gives its next step, so units path around others.
    uint64_t goal = 0, freeC = ~occ & ALL;
    for (int j = 0; j < n; j++) if (u[j].alive && u[j].side != x.side && u[j].untT <= 0) goal |= H.within[u[j].cell][std::min(x.range, 15)];
    uint64_t wave = goal & freeC, seen = wave, nb = H.neigh[x.cell];
    for (int g = 0; g < 40 && wave; g++) {
      if (uint64_t m = wave & nb) { moveTo(x, nth(m)); x.moveT += MOVE_TIME; return; }
      uint64_t nx = 0, w = wave; while (w) { nx |= H.neigh[__builtin_ctzll(w)]; w &= w - 1; }
      wave = nx & freeC & ~seen; seen |= wave;
    }
  }
  void startCast(int i) {
    U &x = u[i]; float spent = x.manamax; x.mana = 0; x.castT = x.d->cast;
    for (int j = 0; j < n; j++) { int k; if (u[j].alive && u[j].side != x.side && proc(u[j], P_IONIC, &k) && dist(i, j) <= 2) { hit(j, i, u[j].pv[k][1] * spent, MAGIC, F_DOT); if (!x.alive) return; } }
  }
  template <class F> void traitTick(int i, F every, bool second) {
    U &x = u[i]; const float *v;
    if (x.spot && (v = T[x.side][TS_MANAGER]) && every(v[2])) managerTick(x);
    if (!x.tr) { if (x.summon && i == idol[x.side]) idolTick(i, every); return; }
    if ((v = T[x.side][TS_KDA]) && has1(x, TS_KDA) && prevBelow(x.age, v[9])) kdaPulse(i);
    if ((v = T[x.side][TS_IONIC]) && has1(x, TS_IONIC) && every(v[0])) { heal(i, v[1] * x.maxhp); x.asb += v[2]; }
    if ((v = T[x.side][TS_SWIFT]) && has1(x, TS_SWIFT) && every(v[1]) && x.age / v[1] <= v[2] + 0.5f) x.asb += v[0];
    if ((v = T[x.side][TS_BEACH]) && has1(x, TS_BEACH)) {
      if (every(3.f)) { heal(i, v[2] * x.maxhp); gainMana(x, v[1]); }
      if (v[3] > 0 && every(10.f)) { heal(i, v[3] * x.maxhp); gainMana(x, v[4]); }
    }
    (void)second;
  }
  static bool prevBelow(float age, float at) { return age >= at && age - DT < at; }
  template <class F> void idolTick(int i, F every) {
    U &x = u[i]; const float *v = T[x.side][TS_ROCK]; int c = tcount[x.side][TS_ROCK];
    if (c >= 5 && every(8.f)) { int j = nearest(i, false), o[MAX_UNITS]; if (j >= 0) { int m = lineOf(i, j, 8, o, 1.2f); for (int q = 0; q < m; q++) hit(i, o[q], 120 + 60.f * stage[x.side], MAGIC, F_AB); } }
    if (c >= 7 && every(v[1])) { int o[MAX_UNITS], m = nearestN(i, x.cell, (int)v[2], o, 1 - x.side); for (int q = 0; q < m; q++) hit(i, o[q], x.c[0] * v[3] / m, MAGIC, F_AB); x.c[0] = 0; }
  }
  void attack(int i) {
    U &x = u[i]; int b = x.tgt; x.natk++;
    float before = x.manamax > 0 ? x.manaatk : 0; bool replaced = x.summon ? false : champAttack(i, b);
    if (!replaced) hit(i, b, x.aa * AD(x), PHYS, F_ATK);
    if (!x.alive) return;
    gainMana(x, before);
    for (int q = 0; q < x.np; q++) { const float *v = x.pv[q]; switch (x.procs[q]) {
      case P_KRAKEN: if (x.ps[q] < v[2]) { x.ps[q]++; x.ad += v[0]; if (x.ps[q] >= v[2]) x.asb += v[1]; } break;
      case P_TITANS: titan(x, q); break;
      case P_NASHOR: gainMana(x, v[0] + (rng.uni() < x.crit ? v[1] : 0)); break; default: break; } }
  }
  void cast(int i) {
    U &x = u[i]; x.casts++;
    if (const float *v = T[x.side][TS_FRONTMAN]) if (has1(x, TS_FRONTMAN) && x.casts == 1) gainHp(x, x.maxhp * (v[1] - v[0]) / (1 + v[0]));
    if (x.d->script) { champCast(i); return; }
    for (const Fx &f : x.d->fx) genericFx(i, f);
  }
  void genericFx(int i, const Fx &f) {     // simple data-driven abilities: 0 damage, 1 heal, 2 shield, 3 stun
    U &x = u[i]; int p = f.target == 5 ? i : f.target == 1 ? farthest(i) : prim(i); if (p < 0) return;
    float v = f.v[x.star] * (f.scale == 1 ? AD(x) : f.scale == 2 ? AP(x) : 1.f);
    if (f.type == 1) { heal(p, v); return; } if (f.type == 2) { shield(p, v, f.dur); return; } if (f.type == 3) { stun(p, f.dur); return; }
    hit(i, p, v, f.dmg, F_AB); if (f.shape == 1) aoe(i, u[p].cell, f.radius, v * f.falloff, f.dmg, p);
  }

#include "champs.inc"
};

}  // namespace tft
