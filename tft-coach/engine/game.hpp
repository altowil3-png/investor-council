// Eight-player game: economy, shop, shared pool, unlock quests, augments, items, carousel, formations, rounds.
#pragma once
#include <atomic>
#include "combat.hpp"
#include <fstream>
#include <sstream>

namespace tft {

constexpr int SEATS = 8, MAX_OWN = 20, MAX_INV = 24, SHOP = 5, NCAND = 12, NAUG = 3, NCAR = 9, NFORM = 6, NHEX = 28, MAX_AUG = 6, MAX_OPS = 8, NPICK = 5, MAX_WAIT = 40;
enum Act { A_END, A_ROLL, A_XP, A_BUY0, A_UNIT0 = A_BUY0 + SHOP, A_ITEM0 = A_UNIT0 + MAX_OWN, A_AUG0 = A_ITEM0 + NCAND, A_AUGR0 = A_AUG0 + NAUG, A_CAR0 = A_AUGR0 + NAUG, A_FORM0 = A_CAR0 + NCAR, A_LOCK = A_FORM0 + NFORM, A_REMOVE, A_REFORGE, A_PICK0,      // lock the shop for next round; strip or reroll the items of one champion; take an offered option, or while planning set the Illbeats mixer
  A_MOVE = A_PICK0 + NPICK, A_HEX0, A_HEXN = A_HEX0 + NHEX - 1,      // move one fielded champion: pick it, then pick a hex
  N_ACT };
enum Phase { PH_PLAN, PH_AUG, PH_GIVE, PH_CAR, PH_PICK, PH_MOVE, PH_HEX };      // the last two: choosing whom to move, and where to
// Choose-one offers. They wait in line and open one by one while planning. Counts are published, except for finished items.
enum OfferKind { OF_COMP, OF_FULL, OF_ARTIFACT, OF_RADIANT, OF_GOLD, OF_COPY, OF_CASH, OF_SCROLL };      // gold: an artifact that makes gold; copy: a component that comes again in the next rounds; cash: cash out True Damage or keep rising; scroll: Prayer or Beast
constexpr int OFFER_N[] = {4, 4, 4, 5, 3, 3, 2, 2};
constexpr int MAX_ACTS = 120, MAX_MOVES = 3;     // per round, per player

// Augment effects: when it happens, what it gives. Orders match data/augments.py.
enum { W_NOW, W_ROUND, W_STAGE, W_AFTER_ROUNDS, W_NEXT_ROUNDS, W_LEVEL, W_LEVELUP, W_AFTER_COMBATS, W_EVERY_COMBATS, W_WIN, W_LOSS, W_COMBAT, W_CAROUSEL, W_NEXT_STAGES, W_NEXT_WINS, W_NEXT_LOSSES,
       W_AT, W_ELIMS, W_BELOW, W_AFTER_WINS, W_ATTACKS, W_PHYS, W_TAKEN, W_MANA, W_SWIFTATK };      // round stage*10+round; players eliminated; health below; wins; the rest count what the player's champions do in combat
enum { K_GOLD, K_XP, K_ROLL, K_HP, K_COMP, K_ITEM, K_EMBLEM, K_RADIANT, K_RUNIT, K_UNIT, K_TUNIT, K_DUP, K_PACK, K_AUGMENT, K_TEAMSIZE, K_CAP, K_NOINTEREST, K_XPBONUS, K_XPCOST, K_FREEROLL, K_STREAK, K_STAT, K_GROW, K_FX, K_HPINT, K_DLOSS, K_FSTREAK, K_NEXTTIER, K_PERM, K_RULE, K_TABLE, K_REMOVER, K_REFORGER, K_TALLY, K_BANK };
// K_TALLY: a permanent stat that grows. v: who, stat, amount per step, what is counted; arg: how many make a step (0 for one).
enum { TL_COMBATS = 1, TL_TAKEDOWNS, TL_LIVED, TL_GIFTS, TL_EXECUTES, TL_BLING, TL_LEVEL, TL_ITEMS, TL_IDOL };
enum { R_INVESTED = 1, R_KINGSLAYER, R_LUCKY, R_CRAFTROLL, R_CLEARMIND, R_CLUTTERED, R_SLAMMIN, R_NOSCOUT, R_THREESTAR1, R_SHROOMS, R_CLONING, R_SALVAGE, R_VIRTUE, R_EGG, R_SPREE, R_MIXITEMS, R_MIXBENCH, R_RECOMB, R_NO3STAR, R_DICE, R_CHAOS, R_COOKPOT, R_STATCONS, R_AIMHIGH,
       R_HIGHROLL, R_STARPOWER, R_LADDER, R_WARPATH, R_PILFER, R_PYRAMID, R_QUEST, R_CHEAT, R_SOLO, R_WEIGHT, R_BONUSORB, R_BAREGOLD, R_TIMESKIP, R_EXPEDITION, R_TREASURE, R_REFORGE, R_DUMMYSELF, R_DANCE, R_MGRGOLD, R_ITSME, R_SLICE, R_NOPICK, R_FIRSTPICK, R_UNLOCK, R_TWINCOPY, R_DRAGON, N_RULES };
struct AugOp { int when, arg, kind; float v[4]; };
// needTrait: a trait that must be active, or -2 champions without items, -3 champions sharing one trait, -4 more health than needCount.
struct AugDef { std::string id; int tier, rounds, needTrait, needCount; std::vector<AugOp> ops; uint32_t events = 0; std::vector<int> clash; };      // events that rule it out, and augments it never appears with
struct TabRow { int at; float w; std::vector<AugOp> ops; };
struct Meta { int main, hold; std::vector<int> units; std::vector<std::pair<int, int>> items; };      // a comp real players use; hold: level to stay at until its cheap carry has three stars
struct Table { std::string id; std::vector<TabRow> rows; };
struct CarRow { int stage; float w; int cost[9]; }; struct CarLoad { int stage; float w; int comps, pans, full, emblems, crowns, theme; };      // what a carousel offers: champion costs, then items
// One event is rolled per game. Weights are the published shares.
enum Event { EV_CRESCENDO, EV_CHEAP, EV_GOLDEN, EV_SCOUT, EV_START_ITEM, EV_START_COMPS, EV_GOLDSUB, EV_GOLD_FIRST, EV_GIFTS, EV_FORGE, EV_ROLLSUB, EV_CRABS, EV_TWO, EV_THREE, EV_UPGRADED, EV_BEATDROP, EV_EMBLEMS, EV_PRIS_FIRST, EV_PRIS_ALL, EV_STAR, EV_LUCKY, EV_TOUR, EV_SUPERSTAR, EV_GOLD_LAST, EV_PRIS_LAST, N_EVENTS };

// Training knobs: share of seats made to save until 4-1, and the reward a round for playing the chosen trait.
inline bool TUNE_PVEHP = true;      // losing to monsters costs health; public sources disagree on this
inline float TUNE_SAVER = 0, TUNE_GOAL = 0.01f;
// Variety: each seat is dealt a different target team and may not repeat the team or carry of its last MEMORY games; later it may.
inline bool TUNE_VARY = false; constexpr int MEMORY = 5; inline std::atomic<int> CARRIES[256];
struct Rules { float odds[11][5]; int copies[5], xpNeed[11], baseDmg[9], streak[8], maxLevel = 10; };

// How a locked champion enters a player's shops.
// 0 unique fielded units of traits a/b/c, 1 their star levels, 2 combats fielding unit a, 3 gold after combat, 4 unit a at two stars with an item,
// 5 level only, 6 unit a or b at two stars, 7 items on one holder of trait a/b/c, 8 rerolls before the first carousel, 9 Hyperpop hype, 10 combats with trait a active (counter b),
// 12 interest earned / 13 team damage / 14 player damage while fielding unit a (counter b), 15 Bling, 16 a 4-win and a 3-loss streak, 17 active traits, 18 costs fielded with trait a active, 19 damage by unit a (counter b) with c instruments collected,
// 20 item built from component a on a Caster or Marksman, 21 casts / 22 kills by trait a while active (counter b), 23 seconds enemies spent Captivated, 24 fan gifts, 25 fight with one champion in the front two rows, 26 Collab inspirations
struct Lock { int unit, level, kind, need, a, b, c; };

struct FullSet : SetData {
  Rules R; std::vector<Lock> locks; std::vector<AugDef> augs; std::vector<int> byCost[5], lockOf, byTier[3], goals, goalNeed; std::vector<Table> tables; std::vector<std::vector<int>> collab; std::vector<Meta> metas; int tab[16] = {0}; std::vector<CarRow> cars; std::vector<CarLoad> loads; int crown = -1;
  std::vector<std::array<float, 4>> unitR; std::vector<std::vector<float>> traitR, itemR; int nComp = 0; std::vector<std::vector<int>> craft; int idx[128] = {0};
#ifndef __wasm__
  void load(const std::string &path) { std::ifstream f(path); if (!f) fail("cannot open " + path); parse(f); }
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
        for (int i = 0; i < nt; i++) { TraitTier tt{}; int a, b, c, s; float v; std::string nm; f >> tt.need >> a; while (a--) { f >> s >> v; tt.self[s] += v; } f >> b; while (b--) { f >> s >> v; tt.team[s] += v; } f >> c; while (c--) { f >> nm >> v; tt.par[nm] = v; } t.tiers.push_back(tt); }
        traits.push_back(t);
      } else if (k == "UNIT") {
        UnitDef u; int nt, nf, np; f >> u.id >> u.cost >> u.role >> u.range >> u.hp >> u.ad >> u.as >> u.armor >> u.mr >> u.mana0 >> u.mana >> u.crit >> u.critdmg >> u.cast >> u.jump >> u.anim >> u.lock >> u.lockShield >> u.fit; for (float &v : u.aa) f >> v;
        f >> nt; while (nt--) { int t; f >> t; u.traits.push_back(t); }
        f >> nf; while (nf--) { Fx x; f >> x.type >> x.target >> x.shape >> x.radius >> x.count; for (float &v : x.v) f >> v; f >> x.scale >> x.dmg >> x.dur >> x.stat >> x.falloff; u.fx.push_back(x); }
        f >> np; while (np--) { std::string nm; std::array<float, 4> v; f >> nm; for (float &q : v) f >> q; u.par[nm] = v; }
        byCost[std::min(u.cost, 5) - 1].push_back((int)units.size()); units.push_back(u);
      } else if (k == "ITEM") {
        ItemDef t; int ns; f >> t.id >> t.comp[0] >> t.comp[1] >> t.kind >> t.trait >> t.proc; for (float &v : t.pv) f >> v; f >> t.fit >> ns; while (ns--) { int s; float v; f >> s >> v; t.st[s] += v; }
        if (t.kind == IK_COMP) nComp = (int)items.size() + 1; items.push_back(t);
      } else if (k == "LOCK") { Lock l; f >> l.unit >> l.level >> l.kind >> l.need >> l.a >> l.b >> l.c; locks.push_back(l); }
      else if (k == "AUG") { AugDef a; int no; f >> a.id >> a.tier >> a.rounds >> a.needTrait >> a.needCount >> no; while (no--) { AugOp o; f >> o.when >> o.arg >> o.kind; for (float &v : o.v) f >> v; a.ops.push_back(o); } byTier[a.tier].push_back((int)augs.size()); augs.push_back(a); }
      else if (k == "CLASH") { int a, m; f >> a; AugDef &d = augs.at(a); f >> d.events >> m; d.clash.resize(m); for (int &x : d.clash) f >> x; }
      else if (k == "CLASS") { int m; f >> m; isClass.assign(traits.size(), 0); while (m--) { int t; f >> t; isClass.at(t) = 1; } }
      else if (k == "TABLE") { Table t; int nr; f >> t.id >> nr; while (nr--) { TabRow r; int no; f >> r.at >> r.w >> no; while (no--) { AugOp o; f >> o.when >> o.arg >> o.kind; for (float &v : o.v) f >> v; r.ops.push_back(o); } t.rows.push_back(r); } tables.push_back(t); }
      else if (k == "META") { Meta t; int m; f >> t.main >> t.hold >> m; t.units.resize(m); for (int &x : t.units) f >> x; f >> m; t.items.resize(m); for (auto &x : t.items) f >> x.first >> x.second; metas.push_back(t); }
      else if (k == "COLLAB") { int m; f >> m; std::vector<int> g(m); for (int &x : g) f >> x; collab.push_back(g); }
      else if (k == "NPC") { UnitDef u; f >> u.id >> u.script >> u.hp >> u.ad >> u.as >> u.armor >> u.mr >> u.range; u.script += MON; u.mana = 0; u.role = u.range >= 3 ? MARKSMAN : FIGHTER; u.aa[0] = u.ad; npcs.push_back(u); }
      else if (k == "CAMP") { Camp c; int m; f >> c.stage >> c.round >> m; c.who.resize(m); for (auto &x : c.who) f >> x.first >> x.second; camps.push_back(c); }
      else if (k == "CAR") { CarRow c; f >> c.stage >> c.w; for (int &x : c.cost) f >> x; cars.push_back(c); }
      else if (k == "CARITEM") { CarLoad c; f >> c.stage >> c.w >> c.comps >> c.pans >> c.full >> c.emblems >> c.crowns >> c.theme; loads.push_back(c); }
      else fail("bad token " + k);
      if (!f) fail("bad data near " + k);
    }
    if (traits.size() > MAX_TRAITS) fail("too many traits");
    if (npcs.empty() || camps.empty() || cars.empty() || loads.empty()) fail("no monsters or carousels: run data/build_set.py");
    for (const Camp &c : camps) for (auto &w : c.who) if (w.first < 0 || w.first >= (int)npcs.size() || w.second < 0 || w.second >= 28) fail("bad camp");
    for (size_t i = 0; i < items.size() && crown < 0; i++) if (items[i].kind == IK_CROWN) crown = (int)i;
    craft.assign(nComp, std::vector<int>(nComp, -1));
    for (size_t i = nComp; i < items.size(); i++) if (items[i].comp[0] >= 0) { int a = items[i].comp[0], b = items[i].comp[1]; craft[a][b] = craft[b][a] = (int)i; }
    lockOf.assign(units.size(), -1); for (size_t i = 0; i < locks.size(); i++) lockOf[locks[i].unit] = (int)i;
    for (size_t i = 0; i < units.size(); i++) if (units[i].cost > 5 && lockOf[i] < 0) { auto &v = byCost[4]; v.erase(std::remove(v.begin(), v.end(), (int)i), v.end()); }
    bind(); for (size_t i = 0; i < units.size(); i++) idx[units[i].script] = (int)i + 1;
    static const char *TN[] = {"TRUEDMG", "HYPE", "DICE", "DIE", "CHAOS", "EGG", "WARPATH", "EXPEDITION", "LADDER", "TREASURE", "EIGHTBIT", "ORB_S1-2", "ORB_S3+"}; for (int i = 0; i < 13; i++) { tab[i] = -1; for (size_t t = 0; t < tables.size(); t++) if (tables[t].id == TN[i]) tab[i] = (int)t; if (tab[i] < 0) fail(std::string("missing table ") + TN[i]); }
    defaults(); goalNeed.assign(traits.size(), 0);
    for (size_t t = 0; t < traits.size(); t++) {
      int have = 0; for (auto &u : units) if (u.cost <= 5) have += std::count(u.traits.begin(), u.traits.end(), (int)t);
      const auto &q = traits[t].tiers; if (q.size() < 2) continue;
      int need = traits[t].byStars ? q[std::min<size_t>(2, q.size() - 1)].need : q[q[0].need == 1 ? 1 : std::min<size_t>(q[1].need <= 3 ? 2 : 1, q.size() - 1)].need;
      if (need >= 3 && (have >= need || traits[t].byStars)) { goals.push_back((int)t); goalNeed[t] = need; }
    }
  }
  int unitOf(int script) const { return idx[script] - 1; }
  void defaults() {
    unitR.clear(); traitR.clear(); itemR.clear();
    for (auto &u : units) { float b = 0.7f + 0.3f * u.cost; unitR.push_back({b, b * 2.2f, b * 5.f, b * 11.f}); }
    for (auto &t : traits) { std::vector<float> v; for (size_t i = 0; i < t.tiers.size(); i++) v.push_back(0.35f * t.tiers[i].need); traitR.push_back(v); }
    for (auto &u : units) { std::vector<float> v; for (auto &it : items) { bool tank = u.role == TANK, ap = u.role == CASTER, mel = u.role == FIGHTER || u.role == REAPER; float s = it.kind == IK_COMP ? 0.1f : it.fit == 2 ? (tank ? 1 : 0.2f) : it.fit == 3 ? (mel ? 1 : tank ? 0.5f : 0.3f) : it.fit == 1 ? (ap ? 1 : 0.3f) : (ap || tank ? 0.2f : 1); v.push_back(s * (it.kind == IK_RADIANT ? 1.2f : 0.8f)); } itemR.push_back(v); }
    rateIdeal();
  }
  void rateIdeal() { for (size_t u = 0; u < units.size(); u++) { std::vector<int> o = fullItems; std::partial_sort(o.begin(), o.begin() + std::min<size_t>(3, o.size()), o.end(), [&](int a, int b) { return itemR[u][a] > itemR[u][b]; }); for (int k = 0; k < 3; k++) ideal[u][k] = o[std::min<size_t>(k, o.size() - 1)]; } }
};

struct Own { int16_t def; int8_t star, board; int16_t it[3]; int8_t fresh = 0, cell = -1; };      // fresh: bought this round; cell: hex chosen by the player, or -1 to stand where the formation says
struct Player {
  int hp, gold, level, xp, streak, place, no, ni, acts, lastOpp, lastOpp2, rolls, lastDmg, lastWin, form, formed, phase, hold, na, nextTier, offerRolled;
  int16_t meta; uint64_t want[2]; bool wants(int d) const { return want[d >> 6] >> (d & 63) & 1; }      // real comp being played, or -1
  int8_t shopLock, tool; int removers, reforgers;      // tool: 1 remover or 2 reforger in hand, waiting for a champion
  int8_t moves, mover;      // moves made this round, and the champion being moved
  uint64_t ban[2]; bool barred(int d) const { return ban[d >> 6] >> (d & 63) & 1; }
  int freeRolls, cap, noInterest, xpBonus, xpCost, teamPlus, doubleLoss, fastStreak, totalRolls, combats, rounds, bought;
  int16_t memo[MAX_AUG], aimed; float tally[MAX_AUG]; uint8_t boost[6]; int orbMiss, weightN;      // per augment: what it remembers (champion, trait or component) and what it has counted
  int8_t waiting[MAX_WAIT], nw, picking, np, mix, mixed; int16_t pick[NPICK];      // offers in line, the open one and its options; mixer setting, changed this round
  int8_t scroll, win8, loss8; float mundo; int mundoRounds; int beats, beatReq; float beast;      // Gu Feng scroll (1 prayer, 2 beast), Smeech's beats
  float blingAll, blingLast, permHP, hpPerInterest, permADAP, freeChance, hype, bling, fame, pop, cook, viego, neeko, akali; int blingRounds, ionicRounds, treasure;
  int pilfer, warDmg, egg, solo, skip, skipXp, weight, expedGold, quest, cheatKind, cheatNeed, cheatCount, cheatPay, ladder, aim, three1, no3, noSell, warDone, pyramid, dummyHp; uint32_t prism;
  bool alive, ended, sawWin4, sawLoss3, bot, beat, saver; int start, subs, score, instruments, insp, star5; int16_t queue[24]; int nq; int8_t corner; int16_t goal; int cnt[12];
  float strength, rew; uint64_t open; int16_t augs[MAX_AUG], offer[NAUG]; int8_t left[MAX_AUG][MAX_OPS];
  Own own[MAX_OWN]; int16_t inv[MAX_INV], shop[SHOP];
  int bench() const { int b = 0; for (int i = 0; i < no; i++) b += !own[i].board; return b; }
};
inline int gold3(int star) { return star == 1 ? 1 : star == 2 ? 3 : star == 3 ? 9 : 27; }
struct FightLog { Team a, b; uint64_t seed; int i, j, ghost, stage, round; };
struct Cand { int item; int16_t a, b; };

class Game {
 public:
  std::vector<FightLog> *trace = nullptr; const FullSet *S; Rng rng; Player P[SEATS]; int pool[128], stage, round, alive, augTier[3]; bool over; long fights = 0; int16_t carUnit[NCAR], carItem[NCAR]; int8_t carPick[SEATS]; int event; uint64_t collabBits[2]; int16_t pastCarry[SEATS][MEMORY], pastGoal[SEATS][MEMORY]; int pastN[SEATS] = {0}; int8_t met[SEATS][4];      // met: last four opponents, newest first
  Game(const FullSet *s, uint64_t seed) : S(s), rng(seed) { for (int i = 0; i < SEATS; i++) for (int k = 0; k < MEMORY; k++) pastCarry[i][k] = pastGoal[i][k] = -1; reset(); }

  static constexpr int META0 = 1000;          // target codes: a trait, or META0 + comp
  int code(const Player &p) const { return p.meta >= 0 ? META0 + p.meta : p.goal; }
  void setTarget(Player &p, int c) { p.meta = -1; p.want[0] = p.want[1] = 0; if (c < META0) { p.goal = (int16_t)c; return; } const Meta &m = S->metas[c - META0]; p.meta = (int16_t)(c - META0); p.goal = (int16_t)m.main; for (int u : m.units) p.want[u >> 6] |= 1ull << (u & 63); }
  bool fits(const Player &p, int d) const { if (p.meta >= 0) return p.wants(d); const auto &v = S->units[d].traits; return p.goal >= 0 && std::find(v.begin(), v.end(), (int)p.goal) != v.end(); }
  float followed(const Player &p, const int *cnt) const {      // how much of the target is on the board
    if (p.goal < 0) return 0; if (p.meta < 0) return std::min(1.f, (float)cnt[p.goal] / S->goalNeed[p.goal]);
    uint64_t on[2] = {0, 0}; for (int i = 0; i < p.no; i++) if (p.own[i].board && p.wants(p.own[i].def)) on[p.own[i].def >> 6] |= 1ull << (p.own[i].def & 63); return std::min(1.f, (__builtin_popcountll(on[0]) + __builtin_popcountll(on[1])) / (float)std::min((int)S->metas[p.meta].units.size(), std::max(3, slots(p))));
  }
  bool listed(const Player &p, int def, int it) const { if (p.meta >= 0) for (auto &x : S->metas[p.meta].items) if (x.first == def && x.second == it) return true; return false; }
  // Training seat that follows a real comp: it takes the comp's champions when it can pay and keeps them. It fights with borrowed champions first, then changes over.
  bool guided(const Player &p) const { return TUNE_VARY && p.meta >= 0 && !p.bot; }
  bool pivot(const Player &p) const { return stage >= 5 || p.level >= (S->metas[p.meta].hold ? S->metas[p.meta].hold : 8); }      // until then it borrows whatever is strong
  bool due(const Player &p, int d) const { if (d < 0 || !p.wants(d)) return false; int top = 0; for (int i = 0; i < p.no; i++) if (p.own[i].def == d) top = std::max(top, (int)p.own[i].star); return top < (S->metas[p.meta].hold && S->units[d].cost <= S->metas[p.meta].hold - 4 ? 3 : 2); }
  bool holding(const Player &p) const {        // rolling for three stars: no buying levels yet
    if (p.meta < 0 || !S->metas[p.meta].hold || p.level < S->metas[p.meta].hold || stage >= 6 || p.hp <= 25) return false; for (int i = 0; i < p.no; i++) if (p.own[i].star >= 3 && p.wants(p.own[i].def)) return false; return true;
  }
  void reset() {
    stage = 1; round = 2; alive = SEATS; over = false; std::memset(met, -1, sizeof met);
    static const float odds[3][3] = {{25.7f, 65.1f, 9.2f}, {32.1f, 49.5f, 18.4f}, {5.5f, 67.9f, 26.6f}};
    for (int k = 0; k < 3; k++) { float r = rng.uni() * 100; augTier[k] = r < odds[k][0] ? 0 : r < odds[k][0] + odds[k][1] ? 1 : 2; }
    for (size_t i = 0; i < S->units.size(); i++) pool[i] = S->R.copies[std::min(S->units[i].cost, 5) - 1];
    { float tot = 0, r; static const float w[N_EVENTS] = {6, 6, 6, 6, 4.5f, 4.5f, 4.5f, 4.5f, 4.5f, 4.5f, 4.5f, 4.5f, 3.8f, 3.8f, 3.8f, 3, 3, 3, 3, 3, 2.3f, 2.3f, 1.5f, 4.5f, 3}; for (float x : w) tot += x; r = rng.uni() * tot; event = 0; while (event < N_EVENTS - 1 && (r -= w[event]) >= 0) event++; }
    if (event == EV_CRESCENDO) { augTier[0] = 0; augTier[1] = 1; augTier[2] = 2; } if (event == EV_GOLDEN) augTier[0] = augTier[1] = augTier[2] = 1; if (event == EV_PRIS_ALL || event == EV_TOUR) augTier[0] = augTier[1] = augTier[2] = 2; if (event == EV_GOLD_FIRST) augTier[0] = 1; if (event == EV_PRIS_FIRST) augTier[0] = 2; if (event == EV_GOLD_LAST) augTier[2] = 1; if (event == EV_PRIS_LAST) augTier[2] = 2;
    collabBits[0] = collabBits[1] = 0; if (!S->collab.empty()) for (int u : S->collab[rng.below((int)S->collab.size())]) collabBits[u >> 6] |= 1ull << (u & 63);
    std::vector<int> gs = S->goals;
    for (Player &p : P) {
      std::memset((void *)&p, 0, sizeof p); p.hp = 100; p.level = 1; p.alive = true; p.lastOpp = p.lastOpp2 = -1; p.corner = (int8_t)rng.below(2); p.goal = p.meta = -1; p.cap = 5; p.hold = -1; p.saver = TUNE_SAVER > 0 && rng.uni() < TUNE_SAVER; p.xpCost = 4; p.weight = -1; p.form = rng.below(2);
      for (auto &s : p.shop) s = -1; for (auto &a : p.augs) a = -1; for (auto &a : p.offer) a = -1;
      int c0 = event == EV_TWO ? 2 : event == EV_THREE ? 3 : 1, d = randomUnit(p, c0); p.start = d; grant(p, d, event == EV_UPGRADED ? 2 : 1);
      if (event == EV_START_ITEM) offer(p, OF_FULL); if (event == EV_START_COMPS) { giveComp(p, -2); giveComp(p, -2); } if (event == EV_EMBLEMS) for (int k = 0; k < 3; k++) addInv(p, S->emblems[rng.below((int)S->emblems.size())]); if (event == EV_TOUR) for (int k = 0; k < 3; k++) grant(p, randomUnit(p, 1));
      p.star5 = -1; if (event == EV_STAR) { int f = randomUnit(p, 5); p.star5 = f; grant(p, f); for (int i = 0; i < p.no; i++) if (p.own[i].def == f) p.own[i].it[0] = (int16_t)S->ideal[f][0]; }
      if (!gs.empty() && rng.uni() < 0.9f) { int k = rng.below((int)gs.size()); setTarget(p, gs[k]); gs[k] = gs.back(); gs.pop_back(); }
      int s = (int)(&p - P); if (TUNE_VARY && s == 1) p.saver = false; if (TUNE_VARY && s != 1) {
        // Seat 0 plays a comp real players use, seat 1 is left to choose for itself, the rest are dealt different traits; no repeats within MEMORY games.
        if (p.goal >= 0) { gs.push_back(p.goal); p.goal = -1; } bool real = !S->metas.empty() && s == 0; std::vector<int> ok; for (int z : gs) if (!real && std::find(pastGoal[s], pastGoal[s] + MEMORY, z) == pastGoal[s] + MEMORY) ok.push_back(z);
        if (real) for (int m = 0; m < (int)S->metas.size(); m++) { bool used = std::find(pastGoal[s], pastGoal[s] + MEMORY, META0 + m) != pastGoal[s] + MEMORY; for (int z = 0; z < s; z++) used |= P[z].meta == m; if (!used) ok.push_back(META0 + m); }
        if (ok.empty()) ok = S->goals; int code = ok[rng.below((int)ok.size())]; setTarget(p, code); auto it = std::find(gs.begin(), gs.end(), code); if (it != gs.end()) gs.erase(it);
        for (int c : pastCarry[s]) if (c >= 0) { const auto &v = S->units[c].traits; bool need = p.wants(c); if (std::find(v.begin(), v.end(), (int)p.goal) != v.end()) { int k = 0; for (const auto &q : S->units) k += q.cost <= 5 && std::find(q.traits.begin(), q.traits.end(), (int)p.goal) != q.traits.end(); need |= k <= S->goalNeed[p.goal] + 2; } if (!need) p.ban[c >> 6] |= 1ull << (c & 63); }      // a small team keeps all its champions
      }
    }
    beginRound();
  }

  // ------------------------------------------------------------- pool, shop, units
  bool locked(const Player &p, int unit) const { int l = S->lockOf[unit]; return l >= 0 && !(p.open >> l & 1); }
  int drawUnit(int tier, const Player &p) {
    int tot = 0; for (int i : S->byCost[tier]) if (!locked(p, i)) tot += std::max(0, pool[i]);
    if (!tot) return -1; int k = rng.below(tot);
    for (int i : S->byCost[tier]) { if (locked(p, i)) continue; k -= std::max(0, pool[i]); if (k < 0) { pool[i]--; return i; } }
    return -1;
  }
  void clearShop(Player &p) { for (auto &s : p.shop) { if (s >= 0) pool[s]++; s = -1; } }
  void rollShop(Player &p) {
    clearShop(p); if (p.skip > 0) return;
    for (auto &s : p.shop) { float r = rng.uni() * 100; int t = 0; for (; t < 4; t++) { r -= S->R.odds[p.level][t]; if (r < 0) break; } while (t > 0 && S->R.odds[p.level][t] <= 0) t--; s = (int16_t)drawUnit(t, p); for (int z = t - 1; s < 0 && z >= 0; z--) s = (int16_t)drawUnit(z, p); }
  }
  int copies(const Player &p, int def, int star) const { int c = 0; for (int i = 0; i < p.no; i++) c += p.own[i].def == def && p.own[i].star == star; return c; }
  void addInv(Player &p, int it) { if (it < 0) return; if (S->items[it].kind == IK_CROWN) { p.teamPlus++; return; } if (p.ni < MAX_INV) p.inv[p.ni++] = (int16_t)it; else p.gold += 3; }
  bool isCollab(int def) const { return collabBits[def >> 6] >> (def & 63) & 1; }
  float compWorth(const Player &p, int c) const {     // the most useful item this component completes now
    float v = 0; for (int i = 0; i < p.ni; i++) if (p.inv[i] < 8) { int it = S->craft[c][p.inv[i]]; if (it >= 0) for (int u = 0; u < p.no; u++) if (p.own[u].board) v = std::max(v, S->itemR[p.own[u].def][it]); } return v;
  }
  const std::vector<int> &offerList(int kind) const { return kind == OF_FULL ? S->fullItems : kind == OF_ARTIFACT ? S->artifacts : kind == OF_GOLD ? S->goldArtifacts : S->radiants; }
  void offer(Player &p, int kind, int n = 1) { while (n-- > 0) { if (p.nw < MAX_WAIT) p.waiting[p.nw++] = (int8_t)kind; else if (kind < OF_CASH) addInv(p, kind == OF_COMP || kind == OF_COPY ? rng.below(8) : randomItem(offerList(kind))); } }      // a full line hands out a random one
  bool offered(const Player &p, int kind) const { for (int i = 0; i < p.nw; i++) if (p.waiting[i] == kind) return true; return p.phase == PH_PICK && p.picking == kind; }
  void openOffer(Player &p) {               // shows the next offer once nothing else is being decided
    if (p.phase != PH_PLAN || !p.nw) return; int k = p.picking = p.waiting[0]; p.nw--; for (int i = 0; i < p.nw; i++) p.waiting[i] = p.waiting[i + 1];
    p.phase = PH_PICK; p.np = 0; for (auto &q : p.pick) q = -1; if (k >= OF_CASH) { p.np = (int8_t)OFFER_N[k]; return; }
    for (int z = 0; z < 400 && p.np < OFFER_N[k]; z++) { int it = k == OF_COMP || k == OF_COPY ? rng.below(8) : offerList(k)[rng.below((int)offerList(k).size())]; if (std::find(p.pick, p.pick + p.np, it) == p.pick + p.np) p.pick[p.np++] = (int16_t)it; }
  }
  void takeOffer(Player &p, int i) {
    p.phase = PH_PLAN; p.np = 0;
    if (p.picking == OF_CASH) { if (!i) { int b = (int)p.bling; p.bling = p.blingLast = 0; giveRow(p, S->tab[0], b); } }
    else if (p.picking == OF_SCROLL) { p.scroll = (int8_t)(i + 1); if (i) addXp(p, p.hp / 5); }
    else { addInv(p, p.pick[i]); if (p.picking == OF_COPY) for (int a = 0; a < p.na; a++) for (const AugOp &o : S->augs[p.augs[a]].ops) if (o.kind == K_COMP && o.v[2] > 1.5f && p.memo[a] < 0) { p.memo[a] = p.pick[i]; break; } }
    arrange(p);
  }
  template <class I> bool hasOrWears(int def, const I *it, int t) const { if (hasTraitId(def, t)) return true; for (int k = 0; k < 3; k++) if (it[k] >= 0 && S->items[it[k]].trait == t) return true; return false; }
  int decibels(const Player &p) const {     // what the Illbeats mixer can spend now
    int t = S->traitOf[TS_ILL]; bool any = false; for (int i = 0; i < p.no && !any; i++) any = t >= 0 && p.own[i].board && hasOrWears(p.own[i].def, p.own[i].it, t); if (!any) return 0; int q = traitNow(p, t); return q < 0 ? 0 : (int)S->traits[t].tiers[q].p[0];
  }
  const TabRow *drawRow(int t, int at) { const auto &R = S->tables[t].rows; int key = -1; for (auto &r : R) if (r.at <= at) key = std::max(key, r.at); if (key < 0) return nullptr; float tot = 0; for (auto &r : R) if (r.at == key) tot += r.w; float z = rng.uni() * tot; const TabRow *last = nullptr; for (auto &r : R) if (r.at == key) { last = &r; if ((z -= r.w) < 0) break; } return last; }
  void giveRow(Player &p, int t, int at) { if (const TabRow *r = drawRow(t, at)) for (const AugOp &o : r->ops) reward(p, o); }
  void giveComp(Player &p, int k = -1) { if (k == -2) { offer(p, OF_COMP); return; } addInv(p, k >= 0 ? k : rng.uni() < 0.03f ? 8 + rng.below(2) : rng.below(8)); }
  void gain(Player &p, int def, int star = 1) {          // copies must already be out of the pool
    Own o; o.def = (int16_t)def; o.star = (int8_t)star; o.board = 0; o.it[0] = o.it[1] = o.it[2] = -1; int top = p.no3 ? 2 : 3; bool twin = false;
    for (int st = star; st < top && copies(p, def, st) >= 2; st++) {
      int k = 0;
      for (int i = 0; i < p.no && k < 2;) if (p.own[i].def == def && p.own[i].star == st) { for (int16_t q : p.own[i].it) if (q >= 0) { bool put = false; for (auto &z : o.it) if (z < 0) { z = q; put = true; break; } if (!put) addInv(p, q); } o.board |= p.own[i].board; if (p.own[i].cell >= 0) o.cell = p.own[i].cell; p.own[i] = p.own[--p.no]; k++; } else i++;
      o.star = (int8_t)(st + 1);
      if (st + 1 == 2 && rule(p, R_STARPOWER) && hasTrait(def, TS_KDA)) traitUnit(p, S->traitOf[TS_KDA], 1, def);
      if (st + 1 == 3 && p.meta >= 0 && p.wants(def)) p.rew += 0.6f * TUNE_GOAL;
      if (st + 1 == 3 && owns(p, SERAPHINE)) { p.subs++; if (p.subs == 1) { AugOp a{0, 0, K_DUP, {3, 1, 0, 0}}; reward(p, a); } else if (p.subs == 2) { giveComp(p, -2); p.gold += 5; } }
      if (st + 1 == 3 && rule(p, R_WEIGHT)) { if (p.weight < 0) p.weight = def; p.weightN += p.weight == def; } twin |= st + 1 == 3 && rule(p, R_TWINCOPY);
    }
    if (p.no < MAX_OWN - 1) p.own[p.no++] = o; else { p.gold += sellValue(o); pool[def] += gold3(o.star); for (int16_t q : o.it) addInv(p, q); }
    if (twin) grant(p, def, 2);
  }
  void grant(Player &p, int def, int star = 1, int n = 1) { while (n-- > 0 && def >= 0) { pool[def] -= gold3(star); gain(p, def, star); } }
  int randomUnit(const Player &p, int cost, int cls = -1, int trait = -1, int avoid = -1) {
    int c[128], m = 0; cost = std::min(5, std::max(1, cost));
    for (size_t i = 0; i < S->units.size(); i++) { const UnitDef &u = S->units[i]; if (u.cost > 5 || (trait < 0 && u.cost != cost) || (int)i == avoid) continue; if (cls == 0 && u.role != TANK) continue; if (cls == 1 && u.role == TANK) continue; if (trait >= 0 && (std::find(u.traits.begin(), u.traits.end(), trait) == u.traits.end() || u.cost > cost)) continue; c[m++] = (int)i; }
    (void)p; return m ? c[rng.below(m)] : -1;
  }
  void traitUnit(Player &p, int trait, int n, int avoid = -1) { for (int k = 0; k < n; k++) grant(p, randomUnit(p, std::min(4, std::max(2, p.level - 2)), -1, trait, avoid)); }
  bool hasTrait(int def, int ts) const { int t = S->traitOf[ts]; const auto &q = S->units[def].traits; return t >= 0 && std::find(q.begin(), q.end(), t) != q.end(); }
  int sellValue(const Own &o) const { int c = S->units[o.def].cost, v = c * gold3(o.star); return o.star > 1 && c > 1 ? v - 1 : v; }
  void drop(Player &p, int i, bool paid) {               // sell or lose a unit; its items come back
    Own o = p.own[i]; if (paid) p.gold += sellValue(o); pool[o.def] += gold3(o.star); bool split = rule(p, R_SALVAGE);
    for (int16_t q : o.it) if (q >= 0) { const ItemDef &d = S->items[q]; if (split && d.kind == IK_FULL) { addInv(p, d.comp[0]); addInv(p, d.comp[1]); } else addInv(p, q); }
    for (int k = i; k + 1 < p.no; k++) p.own[k] = p.own[k + 1]; p.no--;
  }
  void levelUp(Player &p) {
    fire(p, W_LEVELUP); fire(p, W_LEVEL, p.level); if (rule(p, R_SPREE)) p.freeRolls += p.level + 1;
  }
  void addXp(Player &p, int x) { p.xp += x; while (p.level < S->R.maxLevel && p.xp >= need(p)) { p.xp -= need(p); p.level++; levelUp(p); } }
  int need(const Player &p) const { return std::max(1, S->R.xpNeed[p.level] - (event == EV_CHEAP && p.level < S->R.maxLevel ? 2 : 0)); }
  int slots(const Player &p) const { int k = p.level + p.teamPlus; if (const AugOp *o = rule(p, R_DRAGON)) for (int i = 0; i < p.no; i++) k -= Combat::sameItem(*S, p.own[i].it[0], (int)o->v[1]) || Combat::sameItem(*S, p.own[i].it[1], (int)o->v[1]) || Combat::sameItem(*S, p.own[i].it[2], (int)o->v[1]); return p.solo > 0 ? 1 : std::max(1, k); }

  // ------------------------------------------------------------- augments
  const AugOp *rule(const Player &p, int code) const { for (int i = 0; i < p.na; i++) for (const AugOp &o : S->augs[p.augs[i]].ops) if (o.kind == K_RULE && (int)o.v[0] == code) return &o; return nullptr; }
  void offerAugs(Player &p, int k) {
    offerRound = k; countTraits(p, nullptr, offerCnt);
    int t = std::min(2, std::max(0, augTier[k] + p.nextTier)); p.nextTier = 0; p.offerRolled = 0; p.phase = PH_AUG; for (auto &o : p.offer) o = -1; for (auto &o : p.offer) o = (int16_t)pickAug(p, t);
  }
  int offerRound = 0, offerCnt[MAX_TRAITS] = {0};
  int cur = -1;            // the augment whose effect is being applied
  bool offerable(const Player &p, const AugDef &A) const {
    if (!(A.rounds >> offerRound & 1)) return false; if (A.needTrait >= 0) return offerCnt[A.needTrait] >= A.needCount; if (A.needTrait == -4) return p.hp > A.needCount; int k = 0;
    if (A.needTrait == -2) for (int i = 0; i < p.no; i++) k += p.own[i].board && p.own[i].it[0] < 0; if (A.needTrait == -3) for (size_t t = 0; t < S->traits.size(); t++) k = std::max(k, offerCnt[t]); return A.needTrait == -1 || k >= A.needCount;
  }
  bool clashes(const Player &p, const AugDef &A) const { if (A.events >> event & 1) return true; for (int c : A.clash) for (int i = 0; i < p.na; i++) if (p.augs[i] == c) return true; return false; }
  int pickAug(const Player &p, int tier, bool nested = false) {
    const auto &L = S->byTier[tier];
    for (int z = 0; z < 160; z++) {
      int a = L[rng.below((int)L.size())]; const AugDef &A = S->augs[a]; bool bad = clashes(p, A) || (z < 120 && !offerable(p, A)); for (int i = 0; i < p.na; i++) bad |= p.augs[i] == a; for (int o : p.offer) bad |= o == a;
      for (const AugOp &o : S->augs[a].ops) { bad |= o.when == W_LEVEL && o.arg <= p.level && S->augs[a].ops.size() < 3; bad |= o.when == W_AT && o.arg <= stage * 10 + round; bad |= nested && o.kind == K_AUGMENT; bad |= o.kind == K_NEXTTIER && stage >= 4; bad |= o.kind == K_RULE && (int)o.v[0] == R_LADDER && stage > 3; }
      if (!bad) return a;
    }
    return L[0];
  }
  void takeAug(Player &p, int a) {
    if (p.na >= MAX_AUG) return; int s = p.na++; p.augs[s] = (int16_t)a; const auto &ops = S->augs[a].ops;
    for (size_t k = 0; k < ops.size() && k < MAX_OPS; k++) p.left[s][k] = (int8_t)std::min(120, ops[k].arg);
    p.memo[s] = -1; p.tally[s] = 0; int was = cur; cur = s; for (const AugOp &o : ops) if (o.when == W_NOW) reward(p, o); cur = was;
  }
  void fire(Player &p, int when, int arg = 0) {
    int was = cur; for (int i = 0; i < p.na; i++) { cur = i; const auto &ops = S->augs[p.augs[i]].ops; for (size_t k = 0; k < ops.size() && k < MAX_OPS; k++) { const AugOp &o = ops[k]; int8_t &l = p.left[i][k];
      if (o.when == when && when < W_AT) { if (when == W_LEVEL) { if (o.arg == arg) reward(p, o); } else if (when == W_ROUND && o.arg == 1) { if (pvp()) reward(p, o); } else if (when != W_LOSS || o.arg <= arg) reward(p, o); }      // a loss may have to be on the B-Side
      if (when == W_ROUND && o.when == W_AT && o.arg == stage * 10 + round) reward(p, o);
      if (when == W_ELIMS && o.when == W_ELIMS && l > 0 && (l = (int8_t)std::max(0, l - arg)) == 0) reward(p, o); if (when == W_BELOW && o.when == W_BELOW && l > 0 && p.hp < o.arg) { l = 0; reward(p, o); } if (when == W_WIN && o.when == W_AFTER_WINS && l > 0 && --l == 0) reward(p, o);
      if (when == W_ROUND) { if (o.when == W_AFTER_ROUNDS && l > 0 && --l == 0) reward(p, o); if (o.when == W_NEXT_ROUNDS && l > 0) { l--; reward(p, o); } }
      if (when == W_STAGE && o.when == W_NEXT_STAGES && l > 0) { l--; reward(p, o); }
      if (when == W_COMBAT) { if (o.when == W_AFTER_COMBATS && l > 0 && --l == 0) reward(p, o); if (o.when == W_EVERY_COMBATS && --l <= 0) { l = (int8_t)o.arg; reward(p, o); } }
      if (when == W_WIN && o.when == W_NEXT_WINS && l > 0) { l--; reward(p, o); } if (when == W_LOSS && o.when == W_NEXT_LOSSES && l > 0) { l--; reward(p, o); }
    } } cur = was;
  }
  int randomItem(const std::vector<int> &L, int fromComp = -1, int fit = -1) { for (int z = 0; z < 80; z++) { int i = L[rng.below((int)L.size())]; const ItemDef &d = S->items[i]; if (fromComp >= 0 && d.comp[0] != fromComp && d.comp[1] != fromComp) continue; if (fit >= 0 && d.fit != fit) continue; return i; } return L[0]; }
  float itemWorth(const Player &p, int it) const { float v = -9; for (int u = 0; u < p.no; u++) v = std::max(v, S->itemR[p.own[u].def][it] * (1 + 0.2f * p.own[u].star)); return v; }
  void reward(Player &p, const AugOp &o) {
    const float *v = o.v; int n = (int)v[1]; int16_t none = -1, &memo = cur >= 0 ? p.memo[cur] : none;
    switch (o.kind) {
      case K_GOLD: p.gold = std::max(0, p.gold + (int)v[0]); break; case K_XP: addXp(p, (int)v[0]); break; case K_ROLL: p.freeRolls += (int)v[0] + (n > 0 ? (int)p.hype / n : 0); break; case K_HP: p.hp = std::max(1, std::min(150, p.hp + (int)v[0])); break;
      case K_COMP: {      // v0 -1 random, -2 a choice, -3 one not given by this augment yet; v2 1 all the same and remembered, 2 the remembered one
        if (v[2] > 0.5f) { if (v[0] < -1.5f && v[2] < 1.5f) { offer(p, OF_COPY); break; } if (memo < 0 || v[2] < 1.5f) memo = (int16_t)rng.below(8); for (int k = 0; k < n; k++) addInv(p, memo); break; }
        for (int k = 0; k < n; k++) { if (v[0] > -2.5f) { giveComp(p, (int)v[0]); continue; } int had = memo < 0 ? 0 : memo, c; do c = rng.below(8); while ((had & 255) != 255 && had >> c & 1); memo = (int16_t)(had | 1 << c); addInv(p, c); } break; }
      // v0 an item, -1 a finished item, -2 an artifact, -3 one that makes gold. The last three are a choice, unless v2 (a component) or v3 (a role) narrows it or v2 is -2 for a random one.
      case K_ITEM: if (v[0] < 0 && v[2] == -1 && v[3] < 0) offer(p, v[0] < -2.5f ? OF_GOLD : v[0] < -1.5f ? OF_ARTIFACT : OF_FULL, n); else for (int k = 0; k < n; k++) addInv(p, v[0] >= 0 ? (int)v[0] : randomItem(v[0] < -1.5f ? S->artifacts : S->fullItems, (int)v[2], (int)v[3])); break;
      case K_EMBLEM: if (v[0] < -1.5f) {      // -2 a class of the remembered champion, -3 any of its traits, -4 a random trait, which is remembered
          std::vector<int> c; for (int e : S->emblems) { int t = S->items[e].trait; if (v[0] < -3.5f) { int m = 0; for (const auto &u : S->units) m += u.cost <= 5 && hasTraitId((int)(&u - &S->units[0]), t); if (m >= 5) c.push_back(e); } else if (memo >= 0 && hasTraitId(memo, t) && (v[0] < -2.5f || S->isClass[t])) c.push_back(e); }
          int e = c.empty() ? S->emblems[rng.below((int)S->emblems.size())] : c[rng.below((int)c.size())]; addInv(p, e); if (v[0] < -3.5f) memo = (int16_t)S->items[e].trait; break; }
        for (int k = 0; k < n; k++) { int it = -1; for (int e : S->emblems) if (S->items[e].trait == (int)v[0]) it = e; addInv(p, it >= 0 ? it : S->emblems[rng.below((int)S->emblems.size())]); } break;
      case K_RADIANT: offer(p, OF_RADIANT, n); break;
      case K_RUNIT: {      // v0 cost (0: remembered unit, -1: by stage, -4: level minus four), v1 star, v2 count, v3 class (-2: remember it, -3: the remembered one, -4: one of each)
        if (v[3] < -3.5f) { for (size_t i = 0; i < S->units.size(); i++) if (S->units[i].cost == (int)v[0]) grant(p, (int)i); break; }
        float cnt = v[2]; if (cnt < 1 && rng.uni() > cnt) break; int m = std::max(1, (int)cnt), d = -1;
        if (v[3] < -2.5f) { grant(p, memo, (int)v[1], m); break; }
        for (int k = 0; k < m; k++) { int cost = v[0] > 0.5f ? (int)v[0] : v[0] < -3 ? p.level - 4 : stage; if (v[3] > -1.5f || d < 0) d = randomUnit(p, cost, v[3] >= 0 ? (int)v[3] : -1); grant(p, d, (int)v[1]); }
        memo = (int16_t)d; break; }
      case K_UNIT: grant(p, (int)v[0], std::max(1, (int)v[1]), std::max(1, (int)v[2])); break; case K_TUNIT: traitUnit(p, (int)v[0], n); break;
      case K_DUP: for (int k = 0; k < n; k++) { int b = -1; float bs = -1; for (int i = 0; i < p.no; i++) { const Own &w = p.own[i]; if (S->units[w.def].cost > (int)v[0] || w.star > 1) continue; float q = S->units[w.def].cost + (copies(p, w.def, 1) == 2 ? 10.f : copies(p, w.def, 1) == 1 && copies(p, w.def, 2) ? 3.f : 0.f); if (q > bs) { bs = q; b = w.def; } } if (b >= 0) grant(p, b); else p.gold += (int)v[0]; } break;
      case K_PACK: { int g = (int)v[0];
        if (n) { int t = -1; for (int z = 0; z < 60; z++) { int c = rng.below((int)S->traits.size()), m = 0; for (const auto &u : S->units) m += u.cost <= std::min(5, stage + 1) && hasTraitId((int)(&u - &S->units[0]), c); if (m >= 4) { t = c; break; } } while (t >= 0 && g > 0) { int d = randomUnit(p, std::min(g, std::min(5, stage + 1)), -1, t); if (d < 0) break; grant(p, d); g -= S->units[d].cost; } if (t >= 0) { p.gold += g; break; } }      // all from one trait; what no champion fits is paid in gold
        while (g > 0) { int c = std::min(g, 1 + rng.below(std::min(5, stage + 1))); grant(p, randomUnit(p, c)); g -= c; } break; }
      case K_AUGMENT: takeAug(p, pickAug(p, (int)v[0], true)); break; case K_TEAMSIZE: p.teamPlus += (int)v[0]; break; case K_CAP: p.cap += (int)v[0]; break; case K_NOINTEREST: p.noInterest = 1; break; case K_XPBONUS: p.xpBonus += (int)v[0]; break; case K_XPCOST: p.xpCost -= (int)v[0]; break;
      case K_FREEROLL: p.freeChance = v[0]; break; case K_STREAK: p.streak = (int)v[0]; break; case K_HPINT: p.hpPerInterest += v[0]; break; case K_DLOSS: p.doubleLoss = 1; break; case K_FSTREAK: p.fastStreak = 1; break; case K_NEXTTIER: p.nextTier = (int)v[0]; break;
      case K_RULE: startRule(p, o); break; case K_REMOVER: if (p.removers >= 90 && v[0] < 90) p.reforgers += (int)v[0]; else p.removers += (int)v[0]; break;      // a golden remover turns later ones into reforgers
      case K_BANK: if (cur >= 0) p.gold += (int)(v[0] * p.tally[cur] + 0.01f); break; case K_REFORGER: p.reforgers += (int)v[0]; break; case K_TABLE: for (int k = 0; k < std::max(1, n); k++) { if (v[0] < 0) grayOrb(p); else { giveRow(p, (int)v[0], 0); if (!S->tables[(int)v[0]].id.compare(0, 4, "ORB_")) orbLuck(p); } } break; default: break;       // combat effects are read when a team is built
    }
  }
  int orbDepth = 0;        // orbs dropped by orbs
  void grayOrb(Player &p) { giveRow(p, S->tab[stage <= 2 ? 11 : 12], 0); orbLuck(p); }
  void orbLuck(Player &p) {      // Bonus Gifts: an opened orb may drop a gray one, more often from monsters; a fourth miss in a row cannot happen
    const AugOp *o = rule(p, R_BONUSORB); if (!o || orbDepth >= 4) return; bool mob = !pvp() && !orbDepth; if (rng.uni() >= o->v[mob ? 1 : 2] && !(mob && ++p.orbMiss > 3)) return; p.orbMiss = 0; orbDepth++; grayOrb(p); orbDepth--;
  }
  int remake(int q, int def = -1) {      // another item of the same kind, as a reforger does
    int k = S->items[q].kind; if (k == IK_COMP) return (q + 1 + rng.below(7)) % 8; const auto &L = k == IK_FULL ? S->fullItems : k == IK_RADIANT ? S->radiants : k == IK_ARTIFACT ? S->artifacts : S->emblems;
    for (int z = 0; z < 12; z++) { int c = L[rng.below((int)L.size())]; if (c != q && S->items[c].proc != P_THIEF && !(k == IK_EMBLEM && def >= 0 && hasTraitId(def, S->items[c].trait))) return c; } return q;
  }
  void loot(Player &p, float worth) {                    // a mixed bag of roughly this much gold value
    while (worth >= 1) { int k = rng.below(6); if (k == 0 && worth >= 6) { giveComp(p); worth -= 6; } else if (k == 1 && worth >= 13) { offer(p, OF_FULL); worth -= 13; } else if (k == 2 && worth >= 4) { p.freeRolls += 2; worth -= 4; } else if (k == 3 && worth >= 4) { addXp(p, 4); worth -= 4; } else if (k == 4 && worth >= 3) { int c = std::min(5, std::min((int)worth, 1 + stage)); grant(p, randomUnit(p, c)); worth -= c; } else { int g = std::min((int)worth, 4); p.gold += g; worth -= g; } }
  }
  void dice(Player &p, int n) { giveRow(p, S->tab[n == 1 ? 3 : 2], 0); if (rng.below(6) == 0) p.permHP += n == 1 ? 20 : 40; }
  void newCheat(Player &p) { static const int kind[3] = {A_ROLL, A_BUY0, A_XP}; int k = rng.below(3); p.cheatKind = kind[k]; p.cheatNeed = k == 0 ? 3 + rng.below(3) : k == 1 ? 4 + rng.below(3) : 2 + rng.below(3); p.cheatCount = 0; }
  void startRule(Player &p, const AugOp &o) {
    switch ((int)o.v[0]) {
      case R_THREESTAR1: p.three1 = 1; break; case R_EGG: p.egg = (int)o.v[1]; break; case R_NO3STAR: p.no3 = 1; break; case R_AIMHIGH: p.aim = (int)o.v[1]; break; case R_LADDER: p.ladder = (int)o.v[1]; break; case R_SOLO: p.solo = (int)o.v[1]; break;
      case R_TIMESKIP: p.skip = (int)o.v[1]; p.skipXp = (int)o.v[2]; clearShop(p); break; case R_STATCONS: for (int k = 0; k < (int)o.v[1]; k++) p.boost[rng.below(6)]++; break; case R_UNLOCK: if (int l = S->lockOf[(int)o.v[1]] + 1) p.open |= 1ull << (l - 1); break;
      case R_SHROOMS: { int big = 0, kinds[2] = {0, 0}, m = (int)o.v[1]; for (int k = 0; k < m; k++) { int c = rng.below(3); if (m - k <= (int)o.v[2] - kinds[1]) c = rng.below(2); kinds[c < 2]++; int x = big < 2 && rng.uni() < o.v[3] ? 2 : 1; big += x == 2; if (c == 0) p.freeRolls += x; else if (c == 1) addXp(p, 2 * x); else p.hp = std::min(150, p.hp + 3 * x); } break; } case R_CHEAT: p.cheatPay = (int)o.v[1]; newCheat(p); break; case R_PYRAMID: p.pyramid = 1; break;
      case R_DICE: dice(p, (int)o.v[1]); break; case R_CHAOS: giveRow(p, S->tab[4], 0); break;
      case R_REFORGE: for (int i = 0; i < p.no; i++) for (auto &q : p.own[i].it) if (q >= 0) q = (int16_t)remake(q, p.own[i].def); for (int i = 0; i < p.ni; i++) p.inv[i] = (int16_t)remake(p.inv[i]); break;
      case R_RECOMB: for (int i = 0; i < p.no; i++) if (p.own[i].board) { int c = std::min(5, S->units[p.own[i].def].cost + 1), d = randomUnit(p, c); if (d >= 0) { pool[p.own[i].def] += gold3(p.own[i].star); pool[d] -= gold3(p.own[i].star); p.own[i].def = (int16_t)d; } } break;
      case R_DUMMYSELF: { float h = 0; while (p.no > 0) { const Own &w = p.own[0]; static const float m[4] = {1, 1.8f, 3.24f, 4.68f}; h += S->units[w.def].hp * m[w.star - 1]; drop(p, 0, false); } p.dummyHp = (int)(1500 + o.v[1] * h); break; }
      default: break;
    }
  }

  // ------------------------------------------------------------- unlock quests
  bool inTraits(const Own &o, int a, int b, int c) const { int t[10]; Placed q{o.def, o.star, 0, {o.it[0], o.it[1], o.it[2]}, isCollab(o.def)}; int k = Combat::traitsOf(*S, q, t); for (int i = 0; i < k; i++) if (t[i] == a || t[i] == b || (c > 0 && t[i] == c)) return true; return false; }
  bool fields(const Player &p, int def) const { for (int i = 0; i < p.no; i++) if (p.own[i].board && p.own[i].def == def) return true; return false; }
  int traitNow(const Player &p, int t) const { int cnt[MAX_TRAITS]; countTraits(p, nullptr, cnt); return Combat::tierOf(S->traits[t], cnt[t]); }
  float progress(const Player &p, const Lock &k) const {
    int have = 0;
    switch (k.kind) {
      case 0: case 1: for (int i = 0; i < p.no; i++) { if (!p.own[i].board || !inTraits(p.own[i], k.a, k.b, k.c)) continue; bool dup = false; int best = p.own[i].star; for (int j = 0; j < p.no; j++) if (j != i && p.own[j].board && p.own[j].def == p.own[i].def) { dup |= j < i; best = std::max(best, (int)p.own[j].star); } if (!dup) have += k.kind ? best : 1; } break;
      case 3: have = p.gold; break; case 4: for (int i = 0; i < p.no; i++) have |= p.own[i].def == k.a && p.own[i].star >= 2 && p.own[i].it[0] >= 0; break; case 5: return p.level >= k.level; case 6: for (int i = 0; i < p.no; i++) have |= (p.own[i].def == k.a || p.own[i].def == k.b) && p.own[i].star >= 2; break;
      case 7: for (int i = 0; i < p.no; i++) if (p.own[i].board && inTraits(p.own[i], k.a, k.b, k.c)) have = std::max(have, (p.own[i].it[0] >= 0) + (p.own[i].it[1] >= 0) + (p.own[i].it[2] >= 0)); break;
      case 8: have = stage < 2 || (stage == 2 && round <= 4) ? p.totalRolls : 0; break; case 9: have = (int)p.hype; break; case 10: case 2: case 12: case 13: case 14: have = p.cnt[k.b]; break; case 15: have = (int)p.blingAll; break; case 16: return p.level >= k.level ? 0.5f * p.sawWin4 + 0.5f * p.sawLoss3 : 0;
      case 17: { int cnt[MAX_TRAITS]; countTraits(p, nullptr, cnt); for (size_t t = 0; t < S->traits.size(); t++) have += (S->traits[t].tiers[0].need > 1 || S->traits[t].tiers.size() > 1) && Combat::tierOf(S->traits[t], cnt[t]) >= 0; break; }
      case 18: { if (traitNow(p, k.a) < 0) return 0; int m = 0; for (int i = 0; i < p.no; i++) if (p.own[i].board) m |= 1 << std::min(5, S->units[p.own[i].def].cost); have = __builtin_popcount(m); break; }
      case 19: return 0.5f * std::min(1.f, p.cnt[k.b] / (float)k.need) + 0.5f * std::min(1.f, p.instruments / (float)std::max(1, k.c));
      case 20: for (int i = 0; i < p.no; i++) if (p.own[i].board && (S->units[p.own[i].def].role == CASTER || S->units[p.own[i].def].role == MARKSMAN)) for (int16_t q : p.own[i].it) if (q >= 0) have |= S->items[q].comp[0] == k.a || S->items[q].comp[1] == k.a || q == k.a; break;
      case 21: case 22: case 23: case 24: case 26: have = p.cnt[k.b]; break; case 25: { int f = 0; for (int i = 0; i < p.no; i++) f += p.own[i].board && (S->units[p.own[i].def].role == TANK || S->units[p.own[i].def].range < 3); have = f <= 3 || p.cnt[10]; break; }
    }
    return std::min(1.f, have / (float)std::max(1, k.need));
  }
  void unlocks(Player &p) { for (size_t l = 0; l < S->locks.size(); l++) if (!(p.open >> l & 1) && p.level >= S->locks[l].level && !rival(p, S->locks[l].unit) && progress(p, S->locks[l]) >= 1) p.open |= 1ull << l; }
  // Only one of the two Akalis can be unlocked.
  bool rival(const Player &p, int unit) const { int sc = S->units[unit].script; if (sc != AKALI_KDA && sc != AKALI_TD) return false; return !locked(p, S->unitOf(sc == AKALI_KDA ? AKALI_TD : AKALI_KDA)); }

  // ------------------------------------------------------------- legality and actions
  int cands(const Player &p, Cand *o) const {            // items that can be put on a unit now, best first
    int c = 0, first[16]; for (int &q : first) q = -1; int second[16]; for (int &q : second) q = -1; float key[80]; Cand tmp[80];
    for (int i = 0; i < p.ni; i++) { int k = p.inv[i]; if (k < S->nComp) { if (first[k] < 0) first[k] = i; else if (second[k] < 0) second[k] = i; } else { bool dup = false; for (int z = 0; z < c; z++) dup |= tmp[z].item == k; if (!dup && c < 78) tmp[c++] = {k, (int16_t)i, -1}; } }
    for (int a = 0; a < S->nComp; a++) if (first[a] >= 0) for (int b = a; b < S->nComp; b++) { int j = a == b ? second[a] : first[b]; if (j < 0) continue; int it = S->craft[a][b]; if (it >= 0 && c < 80) tmp[c++] = {it, (int16_t)first[a], (int16_t)j}; }
    for (int z = 0; z < c; z++) { float v = -9; int kd = S->items[tmp[z].item].kind; for (int i = 0; i < p.no; i++) if (p.own[i].board && p.own[i].it[2] < 0) v = std::max(v, S->itemR[p.own[i].def][tmp[z].item] * (1 + 0.15f * p.own[i].star)); key[z] = kd == IK_CROWN ? 9 : kd == IK_EMBLEM ? 1.2f : v; }
    for (int a = 0; a < c && a < NCAND; a++) { int m = a; for (int b = a + 1; b < c; b++) if (key[b] > key[m] + 1e-6f || (key[b] > key[m] - 1e-6f && tmp[b].item < tmp[m].item)) m = b; std::swap(key[a], key[m]); std::swap(tmp[a], tmp[m]); o[a] = tmp[a]; }
    return std::min(c, NCAND);
  }
  bool canHold(const Own &o, int it) const { if (o.it[2] >= 0) return false; if (o.it[0] >= 0 && (S->items[it].proc == P_THIEF || S->items[o.it[0]].proc == P_THIEF)) return false; for (int16_t q : o.it) if (q == it && S->items[it].kind >= IK_EMBLEM && S->items[it].kind != IK_RADIANT) return false; if (S->items[it].trait >= 0) { const auto &t = S->units[o.def].traits; if (std::find(t.begin(), t.end(), S->items[it].trait) != t.end()) return false; } return true; }
  void maskOf(int s, uint8_t *m, bool wide = false) const {      // wide: what would be allowed without the saving rule
    std::memset(m, 0, N_ACT); const Player &p = P[s]; if (!p.alive || p.ended) return;
    if (p.phase == PH_AUG) { for (int i = 0; i < NAUG; i++) { m[A_AUG0 + i] = 1; m[A_AUGR0 + i] = (p.offerRolled >> (2 * i) & 3) < (event == EV_SCOUT ? 2 : 1); } return; }
    if (p.phase == PH_PICK) { for (int i = 0; i < p.np; i++) m[A_PICK0 + i] = 1; return; }
    if (p.phase == PH_CAR) { bool any = false; for (int i = 0; i < NCAR; i++) any |= (m[A_CAR0 + i] = p.bot || !p.barred(carUnit[i])); if (!any) for (int i = 0; i < NCAR; i++) m[A_CAR0 + i] = 1; return; }
    if (p.phase == PH_GIVE && p.tool) { bool any = false; for (int i = 0; i < p.no; i++) any |= (m[A_UNIT0 + i] = p.own[i].it[0] >= 0); if (!any) m[A_END] = 1; return; }
    if (p.phase == PH_GIVE) { bool any = false; for (int i = 0; i < p.no; i++) any |= (m[A_UNIT0 + i] = canHold(p.own[i], p.hold)); if (!any) m[A_END] = 1; bool due = false; for (int i = 0; i < p.no; i++) due |= m[A_UNIT0 + i] && listed(p, p.own[i].def, p.hold); if (due) for (int i = 0; i < p.no; i++) m[A_UNIT0 + i] &= listed(p, p.own[i].def, p.hold); else if (guided(p) && pivot(p)) { bool own = false; for (int i = 0; i < p.no; i++) own |= m[A_UNIT0 + i] && p.wants(p.own[i].def); if (own) for (int i = 0; i < p.no; i++) m[A_UNIT0 + i] &= p.wants(p.own[i].def); } return; }      // the comp's item goes to the comp's holder, others to its champions
    if (p.phase == PH_MOVE) { bool any = false; for (int i = 0; i < p.no; i++) any |= (m[A_UNIT0 + i] = p.own[i].board); if (!any) m[A_END] = 1; return; }
    if (p.phase == PH_HEX) { int8_t at[MAX_OWN]; cellsOf(p, at); for (int c = 0; c < NHEX; c++) m[A_HEX0 + c] = c != at[p.mover]; return; }
    m[A_END] = 1; if (p.acts >= MAX_ACTS) return;
    m[A_ROLL] = (p.gold >= 2 || p.freeRolls > 0) && !p.skip; m[A_XP] = p.gold >= p.xpCost && p.level < S->R.maxLevel && (p.bot || !holding(p));
    for (int i = 0; i < SHOP; i++) { int d = p.shop[i]; m[A_BUY0 + i] = d >= 0 && (p.bot || !p.barred(d)) && p.gold >= S->units[d].cost && (p.no < std::min(MAX_OWN - 1, 9 + slots(p)) || copies(p, d, 1) >= 2); }
    if (p.no > 1) for (int i = 0; i < p.no; i++) m[A_UNIT0 + i] = !(p.noSell && p.own[i].board) && !(p.own[i].fresh && p.no < 9 + slots(p));      // a champion just bought is only sold again when space runs out
    if (p.ni > 0) { Cand c[NCAND]; int k = cands(p, c); for (int i = 0; i < k; i++) { bool any = S->items[c[i].item].kind == IK_CROWN; for (int j = 0; j < p.no && !any; j++) any = canHold(p.own[j], c[i].item); m[A_ITEM0 + i] = any; }
      if (p.meta >= 0) { bool due[NCAND] = {false}, some = false; for (int i = 0; i < k; i++) for (int j = 0; j < p.no; j++) if (m[A_ITEM0 + i] && canHold(p.own[j], c[i].item) && listed(p, p.own[j].def, c[i].item)) due[i] = some = true; if (some) for (int i = 0; i < k; i++) m[A_ITEM0 + i] &= due[i]; } }
    for (int i = 0; i < NFORM; i++) m[A_FORM0 + i] = i != p.form && !p.formed;
    if (p.moves < MAX_MOVES) for (int i = 0; i < p.no; i++) if (p.own[i].board) m[A_MOVE] = 1;
    if (int db = p.mixed ? 0 : decibels(p)) for (int i = 0; i < NMIX; i++) { bool same = mixOf(db, i) == mixOf(db, p.mix); for (int j = 0; j < i; j++) same |= mixOf(db, i) == mixOf(db, j); m[A_PICK0 + i] = !same; }      // once a round; settings that come to the same split are shown once
    { bool worn = false; for (int i = 0; i < p.no; i++) worn |= p.own[i].it[0] >= 0; m[A_REMOVE] = p.removers > 0 && worn && p.ni + 3 <= MAX_INV; m[A_REFORGE] = p.reforgers > 0 && worn; bool any = false; for (int d : p.shop) any |= d >= 0; m[A_LOCK] = any && !p.shopLock; }
    if (p.saver && !wide && !p.bot && stage >= 2 && stage < 4 && p.hp > 35) {      // no rolling below 54 gold, experience only at set rounds, no stray buys that drop an interest step
      if (p.gold < 54 && !p.freeRolls) m[A_ROLL] = 0; if (p.gold < 54 && round != 1 && round != 5) m[A_XP] = 0;
      if (p.gold >= 10 && !guided(p)) for (int i = 0; i < SHOP; i++) if (m[A_BUY0 + i] && (p.gold - S->units[p.shop[i]].cost) / 10 < p.gold / 10 && !copies(p, p.shop[i], 1)) m[A_BUY0 + i] = 0;
    }
    if (guided(p) && stage >= 2) {
      bool other = false; for (int i = 0; i < p.no; i++) other |= m[A_UNIT0 + i] && !p.wants(p.own[i].def); for (int i = 0; i < p.no; i++) if (p.wants(p.own[i].def) && (other || p.no < 9 + slots(p))) m[A_UNIT0 + i] = 0;
      bool now = false; for (int i = 0; i < SHOP; i++) now |= m[A_BUY0 + i] && due(p, p.shop[i]); if (now) { for (int i = 0; i < SHOP; i++) m[A_BUY0 + i] &= due(p, p.shop[i]); m[A_END] = m[A_ROLL] = m[A_XP] = 0; }
      else if (stage >= 3 && holding(p) && m[A_ROLL] && p.gold >= (p.hp < 45 ? 20 : 52)) m[A_END] = 0;      // a reroll comp spends what it has above 50 on the shop until its carry has three stars
    }
  }
  bool legal(int s, int a) const { uint8_t m[N_ACT]; maskOf(s, m); return m[a]; }
  void takeFrom(Player &p, int a, int b) { if (b > a) std::swap(a, b); p.inv[a] = p.inv[--p.ni]; if (b >= 0) p.inv[b] = p.inv[--p.ni]; }
  void putItem(Player &p, int unit, const Cand &c) { takeFrom(p, c.a, c.b); if (unit < 0) addInv(p, c.item); else for (auto &q : p.own[unit].it) if (q < 0) { q = (int16_t)c.item; break; } if (c.b >= 0) if (const AugOp *r = rule(p, R_CRAFTROLL)) p.freeRolls += (int)r->v[1]; }

  void useTool(Player &p, Own &o) {          // a remover returns the items; a reforger turns each into another of its kind
    for (int16_t &q : o.it) if (q >= 0) { if (p.tool == 1) { addInv(p, q); q = -1; } else q = (int16_t)remake(q, o.def); }
    if (p.tool == 1) p.removers -= p.removers < 90; else p.reforgers--;
  }
  bool hasTraitId(int def, int t) const { const auto &v = S->units[def].traits; return std::find(v.begin(), v.end(), t) != v.end(); }

  // Applies one action. Returns true when the whole table has finished.
  bool act(int s, int a) {
    Player &p = P[s]; if (!legal(s, a)) { uint8_t m[N_ACT]; maskOf(s, m); a = A_END; if (!m[A_END]) for (int i = 0; i < N_ACT; i++) if (m[i]) { a = i; break; } }
    p.acts++; if (a != A_END) p.rew -= p.phase == PH_PLAN && a >= A_BUY0 && a < A_ITEM0 ? 0.0015f : 0.0003f;      // a small price on buying and selling keeps turns purposeful
    if (p.cheatNeed > 0 && (a == p.cheatKind || (p.cheatKind == A_BUY0 && a >= A_BUY0 && a < A_UNIT0)) && ++p.cheatCount >= p.cheatNeed) { loot(p, (float)p.cheatPay); p.cheatNeed = 0; }
    if (p.phase == PH_AUG) { if (a >= A_AUGR0) { int i = a - A_AUGR0, t = S->augs[p.offer[i]].tier; p.offerRolled += 1 << (2 * i); p.offer[i] = (int16_t)pickAug(p, t); } else { int k = p.offer[a - A_AUG0]; p.phase = PH_PLAN; for (auto &o : p.offer) o = -1; takeAug(p, k); arrange(p); openOffer(p); } return false; }
    if (p.phase == PH_PICK) { takeOffer(p, a - A_PICK0); openOffer(p); return false; }
    if (p.phase == PH_CAR) { carPick[s] = (int8_t)(a - A_CAR0); p.ended = true; }
    else if (p.phase == PH_GIVE && p.tool) { if (a >= A_UNIT0 && a < A_ITEM0) useTool(p, p.own[a - A_UNIT0]); p.tool = 0; p.phase = PH_PLAN; arrange(p); }
    else if (p.phase == PH_GIVE) { Cand c[NCAND]; int k = cands(p, c), z = -1; for (int i = 0; i < k; i++) if (c[i].item == p.hold) z = i; if (a >= A_UNIT0 && a < A_ITEM0 && z >= 0) putItem(p, a - A_UNIT0, c[z]); p.phase = PH_PLAN; p.hold = -1; arrange(p); }
    else if (p.phase == PH_MOVE) { if (a >= A_UNIT0 && a < A_ITEM0) { p.mover = (int8_t)(a - A_UNIT0); p.phase = PH_HEX; } else p.phase = PH_PLAN; }
    else if (p.phase == PH_HEX) { moveTo(p, p.mover, a - A_HEX0); p.moves++; p.phase = PH_PLAN; }
    else if (a == A_END) p.ended = true;
    else if (a == A_ROLL) { p.shopLock = 0; bool free = p.freeRolls > 0; if (free) p.freeRolls--; else { p.gold -= 2; p.pop += 2; } p.pop += free; p.rolls++; p.totalRolls++; if (p.freeChance > 0 && rng.uni() < p.freeChance) p.freeRolls++; rollShop(p); if (stage == 2 && round <= 4) unlocks(p); if (p.pop >= 20 && owns(p, SERAPHINE)) { p.pop -= 20; grant(p, randomUnit(p, std::min(4, std::max(1, p.level - 4)))); } }
    else if (a == A_XP) { p.gold -= p.xpCost; addXp(p, 4 + p.xpBonus); }
    else if (a < A_UNIT0) {
      int16_t &d = p.shop[a - A_BUY0]; int def = d; p.gold -= S->units[def].cost; d = -1; p.bought++;
      if (p.three1 && S->units[def].cost == 1) { p.three1 = 0; pool[def] -= 8; gain(p, def, 3); } else { gain(p, def); if (p.no && p.own[p.no - 1].def == def && p.own[p.no - 1].star == 1) p.own[p.no - 1].fresh = 1; }
      if (p.aim > 0 && S->units[def].cost >= 5 && S->lockOf[def] >= 0 && p.aimed != def + 1) if (const AugOp *r = rule(p, R_AIMHIGH)) { p.aim--; p.aimed = (int16_t)(def + 1); p.gold += (int)r->v[2]; addInv(p, S->ideal[def][0]); }
    } else if (a < A_ITEM0) drop(p, a - A_UNIT0, true);
    else if (a < A_AUG0) { Cand c[NCAND]; cands(p, c); const Cand &k = c[a - A_ITEM0]; if (S->items[k.item].kind == IK_CROWN) putItem(p, -1, k); else { p.hold = k.item; p.phase = PH_GIVE; } }
    else if (a == A_MOVE) p.phase = PH_MOVE;
    else if (a == A_LOCK) p.shopLock = 1; else if (a >= A_PICK0) { p.mix = (int8_t)(a - A_PICK0); p.mixed = 1; } else if (a > A_LOCK) { p.tool = (int8_t)(a - A_LOCK); p.phase = PH_GIVE; }
    else { setForm(p, a - A_FORM0); p.formed = 1; }      // one change a round, or self-play wastes its turns shuffling
    if (a >= A_XP && a < A_ITEM0 && p.phase == PH_PLAN) arrange(p);
    if (!p.ended) openOffer(p);
    for (const Player &q : P) if (q.alive && !q.ended) return false;
    return true;
  }
  bool owns(const Player &p, int script) const { int d = S->unitOf(script); for (int i = 0; i < p.no; i++) if (p.own[i].def == d) return true; return false; }

  // ------------------------------------------------------------- board
  void countTraits(const Player &p, const bool *on, int *cnt) const {
    for (size_t t = 0; t < S->traits.size(); t++) cnt[t] = 0;
    for (int i = 0; i < p.no; i++) {
      if (on ? !on[i] : !p.own[i].board) continue; const Own &o = p.own[i]; bool dup = false; for (int j = 0; j < i; j++) dup |= (on ? on[j] : (bool)p.own[j].board) && p.own[j].def == o.def;
      if (!dup) for (int t : S->units[o.def].traits) cnt[t] += S->traits[t].byStars ? o.star : 1;
      if (!dup && isCollab(o.def)) { int t = S->traitOf[TS_COLLAB]; const auto &v = S->units[o.def].traits; if (t >= 0 && std::find(v.begin(), v.end(), t) == v.end()) cnt[t]++; }
      for (int16_t q : o.it) if (q >= 0 && S->items[q].trait >= 0) { int t = S->items[q].trait; const auto &v = S->units[o.def].traits; if (std::find(v.begin(), v.end(), t) == v.end()) cnt[t] += S->traits[t].byStars ? o.star : 1; }
    }
  }
  float boardStrength(const Player &p, const bool *on, int *cnt) const {
    float v = 0; countTraits(p, on, cnt);
    for (int i = 0; i < p.no; i++) { if (!on[i]) continue; const Own &o = p.own[i]; v += S->unitR[o.def][o.star - 1]; for (int16_t q : o.it) if (q >= 0) v += S->itemR[o.def][q] * (1 + 0.5f * (o.star - 1)); for (int j = 0; j < i; j++) if (on[j] && p.own[j].def == o.def) { v -= 0.3f; break; } }
    for (size_t t = 0; t < S->traits.size(); t++) if (cnt[t]) { int k = Combat::tierOf(S->traits[t], cnt[t]); if (k >= 0) v += S->traitR[t][k]; }
    return v;
  }
  void arrange(Player &p) {        // strongest legal lineup, leaning toward the trait this player aims for
    bool on[MAX_OWN] = {false}; int idx[MAX_OWN], cnt[MAX_TRAITS]; for (int i = 0; i < p.no; i++) idx[i] = i;
    auto rate = [&](int i) { const Own &o = p.own[i]; float v = S->unitR[o.def][o.star - 1]; for (int16_t q : o.it) if (q >= 0) v += 0.8f; if (fits(p, o.def)) v += p.meta >= 0 ? (guided(p) ? (!pivot(p) ? 0.15f : S->metas[p.meta].hold ? 0.5f : 1.f) : 0.6f) : 0.3f; return v; };
    auto value = [&]() { float v = boardStrength(p, on, cnt); if (p.goal < 0) return v; if (p.meta < 0) return v + 0.3f * std::min(cnt[p.goal], S->goalNeed[p.goal]); uint64_t w[2] = {0, 0}; for (int i = 0; i < p.no; i++) if (on[i] && p.wants(p.own[i].def)) w[p.own[i].def >> 6] |= 1ull << (p.own[i].def & 63); return v + 0.6f * (__builtin_popcountll(w[0]) + __builtin_popcountll(w[1])); };
    std::sort(idx, idx + p.no, [&](int a, int b) { float x = rate(a), y = rate(b); return x != y ? x > y : a < b; });
    bool early = stage < 4 || (stage == 4 && round < 6); auto barred = [&](int i) { return early && p.star5 >= 0 && p.own[i].def == p.star5; };      // the gifted five-cost waits for 4-6
    int m = std::min(p.no, std::min(slots(p), MAX_SIDE - 3)), used = 0; for (int i = 0; i < p.no && used < m; i++) { int w = S->units[p.own[idx[i]].def].script == BARON ? 2 : 1; if (used + w > m || barred(idx[i])) continue; on[idx[i]] = true; used += w; }
    float best = value();
    if (p.no > m) for (int pass = 0; pass < 2; pass++) {
      bool any = false;
      for (int i = 0; i < p.no; i++) if (on[i] && S->units[p.own[i].def].script != BARON) for (int j = 0; j < p.no; j++) if (!on[j] && !barred(j) && S->units[p.own[j].def].script != BARON) { on[i] = false; on[j] = true; float v = value(); if (v > best + 1e-4f) { best = v; any = true; break; } on[i] = true; on[j] = false; }
      if (!any) break;
    }
    for (int i = 0; i < p.no; i++) { p.own[i].board = on[i]; if (!on[i]) p.own[i].cell = -1; } p.strength = boardStrength(p, on, cnt);
  }
  void autoItems(Player &p, int keep) {                  // used for scripted players, and as a backstop when items pile up
    while (p.ni > keep) {
      Cand c[NCAND]; int k = cands(p, c), bu = -1, bi = -1; float best = -1e9f;
      for (int z = 0; z < k; z++) { if (S->items[c[z].item].kind == IK_CROWN) { bi = z; bu = -1; best = 1e9f; break; } for (int u = 0; u < p.no; u++) { const Own &o = p.own[u]; if (!o.board || !canHold(o, c[z].item)) continue; int have = (o.it[0] >= 0) + (o.it[1] >= 0); float v = (S->items[c[z].item].kind == IK_EMBLEM ? 0.8f : S->itemR[o.def][c[z].item]) * (1 + S->unitR[o.def][o.star - 1] * 0.3f + 0.4f * have); if (v > best) { best = v; bu = u; bi = z; } } }
      if (bi < 0) break; putItem(p, bu, c[bi]);
    }
  }
  // Six ways to set up a board. 0/1 carry in the left/right corner, 2 carry in the centre, 3 spread out, 4 everyone forward, 5 tight box around the carry.
  // fix: a hex chosen by the player for each champion, or -1. It still uses up its formation spot, so moving one champion leaves the others where they are.
  static void place(const SetData &S, Team &t, int form, const int8_t *fix = nullptr) {
    static const int F[7] = {3, 2, 4, 1, 5, 0, 6}, SP[7] = {0, 3, 6, 2, 4, 1, 5}, L[7] = {0, 1, 2, 3, 4, 5, 6}; int nf = 0, nb = 0, nm = 0; bool used[28] = {false}; int ord[MAX_SIDE]; for (int i = 0; i < t.n; i++) ord[i] = i;
    auto worth = [&](int i) { int c = 0; for (int q : t.u[i].items) c += q >= 0; return c * 10 + t.u[i].star * 3 + S.units[t.u[i].def].cost; };
    std::sort(ord, ord + t.n, [&](int a, int b) { int x = worth(a), y = worth(b); return x != y ? x > y : a < b; });
    bool set[MAX_SIDE] = {false}; if (fix) for (int i = 0; i < t.n; i++) if (fix[i] >= 0 && fix[i] < 28 && !used[fix[i]]) { set[i] = used[fix[i]] = true; t.u[i].cell = fix[i]; }
    for (int q = 0; q < t.n; q++) {
      Placed &u = t.u[ord[q]]; const UnitDef &d = S.units[u.def]; int c; bool back = d.range >= 3, tank = d.role == TANK;
      if (back && nb < 7) { int k = nb++; c = form == 2 ? F[k] : form == 3 ? SP[k] : form == 4 ? 7 + F[k] : L[k]; }
      else if (tank && nf < 7) { int k = nf++; static const int C[7] = {1, 0, 2, 3, 4, 5, 6}; c = form == 5 ? (k < 4 ? 14 + C[k] : 21 + C[k - 4]) : form == 3 ? 21 + SP[k] : form <= 1 ? 21 + (k < 5 ? F[k] : F[k]) : 21 + F[k]; }
      else if (nm < 7) { int k = nm++; c = form == 5 ? 7 + L[k] : form == 3 ? 14 + SP[k] : 14 + F[k]; } else c = 27;
      if (set[ord[q]]) continue; if (form == 1) c = c / 7 * 7 + 6 - c % 7; for (int z = 0; used[c] && z < 28; z++) c = (c + 1) % 28; used[c] = true; u.cell = c;
    }
  }
  float steps(const Player &p, int i, const AugOp &o) const {      // how far a growing bonus has come
    switch ((int)o.v[3]) { case TL_LEVEL: return p.level; case TL_BLING: return p.streak < 0 ? 0 : std::floor(p.blingAll / std::max(1, o.arg));      // only on the A-side
      case TL_ITEMS: { int k = 0; for (int u = 0; u < p.no; u++) if (p.own[u].board && p.own[u].def == p.memo[i]) k = std::max(k, (p.own[u].it[0] >= 0) + (p.own[u].it[1] >= 0) + (p.own[u].it[2] >= 0)); return k; } default: break; }
    return std::floor(p.tally[i] / std::max(1, o.arg) + 1e-3f);
  }
  // Adds one fight to what each augment counts, and pays out the ones that reach their mark.
  void count(Player &p, const Team &t, const Result &r, int side, int off, const int *cnt) {
    auto held = [&](int q, int it) { int k = 0; for (int z : t.u[q].items) k += Combat::sameItem(*S, z, it); return k; }; auto active = [&](int ts) { int q = S->traitOf[ts]; return q >= 0 && Combat::tierOf(S->traits[q], cnt[q]) >= 0 ? cnt[q] : 0; };
    int was = cur, na = p.na; for (int i = 0; i < na; i++) {
      cur = i; const auto &ops = S->augs[p.augs[i]].ops; float add = 0;
      for (const AugOp &o : ops) {
        bool seen = true; switch (o.when) { case W_PHYS: add = r.phys[side]; break; case W_ATTACKS: case W_TAKEN: case W_MANA: case W_SWIFTATK: for (int q = 0; q < t.n; q++) { int z = off + q; if (o.when == W_SWIFTATK && !hasWith(t.u[q], S->traitOf[TS_SWIFT])) continue; add += o.when == W_TAKEN ? r.taken[z] : o.when == W_MANA ? r.spent[z] : (float)r.attacks[z]; } break; default: seen = false; } if (seen) break;
        if (o.kind != K_TALLY) continue;
        switch ((int)o.v[3]) { case TL_COMBATS: add = 1; break; case TL_EXECUTES: add = (float)r.executes[side]; break; case TL_GIFTS: add = active(TS_IONIC) * r.time / 4; break;
          case TL_TAKEDOWNS: for (int q = 0; q < t.n; q++) if (held(q, (int)o.v[0] - 500)) add += r.takes[off + q]; break; case TL_LIVED: for (int q = 0; q < t.n; q++) if (held(q, (int)o.v[0] - 500)) add += std::floor((r.lived[off + q] + 0.01f) / 10); break;
          case TL_IDOL: add = (float)r.idolTakes[side]; for (int q = 0; q < t.n; q++) if (hasWith(t.u[q], S->traitOf[TS_ROCK])) add += r.takes[off + q]; break; default: break; }
        break;
      }
      float before = p.tally[i]; p.tally[i] += std::max(0.f, add);
      for (const AugOp &o : ops) if (o.when >= W_ATTACKS && before < o.arg && p.tally[i] >= o.arg) reward(p, o);
    }
    cur = was;
  }
  bool hasWith(const Placed &u, int t) const { int o[10], k = Combat::traitsOf(*S, u, o); for (int q = 0; q < k; q++) if (o[q] == t) return true; return false; }      // native or from an emblem
  void setForm(Player &p, int f) { p.form = f; for (int i = 0; i < p.no; i++) p.own[i].cell = -1; }      // a new formation starts clean
  void cellsOf(const Player &p, int8_t *at) const { Team t = teamOf(p); int k = 0; for (int i = 0; i < p.no; i++) at[i] = p.own[i].board && k < t.n ? (int8_t)t.u[k++].cell : (int8_t)-1; }      // where every owned champion stands, -1 on the bench
  void moveTo(Player &p, int i, int c) {      // whoever stands there swaps places; everyone else is held where they are
    int8_t at[MAX_OWN], now[MAX_OWN]; cellsOf(p, at); if (at[i] < 0) return; for (int j = 0; j < p.no; j++) if (j != i && at[j] == c) p.own[j].cell = at[j] = at[i]; p.own[i].cell = at[i] = (int8_t)c;
    bool again = true; for (int z = 0; z <= p.no && again; z++) { again = false; cellsOf(p, now); for (int j = 0; j < p.no; j++) if (now[j] != at[j]) { p.own[j].cell = at[j]; again = true; } }
  }
  // Players the next fight can be against: those met least lately, as the pairing in resolve() prefers.
  bool likely(int s, int o) const { if (o == s || !P[o].alive) return false; int c = repeats(s, o) + repeats(o, s); for (int j = 0; j < SEATS; j++) if (j != s && P[j].alive && repeats(s, j) + repeats(j, s) < c) return false; return true; }
  Team teamOf(const Player &p) const {
    Team t; t.stage = stage; t.level = p.level; t.hp = p.hp; t.gold = p.gold; t.mix = p.mix; t.prism = p.prism; t.neeko = p.neeko; t.viego = p.viego; t.hype = p.hype; t.cook = p.cook; std::copy(p.boost, p.boost + 6, t.boost); t.mundo = p.mundo; t.sideB = p.streak < 0; if (fields(p, S->unitOf(MALZAHAR))) t.instruments = p.instruments; t.dummy = p.dummyHp > 0 ? p.dummyHp + 1150.f * std::max(0, stage - 2) : 0;
    for (int i = 0; i < p.no && t.n < MAX_SIDE - 2; i++) if (p.own[i].board) { Placed &u = t.u[t.n++]; u.def = p.own[i].def; u.star = p.own[i].star; u.collab = isCollab(u.def); for (int k = 0; k < 3; k++) u.items[k] = p.own[i].it[k]; }
    if (p.scroll) { int b = -1; for (int i = 0; i < t.n; i++) { int f = 0; for (int q : t.u[i].items) f += q < 0; if (hasTrait(t.u[i].def, TS_GUFENG) && f >= (p.scroll == 1 ? 2 : 1) && (b < 0 || S->units[t.u[i].def].cost * t.u[i].star > S->units[t.u[b].def].cost * t.u[b].star)) b = i; }      // the scroll takes a slot
      if (b >= 0 && p.scroll == 2) t.u[b].beast = true; if (b >= 0 && p.scroll == 1) for (int &q : t.u[b].items) if (q < 0) { q = S->ideal[t.u[b].def][(stage * 7 + round) % 3]; break; } }
    if (fields(p, S->unitOf(MUNDO))) for (int k = 0; k < 1 + p.mundoRounds / 4; k++) {      // Record Mogul: one contract now and one more every four rounds, on the best carries
      int b = -1, bv = -1; for (int i = 0; i < t.n; i++) { int f = 0; for (int q : t.u[i].items) f += q >= 0; const UnitDef &d = S->units[t.u[i].def]; int v = t.u[i].contract || d.script == MUNDO ? -1 : f * 20 + t.u[i].star * 5 + d.cost + (d.role == TANK ? 0 : 30); if (v > bv) { bv = v; b = i; } } if (b < 0) break; t.u[b].contract = true; }
    int8_t fix[MAX_SIDE]; int k = 0; for (int i = 0; i < p.no && k < t.n; i++) if (p.own[i].board) fix[k++] = p.own[i].cell;
    place(*S, t, p.form, fix);
    if (p.permHP > 0) t.mod(CM_STAT, CO_ALL, S_HP, p.permHP); if (p.permADAP > 0) { t.mod(CM_STAT, CO_ALL, S_AD, p.permADAP); t.mod(CM_STAT, CO_ALL, S_AP, p.permADAP); }
    if (p.solo > 0) { t.mod(CM_STAT, CO_ALL, S_HP, 525); t.mod(CM_STAT, CO_ALL, S_DR, 0.8f); t.mod(CM_STAT, CO_ALL, S_CRIT, 0.1f); t.mod(CM_STAT, CO_ALL, S_AD, 0.5f); t.mod(CM_STAT, CO_ALL, S_AP, 0.5f); t.mod(CM_STAT, CO_ALL, S_AS, 1.5f); t.mod(CM_STAT, CO_ALL, S_AMP, 0.3f); t.mod(CM_STAT, CO_ALL, S_VAMP, 0.2f); }
    for (int i = 0; i < p.na; i++) for (const AugOp &o : S->augs[p.augs[i]].ops) {
      if (o.kind == K_STAT) t.mod(CM_STAT, (int)o.v[0] == CO_SAVED ? (p.memo[i] >= 0 ? 100 + p.memo[i] : CO_SAVED) : (int)o.v[0], o.v[1], o.v[2], o.v[3]);
      else if (o.kind == K_TALLY) { float k = steps(p, i, o); if (k > 0) { if ((int)o.v[0] == CO_IDOL) t.mod(CM_FX, FX_IDOLGROW, o.v[1], o.v[2] * k); else t.mod(CM_STAT, (int)o.v[0], o.v[1], o.v[2] * k); } }
      else if (o.kind == K_GROW) t.mod(CM_GROW, (int)o.v[0], o.v[1], o.v[2], o.v[3]); else if (o.kind == K_FX) t.mod(CM_FX, (int)o.v[0], o.v[1], o.v[2], o.v[3]); else if (o.kind == K_RULE && (int)o.v[0] == R_LUCKY) t.lucky = true; }
    return t;
  }

  // ------------------------------------------------------------- rounds
  bool pvp() const { return stage >= 2 && round != 4 && round != 7; }
  void invested(Player &p) { if (rule(p, R_INVESTED)) p.freeRolls += std::max(0, std::min(80, p.gold) / 10 - 5); }      // every round, the carousel included
  void income(Player &p) {
    int base = stage == 1 ? (round <= 3 ? 2 : 3) : (stage == 2 && round == 1 ? 4 : 5), interest = p.noInterest ? 0 : std::min(p.cap, p.gold / 10);
    invested(p);
    p.gold += base + interest; if (stage > 1) p.gold += S->R.streak[std::min(7, std::abs(p.streak))]; p.permHP += p.hpPerInterest * interest;
    for (int i = 0; i < p.na; i++) for (const AugOp &o : S->augs[p.augs[i]].ops) if (o.kind == K_BANK) { p.tally[i] += interest; break; }
    for (const Lock &k : S->locks) if (k.kind == 12 && fields(p, k.a)) p.cnt[k.b] += interest;
  }
  void roundRules(Player &p) {
    fire(p, W_ROUND); if (round == 1 && stage >= 2) fire(p, W_STAGE); p.rounds++;
    for (int i = 0; i < p.na; i++) for (const AugOp &o : S->augs[p.augs[i]].ops) if (o.kind == K_RULE) switch ((int)o.v[0]) {
      case R_VIRTUE: if (!p.bought) p.freeRolls++; break; case R_CHEAT: if (round == 1) newCheat(p); break; case R_DICE: if (round == 1 && o.v[2] > 1 && p.left[i][0] < (int)o.v[2] - 1) { p.left[i][0]++; dice(p, (int)o.v[1]); } break;
      case R_COOKPOT: for (int u = 0; u < p.no; u++) if (p.own[u].board) { bool pan = false; for (int16_t q : p.own[u].it) pan |= q >= 0 && (S->items[q].comp[0] >= 8 || S->items[q].comp[1] >= 8); if (pan) p.cook += o.v[1]; } break; case R_STATCONS: if (++p.left[i][0] >= 5) { p.left[i][0] = 0; startRule(p, o); } break;
      case R_SLICE: if (!p.left[i][0] && stage >= 2 && (round == 2 || round == 5)) { grant(p, randomUnit(p, std::min(5, stage))); p.left[i][0] = stage >= 5; } break;      // twice a stage, until the first five-cost
      case R_MIXITEMS: for (int k = 0; k < p.ni; k++) { const ItemDef &d = S->items[p.inv[k]]; if (d.kind == IK_COMP) p.inv[k] = (int16_t)rng.below(8); else if (d.kind == IK_FULL) p.inv[k] = (int16_t)randomItem(S->fullItems); else if (d.kind == IK_RADIANT) p.inv[k] = (int16_t)randomItem(S->radiants); else if (d.kind == IK_ARTIFACT) p.inv[k] = (int16_t)randomItem(S->artifacts); else if (d.kind == IK_EMBLEM) p.inv[k] = (int16_t)randomItem(S->emblems); } break;
      case R_MIXBENCH: { int k = 0; for (int u = p.no - 1; u >= 0 && k < 3; u--) if (!p.own[u].board) { k++; int d = randomUnit(p, S->units[p.own[u].def].cost); if (d >= 0) { pool[p.own[u].def] += gold3(p.own[u].star); pool[d] -= gold3(p.own[u].star); p.own[u].def = (int16_t)d; } } break; }
      case R_EXPEDITION: if (p.expedGold >= 0) for (int u = p.no - 1; u >= 0; u--) if (!p.own[u].board) { p.expedGold += S->units[p.own[u].def].cost * gold3(p.own[u].star); drop(p, u, false); if (p.expedGold >= (int)o.v[1]) { p.expedGold = -1; giveRow(p, S->tab[7], 0); } break; } break;
      case R_PYRAMID: { int m = 0; for (const Player &q : P) m += q.alive && q.pyramid; p.gold += m >= alive ? 10 : m; break; } case R_WEIGHT: if (p.weight >= 0) grant(p, p.weight, 1, std::max(1, p.weightN)); break; default: break; }
    if (round == 1 && stage >= 2) { if (event == EV_GOLDSUB) p.gold += evGold; if (event == EV_ROLLSUB) p.freeRolls += 3; if (event == EV_FORGE && stage == 4) offer(p, OF_FULL, 2); if (event == EV_LUCKY && stage == 4) offer(p, OF_RADIANT); } if (event == EV_GIFTS && round == 5 && (stage == 2 || stage == 3)) giveComp(p);
    if (p.egg > 0 && --p.egg <= 0) hatch(p);
    if (p.skip > 0 && --p.skip == 0) addXp(p, p.skipXp);
    p.bought = 0;
  }
  void hatch(Player &p) { p.egg = 0; giveRow(p, S->tab[5], 0); }
  int evGold = 0; const TabRow *lootRow[SEATS] = {nullptr};
  void beginRound() {
    if (round == 1) evGold = 3 + rng.below(8);
    for (Player &p : P) if (p.alive) { bool draft = stage >= 2 && round == 4; if (draft) invested(p); else income(p); if (!draft && !(stage == 1 && round == 2)) addXp(p, 2); roundRules(p); }      // the carousel has no planning phase: no income, no experience
    bool car = stage >= 2 && round == 4; int ak = stage == 2 && round == 1 ? 0 : stage == 3 && round == 2 ? 1 : stage == 4 && round == 2 ? 2 : -1;
    if (car) setCarousel();
    for (int s = 0; s < SEATS; s++) { Player &p = P[s]; if (!p.alive) continue; p.ended = false; p.acts = 0; p.formed = p.mixed = p.moves = 0; if (guided(p) && pivot(p)) for (int c = 0; c < (int)S->units.size(); c++) if (S->units[c].cost >= 3 && S->units[c].role != TANK && !p.wants(c)) p.ban[c >> 6] |= 1ull << (c & 63); for (int i = 0; i < p.no; i++) p.own[i].fresh = 0; p.rolls = 0; p.phase = PH_PLAN; p.hold = -1; carPick[s] = -1; if (car) { p.phase = PH_CAR; continue; } if (!(stage == 1 && round == 2) && !p.shopLock) rollShop(p); p.shopLock = 0; if (ak >= 0) offerAugs(p, ak); arrange(p); openOffer(p); }
  }
  template <class V> const typename V::value_type &byStage(const V &L) {      // a weighted row for this stage, or for the last stage listed
    int at = 0; float tot = 0; for (auto &r : L) if (r.stage <= stage) at = std::max(at, r.stage); for (auto &r : L) if (r.stage == at) tot += r.w;
    float z = rng.uni() * tot; size_t last = 0; for (size_t i = 0; i < L.size(); i++) if (L[i].stage == at) { last = i; if ((z -= L[i].w) < 0) break; } return L[last];
  }
  void setCarousel() {        // nine champions, no two alike where possible. Real ones sometimes have eleven or thirteen, but only nine can be shown.
    const CarRow &c = byStage(S->cars); const CarLoad &l = byStage(S->loads); int it[NCAR + 1], m = 0; auto put = [&](int x) { if (m < NCAR) it[m++] = x; };
    for (int i = 0; i < NCAR; i++) { for (int z = 0; z < 12; z++) { carUnit[i] = (int16_t)randomUnit(P[0], c.cost[i]); if (std::find(carUnit, carUnit + i, carUnit[i]) == carUnit + i) break; } }
    for (int k = 0; k < l.pans; k++) put(8 + rng.below(2)); for (int k = 0; k < l.crowns; k++) put(S->crown); int th = l.theme ? rng.below(8) : -1;
    for (int k = 0; k < l.emblems; k++) { int e = -1; for (int z = 0; z < 40; z++) { e = S->emblems[rng.below((int)S->emblems.size())]; if (th < 0 || S->items[e].comp[0] == th || S->items[e].comp[1] == th) break; } put(e); }
    for (int k = 0; k < l.full; k++) put(randomItem(S->fullItems, th)); if (l.comps < 0) for (int k = 0; k < 8; k++) put(k); else for (int k = 0; k < l.comps; k++) put(rng.below(8)); while (m < NCAR) put(rng.below(8));
    for (int i = NCAR - 1; i > 0; i--) std::swap(it[i], it[rng.below(i + 1)]); for (int i = 0; i < NCAR; i++) carItem[i] = (int16_t)it[i];
  }
  float carWorth(const Player &p, int i) const {      // how much a player wants carousel champion i: the target and pairs, then what the item does on the board
    int d = carUnit[i], it = carItem[i], c1 = copies(p, d, 1); float v = 0.15f * S->units[d].cost + (fits(p, d) ? 0.8f : 0) + (c1 == 2 ? 1.5f : c1 == 1 ? 0.5f : 0) - (!p.bot && p.barred(d) ? 9 : 0), b = 0;
    auto use = [&](int x) { float m = 0; for (int u = 0; u < p.no; u++) if (p.own[u].it[2] < 0) m = std::max(m, S->itemR[p.own[u].def][x] * (1 + 0.15f * p.own[u].star)); return m; }; int kd = S->items[it].kind;
    if (kd == IK_CROWN) b = 3; else if (kd == IK_EMBLEM) b = S->items[it].trait == p.goal ? 2.f : 1.f; else if (kd != IK_COMP) b = use(it); else { b = it >= 8 ? 0.9f : 0.3f; for (int k = 0; k < p.ni; k++) if (p.inv[k] < S->nComp) { int x = S->craft[it][p.inv[k]]; if (x >= 0) b = std::max(b, S->items[x].kind == IK_CROWN ? 3.f : 0.8f * use(x)); } }
    return v + b;
  }
  // Players are let go two at a time, the lowest health first. Whoever finds their choice gone takes the best of what is left for them.
  void carousel() {
    int o[SEATS], grp[SEATS], m = 0; for (int s = 0; s < SEATS; s++) if (P[s].alive) o[m++] = s; for (int i = m - 1; i > 0; i--) std::swap(o[i], o[rng.below(i + 1)]);      // equal health: in random order
    auto turn = [&](int s) { return rule(P[s], R_NOPICK) ? 2 : rule(P[s], R_FIRSTPICK) ? 0 : 1; };      // augments: always first, or no choice at all
    std::stable_sort(o, o + m, [&](int a, int b) { int x = turn(a), y = turn(b); return x != y ? x < y : P[a].hp < P[b].hp; });
    for (int k = 0, q = 0; k < m; k++) grp[k] = turn(o[k]) == 2 ? 99 : turn(o[k]) == 0 ? -1 : q++ / 2;
    for (int k = 0; k + 1 < m; k++) for (int e = k + 1; e < m && grp[e] == grp[k]; e++) if (rng.below(2)) std::swap(o[k], o[e]);      // within a pair either may get there first
    bool taken[NCAR] = {false};
    for (int k = 0; k < m; k++) {
      Player &p = P[o[k]]; int c = carPick[o[k]], b = -1; float bv = -1e9f;
      if (grp[k] == 99) { int z = 0; for (int i = 0; i < NCAR; i++) if (!taken[i] && rng.below(++z) == 0) c = i; }      // Hard Bargain: handed one nobody took
      if (c < 0 || c >= NCAR || taken[c]) { for (int i = 0; i < NCAR; i++) if (!taken[i]) { float v = carWorth(p, i); if (v > bv) { bv = v; b = i; } } c = b; }
      taken[c] = true; grant(p, carUnit[c]); addInv(p, carItem[c]); fire(p, W_CAROUSEL);
    }
  }
  void fight(int i, int j, bool ghost) {   // ghost: j is a copy and takes no result
    uint64_t seed = rng.next(); Combat c(*S, seed); Team ta = teamOf(P[i]), tb = teamOf(P[j]); if (trace) trace->push_back({ta, tb, seed, i, j, ghost, stage, round});
    c.addTeam(ta, 0); int n0 = c.n; c.addTeam(tb, 1); Result r = c.run(); fights++; for (int q = 0; q < ta.n && q < n0; q++) if (c.u[q].star == 3) ta.u[q].star = 4; for (int q = 0; q < tb.n && n0 + q < c.n; q++) if (c.u[n0 + q].star == 3) tb.u[q].star = 4;      // four stars reached during the fight count for what follows
    int hpi = P[i].hp, hpj = P[j].hp; settle(P[i], ta, r, 0, 0, hpj > hpi, tb); P[i].lastOpp2 = P[i].lastOpp; P[i].lastOpp = j;
    if (!ghost) { settle(P[j], tb, r, 1, n0, hpi > hpj, ta); P[j].lastOpp2 = P[j].lastOpp; P[j].lastOpp = i; if (P[i].pyramid && !P[j].pyramid) { P[j].pyramid = 1; P[j].gold = std::max(0, P[j].gold - 1); P[i].gold++; } else if (P[j].pyramid && !P[i].pyramid) { P[i].pyramid = 1; P[i].gold = std::max(0, P[i].gold - 1); P[j].gold++; } }
  }
  void settle(Player &p, const Team &t, const Result &r, int side, int off, bool richer, const Team &foe) {
    bool win = r.winner == side; int dmg = win ? 0 : S->R.baseDmg[std::min(stage, 8)] + r.alive[1 - side]; if (p.doubleLoss) dmg *= 2; int step = p.fastStreak ? 2 : 1;
    p.hp -= dmg; p.lastDmg = dmg; p.lastWin = win; const bool sideB = p.streak < 0; p.streak = win ? (p.streak > 0 ? p.streak + step : step) : (p.streak < 0 ? p.streak - step : -step); p.combats++; if (p.level >= 8) { p.win8 = (int8_t)(win ? std::min(9, p.win8 + 1) : 0); p.loss8 = (int8_t)(win ? 0 : std::min(9, p.loss8 + 1)); p.sawWin4 |= p.win8 >= 4; p.sawLoss3 |= p.loss8 >= 3; }
    if (win) p.gold++; p.rew += (win ? 0.01f : -0.01f) - 0.002f * dmg; p.gold += (int)r.gold[side];
    // What fielded champions and traits bring in.
    int dealt = win ? S->R.baseDmg[std::min(stage, 8)] + r.alive[side] : 0; float team = 0, kills = 0; int cnt[MAX_TRAITS]; countTraits(p, nullptr, cnt); auto tier = [&](int ts) { int q = S->traitOf[ts]; return q < 0 ? -1 : Combat::tierOf(S->traits[q], cnt[q]); }; auto cnt1 = [&](int ts) { int q = S->traitOf[ts]; return q < 0 ? 0 : cnt[q]; };
    for (int q = 0; q < t.n; q++) {
      int u = off + q, sc = S->units[t.u[q].def].script; team += r.dealt[u]; kills += r.kills[u];
      if (sc == ILLAOI) { if (p.fame >= 175) p.gold += r.casts[u]; else p.fame += r.casts[u] * (3 + std::min(70, p.gold) / 10); } else if (sc == QIYANA) { for (int z = 0; z < r.casts[u]; z++) p.gold += rng.uni() < (t.u[q].star >= 3 ? 0.2f : 0.1f); } else if (sc == VIEGO) p.viego += r.kills[u] / 8.f; else if (sc == NEEKO) p.neeko += 0.01f * r.kills[u];
      else if (sc == AKALI_TD) { p.akali += r.kills[u] * 1.5f; while (p.akali >= 4) { p.akali -= 4; if (sideB) p.hp = std::min(100, p.hp + 1); else p.gold += 2; } } else if (sc == TWISTEDFATE && p.rolls) p.gold += 1 + rng.below(2); else if (sc == MALZAHAR) { for (const Lock &k : S->locks) if (k.kind == 19) p.cnt[k.b] += (int)r.dealt[u]; if (p.instruments < 5 && rng.uni() < std::min(0.5f, 0.1f + 0.06f * p.rolls)) p.instruments++; } else if (sc == BARD && t.u[q].items[0] < 0) addXp(p, r.casts[u]);
      else if (sc == SMEECH) { if (!p.beatReq) p.beatReq = 15; for (p.beats += r.casts[u] * 9; p.beats >= p.beatReq; p.beatReq += 15) { p.beats -= p.beatReq; int c[64], m = 0; for (int e : S->emblems) { int z = S->items[e].trait; if (z >= 0 && m < 64 && Combat::tierOf(S->traits[z], cnt[z]) < 0) c[m++] = e; } if (m) addInv(p, c[rng.below(m)]); } }
      else if (sc == MISSFORTUNE) p.score += (int)(2 * r.dealt[u] / 1000); else if (sc == MUNDO) p.mundoRounds++; if (t.u[q].contract) p.mundo += 25 * r.kills[u];
      if (const AugOp *o = rule(p, R_HIGHROLL)) if (hasWith(t.u[q], (int)o->v[2])) for (int w = 0; w < r.kills[u]; w++) if (rng.uni() < o->v[1] * r.crit[u] / 0.25f) p.gold += 1 + rng.below(3) + (rng.uni() < r.crit[u] ? 1 + rng.below(3) : 0);      // crit chance raises both the odds and the size
    }
    if (tier(TS_HYPERPOP) >= 0) { const float *v = S->traits[S->traitOf[TS_HYPERPOP]].tiers[tier(TS_HYPERPOP)].p; (void)v; static const float mult[4] = {1, 1.5f, 2.5f, 3}; float g = 0; for (int q = 0; q < t.n; q++) { int o[10], m = Combat::traitsOf(*S, t.u[q], o); bool in = false, dup = false; for (int z = 0; z < m; z++) in |= S->traits[o[z]].script == TS_HYPERPOP; for (int z = 0; z < q; z++) dup |= t.u[z].def == t.u[q].def; if (in) g += dup ? r.kills[off + q] : (t.u[q].star == 1 ? 3 : t.u[q].star == 2 ? 6 : t.u[q].star == 3 ? 12 : 40) + r.kills[off + q] + (fields(p, S->unitOf(TEEMO)) ? std::floor(r.dealt[off + q] / 2500) + std::floor(r.taken[off + q] / 2500) : 0.f); } int before = (int)p.hype; p.hype += std::floor(g * mult[std::min(3, tier(TS_HYPERPOP))]); const auto &R = S->tables[S->tab[1]].rows; int last = -1; for (const auto &q : R) if (q.at > before && q.at <= (int)p.hype && q.at != last) { last = q.at; giveRow(p, S->tab[1], q.at); } }
    if (tier(TS_TRUEDMG) >= 0) { int q = tier(TS_TRUEDMG); // The side is chosen before the fight: a player on a losing run plays the B-Side. Its first loss there pays 26.
      bool pr = p.prism >> TS_TRUEDMG & 1; if (!sideB) { if (win) p.bling += pr ? 30 + 10 * kills : (q ? 20 : 15) + (q ? 4 : 2) * kills; } else if (win) { if (!pr) p.bling *= 0.9f; } else p.bling += 22 + 4 * (std::abs(p.streak) - 1); if (q >= 1 && sideB) { p.hp = std::min(100, p.hp + 2); addXp(p, 2); } p.blingAll += std::max(0.f, p.bling - p.blingLast); p.blingLast = p.bling; if (++p.blingRounds % 4 == 0 && !offered(p, OF_CASH)) offer(p, OF_CASH); }      // cash out or keep rising
    if (int q = tier(TS_ILL); q >= 0) { const float *v = S->traits[S->traitOf[TS_ILL]].tiers[q].p; if (int z = mixOf((int)v[0], t.mix).gold) {      // gold for kills, by stage
      static const float ch[11] = {0, .02f, .04f, .06f, .08f, .10f, .12f, .136f, .152f, .166f, .18f}; static const int pay[9] = {1, 1, 1, 2, 2, 3, 4, 6, 6};
      for (int i = 0; i < t.n; i++) for (int w = 0; w < r.kills[off + i]; w++) if (rng.uni() < ch[z] * v[2] * (hasOrWears(t.u[i].def, t.u[i].items, S->traitOf[TS_ILL]) ? 1.f : v[1])) p.gold += pay[std::min(9, stage) - 1]; } }
    if (cnt1(TS_IONIC) >= 7 && ++p.ionicRounds % 2 == 0) { p.gold += 4; p.permHP += 10; } for (int z = 0; z < foe.n; z++) if (r.joined[side] >> z & 1) grant(p, foe.u[z].def);      // Captivated enemies that joined the bench
    for (const Lock &k : S->locks) { if (k.kind == 10 && cnt[k.a] > 0 && Combat::tierOf(S->traits[k.a], cnt[k.a]) >= 0) p.cnt[k.b]++; if (k.kind == 2 && fields(p, k.a)) p.cnt[k.b]++; if (k.kind == 13 && fields(p, k.a)) p.cnt[k.b] += (int)team; if (k.kind == 14 && fields(p, k.a)) p.cnt[k.b] += dealt; }
    if (owns(p, MISSFORTUNE) && fields(p, S->unitOf(MISSFORTUNE))) { int before = p.score; p.score += (int)(team / 1000); const auto &R = S->tables[S->tab[10]].rows; for (const auto &q : R) if (q.at > before && q.at <= p.score) giveRow(p, S->tab[10], q.at); }
    { int casts = 0, on = 0, fans = tier(TS_IONIC) >= 0 ? cnt1(TS_IONIC) : 0; for (const Lock &k : S->locks) if (k.kind >= 21 && k.kind <= 26) { if (k.kind <= 22 && Combat::tierOf(S->traits[k.a], cnt[k.a]) >= 0) { casts = 0; for (int q = 0; q < t.n; q++) { const auto &v = S->units[t.u[q].def].traits; if (std::find(v.begin(), v.end(), k.a) != v.end()) { casts += r.casts[off + q]; } } p.cnt[k.b] += k.kind == 21 ? casts : (int)kills; } else if (k.kind == 23) p.cnt[k.b] += (int)r.capSec[side]; else if (k.kind == 24) p.cnt[k.b] += (int)(fans * r.time / 4); else if (k.kind == 26) p.cnt[k.b] += r.insp[side]; } (void)on; }
    if (cnt1(TS_GUFENG) >= 4 && !p.scroll) { if (!offered(p, OF_SCROLL)) offer(p, OF_SCROLL); }
    else if (p.scroll == 2) { if (win) { if (p.level < S->R.maxLevel) addXp(p, 4 + (int)(kills / std::max(1, t.n))); else if (p.beast < 999 && (p.beast += 200 + 15 * (int)(kills / std::max(1, t.n))) >= 999) { p.teamPlus++; p.permADAP += 1; p.permHP += 1000; } } else if (p.streak <= -2 && p.beast < 999) p.hp -= 100; }
    if (tier(TS_COLLAB) >= 0) { int before = p.insp / 7; p.insp += r.insp[side]; for (int z = before; z < p.insp / 7; z++) collabCopies(p); }
    if (event == EV_SUPERSTAR && p.combats % 2 == 0) grant(p, p.start); if (event == EV_BEATDROP && !p.beat && p.hp <= 40) { p.beat = true; for (size_t z = 0; z < S->tables.size(); z++) if (S->tables[z].id == "ORB_G4+") giveRow(p, (int)z, 0); }
    count(p, t, r, side, off, cnt); fire(p, win ? W_WIN : W_LOSS, sideB); fire(p, W_COMBAT); if (p.solo > 0) { addXp(p, (int)kills); p.solo--; }
    for (int i = 0; i < p.na; i++) for (const AugOp &o : S->augs[p.augs[i]].ops) if (o.kind == K_RULE) switch ((int)o.v[0]) {
      case R_KINGSLAYER: if (win) p.gold += richer ? 6 : 1; break; case R_CLEARMIND: if (p.bench() == 0) addXp(p, (int)o.v[1]); break; case R_CLUTTERED: if (p.bench() >= 9) addXp(p, (int)o.v[1]); break; case R_SLAMMIN: if (p.ni == 0) addXp(p, (int)o.v[1]); break; case R_NOSCOUT: p.noSell = 1; break; case R_DANCE: if (win) for (int z = 0; z < r.alive[side]; z++) p.gold += rng.uni() < o.v[1] + o.v[2] * cnt1(TS_CHOREO); break;
      case R_ITSME: for (int q = 0; q < t.n; q++) if (t.u[q].cell == 6) for (p.tally[i] += r.takes[off + q]; p.tally[i] >= o.v[1]; p.tally[i] -= o.v[1]) p.gold++; break;
      case R_MGRGOLD: { float before = p.tally[i]; int got = 0; for (int z = 0; z < r.spots[side]; z++) got += rng.uni() < o.v[1]; p.gold += got; p.tally[i] += got + (tier(TS_MANAGER) >= 0 ? r.spots[side] * S->traits[S->traitOf[TS_MANAGER]].tiers[tier(TS_MANAGER)].p[3] : 0); if (before < o.v[2] && p.tally[i] >= o.v[2]) { grant(p, S->unitOf(MUNDO)); addInv(p, (int)o.v[3]); } break; }
      case R_CLONING: if (t.n) { int d = t.u[rng.below(t.n)].def, m = 0; for (int q = 0; q < t.n; q++) { bool dup = false; for (int z = 0; z < q; z++) dup |= t.u[z].def == t.u[q].def; m += !dup; } if (m < 3) p.gold += S->units[d].cost; else grant(p, d); } break;      // fewer than three different champions: gold instead
        case R_EGG: if (win && p.egg > 0 && --p.egg <= 0) hatch(p); break; case R_WARPATH: p.warDmg += dealt; if (!p.warDone && p.warDmg >= (int)o.v[1]) { p.warDone = 1; giveRow(p, S->tab[6], 0); } break;
      case R_PILFER: if (int d = r.firstDead[1 - side]; d >= 0) { grant(p, d); bool due = p.pilfer < (int)o.v[1]; p.pilfer += S->units[d].cost; if (due && p.pilfer >= (int)o.v[1]) for (size_t z = 0; z < S->items.size(); z++) if (S->items[z].proc == P_THIEF && S->items[z].kind == IK_FULL) { addInv(p, (int)z); break; } } break;
      case R_LADDER: { int a = 0; const auto &rows = S->tables[S->tab[8]].rows; for (size_t z = 0; z < S->traits.size(); z++) a += (S->traits[z].tiers[0].need > 1 || S->traits[z].tiers.size() > 1) && Combat::tierOf(S->traits[z], cnt[z]) >= 0; while (a >= p.ladder) { bool step = false; for (const auto &q : rows) step |= q.at == p.ladder; if (step) giveRow(p, S->tab[8], p.ladder); p.ladder++; } break; }      // some steps have no published reward
      case R_QUEST: { int q = (int)o.v[1]; if (cnt[q] >= (int)o.v[2] && !(p.prism >> S->traits[q].script & 1) && ++p.quest >= (int)o.v[3]) { p.prism |= 1u << S->traits[q].script; loot(p, 20); } break; }
      case R_BAREGOLD: for (int z = 0; z < r.bareDead[side]; z++) p.gold += rng.uni() < o.v[1]; break; case R_TREASURE: for (int z = 0; z < r.empowered[side]; z++) if (rng.uni() < o.v[1]) giveRow(p, S->tab[9], std::min(6, stage)); break; default: break; }
  }
  // A monster round. Every monster carries a share of the published loot of this stage and drops it when it dies; stage 1 spreads one table over its three rounds.
  const Camp &camp() const { const Camp *b = &S->camps[0]; for (const Camp &c : S->camps) if (c.stage < stage || (c.stage == stage && c.round <= round)) b = &c; return *b; }
  void hunt(Player &p) {
    const Camp &m = camp(); Combat c(*S, rng.next()); c.horn = false; c.addTeam(teamOf(p), 0); int n0 = c.n; c.addCamp(m, 1, event == EV_CRABS); int k = c.n - n0; Result r = c.run(); p.gold += (int)r.gold[0];
    int left = 0, s = (int)(&p - P), off = rng.below(std::max(1, k)), at = 0; for (int i = 0; i < k; i++) left += c.u[n0 + i].alive; auto dropped = [&]() { return k > 0 && !c.u[n0 + (off + at++) % k].alive; }; hunts[std::min(stage, 7) - 1][left > 0]++;
    int lt = -1; std::string nm = "LOOT" + std::to_string(std::min(6, stage)); for (size_t z = 0; z < S->tables.size(); z++) if (S->tables[z].id == nm) lt = (int)z;
    if (stage > 1 || round == 2) lootRow[s] = drawRow(lt, 0);
    if (const TabRow *row = lootRow[s]) { int q = 0; for (const AugOp &o : row->ops) { AugOp one = o; int cnt = std::max(1, (int)o.v[1]); one.v[1] = 1; for (int z = 0; z < cnt; z++, q++) if (stage > 1 || q % 3 == round - 2) if (dropped()) reward(p, one); } }
    if (event == EV_CRABS) for (int z = 2 + rng.below(3); z > 0; z--) p.gold += dropped();
    if (left && stage > 1 && TUNE_PVEHP) { int dmg = S->R.baseDmg[std::min(stage, 8)] + left; p.hp -= dmg; p.rew -= 0.002f * dmg; }      // the same rule as against players; nothing in stage 1
  }
  long hunts[7][2] = {{0}};      // monster rounds played and lost, by stage
  void collabCopies(Player &p) {          // published table: share, then the costs handed out
    struct Row { float w; int a, b; }; static const Row R[4][6] = {{{40, 1, 1}, {32, 2, 0}, {18, 1, 0}, {10, 3, 0}}, {{26, 2, 0}, {30, 2, 1}, {25, 3, 0}, {18, 1, 1}, {1, 4, 0}}, {{35, 3, 0}, {1, 3, 1}, {49, 1, 2}, {4, 4, 0}, {10, 2, 2}, {1, 5, 0}}, {{1, 3, 2}, {28, 4, 0}, {29, 2, 2}, {1, 4, 1}, {39, 3, 1}, {2, 5, 0}}};
    const Row *q = R[std::min(3, std::max(0, stage - 2))]; float z = rng.uni() * 100; int k = 0; while (k < 5 && q[k + 1].w > 0 && (z -= q[k].w) >= 0) k++;
    for (int want : {q[k].a, q[k].b}) for (int cost = want; cost > 0; cost--) {          // a group without that cost gives the next lower one
      int c[32], m = 0; for (size_t i = 0; i < S->units.size() && m < 32; i++) if (isCollab((int)i) && S->units[i].cost == cost) c[m++] = (int)i; if (m) { grant(p, c[rng.below(m)]); break; } }
  }
  // Opponents met lately are avoided: four back with eight players, fewer as the table shrinks. Starts over when someone is out.
  int repeats(int i, int j) const { int w = std::max(1, alive / 2), c = 0; for (int k = 0; k < w && k < 4; k++) c += (met[i][k] == j) << (4 - k); return c; }
  void meet(int i, int j) { for (int k = 3; k > 0; k--) met[i][k] = met[i][k - 1]; met[i][0] = (int8_t)j; }
  void resolve() {
    if (stage >= 2 && round == 4) { carousel(); round = 5; for (Player &p : P) if (p.alive) arrange(p); beginRound(); return; }
    for (Player &p : P) if (p.alive) { if (p.bot) autoItems(p, 0); else if (p.ni > 9) autoItems(p, 8); arrange(p); }
    if (pvp()) {
      for (Player &p : P) if (p.alive && p.goal >= 0) { int cnt[MAX_TRAITS]; countTraits(p, nullptr, cnt); float f = followed(p, cnt); p.rew += TUNE_GOAL * f * f; }
      int q[SEATS], m = 0; for (int i = 0; i < SEATS; i++) if (P[i].alive) q[m++] = i;
      int best[SEATS], bc = 1 << 20; for (int tries = 0; tries < 300 && bc; tries++) { for (int i = m - 1; i > 0; i--) std::swap(q[i], q[rng.below(i + 1)]); int c = 0; for (int i = 0; i + 1 < m; i += 2) c += repeats(q[i], q[i + 1]) + repeats(q[i + 1], q[i]); if (m & 1 && m > 1) c += repeats(q[m - 1], q[0]); if (c < bc) { bc = c; std::copy(q, q + m, best); } }      // the odd one out fights a copy of the first
      for (int i = 0; i + 1 < m; i += 2) { meet(best[i], best[i + 1]); meet(best[i + 1], best[i]); fight(best[i], best[i + 1], false); } if (m & 1) { meet(best[m - 1], best[0]); fight(best[m - 1], best[0], true); }
    } else for (Player &p : P) if (p.alive) hunt(p);
    for (Player &p : P) if (p.alive) unlocks(p);
    int dead[SEATS], nd = 0; for (int i = 0; i < SEATS; i++) if (P[i].alive && P[i].hp <= 0) dead[nd++] = i;      // lower remaining health finishes lower
    std::sort(dead, dead + nd, [&](int a, int b) { return P[a].hp != P[b].hp ? P[a].hp < P[b].hp : a < b; }); for (int k = 0; k < nd; k++) finish(P[dead[k]], alive--); if (nd) std::memset(met, -1, sizeof met);
    for (Player &p : P) if (p.alive) { if (nd) fire(p, W_ELIMS, nd); fire(p, W_BELOW); }
    if (alive <= 1) { for (Player &p : P) if (p.alive) finish(p, 1); over = true; return; }
    if (stage == 1 ? round == 4 : round == 7) { stage++; round = 1; } else round++;
    beginRound();
  }
  int carryOf(const Player &p) const { int b = -1, bv = 99; for (int i = 0; i < p.no; i++) if (p.own[i].board && S->units[p.own[i].def].role != TANK) { int k = 0; for (int q : p.own[i].it) k += q >= 0; int v = k * 100 + p.own[i].star * 10 + S->units[p.own[i].def].cost; if (v > bv) { bv = v; b = p.own[i].def; } } return b; }
  void finish(Player &p, int place) { if (!p.bot) { int c = carryOf(p); if (c >= 0) CARRIES[c].fetch_add(1, std::memory_order_relaxed); int s = (int)(&p - P), k = pastN[s]++ % MEMORY; pastCarry[s][k] = (int16_t)c; pastGoal[s][k] = (int16_t)code(p); } p.alive = false; p.ended = true; p.nw = 0; p.place = place; p.rew += (4.5f - place) / 3.5f; clearShop(p); for (int i = 0; i < p.no; i++) pool[p.own[i].def] += gold3(p.own[i].star); }
};

}  // namespace tft
