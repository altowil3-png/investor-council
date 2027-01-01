// Hex auto-battle: movement, targeting, attacks, mana, statuses, items, traits.
// Champion abilities live in champs.inc, included inside the class.
#pragma once
#include "defs.hpp"

namespace tft {

struct Result { int winner; int alive[2]; float time; float dealt[MAX_UNITS], taken[MAX_UNITS], healed[MAX_UNITS]; int casts[MAX_UNITS], kills[MAX_UNITS]; float hpfrac[2], gold[2], capSec[2]; int bareDead[2], insp[2];
  // Counted for augments. takes: takedowns; spent: mana used; lived: seconds alive; firstDead: the first champion each side lost, or -1.
  int attacks[MAX_UNITS], takes[MAX_UNITS]; float spent[MAX_UNITS], lived[MAX_UNITS], crit[MAX_UNITS], phys[2]; int spots[2], executes[2], empowered[2], idolTakes[2], firstDead[2]; uint32_t joined[2]; };      // joined: bit i set when enemy i was won over
struct Frame { float t; int n; struct { int8_t cell, alive; float hp, mana; int8_t casting, tgt, shield, stun, atk; } u[MAX_UNITS]; };

enum HitFlag { F_AB = 1, F_ATK = 2, F_BOUNCE = 4, F_DOT = 8 };
enum OverKind { O_HIT, O_HEAL, O_ZONE, O_SPLITZONE, O_AURA, O_MANA };
enum OverMode { M_FIXED, M_CURRENT, M_SPREAD };

struct Over {            // anything that repeats: channels, zones, damage and heal over time
  int8_t kind, mode, dmg, flags; int8_t cell, radius; int16_t src, tgt; int left;
  float v, next, interval, pct, pen, rend;      // pen: share of resistance ignored; rend: armor removed for good by each hit
};

struct U {
  const UnitDef *d; int side, star, cell, cost; bool alive, summon, bias, revived, spot;
  float hp, maxhp, aa, ad, adm, ap, apm, as0, asb, armor, mr, crit, critdmg, prec;
  float mana, manamax, regen, dr, amp, vamp, hpow, manaatk, flatdr, shred0;
  int range, tgt, items, natk, casts, role;
  float shield, shieldT, stun, castT, busy, atkT, moveT, age, untT, immT;
  float burnT, woundT, sunder, sunderT, shred, shredT, slow, slowT, weak, weakT, capT, vuln, vulnT, vampMiss, asMiss, captDA;
  float venom, venomR, discDmg; int venomSrc, discs, nail, blues;
  float lockT; bool lockSh, emp; float mul, c[6], healedTot, recv, over, overCap, defer, deferR, lichT; int kills, hero, hitsTaken, bind; float elT, execu; bool front, bare, tango; uint32_t tm; float burnP, blightT, mogulT;
  float onhit, onhitT, grown, grownT, echo; int burnSrc; uint32_t robbed;      // magic damage added to attacks for a while; temporary health; share of damage a clone deals; who set the burn; enemies Zeri has stolen from
  struct { int stat; float v, t; } buf[10]; int nb;
  int itemIx[3]; int procs[3]; const float *pv[3]; float ps[3]; int np;
  uint32_t tr;            // scripted traits this unit holds
  uint32_t hurtBy; int takes; float spent, flight, manaUp; bool top, statue;      // who damaged it; top: strongest copy of its champion
  float dealt, taken, healed;
};

class Combat {
 public:
  const SetData &S; Rng rng; U u[MAX_UNITS]; int n = 0; uint64_t occ = 0; float t = 0;
  std::vector<Frame> *rec = nullptr; float limit = MAX_TIME, drip = 0, taken0 = 0; bool horn = true;      // drip: steady half-physical, half-magic damage on side 0, for measuring tanks
  const float *T[2][N_TS]; int tcount[2][N_TS]; int stage[2], level[2], ghouls[2], mix[2] = {0, 0}; float dmgSum[2]; int idol[2];
  Over ov[160]; int no = 0; UnitDef sdef[4];
  struct TMod { int16_t kind, stat; float v, a; } tmods[2][24]; int ntm[2] = {0, 0}; CMod fx[2][24]; int nfx[2] = {0, 0}; float gold[2] = {0, 0}; int bareDead[2] = {0, 0}, statues[2] = {0, 0}, dummyIx[2] = {-1, -1}, actor = -1; int pgold[2] = {30, 30}; uint32_t prism[2] = {0, 0}; float capSec[2] = {0, 0}; int insp[2] = {0, 0}; bool illAP[2] = {false, false}; int maiden[2] = {0, 0}; bool sideB[2] = {false, false}; uint32_t joined[2] = {0, 0}; int firstOf[2] = {0, 0}, vlad[2] = {-1, -1};
  float phys[2] = {0, 0}, heartMana[2] = {0, 0}; int spots[2] = {0, 0}, executes[2] = {0, 0}, empowered[2] = {0, 0}, firstDead[2] = {-1, -1}, bands = 0;
  Combat(const SetData &s, uint64_t seed) : S(s), rng(seed) {
    std::memset((void *)T, 0, sizeof T); std::memset(tcount, 0, sizeof tcount);
    for (int k = 0; k < 2; k++) { stage[k] = 4; level[k] = 8; ghouls[k] = 0; dmgSum[k] = 0; idol[k] = -1; }
  }

  static int traitsOf(const SetData &S, const Placed &p, int *out) {      // native traits plus emblems
    int c = 0; for (int t : S.units[p.def].traits) out[c++] = t;
    for (int k = 0; k < 3; k++) if (p.items[k] >= 0) { int t = S.items[p.items[k]].trait; if (t < 0) continue; bool dup = false; for (int q = 0; q < c; q++) dup |= out[q] == t; if (!dup) out[c++] = t; }
    if (p.collab) { int t = S.traitOf[TS_COLLAB]; if (t >= 0) { bool dup = false; for (int q = 0; q < c; q++) dup |= out[q] == t; if (!dup) out[c++] = t; } }
    return c;
  }
  static void traitCounts(const SetData &S, const Team &tm, int *cnt) {
    for (size_t i = 0; i < S.traits.size(); i++) cnt[i] = 0;
    for (int i = 0; i < tm.n; i++) {
      int mine[10], m = traitsOf(S, tm.u[i], mine), best = tm.u[i].star; for (int j = 0; j < tm.n; j++) if (tm.u[j].def == tm.u[i].def) best = std::max(best, tm.u[j].star);
      for (int q = 0; q < m; q++) {
        bool seen = false; for (int j = 0; j < i && !seen; j++) if (tm.u[j].def == tm.u[i].def) { int o[10], k = traitsOf(S, tm.u[j], o); for (int z = 0; z < k; z++) seen |= o[z] == mine[q]; }
        if (!seen) cnt[mine[q]] += S.traits[mine[q]].byStars ? best : 1;
      }
    }
    if (int b = bandOf(S, tm, cnt); b >= 0) for (int i = 0; i < tm.n; i++) if (S.units[tm.u[i].def].script == SONA) { cnt[b] += S.traits[b].byStars ? tm.u[i].star : 1; break; }
  }
  // Sona features one band and counts for it: the one that reaches a new tier, or else the largest.
  static int bandOf(const SetData &S, const Team &tm, const int *cnt) {
    bool on = false; for (int i = 0; i < tm.n; i++) on |= S.units[tm.u[i].def].script == SONA; if (!on) return -1; int b = -1, bs = -1;
    for (int ts : {TS_HEARTSTEEL, TS_IONIC, TS_KDA, TS_PENTAKILL, TS_TRUEDMG}) { int t = S.traitOf[ts]; if (t < 0) continue; int v = cnt[t] + (tierOf(S.traits[t], cnt[t] + 1) > tierOf(S.traits[t], cnt[t]) ? 100 : 0); if (v > bs) { bs = v; b = t; } }
    return b;
  }
  static int tierOf(const TraitDef &T, int c) { int k = -1; for (size_t i = 0; i < T.tiers.size(); i++) if (c >= T.tiers[i].need) k = (int)i; return k; }

  static bool sameItem(const SetData &S, int q, int it) { return q >= 0 && (q == it || S.items[q].base == it); }      // a radiant version counts as the item
  // How often a bonus applies to a champion: 0 or 1, or once per item for the per-item conditions.
  int condFits(int c, const Placed &p, const UnitDef &d, const Team &tm) const {
    int row = p.cell / COLS, its = 0; for (int q : p.items) its += q >= 0;
    if (c >= 900) { int k = 0; for (int q : p.items) if (q >= 0) k += (q == c - 900) + (S.items[q].comp[0] == c - 900) + (S.items[q].comp[1] == c - 900); return k; }
    if (c >= 200) { int k = 0; for (int q : p.items) k += sameItem(S, q, c >= 500 ? c - 500 : c - 200); return c >= 500 ? k : k > 0; }
    if (c >= 100) { int o[10], k = traitsOf(S, p, o); for (int q = 0; q < k; q++) if (o[q] == c - 100) return true; return false; }
    switch (c) {
      case CO_ALL: return true; case CO_BACK: return row == 0; case CO_BACK2: return row <= 1; case CO_FRONT: return row == 3; case CO_FRONT2: return row >= 2; case CO_BARE: return its == 0; case CO_HOLDING: return its > 0;
      case CO_FIVE: return d.cost >= 5; case CO_MELEE: return d.role == FIGHTER || d.role == REAPER; case CO_CENTER: return row == 3 && p.cell % COLS == 3; case CO_ONE: return d.cost == 1; case CO_UPTO4: { bool five = false; for (int i = 0; i < tm.n; i++) five |= S.units[tm.u[i].def].cost >= 5; return d.cost <= 4 && five; }
      case CO_EMBLEM3: { if (d.cost == 3) return true; for (int q : p.items) if (q >= 0 && S.items[q].trait >= 0) return true; return false; } case CO_BOTTOMRIGHT: return p.cell == 6;
      case CO_TWINS: { int k = 0; for (int i = 0; i < tm.n; i++) k += tm.u[i].cell / COLS == 3; return row == 3 && k == 2; } case CO_BANDS: return bands >= 2;
      case CO_PANS: { int k = 0; for (int q : p.items) k += q >= 0 && (S.items[q].comp[0] >= 8 || S.items[q].comp[1] >= 8); return k; } default: return false;
    }
  }
  void addTeam(const Team &tm, int side) {
    int cnt[MAX_TRAITS], tier[MAX_TRAITS], first = n, nT = (int)S.traits.size(); stage[side] = tm.stage; level[side] = tm.level; pgold[side] = tm.gold; prism[side] = tm.prism; mix[side] = tm.mix; sideB[side] = tm.sideB; firstOf[side] = n;
    traitCounts(S, tm, cnt); int band = -1; { int c0[MAX_TRAITS]; Team q = tm; for (int i = 0; i < q.n; i++) if (S.units[q.u[i].def].script == SONA) { q.u[i] = q.u[--q.n]; i--; } traitCounts(S, q, c0); band = bandOf(S, tm, c0); } noteTeam(tm, side); int activeTraits = 0; bands = 0; float team[N_STATS] = {0};
    for (int k = 0; k < nT; k++) {
      int ti = tier[k] = tierOf(S.traits[k], cnt[k]); if (ti < 0) continue;
      if (S.traits[k].tiers[0].need > 1 || S.traits[k].tiers.size() > 1) activeTraits++;
      if (S.traits[k].script) { T[side][S.traits[k].script] = S.traits[k].tiers[ti].p; tcount[side][S.traits[k].script] = cnt[k]; }
      for (int q = 0; q < N_STATS; q++) team[q] += S.traits[k].tiers[ti].team[q];
      bands += !S.isClass[k] && (S.traits[k].tiers[0].need > 1 || S.traits[k].tiers.size() > 1);
    }
    int nf = 0, allItems = 0, allEmblems = 0; for (int i = 0; i < tm.n; i++) { nf += tm.u[i].cell / COLS == 3; for (int q : tm.u[i].items) { allItems += q >= 0; allEmblems += q >= 0 && S.items[q].kind == IK_EMBLEM; } }
    auto strongest = [&](int i) { auto w = [&](int j) { int c = 0; for (int q : tm.u[j].items) c += q >= 0; return c * 10 + tm.u[j].star * 11; }; for (int j = 0; j < tm.n; j++) if (tm.u[j].def == tm.u[i].def && (w(j) > w(i) || (w(j) == w(i) && j < i))) return false; return true; };
    for (int k = 0; k < tm.nm; k++) if (tm.m[k].kind == CM_FX && nfx[side] < 24) fx[side][nfx[side]++] = tm.m[k];
    if (T[side][TS_ILL]) { float bs = -1; for (int i = 0; i < tm.n; i++) { int o[10], k = traitsOf(S, tm.u[i], o), its = 0; bool ill = false; for (int q = 0; q < k; q++) ill |= S.traits[o[q]].script == TS_ILL; for (int q : tm.u[i].items) its += q >= 0; const UnitDef &d = S.units[tm.u[i].def]; float v = its * 10 + d.cost * (1 + tm.u[i].star); if (d.role != TANK && (v + (ill ? 15 : 0)) > bs) { bs = v + (ill ? 15 : 0); illAP[side] = apUser(d.script); } } }
    uint32_t emp = 0; if (T[side][TS_BEACH]) for (int z = 0, k = tcount[side][TS_BEACH] >= 5 ? 2 : 1; z < k; z++) {      // each instrument goes to the free hex that reaches the most champions, its own team first
      int bc = -1, bs = 0; for (int c = 0; c < 28; c++) { int v = 0; bool used = false; for (int i = 0; i < tm.n; i++) { used |= tm.u[i].cell == c; if (emp >> i & 1 || hex().dist[tm.u[i].cell][c] != 1) continue; int o[10], q = traitsOf(S, tm.u[i], o); bool own = false; for (int a = 0; a < q; a++) own |= S.traits[o[a]].script == TS_BEACH; v += own ? 4 : 1; } if (!used && v > bs) { bs = v; bc = c; } }
      if (bc >= 0) for (int i = 0; i < tm.n; i++) if (hex().dist[tm.u[i].cell][bc] == 1) emp |= 1u << i;
    }
    for (int i = 0; i < tm.n; i++) if (emp >> i & 1) { int o[10], q = traitsOf(S, tm.u[i], o); bool own = false, dup = false; for (int a = 0; a < q; a++) own |= S.traits[o[a]].script == TS_BEACH; for (int j = 0; j < i; j++) dup |= (emp >> j & 1) && tm.u[j].def == tm.u[i].def; empowered[side] += own && !dup; }
    int wild[2] = {-1, -1};
    if (fxOf(side, FX_RUNWILD)) for (int z = 0; z < 2; z++) { float bs = -1; for (int i = 0; i < tm.n; i++) { if (i == wild[0]) continue; int its = 0, o[10], c = traitsOf(S, tm.u[i], o); bool kda = false; for (int q = 0; q < c; q++) kda |= S.traits[o[q]].script == TS_KDA; for (int q : tm.u[i].items) its += q >= 0; float v = S.units[tm.u[i].def].cost * (1 + tm.u[i].star); if (kda && its < 3 && v > bs) { bs = v; wild[z] = i; } } }
    for (int i = 0; i < tm.n && n < MAX_UNITS; i++) {
      Placed p = tm.u[i]; const UnitDef &d = S.units[p.def]; float st[N_STATS]; std::memcpy(st, team, sizeof st);
      U &x = u[n]; std::memset((void *)&x, 0, sizeof x); x.emp = emp >> i & 1; int mine[11], m = traitsOf(S, p, mine); if (d.script == SONA && band >= 0) mine[m++] = band;
      for (int q = 0; q < m; q++) { int t = mine[q]; if (S.traits[t].script) x.tr |= 1u << S.traits[t].script; if (tier[t] >= 0) for (int z = 0; z < N_STATS; z++) st[z] += S.traits[t].tiers[tier[t]].self[z]; }
      if (i == wild[0] || i == wild[1]) for (int k = 0; k < 3; k++) if (p.items[k] < 0) { p.items[k] = S.ideal[p.def][k]; st[S_HP] += 30; break; }
      int its[3] = {p.items[0], p.items[1], p.items[2]};
      for (int k = 0; k < 3; k++) if (its[k] >= 0 && S.items[its[k]].proc == P_THIEF) {   // two random finished items, or the fitting ones with Lucky Gloves
        bool rad = S.items[its[k]].kind == IK_RADIANT; applyItem(x, st, its[k]); const auto &poolI = rad ? S.radiants : S.fullItems;
        its[0] = poolI[rng.below((int)poolI.size())]; its[1] = poolI[rng.below((int)poolI.size())]; its[2] = -1; if (tm.lucky) for (int z = 0; z < 2; z++) { its[z] = S.ideal[p.def][z]; if (rad) for (int q : S.radiants) if (S.items[q].base == S.ideal[p.def][z]) its[z] = q; } break;
      }
      for (int k = 0; k < 3; k++) if (its[k] >= 0) { applyItem(x, st, its[k]); x.items++; }
      for (int k = 0; k < tm.nm; k++) {
        const CMod &c = tm.m[k]; if (c.kind != CM_STAT || c.v3 > 0) continue; if (int k1 = condFits(c.a, p, d, tm)) st[(int)c.v1] += c.v2 * k1;
      }
      static const float HPM[4] = {1.f, 1.8f, 3.24f, 4.68f};
      int s0 = std::min(std::max(p.star, 1), 4) - 1;
      x.d = &d; x.side = side; x.star = s0; x.alive = true; x.cost = d.cost; x.role = d.role; x.tgt = -1; x.venomSrc = x.burnSrc = -1; x.mul = 1; x.bind = -1; x.front = p.cell / COLS >= 2; x.bare = x.items == 0;
      x.cell = side == 0 ? p.cell : CELLS - 1 - p.cell;
      if (occ >> x.cell & 1) x.cell = freeNear(x.cell);
      teamBonuses(x, st, side, activeTraits, p);
      if (const CMod *c = fxOf(side, FX_BOXING)) st[S_HP] += c->v1 * nf;
      if (p.beast) { st[S_AD] += 0.2f; st[S_AP] += 0.2f; st[S_REGEN] += 3; st[S_VAMP] += 0.15f; }      // Scroll of The Beast
      if (const CMod *c = fxOf(side, FX_HOLDLINE)) if (p.cell / COLS <= 1) { st[S_AD] += c->v1 * nf; st[S_AP] += c->v1 * nf; }
      if (const CMod *c = fxOf(side, FX_ITEMHP)) st[S_HP] += c->v1 * (c->v2 > 0 ? allEmblems : allItems);
      if (const CMod *c = fxOf(side, FX_COMEBACK)) { float miss = (float)std::max(0, 100 - tm.hp); st[S_HP] += c->v1 * miss; st[S_AS] += c->v2 * miss; }
      if (const CMod *c = fxOf(side, FX_PLOT)) { st[S_ARMOR] += c->v1; st[S_MR] += c->v1; }
      if (const CMod *c = fxOf(side, FX_MAD)) { if (rng.below(2)) { st[S_HP_PCT] += 0.12f; st[S_AD] += 0.16f; st[S_AP] += 0.16f; } else { st[S_DR] += 0.11f; st[S_AS] += 0.16f; } (void)c; }
      if (const CMod *c = fxOf(side, FX_DOUBLE)) { int k = 0; for (int j = 0; j < tm.n; j++) k += tm.u[j].def == p.def; if (k == 2) { st[S_AD] += c->v1; st[S_AP] += c->v1; st[S_ARMOR] += c->v2; st[S_MR] += c->v2; } }
      if (const CMod *c = fxOf(side, FX_VERTICAL)) { int k = 0; for (int j = 0; j < tm.n; j++) if (j != i) { int o[10], z = traitsOf(S, tm.u[j], o); bool sh = false; for (int a1 = 0; a1 < z; a1++) for (int b1 = 0; b1 < m; b1++) sh |= o[a1] == mine[b1]; k += sh; } st[S_AD] += c->v1 * k; st[S_AP] += c->v1 * k; st[S_ARMOR] += c->v2 * k; st[S_MR] += c->v2 * k; }
      if (const CMod *c = fxOf(side, FX_HUG)) { int k = 0; for (int j = 0; j < tm.n; j++) k += j != i && hex().dist[p.cell][tm.u[j].cell] == 1; st[S_ARMOR] += c->v1 * k; st[S_MR] += c->v1 * k; }
      if (const CMod *c = fxOf(side, FX_DUET)) { auto near = [&](int a1) { int k = 0, w = -1; for (int j = 0; j < tm.n; j++) if (j != a1 && hex().dist[tm.u[a1].cell][tm.u[j].cell] == 1) { k++; w = j; } return std::make_pair(k, w); }; auto a1 = near(i); if (a1.first == 1 && near(a1.second).first == 1) { st[S_DR] += c->v1; st[S_AMP] += c->v2; } }
      if (const CMod *c = fxOf(side, FX_ALONEROW)) if (condFits(200 + (int)c->v1, p, d, tm)) { int k = 0; for (int j = 0; j < tm.n; j++) k += j != i && tm.u[j].cell / COLS == p.cell / COLS; if (!k) st[S_HP_PCT] += c->v2; }
      if (prism[side] >> TS_HEARTSTEEL & 1 && (x.tr >> TS_HEARTSTEEL & 1)) { st[S_AD] += 0.75f; st[S_AP] += 0.75f; st[S_ARMOR] += 75; st[S_MR] += 75; st[S_AS] += 1.5f; }
      if (prism[side] >> TS_IONIC & 1 && (x.tr >> TS_IONIC & 1)) st[S_HP] += 800;
      if (d.script == NEEKO) st[S_AP] += tm.neeko; if (d.script == KOBUKO) st[S_HP] += 0.75f * tm.hype;
      if (d.script == VIEGO) x.c[3] = tm.viego; if (d.script == MUNDO) st[S_HP] += tm.mundo; if (p.contract) st[S_AMP] += 0.05f;
      if (tm.instruments) st[S_AP] += 0.03f * tm.instruments * (d.script == MALZAHAR ? 2 : 1);      // Composer
      x.top = strongest(i); if (const CMod *c = fxOf(side, FX_MANAUP)) x.manaUp = c->v2 * condFits(500 + (int)c->v1, p, d, tm);
      if (const CMod *c = fxOf(side, FX_FLIGHT)) if (condFits(CO_MELEE, p, d, tm)) x.flight = c->v1;
      if (const CMod *c = x.top ? fxOf(side, FX_HERO, p.def) : nullptr) { x.hero = 1; heroStats(x, st); (void)c; }
      float hpBase = d.hp; if (x.hero && d.script == OLAF) hpBase *= 0.8f;
      x.maxhp = (hpBase * HPM[s0] + st[S_HP]) * (1 + st[S_HP_PCT]);
      if (d.script == SETT && !x.hero) x.maxhp *= d.p[0][s0];
      x.hp = x.maxhp; if (const CMod *c = fxOf(side, FX_GLASS)) if (p.cell / COLS == 0) x.hp *= c->v1;
      x.aa = d.aa[s0]; x.ad = st[S_AD]; x.adm = 1 + st[S_AD_MULT]; x.ap = st[S_AP]; x.apm = 1 + st[S_AP_MULT];
      x.as0 = d.as; x.asb = st[S_AS]; x.armor = d.armor + st[S_ARMOR]; x.mr = d.mr + st[S_MR];
      x.crit = d.crit + st[S_CRIT]; x.critdmg = d.critdmg + st[S_CRITDMG]; x.prec = st[S_PRECISION];
      if (x.prec > 1) x.critdmg += 0.1f * (x.prec - 1);
      x.manamax = (x.hero ? heroMana(x) : d.mana) * (x.tr >> TS_KDA & 1 && T[side][TS_KDA] ? 1 - T[side][TS_KDA][0] * kdaBoost(side) : 1.f);
      int kk; if (proc(x, P_DAWNCORE, &kk)) x.manamax = std::max(x.pv[kk][2], x.manamax - x.pv[kk][0]);
      x.mana = std::min((x.hero ? 0 : d.mana0) + st[S_MANA0], x.manamax);
      x.regen = st[S_REGEN] + (x.role == CASTER ? 2.f : 0.f);
      x.dr = st[S_DR]; x.amp = st[S_AMP] + d.fit; x.vamp = st[S_VAMP]; x.hpow = st[S_HEALPOWER];
      if (x.role == FIGHTER) x.asb += std::min(0.30f, 0.05f * tm.stage);
      if (!x.hero) x.range = d.range; x.range += (int)st[S_RANGE];
      static const float MPA[6] = {5, 10, 10, 10, 7, 0};      // specialists fill their bar in their own way
      x.manaatk = MPA[x.role] + st[S_MANA_ATK];
      if (const CMod *c = fxOf(side, FX_OVERHEAL)) x.overCap = c->v1;
      if (st[S_SHIELD_PCT] > 0) { x.shield += st[S_SHIELD_PCT] * x.maxhp; x.shieldT = std::max(x.shieldT, 12.f); }
      x.atkT = 0.2f * rng.uni();
      occ |= 1ull << x.cell; n++;
    }
    // Timed and growing stats: remembered per unit as bits.
    for (int k = 0; k < tm.nm && ntm[side] < 24; k++) {
      const CMod &c = tm.m[k]; if (c.kind == CM_FX || (c.kind == CM_STAT && c.v3 <= 0)) continue; int b = ntm[side]++; tmods[side][b] = {c.kind, (int16_t)c.v1, c.v2, c.v3};
      for (int i = 0; i < tm.n && first + i < n; i++) if (condFits(c.a, tm.u[i], S.units[tm.u[i].def], tm)) u[first + i].tm |= 1u << b;
    }
    { int k = 0; for (int q : tm.boost) k += q; int b = tm.cook > 0 || k ? bestOf(side, first, 0, true) : -1; if (b >= 0) { U &x = u[b]; const uint8_t *q = tm.boost; gainHp(x, tm.cook + 100 * q[0]); x.asb += 0.08f * q[1]; x.ad += 0.08f * q[2]; x.ap += 0.08f * q[3]; x.armor += 10 * q[4]; x.mr += 10 * q[4]; x.regen += q[5]; } }
    pickSpecial(side, first);
    if (const CMod *c = fxOf(side, FX_MOREHEX)) if (T[side][TS_MANAGER]) { bool sk[MAX_UNITS] = {false}; for (int i = first; i < n; i++) sk[i] = u[i].spot || u[i].summon; for (int z = 0; z < (int)c->v1; z++) { int b = bestOf(side, first, 1u << TS_MANAGER, false, sk); if (b < 0) b = bestOf(side, first, 0, true, sk); if (b >= 0) u[b].spot = sk[b] = true; } for (int i = first; i < n; i++) if (u[i].spot && has1(u[i], TS_MANAGER)) gainHp(u[i], 0.1f * u[i].maxhp); }
    // Training dummies stand in front and take no team slot.
    // A dummy has 550 health and 30 resists. Three augments add a published amount of health per stage.
    static const float PINATA[8] = {0, 0, 0, 100, 100, 200, 200, 300}, SACR[8] = {550, 550, 550, 750, 1000, 1500, 2000, 2000}, TOWER[8] = {450, 450, 450, 700, 1250, 1600, 1600, 1600}; const int sg = std::min(7, std::max(0, tm.stage));
    auto gear = [&](int z, int it) { float st[N_STATS] = {0}; applyItem(u[z], st, it); U &x = u[z]; x.items++; gainHp(x, (x.maxhp + st[S_HP]) * (1 + st[S_HP_PCT]) - x.maxhp); x.armor += st[S_ARMOR]; x.mr += st[S_MR]; x.dr += st[S_DR]; x.hpow += st[S_HEALPOWER]; };
    auto stand = [&](float hp, float res) { int cell = side == 0 ? 23 : CELLS - 1 - 23; int z = summon(side, cell, hp, 0, 0.5f, 1, res, true); if (z >= 0) { u[z].aa = 0; dummyIx[side] = z; } return z; };
    if (fxOf(side, FX_DUMMY)) { int z = stand(550, 30); if (z >= 0) { for (size_t it = 0; it < S.items.size(); it++) if (S.items[it].proc == P_THIEF && S.items[it].kind == IK_FULL) { gear(z, (int)it); break; } for (int k = 0; k < 2; k++) { int it = -1; for (int q = 0; q < 200; q++) { it = S.fullItems[rng.below((int)S.fullItems.size())]; if (S.items[it].fit == 2) break; } gear(z, it); } } }      // gloves that always roll tank items
    if (fxOf(side, FX_TOWER)) stand(600 + TOWER[sg], 30); if (fxOf(side, FX_PINATA)) { int z = stand(550 + PINATA[sg], 30); if (z >= 0) for (int k = 0; k < 3; k++) gear(z, 6); } if (const CMod *c = fxOf(side, FX_SACRIFICE)) { int z = stand(550 + SACR[sg], 30); if (z >= 0) u[z].dr = c->v1; } if (tm.dummy > 0) stand(tm.dummy, 30);
    int kk; for (int i = first, e = n; i < e; i++) if (proc(u[i], P_ZZROT, &kk)) summon(side, u[i].cell, 500 + 350.f * tm.stage, 40 + 10.f * tm.stage, 0.6f, 1, 30, true);
  }
  void addCamp(const Camp &m, int side, bool crabs = false) {      // monsters: plain attackers without mana, items or traits; crabs take their place and barely fight
    firstOf[side] = n; for (auto &w : m.who) if (n < MAX_UNITS) {
      const UnitDef &m0 = S.npcs[w.first], &d = crabs ? S.npcs.back() : m0; U &x = u[n]; std::memset((void *)&x, 0, sizeof x); x.d = &d; x.side = side; x.alive = true; x.role = d.role; x.tgt = x.venomSrc = x.burnSrc = x.bind = -1; x.adm = x.apm = x.mul = 1; x.cost = 1;
      x.cell = side == 0 ? w.second : CELLS - 1 - w.second; if (occ >> x.cell & 1) x.cell = freeNear(x.cell);
      x.hp = x.maxhp = m0.hp; x.aa = d.aa[0]; x.as0 = d.as; x.armor = d.armor; x.mr = d.mr; x.crit = d.crit; x.critdmg = d.critdmg; x.range = d.range; x.front = w.second >= 14; x.atkT = 0.2f * rng.uni(); occ |= 1ull << x.cell; n++;
    }
  }
  const CMod *fxOf(int side, int code, int arg = -1) const { for (int i = 0; i < nfx[side]; i++) if (fx[side][i].a == code && (arg < 0 || (int)fx[side][i].v1 == arg)) return &fx[side][i]; return nullptr; }
  // Champions that an augment turns into a different role. Their numbers are not in the data, so these are estimates.
  void heroStats(U &x, float *st) const {
    switch (x.d->script) { case OLAF: x.role = MARKSMAN; x.range = 4; st[S_AS] += 0.15f; break; case SETT: x.role = FIGHTER; x.range = 1; st[S_AD] += 0.3f; st[S_AS] += 0.2f; break; case RENEKTON: x.role = FIGHTER; x.range = 1; st[S_AD] += 0.3f; st[S_VAMP] += 0.15f; break; case LILLIA: x.role = FIGHTER; x.range = 1; st[S_AP] += 0.2f; break;
      case ANNIE: x.role = CASTER; x.range = 4; st[S_DR] += 0.1f; break; case ELISE: x.role = REAPER; x.range = 1; st[S_AP] += 0.2f; st[S_AS] += 0.2f; break; case KENNEN: x.role = REAPER; x.range = 1; st[S_AP] += 0.2f; st[S_AS] += 0.2f; break; default: x.range = x.d->range; }
  }
  static float heroMana(const U &x) { switch (x.d->script) { case OLAF: return 40; case SETT: return 40; case RENEKTON: return 50; case LILLIA: return 40; case ANNIE: return 50; case ELISE: return 35; case KENNEN: return 40; default: return x.d->mana; } }

  Result run() {
    for (int i = 0, m = n; i < m; i++) if (u[i].alive) begin(i);
    float nextFrame = 0;
    while (t < limit) {
      if (rec && t >= nextFrame) { snap(); nextFrame += 0.2f; }
      int m = n, off = rng.below(m);
      for (int k = 0; k < m; k++) { int i = (k + off) % m; if (u[i].alive) step(i); }
      if (drip > 0) for (int i = 0; i < n; i++) if (u[i].side == 0 && u[i].alive) { int src = -1; for (int j = 0; j < n; j++) if (u[j].side == 1) src = j; taken0 += drip * DT; hit(src, i, drip * DT / 2, PHYS, F_ATK | F_BOUNCE); if (u[i].alive) hit(src, i, drip * DT / 2, MAGIC, F_AB | F_BOUNCE); }
      runOvers(); teamTick(0); teamTick(1); t += DT;
      int a[2] = {0, 0}; for (int i = 0; i < n; i++) if (u[i].alive) a[u[i].side]++;
      if (!a[0] || !a[1]) break;
    }
    if (rec) snap();
    Result r; std::memset(&r, 0, sizeof r); float mh[2] = {0, 0}, h[2] = {0, 0};
    for (int i = 0; i < n; i++) {
      mh[u[i].side] += u[i].maxhp;
      if (u[i].alive) { if (!u[i].summon) r.alive[u[i].side]++; h[u[i].side] += u[i].hp; }
      r.dealt[i] = u[i].dealt; r.taken[i] = u[i].taken; r.casts[i] = u[i].casts; r.healed[i] = u[i].healed; r.kills[i] = u[i].kills; r.attacks[i] = u[i].natk; r.takes[i] = u[i].takes; r.spent[i] = u[i].spent; r.lived[i] = u[i].age; r.crit[i] = u[i].crit + buff(u[i], S_CRIT);
    }
    for (int q = 0; q < 2; q++) { r.gold[q] = gold[q]; r.bareDead[q] = bareDead[q]; r.capSec[q] = capSec[q]; r.insp[q] = insp[q]; r.phys[q] = phys[q]; r.spots[q] = spots[q]; r.executes[q] = executes[q]; r.empowered[q] = empowered[q]; r.idolTakes[q] = idol[q] >= 0 ? u[idol[q]].takes : 0; r.firstDead[q] = firstDead[q]; r.joined[q] = joined[q]; if (const CMod *c = fxOf(q, FX_PINATA)) for (int i = 0; i < n; i++) if (u[i].side == q && u[i].summon && u[i].aa <= 0 && !u[i].statue) r.gold[q] += std::floor(u[i].taken / c->v1); }      // every training dummy pays
    int live[2] = {0, 0}; for (int i = 0; i < n; i++) if (u[i].alive) live[u[i].side]++;
    for (int s = 0; s < 2; s++) r.hpfrac[s] = mh[s] > 0 ? h[s] / mh[s] : 0;
    r.time = t; r.winner = (live[0] && live[1]) || (!live[0] && !live[1]) ? -1 : (live[0] ? 0 : 1);
    return r;
  }

 private:
  // ------------------------------------------------------------ setup
  void applyItem(U &x, float *st, int it) {
    const ItemDef &d = S.items[it]; for (int &q : x.itemIx) if (q == 0) { q = it; break; }
    for (int s = 0; s < N_STATS; s++) st[s] += d.st[s];
    if (d.proc != P_NONE && x.np < 3) { x.procs[x.np] = d.proc; x.pv[x.np] = d.pv; x.np++; }
  }
  float kdaBoost(int s) const { return tcount[s][TS_KDA] >= 10 ? T[s][TS_KDA][5] : 1.f; }
  bool has(const U &x, int ts) const { return T[x.side][ts] && (x.tr >> ts & 1); }
  void teamBonuses(U &x, float *st, int side, int active, const Placed &p) {
    if (const float *v = T[side][TS_HEARTSTEEL]) {
      float own = has1(x, TS_HEARTSTEEL) ? 1 + v[8] : 1.f; if (const CMod *c = fxOf(side, FX_SQUAD)) if (tcount[side][TS_HEARTSTEEL] <= (int)c->v2) own *= 1 + c->v1;
      static const int who[7] = {ALUNE, APHELIOS, EZREAL, KSANTE, KAYN, SETT, YONE}; static const int stat[7] = {S_AP, S_AS, S_CRIT, S_ARMOR, S_AD, S_HP, S_VAMP};
      if (fielded[side] >> 7 & 1) st[S_DR] += v[9] * own;      // the emblem brings its own bonus
      for (int q = 0; q < 7; q++) if (fielded[side] >> q & 1) { st[stat[q]] += v[1 + q] * own; if (who[q] == KSANTE) st[S_MR] += v[1 + q] * own; }
    }
    if (const float *v = T[side][TS_GUFENG]) if (has1(x, TS_GUFENG)) { float l = (float)level[side]; st[S_AD] += 0.01f * v[0] * l; st[S_AP] += 0.01f * v[0] * l; st[S_ARMOR] += v[0] * l; st[S_MR] += v[0] * l; st[S_HP_PCT] += v[1] * l; }
    if (const float *v = T[side][TS_JAZZ]) { float k = active * (1 + (has1(x, TS_JAZZ) && tcount[side][TS_JAZZ] >= 4 ? v[2] : 0.f) + (has1(x, TS_JAZZ) && fxOf(side, FX_JAZZUP) ? fxOf(side, FX_JAZZUP)->v1 : 0.f)); st[S_HP_PCT] += v[0] * k; st[S_AMP] += v[1] * k; }
    if (const float *v = T[side][TS_HYPERPOP]) if (has1(x, TS_HYPERPOP)) { st[S_HP] += v[0]; st[S_AS] += v[1]; }
    if (const float *v = T[side][TS_CHOREO]) { float k = has1(x, TS_CHOREO) ? 2.f : 1.f; if (p.cell >= 14) { x.shield += v[0] * k; x.shieldT = 20; } else st[S_AMP] += v[1] * k; }
    if (const float *v = T[side][TS_FRONTMAN]) if (has1(x, TS_FRONTMAN)) st[S_HP_PCT] += v[0];
    if (const float *v = T[side][TS_ILL]) {      // mixer: damage goes to whichever of AD or AP the carry uses; gold is paid after the fight
      static const float ad[11] = {0, .035f, .07f, .102f, .134f, .162f, .19f, .215f, .24f, .26f, .28f}, ap[11] = {0, .032f, .064f, .094f, .124f, .149f, .174f, .197f, .22f, .24f, .26f}, hp[11] = {0, .018f, .036f, .052f, .068f, .084f, .10f, .116f, .132f, .146f, .16f};
      Mix x1 = mixOf((int)v[0], mix[side]); int d = x1.dmg, h = x1.hp; float k = v[2] * (has1(x, TS_ILL) ? 1.f : v[1]); st[illAP[side] ? S_AP : S_AD] += k * (illAP[side] ? ap[d] : ad[d]); st[S_HP_PCT] += k * hp[h]; }
    if (const float *v = T[side][TS_BEACH]) if (x.emp && has1(x, TS_BEACH)) st[S_AS] += v[0];
  }
  bool has1(const U &x, int ts) const { return x.tr >> ts & 1; }

 public:
  uint32_t fielded[2] = {0, 0};      // which Heartsteel members are on the board
  void noteTeam(const Team &tm, int side) {
    static const int who[7] = {ALUNE, APHELIOS, EZREAL, KSANTE, KAYN, SETT, YONE};
    for (int i = 0; i < tm.n; i++) for (int q = 0; q < 7; q++) if (S.units[tm.u[i].def].script == who[q]) fielded[side] |= 1u << q;
    for (int i = 0; i < tm.n; i++) for (int q : tm.u[i].items) if (q >= 0 && S.items[q].proc == P_EHEART) fielded[side] |= 1u << 7;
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
  void heartBonus(U &x, const float *v, int side, float k) {      // the active Heartsteel bonuses once more, at k strength
    static const int who[7] = {ALUNE, APHELIOS, EZREAL, KSANTE, KAYN, SETT, YONE}, stat[7] = {S_AP, S_AS, S_CRIT, S_ARMOR, S_AD, S_HP, S_VAMP};
    for (int q = 0; q < 7; q++) if (fielded[side] >> q & 1) { addStat(x, stat[q], v[1 + q] * k); if (who[q] == KSANTE) addStat(x, S_MR, v[1 + q] * k); } if (fielded[side] >> 7 & 1) addStat(x, S_DR, v[9] * k);
  }
  void pickSpecial(int side, int first) {
    bool skip[MAX_UNITS] = {false};
    if (const float *v = T[side][TS_HEARTSTEEL]) for (int k = 0; k < (int)v[0]; k++) { int b = bestOf(side, first, 1u << TS_HEARTSTEEL, false, skip); if (b >= 0) { u[b].bias = true; skip[b] = true; if (const CMod *c = fxOf(side, FX_BIGSOLO)) heartBonus(u[b], v, side, c->v1); int z; if (proc(u[b], P_EHEART, &z)) { static const int stat[7] = {S_AP, S_AS, S_CRIT, S_ARMOR, S_AD, S_HP, S_VAMP}; float k2 = u[b].pv[z][0]; for (int q = 0; q < 7; q++) addStat(u[b], stat[q], v[1 + q] * k2); addStat(u[b], S_MR, v[4] * k2); } } }
    std::memset(skip, 0, sizeof skip);
    if (const float *v = T[side][TS_HITMAKER]) for (int i = first; i < n; i++) for (int q : u[i].itemIx) if (q > 0 && !skip[i] && S.items[q].trait == S.traitOf[TS_HITMAKER]) { u[i].ad += v[1]; skip[i] = true; }      // the emblem makes its holder an extra Big Shot
    if (const float *v = T[side][TS_HITMAKER]) for (int k = 0; k < (int)v[0]; k++) { int b = bestOf(side, first, 1u << TS_HITMAKER, false, skip); if (b >= 0) { u[b].ad += v[1]; skip[b] = true; } }
    if (T[side][TS_MANAGER]) { int b = bestOf(side, first, 0, true); if (b >= 0) u[b].spot = true; }
    if (const float *v = T[side][TS_IONIC]) if (v[5] >= 2) for (int i = first; i < n; i++) if (has1(u[i], TS_IONIC)) { bool ap = magicUser(u[i]); (ap ? u[i].ap : u[i].ad) += ap ? v[4] : v[3]; }
    if (const float *v = T[side][TS_PENTAKILL]) ghouls[side] = (int)v[1];
    if (T[side][TS_ROCK]) {
      int c = tcount[side][TS_ROCK], r = c >= 7 ? 3 : c >= 5 ? 2 : c >= 4 ? 1 : 0, g = std::min(6, std::max(1, stage[side])), stars = 0; static const float mu[4][7] = {{0, .75f, 1.05f, 1.35f, 2.4f, 3.05f, 3.75f}, {0, 1, 1.2f, 1.45f, 2.6f, 3.85f, 5.25f}, {0, .8f, 1.25f, 1.7f, 3.3f, 5, 6.5f}, {0, 1.2f, 2.2f, 3.25f, 4.75f, 7.5f, 8.5f}}, aa[4] = {40, 60, 110, 175}; for (int i = first; i < n; i++) if (has1(u[i], TS_ROCK)) stars += u[i].star + 1; float h = 1000 * mu[r][g] + 35 * stars;
      int cell = side == 0 ? 24 : CELLS - 1 - 24; idol[side] = summon(side, cell, h, aa[r], 0.6f, 1, 50, true); if (idol[side] >= 0) for (int q = 0; q < nfx[side]; q++) if (fx[side][q].a == FX_IDOLGROW) addStat(u[idol[side]], (int)fx[side][q].v1, fx[side][q].v2);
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
    x.as0 = as; x.armor = x.mr = res; x.crit = 0.25f; x.critdmg = 1.4f; x.range = range; x.tgt = x.venomSrc = x.burnSrc = -1; x.role = d.role;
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
  float late() const { return t > OVERTIME ? 0.1f * (std::floor(t - OVERTIME) + 1) : 0.f; }      // overtime: each second adds 10% damage and attack speed, and takes 10% (at most 70%) off healing, shields and stuns
  float ebb() const { return 1 - std::min(0.7f, late()); }
  // Two of the same item count twice.
  float procSum(const U &x, int p, int f) const { float s = 0; for (int i = 0; i < x.np; i++) if (x.procs[i] == p) s += x.pv[i][f]; return s; }
  float buff(const U &x, int s) const { float v = 0; for (int i = 0; i < x.nb; i++) if (x.buf[i].stat == s) v += x.buf[i].v; return v; }
  void addBuff(U &x, int s, float v, float dur) {
    if (x.nb == 10) { int k = 0; for (int i = 1; i < 10; i++) if (x.buf[i].t < x.buf[k].t) k = i; x.buf[k] = {s, v, dur}; return; }
    x.buf[x.nb++] = {s, v, dur};
  }
  void fading(U &x, int s, float v, float dur) { addBuff(x, s, v * 0.5f, dur * 0.5f); addBuff(x, s, v * 0.25f, dur); }      // decays to nothing over its length: three quarters, then a quarter
  float AD(const U &x) const { float b = x.ad + buff(x, S_AD); return 1 + (b > 0 ? b * x.adm : b); }      // multipliers apply to bonus damage only
  float AP(const U &x) const { float b = x.ap + buff(x, S_AP); return 1 + (b > 0 ? b * x.apm : b); }
  float A(const U &x, float v) const { return v * AD(x) * x.mul; }
  float M(const U &x, float v) const { return v * AP(x) * x.mul; }
  float missing(const U &x) const { return std::min(1.f, std::max(0.f, 1 - x.hp / x.maxhp)); }
  float AS(const U &x) const {
    float b = x.asb + buff(x, S_AS) + late(); if (x.flight > 0) b += x.flight * (x.hp < 0.5f * x.maxhp ? 2 : 1);
    if (const float *v = T[x.side][TS_SLAYER]) if (has1(x, TS_SLAYER)) b += v[0] * missing(x);
    int k; if (proc(x, P_SILVERMERE, &k)) return x.pv[k][0]; if (proc(x, P_HATCHET, &k)) b += x.pv[k][1] * 100 * missing(x); if (proc(x, P_GAMBLER, &k)) b += x.pv[k][0] * std::min(x.pv[k][1], (float)pgold[x.side]);
    float as = x.as0 * (1 + b) * (x.slowT > 0 ? 1 - x.slow : 1.f);
    return std::min(6.f, std::max(0.2f, as));
  }
  bool proc(const U &x, int p, int *k) const { for (int i = 0; i < x.np; i++) if (x.procs[i] == p) { *k = i; return true; } return false; }
  // Mana past the maximum carries into the next cast, except mana from taking damage (patch 14.15 rule).
  void gainMana(U &x, float v, bool hurt = false) { if (x.manamax <= 0 || x.castT > 0 || x.lockT > 0) return; v *= 1 + x.manaUp; v *= 1 + procSum(x, P_HELM, 0); x.mana = hurt ? std::max(x.mana, std::min(x.manamax, x.mana + v)) : x.mana + v; }
  void shield(int i, float v, float dur) { U &x = u[i]; if (!x.alive) return; v *= (1 + x.hpow) * ebb(); int k; if (proc(x, P_IDOL, &k)) { gainHp(x, v * x.pv[k][0]); v *= 1 - x.pv[k][0]; } x.shield += v; x.shieldT = std::max(x.shieldT, dur); x.recv += v; }
  void addStat(U &x, int st, float v) {
    switch (st) { case S_HP: gainHp(x, v); break; case S_HP_PCT: gainHp(x, v * x.maxhp); break; case S_AD: x.ad += v; break; case S_AP: x.ap += v; break; case S_AS: x.asb += v; break; case S_ARMOR: x.armor += v; break; case S_MR: x.mr += v; break; case S_CRIT: x.crit += v; break; case S_CRITDMG: x.critdmg += v; break; case S_REGEN: x.regen += v; break; case S_DR: x.dr += v; break; case S_AMP: x.amp += v; break; case S_VAMP: x.vamp += v; break; case S_PRECISION: x.prec += v; break; case S_MANA0: gainMana(x, v); break; default: break; }
  }
  void heal(int i, float v) {
    U &x = u[i]; if (!x.alive || v <= 0) return;
    v *= (1 + x.hpow) * (x.woundT > 0 ? 0.67f : 1.f) * ebb();
    float g = std::min(x.maxhp - x.hp, v); if (x.overCap > 0) x.over = std::min(x.overCap, x.over + v - g); x.hp += g; x.healed += g; x.recv += v;
  }
  void gainHp(U &x, float v) { x.maxhp += v; x.hp += v; }
  void stun(int i, float d) { U &x = u[i]; if (!x.alive || d <= 0) return; int k; if (actor >= 0 && u[actor].alive && u[actor].side != x.side && proc(u[actor], P_HORIZON, &k) && u[actor].age > u[actor].ps[k]) { u[actor].ps[k] = u[actor].age + 0.5f; hit(actor, i, u[actor].pv[k][0] * x.maxhp, MAGIC, F_DOT); if (!x.alive) return; } if (x.immT > 0) return; x.stun = std::max(x.stun, d * ebb()); }
  void captivate(int i, int j, float d) { if (T[u[i].side][TS_CLASSICAL]) u[j].capT = std::max(u[j].capT, d); }
  void sunder(U &b, float v, float d) { b.sunder = std::max(b.sunderT > 0 ? b.sunder : 0.f, v); b.sunderT = std::max(b.sunderT, d); }
  void shredMR(U &b, float v, float d) { b.shred = std::max(b.shredT > 0 ? b.shred : 0.f, v); b.shredT = std::max(b.shredT, d); }
  void slowIt(U &b, float v, float d) { int k; if (proc(b, P_MITTENS, &k)) return; b.slow = std::max(b.slowT > 0 ? b.slow : 0.f, v); b.slowT = std::max(b.slowT, d); }
  void weaken(U &b, float v, float d) { b.weak = v; b.weakT = std::max(b.weakT, d); }
  void burn(int src, U &b, float d, float pct = 0.01f) { int k; if (proc(b, P_MITTENS, &k)) return; if (b.burnT <= 0 || src >= 0) b.burnSrc = src; b.burnP = std::max(b.burnT > 0 ? b.burnP : 0.f, pct); b.burnT = std::max(b.burnT, d); b.woundT = std::max(b.woundT, d); }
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
      if (al > 0 && al <= len + 0.3f && pe <= 1.0f * al + 0.4f) out[c++] = k;
    }
    return c;
  }
  // First enemy a shot fired at e runs into.
  int firstHit(int i, int e) { int o[MAX_UNITS], c = lineOf(i, e, 15, o, 0.5f), b = e; for (int q = 1; q < c; q++) if (dist(i, o[q]) < dist(i, b)) b = o[q]; return b; }
  // Adjacent enemies on the side of the unit that faces its target.
  int halfCircle(int i, int tg, int *out) { const Hex &H = hex(); float dx = H.x[u[tg].cell] - H.x[u[i].cell], dy = H.y[u[tg].cell] - H.y[u[i].cell]; int o[MAX_UNITS], c = inRange(u[i].cell, 1, 1 - u[i].side, o, tg), k = 0; for (int q = 0; q < c; q++) if ((H.x[u[o[q]].cell] - H.x[u[i].cell]) * dx + (H.y[u[o[q]].cell] - H.y[u[i].cell]) * dy > -0.01f) out[k++] = o[q]; return k; }
  // Land on the far side of an enemy.
  void behind(int i, int j) { U &x = u[i]; const Hex &H = hex(); uint64_t m = H.neigh[u[j].cell] & ~occ; int from = x.cell, best = -1; float bd = -1; while (m) { int c = __builtin_ctzll(m); m &= m - 1; float dx = H.x[c] - H.x[from], dy = H.y[c] - H.y[from], d = dx * dx + dy * dy; if (d > bd) { bd = d; best = c; } } if (best >= 0) moveTo(x, best); x.tgt = j; }
  void dashTo(int i, int j) { U &x = u[i]; if (dist(i, j) <= 1) { x.tgt = j; return; } uint64_t m = hex().neigh[u[j].cell] & ~occ; if (m) { int best = -1, bd = 99; uint64_t w = m; while (w) { int c = __builtin_ctzll(w); w &= w - 1; int d = hex().dist[c][x.cell]; if (d < bd) { bd = d; best = c; } } moveTo(x, best); } x.tgt = j; }
  int countAlive(int side) const { int c = 0; for (int i = 0; i < n; i++) c += u[i].alive && u[i].side == side; return c; }
  Over &over(int kind, int src, int tgt, float v, float interval, int times, int dmg = MAGIC, int fl = F_AB) {
    static thread_local Over spare; if (no >= 160) return spare;
    Over &o = ov[no++]; std::memset((void *)&o, 0, sizeof o);
    o.kind = (int8_t)kind; o.mode = M_FIXED; o.src = (int16_t)src; o.tgt = (int16_t)tgt; o.cell = -1; o.v = v; o.interval = interval; o.next = t + interval; o.left = times; o.dmg = (int8_t)dmg; o.flags = (int8_t)fl; o.pct = 1; o.radius = 1; return o;
  }
  // A volley of equal hits over `dur` seconds, a share on the main target and the rest spread nearby.
  Over &volley(int i, int tg, int hits, float v, int type, float dur, float share, int radius, float pen = 0) {
    dur = std::max(0.25f, u[i].d->anim - u[i].d->cast);
    Over &o = over(O_HIT, i, tg, v, dur / hits, hits, type); o.mode = share < 1 ? M_SPREAD : M_CURRENT; o.pct = share; o.radius = (int8_t)radius; o.pen = pen; o.next = t; u[i].busy = std::max(u[i].busy, dur); return o;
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
            s.shred0 = o.pen; hit(o.src, j, o.v, o.dmg, o.flags); s.shred0 = 0; if (o.rend > 0) u[j].armor = std::max(0.f, u[j].armor - o.rend); break; }
          case O_HEAL: if (u[o.tgt].alive) heal(o.tgt, o.v); else drop = true; break;
          case O_MANA: if (u[o.tgt].alive) gainMana(u[o.tgt], o.v); break;
          case O_AURA: { const U &at = o.tgt >= 0 ? u[o.tgt] : s; if (!at.alive) { drop = true; break; } aoe(o.src, at.cell, o.radius, o.v, o.dmg, -1, o.flags); break; }      // around the caster, or around the ally it was given to
          case O_ZONE: aoe(o.src, o.cell, o.radius, o.v, o.dmg, -1, o.flags); break;
          case O_SPLITZONE: c = inRange(o.cell, o.radius, 1 - s.side, out); for (int k = 0; k < c; k++) hit(o.src, out[k], o.v / c, o.dmg, o.flags); break;
        }
      }
      if (drop || o.left <= 0) ov[q] = ov[--no]; else q++;
    }
  }

  void raise(int s, int cell) {           // Pentakill: a ghoul, or the Iron Maiden for the first at seven
    static const float gh[8] = {300, 300, 300, 400, 500, 650, 800, 800}, ga[8] = {25, 25, 37.5f, 56.25f, 85, 110, 140, 140}, mh[8] = {1000, 1000, 1200, 1300, 1750, 2500, 3000, 3000}; int g = std::min(7, std::max(0, stage[s])); bool big = tcount[s][TS_PENTAKILL] >= 7 && !maiden[s];
    int z = big ? summon(s, cell, mh[g], 140, 1.3f, 1, 50, false) : summon(s, cell, gh[g], ga[g], 0.7f, 1, 20, false); if (big) maiden[s] = 1; else if (z >= 0) { fading(u[z], S_AS, 3, 4); }
  }
  void teamTick(int s) {
    if (vlad[s] >= 0 && T[s][TS_CLASSICAL] && u[vlad[s]].alive) for (int j = 0; j < n; j++) { U &e = u[j]; if (e.alive && e.side != s && (e.burnT > 0 || e.woundT > 0 || e.shredT > 0 || e.sunderT > 0 || e.slowT > 0 || e.weakT > 0 || e.vulnT > 0)) e.capT = std::max(e.capT, u[vlad[s]].d->p[7][u[vlad[s]].star]); }      // Vladimir captivates the debuffed
    auto at = [&](float q) { return t + 1e-4f >= q && t + 1e-4f < q + DT; }; auto every = [&](float p) { int a = (int)((t + DT) / p + 1e-3f), b = (int)(t / p + 1e-3f); return a != b; }; int foe = 1 - s;
    if (prism[s] >> TS_KDA & 1 && T[s][TS_KDA] && every(2.5f)) ascend(s);
    if (prism[s] >> TS_PENTAKILL & 1 && T[s][TS_PENTAKILL] && every(1.f)) for (int j = 0; j < n; j++) if (u[j].alive) { if (u[j].side == foe) { u[j].hp -= 0.12f * u[j].maxhp; if (u[j].hp <= 0) die(j, -1); } else heal(j, 0.10f * u[j].maxhp); }
    for (int q = 0; q < nfx[s]; q++) { const CMod &c = fx[s][q]; switch (c.a) {
      case FX_MASSSTUN: if (at(c.v1) || at(c.v2)) for (int j = 0; j < n; j++) if (u[j].side == foe) { actor = -1; stun(j, c.v3); } break;
      case FX_DROP: if (at(c.v3)) for (int j = 0; j < n; j++) if (u[j].alive) { if (u[j].side == s) heal(j, c.v1 * u[j].maxhp); else { u[j].hp -= c.v2 * u[j].maxhp; if (u[j].hp <= 0) die(j, -1); } } break;
      case FX_CORRODE: if (every(2.f)) for (int j = 0; j < n; j++) if (u[j].alive && u[j].side == foe && u[j].front) { u[j].armor = std::max(0.f, u[j].armor - c.v1); u[j].mr = std::max(0.f, u[j].mr - c.v1); } break;
      case FX_SKY: if (every(3.f)) { int k = tcount[s][TS_IONIC], src = -1; for (int j = 0; j < n; j++) if (u[j].alive && u[j].side == s) src = j; if (src < 0) break; bool used[MAX_UNITS] = {false}; for (int z = 0; z < 3; z++) { int b = -1; for (int j = 0; j < n; j++) if (u[j].alive && u[j].side == foe && !used[j] && (b < 0 || u[j].hp > u[b].hp)) b = j; if (b < 0) break; used[b] = true; hit(src, b, (c.v1 + c.v2 * k) * u[b].maxhp, MAGIC, F_DOT); } } break;
      case FX_TOWER: if (every(4.f) && dummyIx[s] >= 0 && u[dummyIx[s]].alive) { int o[MAX_UNITS], k = nearestN(0, u[dummyIx[s]].cell, 3, o, foe); for (int z = 0; z < k; z++) hit(dummyIx[s], o[z], c.v1 * u[o[z]].maxhp, TRUE_DMG, F_DOT); } break;
      case FX_ROCKNITE: if (every(c.v2) && idol[s] >= 0 && u[idol[s]].alive) for (int j = 0; j < n; j++) if (u[j].alive && u[j].side == s && has1(u[j], TS_ROCK)) { u[j].ad += c.v1; u[j].ap += c.v1; } break;
      case FX_PIT: if (every(1.f)) for (int j = 0; j < n; j++) if (u[j].alive && u[j].side == s) { int r = u[j].cell / COLS; if (r >= 2 && r <= 5) { u[j].ad += c.v1; u[j].ap += c.v1; } } break;
      default: break; } }
  }
  // ------------------------------------------------------------ damage
  void die(int i, int by) {
    U &x = u[i];
    if (x.d->script == OLAF && !x.revived) { x.revived = true; x.hp = x.maxhp; x.asb += x.d->p[2][x.star]; x.stun = 0; return; }
    int k; const int foe = 1 - x.side;
    if (x.c[3] > 0 && x.d->script == SETT) x.c[3] = 0;
    x.alive = false; occ &= ~(1ull << x.cell); if (x.bare && !x.summon) bareDead[x.side]++;
    for (uint32_t w = x.hurtBy; w; w &= w - 1) { U &a = u[__builtin_ctz(w)]; if (a.alive && a.side == foe) a.takes++; } if (!x.summon && x.d->script < MON && firstDead[x.side] < 0) firstDead[x.side] = (int)(x.d - S.units.data());
    if (x.statue) if (const CMod *c = fxOf(x.side, FX_STATUE)) { int o[MAX_UNITS], w = inRange(x.cell, 1, foe, o); for (int q = 0; q < w; q++) captivate(i, o[q], c->v2); }
    if (by >= 0) {
      U &a = u[by]; a.kills++;
      for (int q = 0; q < a.np; q++) { const float *v = a.pv[q]; switch (a.procs[q]) {
        case P_RFC: a.range += (int)v[0]; break; case P_SEEKER: a.armor += v[0]; a.mr += v[0]; a.ap += v[1]; break; case P_CAPPA: a.ad += v[0]; a.ap += v[0]; break; case P_EARCANIST: gainMana(a, v[0]); break;
        case P_COLLECTOR: if (!x.summon && rng.uni() < v[1]) gold[a.side]++; break;
        case P_LUDEN: if (a.ps[q] < a.age) { a.ps[q] = a.age + 0.05f; int o[MAX_UNITS], c = nearestN(by, x.cell, 2, o, x.side, i); float d = std::max(0.f, -x.hp) * v[0] + v[1]; for (int z = 0; z < c; z++) hit(by, o[z], d, MAGIC, F_DOT); } break; default: break; } }
    }
    if (const CMod *c = fxOf(foe, FX_HEALKILL)) { int o[MAX_UNITS]; if (nearestN(i, x.cell, 1, o, foe) && hex().dist[x.cell][u[o[0]].cell] <= 3) heal(o[0], c->v1); }
    if (proc(x, P_VOIDG, &k)) { int o[MAX_UNITS], c = inRange(x.cell, 4, foe, o); float v = (x.pv[k][0] + x.pv[k][1] * std::min(24.f, x.age)) * x.maxhp; for (int z = 0; z < c; z++) hit(i, o[z], v / c, MAGIC, F_DOT); }
    if (proc(x, P_CREST, &k)) for (int j = 0; j < n; j++) if (u[j].alive && u[j].side == x.side) shield(j, x.pv[k][1] * (x.armor + x.mr), x.pv[k][2]);
    for (int j = 0; j < n; j++) if (u[j].alive && u[j].side == x.side && u[j].bind == i) { int z; if (proc(u[j], P_PACT, &z)) { u[j].regen += u[j].pv[z][2]; u[j].ap += u[j].pv[z][3]; } u[j].bind = -1; }
    if (const CMod *c = fxOf(x.side, FX_STATUE)) if (!x.summon && statues[x.side] < (int)c->v1) { statues[x.side]++; int z = summon(x.side, x.cell, 0.3f * x.maxhp, 0, 0.5f, 1, 40, true); if (z >= 0) { u[z].aa = 0; u[z].statue = true; } }
    if (const float *v = T[1 - x.side][TS_CLASSICAL]) if (x.capT > 0 && v[3] > 0) { int b = -1; float f = 2; for (int j = 0; j < n; j++) if (u[j].alive && u[j].side != x.side && has1(u[j], TS_CLASSICAL) && u[j].hp / u[j].maxhp < f) { f = u[j].hp / u[j].maxhp; b = j; } if (b >= 0) heal(b, v[3] * u[b].maxhp); }
    if (x.d->script > MON) monsterDeath(x);
    if (const float *v = T[x.side][TS_BODYGUARD]) if (has1(x, TS_BODYGUARD)) { bool left = false; for (int j = 0; j < n; j++) left |= u[j].alive && u[j].side == x.side && has1(u[j], TS_BODYGUARD); if (!left) for (int j = 0; j < n; j++) if (u[j].alive && !u[j].summon && u[j].side == x.side) { u[j].armor -= v[0]; u[j].mr -= v[0]; } }      // the shared defences last while a Bodyguard lives
    if (const float *v = T[foe][TS_CLASSICAL]) if (x.capT > 0 && !x.summon && v[4] > 0 && rng.uni() < v[4]) joined[foe] |= 1u << (i - firstOf[x.side]);
    onDeath(i, by);
  }
  float hit(int ai, int bi, float v, int type, int fl) {
    U &a = u[ai], &b = u[bi]; if (!b.alive || v <= 0) return 0;
    int k; bool crit = false; if (proc(b, P_ZHONYA, &k) && b.ps[k] > 0 && b.age - b.ps[k] < b.pv[k][1]) return 0;      // invulnerable
    if (!(fl & (F_BOUNCE | F_DOT)) && ((fl & F_ATK) || a.prec > 0) && rng.uni() < a.crit + buff(a, S_CRIT)) { crit = true; v *= a.critdmg + std::max(0.f, a.crit - 1) * 0.5f; if (a.d->script == SAMIRA) captivate(ai, bi, a.d->p[3][a.star]); }
    if (crit && proc(a, P_ERENEGADE, &k) && rng.uni() < a.pv[k][0]) v *= 1 + a.pv[k][1] / a.critdmg;
    if (const CMod *c = fxOf(b.side, FX_SACRIFICE)) if (dummyIx[b.side] >= 0 && u[dummyIx[b.side]].alive && dummyIx[b.side] != bi) { (void)c; return hit(ai, dummyIx[b.side], v, type, fl | F_BOUNCE); }
    if (a.echo > 0) v *= a.echo;
    float raw = v, amp = a.amp + buff(a, S_AMP) + a.captDA + late() - (a.weakT > 0 ? a.weak : 0);
    if (b.role == TANK) amp += procSum(a, P_GSLAYER, 0);
    for (int q = 0; q < a.np; q++) if (a.procs[q] == P_STRIKER) { if (crit) { a.ps[q] = std::min(a.pv[q][1], a.ps[q] + 1); a.c[5] = 5; } amp += a.c[5] > 0 ? a.ps[q] * a.pv[q][0] : 0; }
    if (proc(a, P_ESLAYER, &k)) amp += a.pv[k][0] * missing(b);
    if (proc(a, P_EJUGG, &k)) amp += a.pv[k][0] * a.maxhp / 1000;
    if (a.capT > 0 && T[b.side][TS_CLASSICAL]) amp -= T[b.side][TS_CLASSICAL][0];
    if (b.vulnT > 0) amp += b.vuln;
    v *= std::max(0.1f, 1 + amp); float pre = v;
    if (type == PHYS) { float r = std::max(0.f, (b.armor + buff(b, S_ARMOR)) * (1 - std::min(0.95f, (b.sunderT > 0 ? b.sunder : 0) + a.shred0))); v *= 100 / (100 + r); }
    else if (type == MAGIC) { float r = std::max(0.f, (b.mr + buff(b, S_MR)) * (1 - std::min(0.95f, (b.shredT > 0 ? b.shred : 0) + a.shred0))); v *= 100 / (100 + r); }
    if (type != TRUE_DMG) {
      float keep = (1 - std::min(0.9f, b.dr)) * (1 - std::min(0.9f, buff(b, S_DR)));
      if (const float *j = T[b.side][TS_JUGG]) if (has1(b, TS_JUGG)) keep *= 1 - (j[0] + (j[1] - j[0]) * missing(b));
      for (int q = 0; q < b.np; q++) if (b.procs[q] == P_STEADFAST) keep *= 1 - b.pv[q][b.hp > 0.5f * b.maxhp ? 0 : 1]; else if ((fl & F_ATK) && b.procs[q] == P_BRAMBLE) keep *= 1 - b.pv[q][2];
      if (b.role == REAPER && b.tgt != ai) keep *= 0.85f;
      if ((fl & F_AB) && T[b.side][TS_RNB]) keep *= 1 - T[b.side][TS_RNB][0];
      v = std::max(0.f, v * keep - b.flatdr);
      if (b.d->script == EVELYNN && enshrouded(b)) v *= 1 - b.d->p[2][b.star];
    }
    if (const float *q = T[a.side][TS_TRUEDMG]) if (has1(a, TS_TRUEDMG)) v *= 1 + (prism[a.side] >> TS_TRUEDMG & 1 ? 0.99f : sideB[a.side] ? 0.f : q[0]);      // the bonus is for the A-Side
    if (const CMod *c = fxOf(a.side, FX_TRUEBONUS)) if (t >= c->v1) v *= 1 + c->v2;
    if (proc(b, P_DEATHS, &k) && !(fl & F_DOT)) { b.defer += v * b.pv[k][0]; b.deferR = b.defer / b.pv[k][1]; v *= 1 - b.pv[k][0]; }
    if (b.d->script == MEL && tcount[b.side][TS_RNB] >= 2) for (int j = 0; j < n; j++) if (u[j].alive && u[j].side == b.side && u[j].d->script == RELL) { float s = v * T[b.side][TS_RNB][1]; v -= s; u[j].hp = std::max(1.f, u[j].hp - s); break; }
    a.dealt += v; b.taken += v; dmgSum[a.side] += v; if (a.side != b.side) { b.hurtBy |= 1u << ai; if (type == PHYS && !a.summon) phys[a.side] += v; }
    float rem = v; if (b.over > 0) { float s = std::min(b.over, rem); b.over -= s; rem -= s; } if (b.shield > 0) { float s = std::min(b.shield, rem); b.shield -= s; rem -= s; } b.hp -= rem;
    float vamp = a.vamp + buff(a, S_VAMP); if (const float *q = T[a.side][TS_SLAYER]) if (has1(a, TS_SLAYER)) vamp += q[1] * missing(a);
    vamp += procSum(a, P_HOJ, 1) * (a.hp > 0.5f * a.maxhp ? 1 : 2);
    if (vamp > 0 && a.alive) heal(ai, v * vamp);
    if (float g = procSum(a, P_GUNBLADE, 0)) { int al = lowestAlly(ai, true); if (al >= 0) heal(al, v * g); if (const CMod *c = fxOf(a.side, FX_GUNHEAL)) { int se = -1; float f = 2; for (int j = 0; j < n; j++) if (u[j].alive && u[j].side == a.side && j != ai && j != al && u[j].hp / u[j].maxhp < f) { f = u[j].hp / u[j].maxhp; se = j; } if (se >= 0) heal(se, v * g * c->v1); } }
    if (const float *q = T[a.side][TS_PRODIGY]) if ((fl & F_AB) && q[0] > 0 && a.alive && has1(a, TS_PRODIGY)) { int al = lowestAlly(ai); if (al >= 0) heal(al, v * q[0]); }
    if (a.tango) burn(ai, b, 3);      // Tango: both partners burn and wound
    if (a.d->script == MEL && tcount[a.side][TS_RNB] >= 2) for (int j = 0; j < n; j++) if (u[j].alive && u[j].side == a.side && u[j].d->script == RELL) heal(j, v * T[a.side][TS_RNB][2]);
    if (T[a.side][TS_ROCK] && has1(a, TS_ROCK) && tcount[a.side][TS_ROCK] >= 4 && idol[a.side] >= 0) { heal(idol[a.side], v * T[a.side][TS_ROCK][0]); u[idol[a.side]].c[0] += v; }
    if (b.role == TANK && b.manamax > 0) gainMana(b, std::min(50.f, 0.01f * pre + 0.03f * v), true);
    if (a.d->script == ZERI && a.top && !(a.robbed >> bi & 1)) { a.robbed |= 1u << bi; float s = a.d->p[4][a.star]; b.ad -= s; a.ad += s; }      // her bats visit each enemy once
    if (T[a.side][TS_COLLAB]) inspire(a); if (T[b.side][TS_COLLAB]) inspire(b);
    for (int q = 0; q < a.np; q++) { const float *pv = a.pv[q]; switch (a.procs[q]) {
      case P_BURN: burn(ai, b, pv[0], pv[1]); break; case P_VOID: shredMR(b, pv[0], pv[1]); break; case P_LW: sunder(b, pv[0], pv[1]); break;
      case P_BLIGHT: if (type == MAGIC && (!(fl & F_DOT) || b.age >= b.blightT)) { if (fl & F_DOT) b.blightT = b.age + pv[2]; if (b.mr > 0) b.mr = std::max(0.f, b.mr - pv[0]); else gainMana(a, pv[1]); } break;
      case P_ECLASSIC: if (fl & F_AB) captivate(ai, bi, pv[0]); break; case P_COLLECTOR: if (b.alive && b.hp > 0 && b.hp < pv[0] * b.maxhp && !b.summon) b.hp = 0; break;
      case P_WITSEND: if (type == MAGIC) heal(ai, v * pv[1]); break; default: break; } }
    if (a.execu > 0 && b.hp > 0 && b.hp < a.execu * b.maxhp) b.hp = 0;
    if ((fl & F_ATK) && fxOf(b.side, FX_ELECTRO) && ++b.hitsTaken % 4 == 0 && b.age >= b.elT) { const CMod *c = fxOf(b.side, FX_ELECTRO); b.elT = b.age + 1; aoe(bi, b.cell, 1, c->v1 + (c->v2 - c->v1) * std::min(1.f, std::max(0.f, (stage[b.side] - 2) / 4.f)), MAGIC, -1, F_DOT); if (!b.alive) return v; }
    damaged(bi, ai, v, fl);
    if (b.hp <= 0 && b.alive) die(bi, ai);
    else if (b.alive && ghouls[a.side] > 0 && !b.summon && b.hp < T[a.side][TS_PENTAKILL][0] * b.maxhp) {
      ghouls[a.side]--; executes[a.side]++; int c = b.cell; b.hp = 0; die(bi, ai);
      if (!b.alive) raise(a.side, c);
    }
    if (const float *q = T[a.side][TS_TRICKSHOT]) if (has1(a, TS_TRICKSHOT) && !(fl & (F_BOUNCE | F_DOT))) {
      int from = bi; float w = raw; bool used[MAX_UNITS] = {false}; used[bi] = true;
      for (int z = 0; z < (int)q[0]; z++) { int nx = -1, bd = 99; for (int j = 0; j < n; j++) if (u[j].alive && u[j].side == b.side && !used[j]) { int d = hex().dist[u[from].cell][u[j].cell]; if (d < bd) { bd = d; nx = j; } } if (nx < 0) break; w *= q[1]; used[nx] = true; hit(ai, nx, w, type, (fl & F_AB) | F_BOUNCE); from = nx; }
    }
    return v;
  }
  void inspire(U &x) { if (!has1(x, TS_COLLAB) || x.c[4] < 0) return; const float *v = T[x.side][TS_COLLAB]; if (++x.c[4] >= v[0]) { x.c[4] = -1; insp[x.side]++; x.ad += v[1]; x.ap += v[1]; } }
  void damaged(int bi, int ai, float v, int fl) {       // reactions of the unit that was hit
    U &b = u[bi]; float f = b.hp / b.maxhp;
    for (int q = 0; q < b.np; q++) { const float *pv = b.pv[q]; switch (b.procs[q]) {
      case P_TITANS: titan(b, q); break;
      case P_BT: if (!b.ps[q] && f < pv[1] && b.hp > 0) { b.ps[q] = 1; shield(bi, pv[0] * b.maxhp, 5); b.vamp += pv[2]; } break;
      case P_STERAKS: if (!b.ps[q] && f < pv[1] && b.hp > 0) { b.ps[q] = 1; shield(bi, pv[0] * b.maxhp * 0.6f, pv[2]); } break;   // the shield decays, so count part of it
      case P_PROTECTOR: if (!b.ps[q] && f < pv[1] && b.hp > 0) { b.ps[q] = 1; shield(bi, pv[0] * b.maxhp, 5); gainMana(b, pv[2]); } break;
      case P_EDGE: if (!b.ps[q] && f < pv[0] && b.hp > 0) { b.ps[q] = 1; b.stun = b.burnT = b.woundT = b.sunderT = b.shredT = b.slowT = b.weakT = 0; b.untT = pv[2]; heal(bi, pv[1] * (b.maxhp - b.hp)); for (int j = 0; j < n; j++) if (u[j].tgt == bi && u[j].side != b.side) u[j].tgt = -1; } break;
      case P_BRAMBLE: if ((fl & F_ATK) && t >= b.ps[q]) { b.ps[q] = t + pv[1]; aoe(bi, b.cell, 1, pv[0], MAGIC, -1, F_DOT); } break;
      case P_MOGUL: if (b.ps[q] < pv[0]) { b.ps[q]++; b.armor += pv[3]; b.mr += pv[3]; gainHp(b, pv[1]); if (b.ps[q] >= pv[0]) { gold[b.side]++; b.mogulT = b.age; } } break;
      case P_ZHONYA: if (!b.ps[q] && f < pv[0] && b.hp > 0) { b.ps[q] = std::max(0.01f, b.age); b.untT = pv[1]; b.immT = std::max(b.immT, pv[1]); } break;
      default: break; } }
    if (const CMod *c = fxOf(b.side, FX_PLOT)) if (!(b.nb > 0 && b.recv < 0) && f < 0.5f && !(b.hitsTaken & 1 << 20)) { b.hitsTaken |= 1 << 20; b.armor += c->v2 - c->v1; b.mr += c->v2 - c->v1; }
    champDamaged(bi, ai, v, fl);
  }
  void titan(U &x, int q) { const float *v = x.pv[q]; if (x.ps[q] >= v[1]) return; x.ps[q]++; x.ad += v[0]; x.ap += v[0]; if (x.ps[q] >= v[1]) { float g = x.maxhp * v[2]; gainHp(x, g); x.immT = 99; } }

  // ------------------------------------------------------------ monsters
  void monsterBegin(int i) {
    U &x = u[i]; int f = -1;
    if (x.d->script == M_WOLF) { f = farthest(i); if (f >= 0) moveTo(x, freeNear(u[f].cell)); }      // leaps to the back line
    if (x.d->script == M_HERALD && (f = prim(i)) >= 0) { int o[MAX_UNITS], c = lineOf(i, f, 12, o, 0.9f); dashTo(i, f); x.tgt = -1; actor = -1; for (int q = 0; q < c; q++) { hit(i, o[q], 0.5f * u[o[q]].maxhp, MAGIC, F_DOT); stun(o[q], 1.5f); } }      // charges; the stun time is a guess
  }
  void monsterDeath(const U &x) {          // Krugs heal to full, Raptors speed up (by how much is a guess)
    for (int j = 0; j < n; j++) if (u[j].alive && u[j].side == x.side && u[j].d->script == x.d->script) { if (x.d->script == M_KRUG) u[j].hp = u[j].maxhp; else if (x.d->script == M_RAPTOR) u[j].asb += 0.25f; }
  }
  // K/DA's prismatic tier: in a fight its members rise to four stars one at a time, the cheapest first.
  void ascend(int s) {
    int b = -1; for (int j = 0; j < n; j++) if (u[j].alive && u[j].side == s && !u[j].summon && u[j].star < 3 && has1(u[j], TS_KDA) && (b < 0 || u[j].cost < u[b].cost)) b = j;
    if (b < 0) return; U &x = u[b]; gainHp(x, x.d->hp * (4.68f - (x.star == 0 ? 1.f : x.star == 1 ? 1.8f : 3.24f))); x.star = 3; x.aa = x.d->aa[3];
  }

  // ------------------------------------------------------------ start of fight
  void begin(int i) {
    U &x = u[i];
    for (int k = 0; k < x.np; k++) { const float *v = x.pv[k]; switch (x.procs[k]) {
      case P_CROWNGUARD: shield(i, v[0] * x.maxhp, v[1]); break; case P_QSS: x.immT = v[0]; break;
      case P_EVENSHROUD: addBuff(x, S_ARMOR, v[1], v[2]); addBuff(x, S_MR, v[1], v[2]); break;
      case P_HOJ: break;
      case P_HELM: if (x.role == TANK || x.role == FIGHTER) { x.armor += v[1]; x.mr += v[1]; } else { x.ad += v[2]; x.ap += v[2]; } break; 
      case P_INDOM: case P_SILVERMERE: case P_EJUGG: x.immT = 99; break; case P_MITTENS: break;
      case P_HULL: { bool al = true; for (int j = 0; j < n; j++) al &= !(j != i && u[j].alive && u[j].side == x.side && dist(i, j) <= 1); if (al) { gainHp(x, v[0]); x.ad += v[1]; x.ap += v[1]; } break; }
      case P_CAPPA: x.ad += v[0] * 2 * stage[x.side]; x.ap += v[0] * 2 * stage[x.side]; break;
      case P_ZEKE: case P_CHALICE: case P_RANDUIN: for (int j = 0; j < n; j++) if (u[j].alive && u[j].side == x.side && dist(i, j) <= (x.procs[k] == P_RANDUIN ? 1 : 2) && (x.procs[k] == P_RANDUIN || u[j].cell / COLS == x.cell / COLS)) { if (x.procs[k] == P_ZEKE) u[j].asb += v[0]; else if (x.procs[k] == P_CHALICE) { u[j].ap += v[0]; u[j].regen += v[1]; } else { u[j].armor += v[0]; u[j].mr += v[0]; } } break;
      case P_PACT: { int b = -1; for (int j = 0; j < n; j++) if (j != i && u[j].alive && u[j].side == x.side && (b < 0 || u[j].maxhp > u[b].maxhp)) b = j; x.bind = b; break; }
      case P_ECHOREO: if (x.front) x.hpow += v[0]; else x.asb += v[1]; break; case P_EBODY: x.ad += v[0] * x.armor * 0.01f; x.ap += v[0] * x.mr * 0.01f; break;
      default: break; } }
    if (const CMod *c = fxOf(x.side, FX_ROWSHIELD)) { bool row = false; int pr = -1; for (size_t z = 0; z < S.items.size(); z++) if ((int)z == (int)c->v1) pr = (int)z; for (int j = 0; j < n; j++) if (u[j].alive && u[j].side == x.side && u[j].cell / COLS == x.cell / COLS) for (int q = 0; q < 3; q++) row |= u[j].itemIx[q] == pr; if (row) shield(i, c->v2 * x.maxhp, 15); }
    if (x.spot) managerTick(x);
    if (has(x, TS_KDA)) kdaPulse(i);
    if (x.d->script > MON) { monsterBegin(i); return; }
    if (!x.summon && !x.hero) champBegin(i);
    if (x.d->script == BARON) x.immT = 99;      // One Monster Band: unstoppable
    if (x.d->script == TWISTEDFATE) { x.tango = true; if (x.c[1] >= 0) u[(int)x.c[1]].tango = true; }
  }
  void managerTick(U &x) { const float *v = T[x.side][TS_MANAGER]; spots[x.side]++; float k = 1; if (const CMod *c = fxOf(x.side, FX_MOREHEX)) if (has1(x, TS_MANAGER)) k += c->v2; x.ad += v[0] * k; x.ap += v[0] * k; gainMana(x, v[1] * k); gold[x.side] += v[3] * k; }
  void kdaPulse(int i) {
    U &x = u[i]; const float *v = T[x.side][TS_KDA]; int c = tcount[x.side][TS_KDA]; float k = kdaBoost(x.side);
    if (c >= 5) shield(i, v[1] * k * x.maxhp, v[2]);
    if (c >= 7) fading(x, S_AS, v[3] * k, v[4]);
    bool lead = true; for (int j = 0; j < i; j++) lead &= !(u[j].alive && u[j].side == x.side && has1(u[j], TS_KDA));
    if (lead && c >= 13) for (int j = 0; j < n; j++) if (u[j].side != x.side) stun(j, v[6]);
    if (lead && c >= 15) for (int j = 0; j < n; j++) if (u[j].alive && u[j].side != x.side) over(O_HIT, i, j, v[7] * u[j].maxhp / v[8], 1, (int)v[8], MAGIC, F_DOT);
  }

  // ------------------------------------------------------------ one tick of one unit
  void step(int i) {
    U &x = u[i]; const Hex &H = hex(); auto dec = [](float &v) { if (v > 0) v -= DT; };
    float prev = x.age; x.age += DT; auto every = [&](float p) { return (int)(x.age / p + 1e-3f) != (int)(prev / p + 1e-3f); };
    dec(x.shieldT); if (x.shieldT <= 0) x.shield = 0;
    dec(x.woundT); dec(x.sunderT); dec(x.shredT); dec(x.slowT); dec(x.weakT); dec(x.vulnT); dec(x.untT); dec(x.immT); dec(x.lockT); dec(x.onhitT); if (x.grownT > 0) { dec(x.grownT); if (x.grownT <= 0) { x.maxhp -= x.grown; x.hp = std::min(x.hp, x.maxhp); x.grown = 0; } } if (x.lockSh && x.castT <= 0 && x.shield <= 0) { x.lockT = 0; x.lockSh = false; } if (x.c[5] > 0) { x.c[5] -= DT; if (x.c[5] <= 0) for (int q = 0; q < x.np; q++) if (x.procs[q] == P_STRIKER) x.ps[q] = 0; }
    for (int k = 0; k < x.nb;) { x.buf[k].t -= DT; if (x.buf[k].t <= 0) x.buf[k] = x.buf[--x.nb]; else k++; }
    if (x.capT > 0) { x.capT -= DT; capSec[1 - x.side] += DT; if (const float *v = T[1 - x.side][TS_CLASSICAL]) for (int j = 0; j < n; j++) if (u[j].alive && u[j].side != x.side && has1(u[j], TS_CLASSICAL)) u[j].captDA += v[1] * DT / v[2]; }
    if (x.burnT > 0) { x.burnT -= DT; float d = x.burnP * x.maxhp * DT, k = std::min(d, x.shield); x.shield -= k; x.hp -= d - k; x.taken += d; if (x.burnSrc >= 0) { x.hurtBy |= 1u << x.burnSrc; u[x.burnSrc].dealt += d; dmgSum[1 - x.side] += d; } if (x.hp <= 0) { die(i, x.burnSrc); if (!x.alive) return; } }
    if (x.venom > 0.5f && every(0.5f)) { float d = std::min(x.venom, x.venom / std::max(1.f, x.venomR * 0.5f) * 0.5f + 1); x.venom -= d; if (x.venomSrc >= 0) { hit(x.venomSrc, i, d, MAGIC, F_AB | F_DOT); if (!x.alive) return; } }
    bool second = every(1.f); gainMana(x, x.regen * DT);
    if (x.tm) for (int b = 0; b < ntm[x.side]; b++) if (x.tm >> b & 1) { const TMod &m = tmods[x.side][b]; if (m.kind == CM_STAT) { if (prevBelow(x.age, m.a)) addStat(x, m.stat, m.v); } else if (every((float)std::max(1, m.stat / 100)) && (m.a >= 0 ? x.age <= m.a + 0.05f : x.age >= 0.95f - m.a)) addStat(x, m.stat % 100, m.v); }      // growth up to a time, or from a time when it is negative
    if (x.defer > 0) { float d = std::min(x.defer, x.deferR * DT); x.defer -= d; x.hp = std::max(1.f, x.hp - d); }
    traitTick(i, every, second);
    for (int q = 0; q < x.np; q++) { const float *v = x.pv[q]; switch (x.procs[q]) {
      case P_RAGEBLADE: if (second) x.asb += v[0]; break;
      case P_ARCHANGEL: if (every(v[1])) x.ap += v[0]; if (const CMod *c = fxOf(x.side, FX_SERAPH)) if (AP(x) >= 1 + c->v1) gainMana(x, c->v2 * DT); break;
      case P_VISAGE: if (second) heal(i, v[0] * (x.maxhp - x.hp)); if (const CMod *c = fxOf(x.side, FX_REDEEM)) if (every(c->v2)) for (int j = 0; j < n; j++) if (u[j].alive && u[j].side == x.side && dist(i, j) <= 1) heal(j, c->v1 * (u[j].maxhp - u[j].hp)); break;
      case P_DCLAW: if (every(2.f)) heal(i, v[0] * x.maxhp); break;
      case P_QSS: if (second) x.asb += v[1]; break;
      case P_MOGUL: if (x.mogulT > 0 && x.age - x.mogulT >= v[2]) { x.mogulT = x.age; gold[x.side]++; } break;
      case P_CREST: if (every(v[0])) { int a = lowestAlly(i); if (a >= 0) shield(a, v[1] * (x.armor + x.mr), v[2]); } break;
      case P_TALISMAN: if (prevBelow(x.age, v[0])) { gainHp(x, x.maxhp * v[1]); x.amp += v[2]; x.regen += v[3]; } break;
      case P_DAWN: case P_DUSK: { int z; bool both = proc(x, x.procs[q] == P_DAWN ? P_DUSK : P_DAWN, &z); if (every(both ? v[0] * 0.5f : v[0])) { int o[MAX_UNITS], c = inRange(x.cell, 1, 1 - x.side, o); for (int k = 0; k < c; k++) { float &r = x.procs[q] == P_DAWN ? u[o[k]].armor : u[o[k]].mr; float st = std::min(std::max(r, 0.f), v[1]); r -= st; (x.procs[q] == P_DAWN ? x.armor : x.mr) += st; if (x.procs[q] == P_DUSK) hit(i, o[k], x.mr * v[2] * (1 + 0.15f * stage[x.side]), MAGIC, F_DOT); } if (x.procs[q] == P_DAWN) heal(i, x.armor * v[2] * stage[x.side]); } break; }
      case P_PACT: if (x.bind >= 0 && every(v[0])) shield(x.bind, v[1] * 100 * AP(x), 5); break;
      case P_EFRONT: if (every(v[0])) x.ps[q] = 1; break;
      case P_SUNFIRE: if (every(v[1])) { int o[MAX_UNITS], c = inRange(x.cell, 2, 1 - x.side, o); int best = -1; for (int k = 0; k < c; k++) if (best < 0 || u[o[k]].burnT < u[best].burnT) best = o[k]; if (best >= 0) burn(i, u[best], v[0], v[2]); } break;
      case P_IONIC: if (second) { int o[MAX_UNITS], c = inRange(x.cell, 2, 1 - x.side, o); for (int k = 0; k < c; k++) shredMR(u[o[k]], v[0], 1.2f); } break;
      case P_EVENSHROUD: if (second) { int o[MAX_UNITS], c = inRange(x.cell, (int)v[3], 1 - x.side, o); for (int k = 0; k < c; k++) sunder(u[o[k]], v[0], 1.2f); } break;
      case P_GARGOYLE: if (second) { int c = 0; for (int k = 0; k < n; k++) c += u[k].alive && u[k].side != x.side && u[k].tgt == i; x.armor += (c - x.ps[q]) * v[0]; x.mr += (c - x.ps[q]) * v[0]; x.ps[q] = (float)c; } break;
      case P_HOJ: { float want = x.hp > 0.5f * x.maxhp ? v[0] : 0; x.ad += want - x.ps[q]; x.ap += want - x.ps[q]; x.ps[q] = want; } break;
      default: break; } }
    actor = i; if (!x.summon && !x.hero) { champTick(i, every, second); if (!x.alive) return; }
    if (x.hero) { heroTick(i, every); if (!x.alive) return; }
    if (x.stun > 0) { x.stun -= DT; return; }
    if (x.moveT > 0) { x.moveT -= DT; if (x.atkT > 0) x.atkT -= DT; return; }
    if (x.castT > 0) { x.castT -= DT; if (x.castT <= 0) { x.castT = 0; cast(i); if (x.alive) x.busy = std::max(x.busy, x.hero ? 0.3f : x.d->anim - x.d->cast); } return; }
    if (x.busy > 0) { x.busy -= DT; return; }
    if (x.atkT > 0) x.atkT -= DT;
    if (x.d->script == SONA || (x.summon && x.aa <= 0)) return;
    { int k; if (proc(x, P_FISHBONES, &k) && x.atkT <= 0) { int o[MAX_UNITS], c = inRange(x.cell, x.range, 1 - x.side, o); if (c) x.tgt = o[rng.below(c)]; } }

    if (x.tgt >= 0 && (!u[x.tgt].alive || u[x.tgt].untT > 0 || H.dist[x.cell][u[x.tgt].cell] > x.range)) x.tgt = -1;
    if (x.tgt < 0 && !x.summon && !x.hero && x.natk > 0 && hops(x)) { int j = nearest(i); if (j >= 0) dashTo(i, j); x.tgt = -1; }
    if (x.tgt < 0) {
      int bd = 99, b = -1; float bt = 0;
      for (int j = 0; j < n; j++) {
        if (!u[j].alive || u[j].side == x.side || u[j].untT > 0) continue;
        int d = H.dist[x.cell][u[j].cell]; if (d > x.range) continue;
        float w = rng.uni() + (u[j].role == TANK ? 1.f : 0.f);      // equal distance: tanks draw attention first
        if (d < bd || (d == bd && w > bt)) { bd = d; b = j; bt = w; }
      }
      x.tgt = b; if (b >= 0 && !x.summon && !x.hero) champNewTarget(i);
      if (b < 0 && x.manamax > 0 && x.mana >= x.manamax) for (int j = 0; j < n; j++) if (u[j].alive && u[j].side != x.side && u[j].untT > 0 && misty(u[j]) && H.dist[x.cell][u[j].cell] <= x.range) { startCast(i); return; }      // abilities still reach those who hide from attacks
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
      if (uint64_t m = wave & nb) { moveTo(x, nth(m)); x.moveT += x.flight > 0 ? MOVE_TIME * 500 / (500 + 300 * (x.hp < 0.5f * x.maxhp ? 2 : 1)) : MOVE_TIME; return; }
      uint64_t nx = 0, w = wave; while (w) { nx |= H.neigh[__builtin_ctzll(w)]; w &= w - 1; }
      wave = nx & freeC & ~seen; seen |= wave;
    }
  }
  void startCast(int i) {
    U &x = u[i]; float spent = x.manamax; x.spent += spent; { int k; if (proc(x, P_EPRODIGY, &k)) gainHp(x, x.maxhp * x.pv[k][0] * std::floor(spent / x.pv[k][1])); if (proc(x, P_EMANAGER, &k)) for (int j = 0; j < n; j++) if (j != i && u[j].alive && u[j].spot && u[j].side == x.side) gainMana(u[j], x.pv[k][0] * spent); }
    x.mana = std::min(x.manamax * 0.9f, std::max(0.f, x.mana - x.manamax)); x.castT = x.d->cast; x.lockT = std::max(0.1f, x.d->lock); x.lockSh = x.d->lockShield; if (!x.summon && !x.hero) champStart(i); { int k; if (proc(x, P_DAWNCORE, &k)) x.manamax = std::max(x.pv[k][2], x.manamax * (1 - x.pv[k][1])); if (proc(x, P_LICH, &k)) x.lichT = 1; if (proc(x, P_MANAZANE, &k) && !x.ps[k]) { x.ps[k] = 1; over(O_MANA, i, i, x.pv[k][0] / 10, x.pv[k][1] / 10, 10); } for (int j = 0; j < n; j++) if (u[j].alive && u[j].bind == i && proc(u[j], P_PACT, &k)) gainMana(u[j], 10); }
    if (const CMod *c = has1(x, TS_IONIC) ? fxOf(x.side, FX_HEARTS) : nullptr) for (heartMana[x.side] += spent; heartMana[x.side] >= c->v1; heartMana[x.side] -= c->v1) for (int j = 0; j < n; j++) if (u[j].alive && u[j].side == x.side && has1(u[j], TS_IONIC)) shield(j, c->v2 * u[j].maxhp, c->v3);
    for (int j = 0; j < n; j++) { if (!u[j].alive || u[j].side == x.side || dist(i, j) > 2) continue; if (float k = procSum(u[j], P_IONIC, 1)) { hit(j, i, k * spent, MAGIC, F_DOT); if (!x.alive) return; } }
  }
  template <class F> void traitTick(int i, F every, bool second) {
    U &x = u[i]; const float *v;
    if (x.spot && (v = T[x.side][TS_MANAGER]) && every(v[2])) managerTick(x);
    if (x.emp && (v = T[x.side][TS_BEACH]) && every(3.f)) { heal(i, v[2] * x.maxhp); if (has1(x, TS_BEACH)) gainMana(x, v[1]); }
    if (!x.tr) { if (x.summon && i == idol[x.side]) idolTick(i, every); return; }
    if ((v = T[x.side][TS_KDA]) && has1(x, TS_KDA) && prevBelow(x.age, v[9])) kdaPulse(i);
    if ((v = T[x.side][TS_IONIC]) && has1(x, TS_IONIC) && every(v[0])) { heal(i, v[1] * x.maxhp); x.asb += v[2]; }
    if ((v = T[x.side][TS_SWIFT]) && has1(x, TS_SWIFT) && every(v[1]) && x.age / v[1] <= v[2] + 0.5f) x.asb += v[0];
    if ((v = T[x.side][TS_BEACH]) && has1(x, TS_BEACH)) {
      if (v[3] > 0 && every(10.f)) { heal(i, v[3] * x.maxhp); gainMana(x, v[4]); }
    }
    (void)second;
  }
  static bool prevBelow(float age, float at) { return age >= at && age - DT < at; }
  template <class F> void idolTick(int i, F every) {
    U &x = u[i]; const float *v = T[x.side][TS_ROCK]; int c = tcount[x.side][TS_ROCK];
    if (c >= 5 && every(8.f)) { int j = -1, bm = 0, o[MAX_UNITS]; for (int z = 0; z < n; z++) if (u[z].alive && u[z].side != x.side) { int m = lineOf(i, z, 8, o, 1.2f); if (m > bm) { bm = m; j = z; } } heal(i, c >= 7 ? 275 : 200); if (j >= 0) { int m = lineOf(i, j, 8, o, 1.2f); float w = 1; for (int q = 0; q < m; q++) { hit(i, o[q], (c >= 7 ? 650.f : 450.f) * AP(x) * w, MAGIC, F_AB); w *= 0.6f; } } }
    if (c >= 7 && every(v[1])) { int o[MAX_UNITS], m = nearestN(i, x.cell, (int)v[2], o, 1 - x.side); for (int q = 0; q < m; q++) hit(i, o[q], x.c[0] * v[3] / m, MAGIC, F_AB); x.c[0] = 0; }
  }
  void attack(int i) {
    U &x = u[i]; int b = x.tgt; x.natk++;
    float before = x.manamax > 0 ? x.manaatk : 0; bool replaced = x.summon || x.hero ? false : champAttack(i, b);
    if (!replaced) hit(i, b, x.aa * AD(x), PHYS, F_ATK);
    if (x.d->script == M_DRAGON && x.alive) { int o[MAX_UNITS], c = coneOf(i, b, x.range + 1.f, o); for (int q = 1; q < c; q++) hit(i, o[q], x.aa * AD(x), PHYS, F_ATK | F_BOUNCE); }      // splashes behind the target; the size is a guess
    if (!x.alive) return;
    if (x.onhitT > 0) hit(i, b, x.onhit, MAGIC, F_DOT);
    if (!(replaced && !x.summon && !x.hero && x.d->script == ASHE)) gainMana(x, before);      // no mana from her flurries
    for (int q = 0; q < x.np; q++) { const float *v = x.pv[q]; switch (x.procs[q]) {
      case P_KRAKEN: if (x.ps[q] < v[2]) { x.ps[q]++; x.ad += v[0]; if (x.ps[q] >= v[2]) x.asb += v[1]; } break;
      case P_TITANS: titan(x, q); break;
      case P_NASHOR: gainMana(x, v[0] + (rng.uni() < x.crit ? v[1] : 0)); break;
      case P_GAMBLER: if (rng.uni() < v[2]) gold[x.side]++; break; case P_LICH: if (x.lichT > 0) { x.lichT = 0; hit(i, b, v[0] * (0.6f + 0.15f * stage[x.side]), MAGIC, F_ATK); } break;
      case P_FLICKER: x.asb += v[0]; if (x.natk % std::max(1, (int)v[2]) == 0) { x.ad += v[1]; x.ap += v[1]; } break;
      case P_STATIKK: if (x.natk % 3 == 0) { int o[MAX_UNITS], c = nearestN(i, u[b].cell, (int)v[2], o, 1 - x.side); for (int z = 0; z < c; z++) hit(i, o[z], v[0] + v[1] * 100 * AP(x), MAGIC, F_DOT); } break;
      case P_WITSEND: hit(i, b, v[0] * (1 + 0.3f * (stage[x.side] - 1)), MAGIC, F_DOT); break; case P_SILVERMERE: actor = i; stun(b, v[1]); break;
      case P_HYDRA: aoe(i, u[b].cell, 1, v[0] * x.maxhp + v[1] * x.aa * AD(x), PHYS, -1, F_DOT); break; case P_HATCHET: hit(i, b, v[0] * x.maxhp, PHYS, F_DOT); break;
      case P_EFRONT: if (x.ps[q] > 0) { x.ps[q] = 0; hit(i, b, v[1] * x.maxhp, MAGIC, F_DOT); } break; case P_ESWIFT: hit(i, b, v[0] * (1 + 0.3f * (stage[x.side] - 1)), TRUE_DMG, F_DOT); break;
      default: break; } }
    if (const CMod *c = fxOf(x.side, FX_SLAY)) if (x.d->script == KAISA && !x.summon) for (int j = 0; j < n; j++) if (x.top && u[j].alive && u[j].side == x.side && (j == i || (u[j].d->script == EVELYNN && u[j].top))) { u[j].crit += c->v1; if (u[j].crit >= 1 && u[j].d->script == EVELYNN) u[j].execu = c->v2; }
  }
  void cast(int i) {
    U &x = u[i]; x.casts++;
    if (const float *v = T[x.side][TS_FRONTMAN]) if (has1(x, TS_FRONTMAN) && x.casts == 1) gainHp(x, x.maxhp * (v[1] - v[0]) / (1 + v[0]));
    if (x.hero) { heroCast(i); return; }
    if (x.d->script) { champCast(i); return; }
    for (const Fx &f : x.d->fx) genericFx(i, f);
  }
  void genericFx(int i, const Fx &f) {     // simple data-driven abilities: 0 damage, 1 heal, 2 shield, 3 stun
    U &x = u[i]; int p = f.target == 5 ? i : f.target == 1 ? farthest(i) : prim(i); if (p < 0) return;
    float v = f.v[x.star] * (f.scale == 1 ? AD(x) : f.scale == 2 ? AP(x) : 1.f);
    if (f.type == 1) { heal(p, v); return; } if (f.type == 2) { shield(p, v, f.dur); return; } if (f.type == 3) { stun(p, f.dur); return; }
    hit(i, p, v, f.dmg, F_AB); if (f.shape == 1) aoe(i, u[p].cell, f.radius, v * f.falloff, f.dmg, p);
  }

  // Abilities of champions whose role an augment changed (estimated numbers, scaled by star).
  template <class F> void heroTick(int i, F every) { U &x = u[i]; if (x.d->script == LILLIA && x.c[0] > 0 && every(1.f)) aoe(i, x.cell, 1, M(x, 12 * HS(x)) * x.c[0], MAGIC); if (x.d->script == RENEKTON && x.age < 4 && countAlive(x.side) > 1) { bool calm = true; for (int j = 0; j < n; j++) calm &= !(u[j].alive && u[j].side == x.side && u[j].hp < 0.6f * u[j].maxhp); if (calm) { x.untT = 0.2f; x.stun = std::max(x.stun, 0.15f); } } }
  static float HS(const U &x) { static const float k[4] = {1, 1.5f, 2.4f, 4.f}; return k[x.star]; }
  void heroCast(int i) {
    U &x = u[i]; int tg = prim(i), o[MAX_UNITS], c; if (tg < 0) return; float k = HS(x); actor = i;
    switch (x.d->script) {
      case OLAF: hit(i, tg, A(x, 200 * k) * (1 + 0.2f * (x.casts - 1)), PHYS, F_AB); break;
      case SETT: hit(i, tg, A(x, 380 * k), PHYS, F_AB); if (u[tg].alive && u[tg].hp < 0.15f * u[tg].maxhp) { u[tg].hp = 0; die(tg, i); } break;
      case RENEKTON: aoe(i, x.cell, 1, A(x, 170 * k), PHYS); heal(i, 0.1f * x.maxhp); break;
      case LILLIA: x.c[0]++; heal(i, 0.08f * x.maxhp); aoe(i, x.cell, 1, M(x, 170 * k), MAGIC); break;
      case ANNIE: c = coneOf(i, tg, 4, o); for (int q = 0; q < c; q++) { burn(i, u[o[q]], 4); hit(i, o[q], M(x, 190 * k), MAGIC, F_AB); } break;
      case ELISE: for (int z = 0; z < 4; z++) { int j = z ? -1 : tg; if (z) for (int q = 0; q < n; q++) if (u[q].alive && u[q].side != x.side && u[q].hp < 0.4f * u[q].maxhp && (j < 0 || u[q].hp < u[j].hp)) j = q; if (j < 0) break; hit(i, j, M(x, 250 * k), MAGIC, F_AB); if (u[j].alive) break; } break;
      case KENNEN: { int before = x.kills; c = nearestN(i, x.cell, 3, o, 1 - x.side); for (int q = 0; q < c; q++) { hit(i, o[q], M(x, 120 * k), MAGIC, F_AB); hit(i, o[q], (20 + 12 * x.c[0]) * k, TRUE_DMG, F_AB); } x.c[0] += x.kills - before; break; }
      default: break;
    }
  }

#include "champs.inc"
};

}  // namespace tft
