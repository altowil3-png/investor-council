// Static data, hex geometry and the tables that bind scripted abilities to data names.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

namespace tft {

#if defined(__cpp_exceptions)
[[noreturn]] inline void fail(const std::string &m) { throw std::runtime_error(m); }
#else
inline std::string &failMessage() { static std::string m; return m; }
[[noreturn]] inline void fail(const std::string &m) { failMessage() = m; __builtin_trap(); }
#endif

constexpr int COLS = 7, ROWS = 8, CELLS = COLS * ROWS;
constexpr int MAX_SIDE = 16, MAX_UNITS = 2 * MAX_SIDE;
constexpr int MAX_TRAITS = 64, MAX_P = 16;
constexpr float DT = 0.1f;
constexpr float OVERTIME = 30.f, MAX_TIME = 45.f;
constexpr float MOVE_TIME = 0.35f;    // seconds per hex
constexpr uint64_t ALL = (1ull << CELLS) - 1;

struct Rng {
  uint64_t s;
  explicit Rng(uint64_t seed = 1) : s(seed * 0x9E3779B97F4A7C15ull + 0x1234567ull) { next(); next(); }
  uint64_t next() {
    s += 0x9E3779B97F4A7C15ull;
    uint64_t z = s;
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return z ^ (z >> 31);
  }
  float uni() { return (next() >> 40) * (1.0f / (1 << 24)); }
  int below(int n) { return n > 0 ? (int)((next() >> 33) % (uint64_t)n) : 0; }
};

struct Hex {
  uint8_t dist[CELLS][CELLS];
  uint64_t neigh[CELLS], within[CELLS][16];
  float x[CELLS], y[CELLS];
  Hex() {
    int q[CELLS], r[CELLS];
    for (int i = 0; i < CELLS; i++) {
      int row = i / COLS, col = i % COLS;
      q[i] = col - (row - (row & 1)) / 2; r[i] = row;
      x[i] = col + 0.5f * (row & 1); y[i] = row * 0.8660254f;
    }
    for (int i = 0; i < CELLS; i++) {
      neigh[i] = 0;
      for (int k = 0; k < 16; k++) within[i][k] = 0;
      for (int j = 0; j < CELLS; j++) {
        int dq = q[i] - q[j], dr = r[i] - r[j], d = (std::abs(dq) + std::abs(dr) + std::abs(dq + dr)) / 2;
        dist[i][j] = (uint8_t)d;
        if (d == 1) neigh[i] |= 1ull << j;
        for (int k = d; k < 16; k++) within[i][k] |= 1ull << j;
      }
    }
  }
};
inline const Hex &hex() { static const Hex h; return h; }

enum Role { TANK, FIGHTER, REAPER, MARKSMAN, CASTER, SPECIALIST };
enum DmgType { PHYS, MAGIC, TRUE_DMG };
enum Stat {
  S_HP, S_HP_PCT, S_AD, S_AP, S_AS, S_ARMOR, S_MR, S_CRIT, S_CRITDMG, S_MANA0, S_REGEN, S_DR, S_AMP, S_VAMP,
  S_RANGE, S_PRECISION, S_SHIELD_PCT, S_MANA_ATK, S_AD_MULT, S_AP_MULT, S_HEALPOWER, N_STATS
};

// Generic effect, used by units without a scripted ability.
struct Fx { int type = 0, target = 0, shape = 0, radius = 1, count = 1; float v[4] = {0, 0, 0, 0}; int scale = 2, dmg = MAGIC; float dur = 0; int stat = S_AS; float falloff = 1; };

struct UnitDef {
  std::string id;
  int cost = 1, role = FIGHTER, range = 1, script = 0, jump = 0;
  float hp = 600, ad = 50, as = 0.7f, armor = 30, mr = 30, mana0 = 0, mana = 60, crit = 0.25f, critdmg = 1.4f, cast = 0.5f, anim = 0.5f, lock = 1;   // cast: time until the ability takes effect; lock: no mana from cast start
  float fit = 0;                       // extra damage share that brings the champion closer to published damage
  bool lockShield = false;             // mana stays locked while the ability's shield holds
  float aa[4] = {50, 75, 112.5f, 168.75f};
  std::vector<int> traits;
  std::vector<Fx> fx;
  std::map<std::string, std::array<float, 4>> par;
  float p[MAX_P][4] = {{0}};
};

enum Proc {
  P_NONE, P_ARCHANGEL, P_TITANS, P_BT, P_STERAKS, P_BURN, P_STEADFAST, P_VISAGE, P_LW, P_RAGEBLADE, P_CROWNGUARD,
  P_HOJ, P_GUNBLADE, P_DCLAW, P_VOID, P_PROTECTOR, P_BRAMBLE, P_KRAKEN, P_SUNFIRE, P_QSS, P_IONIC, P_EVENSHROUD,
  P_GARGOYLE, P_THIEF, P_HELM, P_EDGE, P_GSLAYER, P_STRIKER, P_NASHOR,
  P_DEATHS, P_MITTENS, P_RFC, P_MOGUL, P_COLLECTOR, P_GAMBLER, P_HORIZON, P_LICH, P_INDOM, P_DAWNCORE, P_FLICKER, P_CREST, P_LUDEN, P_FISHBONES,
  P_SEEKER, P_STATIKK, P_WITSEND, P_ZHONYA, P_SILVERMERE, P_HYDRA, P_TALISMAN, P_HULL, P_BLIGHT, P_CAPPA, P_VOIDG, P_DAWN, P_DUSK, P_PACT, P_HATCHET,
  P_ZEKE, P_RANDUIN, P_CHALICE, P_ZZROT, P_IDOL, P_MANAZANE, P_EFRONT, P_ESWIFT, P_ESLAYER, P_ERENEGADE, P_EJUGG, P_ECHOREO, P_EBODY, P_ECLASSIC, P_EARCANIST, P_EHEART, P_EMANAGER, P_EPRODIGY
};
enum ItemKind { IK_COMP, IK_FULL, IK_EMBLEM, IK_RADIANT, IK_ARTIFACT, IK_CROWN };
struct ItemDef { std::string id; int base = -1;      // base: the normal version of a radiant item
  int comp[2] = {-1, -1}, kind = IK_COMP, trait = -1; float st[N_STATS] = {0}; int proc = P_NONE; float pv[4] = {0, 0, 0, 0}; int fit = 0; };
struct TraitTier { int need; float self[N_STATS]; float team[N_STATS]; std::map<std::string, float> par; float p[MAX_P]; };
struct TraitDef { std::string id; int script = 0; bool byStars = false; std::vector<TraitTier> tiers; };

enum Champ {
  C_NONE, ELISE, GNAR, KATARINA, KAYN, KENNEN, KOBUKO, LILLIA, NEEKO, OLAF, SETT, TARIC, VARUS, YUNARA, ZIGGS, ZOE,
  ANNIE, ASHE, CAMILLE, EZREAL, GRAGAS, ILLAOI, JAX, KARTHUS, LUCIAN, LULU, LUX, NASUS, QIYANA, RENATA, RENEKTON, SAMIRA, SERAPHINE, TRISTANA,
  AMUMU, BARD, BRAUM, BRIAR, DRAVEN, EKKO, EVELYNN, GALIO, KSANTE, KAISA, MALZAHAR, SENNA, SWAIN, SYNDRA, TIBBERS, VIEGO,
  AHRI, ALISTAR, ALUNE, AURORA, GAREN, GRAVES, JHIN, JINX, KAYLE, LEONA, LOCKE, MEL, SHYVANA, THRESH, VAYNE, WUKONG, XAYAH, YASUO, YONE, YORICK, YUUMI, ZAC,
  AKALI_KDA, AKALI_TD, APHELIOS, BARON, MUNDO, GWEN, JANNA, LEESIN, MISSFORTUNE, MORDEKAISER, NIDALEE, NUNU, PYKE, RAKAN, RELL, SMEECH, SONA, TALIYAH, TEEMO, TWISTEDFATE, VI, VLADIMIR, ZERI
};
enum Monster { MON = 200, M_KRUG, M_WOLF, M_RAPTOR, M_DRAGON, M_HERALD };      // scripts of monsters, apart from the champions
enum TraitScript { TS_NONE, TS_BEACH, TS_CHOREO, TS_CLASSICAL, TS_COLLAB, TS_EDM, TS_ENCORE, TS_FRONTMAN, TS_GUFENG, TS_HEARTSTEEL, TS_HITMAKER, TS_HYPERPOP, TS_IONIC, TS_JAZZ, TS_JUGG, TS_KDA, TS_MANAGER, TS_PENTAKILL, TS_RNB, TS_ROCK, TS_SLAYER, TS_SWIFT, TS_TRICKSHOT, TS_TRUEDMG, TS_ILL, TS_PRODIGY, TS_BODYGUARD, N_TS };

struct Bind { const char *id; int script; const char *params; };
// Each ability lists the data fields it reads, in the order the code uses them.
inline const std::vector<Bind> &champBinds() {
  static const std::vector<Bind> B = {
    {"DA_Elise19", ELISE, "BonusHealth HealAmount StunDuration Damage"},
    {"DA_Gnar19", GNAR, "ADDamage AttackSpeedAP"},
    {"DA_Katarina19", KATARINA, "AoEDamageAp TargetDamageAP CaptivateDuration"},
    {"DA_Kayn19", KAYN, "SpellPhysicalDamage SpellMagicDamage HeartsteelStan_PercentHealthTrigger HeartsteelStan_MagicDamagePostTransform SpellHexLength"},
    {"DA_Kennen19", KENNEN, "Damage FlatDR APDR"},
    {"DA_Kobuko19", KOBUKO, "APHeal MaxHealthHeal Duration"},
    {"DA_Lillia19", LILLIA, "HealAmount Damage WeakenPercent WeakenDuration"},
    {"DA_Neeko19", NEEKO, "DamageAP NumProjectiles"},
    {"DA_Olaf19", OLAF, "HealPerAutoAP HealPerAutoHP BonusAS HealthDrainPercent"},
    {"DA_Sett19", SETT, "BonusMaxHealth HealAmount HealthScalePercent MaxHealthDamage HeartsteelStan_RefreshDuration HeartsteelStan_PercentHealth"},
    {"DA_Taric19", TARIC, "ShieldAmountAP Duration"},
    {"DA_Varus19", VARUS, "DamageAD DamageAP AOEDamagePercent SlowLevel SlowDuration"},
    {"DA_Yunara19", YUNARA, "ADDamage APDamage"},
    {"DA_Ziggs19", ZIGGS, "InitialDamage SecondaryDamageAP AADamageAP"},
    {"DA_Zoe19", ZOE, "SpellDamageAP"},
    {"DA_Annie19", ANNIE, "ShieldAP ShieldDuration TargetDamageAP BurnDuration"},
    {"DA_Ashe19", ASHE, "SpellASBase SpellASAP NumFlurryAttacks ArrowsPerFlurry ArrowDamageAD"},
    {"DA_Camille19", CAMILLE, "ADDamage APDamage PassiveDamage"},
    {"DA_Ezreal19", EZREAL, "ADDamage APDamage AoEPercentDamage HeartsteelStan_PercentIncreasedAbilityDamage"},
    {"DA_Gragas19", GRAGAS, "Duration MaxHealthRegen HealAP PercentHPMagicDamage DamageAP KDAIncrease"},
    {"DA_Illaoi19", ILLAOI, "APHeal APDamage"},
    {"DA_Jax19", JAX, "APDamage PercentHeal ASonCast EDM_NumBeams EDM_APDamage EDM_DamageReductionPerEnemyHit"},
    {"DA_Karthus19", KARTHUS, "APDamage PercentDamageOfPreviousCast"},
    {"DA_Lucian19", LUCIAN, "ADDamage APDamage"},
    {"DA_Lulu19", LULU, "WhimsyASFlat WhimsyAS_AP WhimsyDuration WhimsyMagicDamageBonus WildGrowthHealth WildGrowthDuration WildGrowthPerTickDamage"},
    {"DA_Lux19", LUX, "PrimaryDamageAP SecondaryDamageAP ManaRefundOnKill"},
    {"DA_Nasus19", NASUS, "FieldHexRange FieldDuration SelfHPSAP HealPerSecondAP DamagePerSecondAP"},
    {"DA_Qiyana19", QIYANA, "DamageAD DamageAP SecondaryDamagePercent RedBonusDamagePercent GreenHealPercent BlueManaRefund"},
    {"DA_RenataGlasc19", RENATA, "ToxinDamageAP ToxinDuration PrimaryTargetStacks SecondaryTargetStacks NumSecondaryTargets CaptivateDurationShort CaptivateDurationLong"},
    {"DA_Renekton19", RENEKTON, "MaxHealthAP DamageAD DamageHPPercent"},
    {"DA_Samira19", SAMIRA, "NumBullets DamageAD DamageAP CaptivateDuration"},
    {"DA_Seraphine19_Indie", SERAPHINE, "DamageAP ExtraNoteDamageAP RisingStarExtraNotes HighNoteDamageAP RewardsForSecondUpgrade"},
    {"DA_Tristana19", TRISTANA, "ADDamage APDamage FinalShotPercentOfNormalShot"},
    {"DA_Amumu19", AMUMU, "HealAP SpellDamageAP NumTargets StunDuration BonusArmorMR"},
    {"DA_Bard19", BARD, "Meeps_Damage FalloffPerUnit MinimumDamagePercent ManaPerAttack"},
    {"DA_Braum19", BRAUM, "ShieldAP ShieldHPPercent ShieldDuration DamageAP StunDuration"},
    {"DA_Briar19", BRIAR, "HealFrenzyAP DamageAOE_AD NumFrenzyAttacks DamageFrenzyAD FrenzyAS HexRangeSnack"},
    {"DA_Draven19", DRAVEN, "BladeDamage BladeRiftPerSecondAD BladeRiftPerSecondAP Duration"},
    {"DA_Ekko19", EKKO, "BaseHealAP RewindPercent RewindOverTime BaseDamageAP"},
    {"DA_Evelynn19", EVELYNN, "DamageTarget DamageNonTarget PassiveDurability MRPercentIgnore PassiveDuration PassiveNumAllies"},
    {"DA_Galio19", GALIO, "ShieldAP ShieldHPPercent ShieldDuration Damage StunDuration"},
    {"DA_KSante19", KSANTE, "APShield ShieldDuration StunDuration ADDamage HeartsteelStan_ArmorMR HeartsteelStan_ArmorMRPercentDamageOnAttack"},
    {"DA_Kaisa19", KAISA, "NumAttacksForMissiles NumMissiles ADDamage APDamage ASOnCast"},
    {"DA_Malzahar19", MALZAHAR, "DamageAP DamageOverSecondsDONTCHANGE SecondaryDamageAP ShredPercent ShredDuration"},
    {"DA_Senna19", SENNA, "SpellAD SpellAP MarkerPercentOfSpellAD BonusDA"},
    {"DA_Swain19", SWAIN, "MaxHealthGainAP HealAPForSubsequentCasts DamagePassiveTransformed DamageIncreaseForSubsequentCasts"},
    {"DA_Syndra19", SYNDRA, "PrimaryDamageAP SecondaryDamageAP"},
    {"DA_Tibbers19", TIBBERS, "ShieldAP ShieldDuration EnrageThreshold EnrageHealth EnrageAD EnrageAS DecayOverSeconds"},
    {"DA_Viego19", VIEGO, "NumBaseSwords DamagePerSwordAD DamagePerSwordAP"},
    {"DA_19_Ahri", AHRI, "APDamage APDamage_Secondary FoxFiresPerCast BaseFoxFires MaxFoxFires HexRangeAroundTarget"},
    {"DA_Alistar19", ALISTAR, "HealAP HealingIncreaseBasedOnMissingHealthMax Damage HexRange StunDuration Country_HealthThreshold Country_Durability"},
    {"DA_Alune19", ALUNE, "Damage AOESplitDamage HexRadius HeartsteelStan_NumMissiles HeartsteelStan_APDamage OverkillNumTargets"},
    {"DA_Aurora19", AURORA, "PrimaryDamageAP AOEDamageAP"},
    {"DA_Garen19", GAREN, "HealAP HealPercentHealth Damage WeakenPercent WeakenDuration UniqueTrait_HealthThreshold UniqueTrait_PercentHealShieldRepeat UniqueTrait_ShieldDuration"},
    {"DA_Graves19", GRAVES, "NumAttacks AttackSpeed NumMissiles ADDamage APDamage"},
    {"DA_Jhin19", JHIN, "ViolinDamageAD 4thShotDamageAD 4thShotDamageAP DamageReductionPerHit CaptivateDuration ASToADRatio Num4thShotsToAscend"},
    {"DA_Jinx19", JINX, "BaseMissiles DamagePerMissileAD DamagePerMissileAP PercentMissilesOnCurrentTarget BonusASPerBonusMissile"},
    {"DA_Kayle19", KAYLE, "APDamage Duration BonusAttackSpeed AOEDamageAP AOEHexRange SwordAPDamage"},
    {"DA_Leona19", LEONA, "ShieldAP ShieldDuration NumLasers LaserDamageAP LaserShowHexRange MRShred"},
    {"DA_Locke19", LOCKE, "AP_DamageOnAttack APDamage FinalAPDamage BonusPercentPerNail SearchHexRange"},
    {"DA_Mel19", MEL, "NumEnemies NumMissiles APDamage PercentDamageOnCurrentTarget NegativeDRForRadianceBundle RadianceStacksForNegativeDR"},
    {"DA_Shyvana19", SHYVANA, "ShieldAP ShieldHPPercent ShieldDuration TransformHealthThreshold DragonHealth DragonAttackSpeed DamageAP"},
    {"DA_Thresh19", THRESH, "APHeal APHealthToSteal DrainDuration NumEnemiesToDrain Durability CaptivateTimer CaptivateDuration"},
    {"DA_Vayne19", VAYNE, "NumAttacks DamageAD PercentMaxHealthDamage TumbleDurability DurabilityDuration TumbleCooldown"},
    {"DA_Wukong19", WUKONG, "HealAP HealPercentHealth NumClones ResistStealPerHit DamageAD"},
    {"DA_Xayah19", XAYAH, "NumFeathers FeatherDamage FeatherDamageAP ArmorReduction"},
    {"DA_Yasuo19", YASUO, "SlashDamageAD UltDamageAD UltDamageAOEAD UltDamageAOEAP NumCastsToUlt UltKnockupDuration AOEHexRadius SlashHexLength"},
    {"DA_Yone19", YONE, "NumSpirits PrimaryDamage SecondaryDamage NumBonusEnemies PercentStrikesOnTarget HeartsteelStan_ExtraClones HeartsteelStan_ArmorIgnore"},
    {"DA_Yorick19", YORICK, "APHeal HPHeal HexRange APDamagePerSecondInZone DamageAmount ChillAmount DebuffDuration"},
    {"DA_Yuumi19", YUUMI, "DoTDamageAP NumDiscsToPop PoppedDotPercentToMainTarget PoppedDotPercentToOtherTargets NumTargetsToDistributeDiscs MRShredPerSecond"},
    {"DA_Zac19", ZAC, "HealAP HealHPPercent Durability ChargeDuration DamageAP KnockupDuration HexRangeAOE"},
    {"DA_AkaliKDA19", AKALI_KDA, "ADDamage APDamage VunerablePercent MegaCastPercentDamage NumCastsForMegaCast"},
    {"DA_Akali_TrueDamage19", AKALI_TD, "SlashTotalDamage TankDamageIncrease ExplosionDamage ShroudDurability ShroudHexRadius ShroudDuration"},
    {"DA_Aphelios19", APHELIOS, "ADDamage APDamage NumEnemies PostCaseAS PostCaseASDuration PercentSecondaryDamage HeartsteelStan_ADDamage HeartsteelStan_NumAttacksForChakram HeartsteelStan_MaxChakrams HeartsteelStan_CombatStartChakrams MaxChakramsExtraAD"},
    {"DA_BaronNashor19", BARON, "ADDamage APDamage KnockupDuration ADDamagePerSummonAttack NumAttacksPerSummon UniqueTrait_StatSteal"},
    {"DA_DrMundo19", MUNDO, "FlatHealing PercentHealthHeal Duration AOEDamageAP AOEDamageHealth AOEHexRadius PumpedUp_MaxHealthReq PumpedUp_PercentHealthGain PumpedUp_FlatDamage PumpedUp_DamagePercentHealth"},
    {"DA_Gwen19", GWEN, "BonusAutoDamageAP BonusConeDamageAP RowDamageAP SplitDamageAP RefundManaAmount UniqueTraitSeconds UniqueTraitDR"},
    {"DA_Janna19", JANNA, "NumMissiles MissileDamageAP NumCastsForStorm StormDamageAP StormDuration UniqueKnockupDuration"},
    {"DA_LeeSin19", LEESIN, "SlamDamageAD SlamDamageAP SpinDamagePercent PunchDamagePercent BaseComboMoves ExtraMovesPerCast SlamAOEPercent SpinAOEPercent SpinKnockupDuration PunchBonusPercent"},
    {"DA_MissFortune19", MISSFORTUNE, "DamageAmountPhysical DamageAmountMagic DamageReductionPerHit MinimumDamagePercent ProjectileHitNumBeforeExpire"},
    {"DA_Mordekaiser19", MORDEKAISER, "YeetDamage ClawBonusDamageAmp NumToYeet StunDuration Omnivamp SlamDamage SlamAOE SlamRadius RangeBonus Durability"},
    {"DA_Nidalee19", NIDALEE, "PounceDamageAP ExtraDamagePercentPerPounce NumPounces HealAP SpearDamageAP FlowerDamageAP NumFlowers CougarManaReduction HealthThresholdCougar"},
    {"DA_Nunu19", NUNU, "ManaRegen Damage SizeDamageIncrease"},
    {"DA_Pyke19", PYKE, "ExecuteAP ExecuteBase BigBoomADDamage DashADDamage"},
    {"DA_Rakan19", RAKAN, "NumFeathers APDamage KnockupDuration CloneHealthMulitiplier CloneDamageMultiplier NumClones"},
    {"DA_Rell19", RELL, "ShieldAmount ShieldDuration PercentArmorMRSpeakerDamage SlamSingleTargetDamageMultOfConeDamage SlamDamageMultOfConeDamage Trait_PercentHealthTransform Trait_MaxManaReduction Trait_LineDamagePercentArmorMR_Level1 Trait_LineDamagePercentArmorMR_Level2 Trait_LineDamagePercentArmorMR_Level3"},
    {"DA_Smeech19", SMEECH, "BeatGainMin BeatGainMax PassiveDuration ShieldAP ShieldDuration AoEDamageAD MaxStrikes BaseDamagePerStrike DamagePerBeat"},
    {"DA_Sona19", SONA, "PassiveCadence ManaPerPassiveTick PassiveDamage PassiveNumEnemies PassiveShield PassiveNumAllies ActiveDamage ActiveStunDuration ActiveShield ActiveShieldDuration"},
    {"DA_Taliyah19", TALIYAH, "SmallSpellDamageAP SmallSpellNumRocks WaveEveryNthCast SpellDamageAP PercentMaxHPDamageAP KnockupDuration"},
    {"DA_Teemo19", TEEMO, "ViralDamage ZombieExplosionDamage CastDamage PercentReductionFromCenter"},
    {"DA_TwistedFate19", TWISTEDFATE, "AttackSpeed PrimaryTargetDamage APDamage TraitAttackSpeed Duration"},
    {"DA_Vi19", VI, "ShieldAmountAP ShieldDuration AllyShieldPercentAP NumBonusAlliesForShield BoardSlamsTotal ADDamageOnTarget ADDamageOnOtherUnits EDMUpgradeHealPercent EDMExtraSlams"},
    {"DA_Vladimir19", VLADIMIR, "PassiveOmnivamp APDamage NumEnemiesMainCast CaptivateSpellDuration NumCastsForChandelier ChandelierDamage DamageReductionPerHexFromCenter CaptivateDuration"},
    {"DA_Zeri19", ZERI, "NumLasers LaserDamageAD LaserDamageAP ArmorPen UniqueTraitADSteal"},
  };
  return B;
}
inline const std::vector<Bind> &traitBinds() {
  static const std::vector<Bind> B = {
    {"DA_OceanSong19", TS_BEACH, "AttackSpeed ManaRegen HPRegen_1 OceanBreezeHealing OceanBreezeMana"},
    {"DA_Choreographer19", TS_CHOREO, "Shield DamageAmp"},
    {"DA_Virtuosos19", TS_CLASSICAL, "CaptivateDamageReduction DAFromCaptivating SecondsPerDA VirtuosoHeal PercentCaptivateToBench"},
    {"DA_Collab19", TS_COLLAB, "CollabDamageInstancesToTrigger CollabInspiredADAP"},
    {"DA_EDM19", TS_EDM, ""},
    {"DA_Encore19", TS_ENCORE, "RecastEffectiveness"},
    {"DA_Frontman19", TS_FRONTMAN, "TitanPreCast TitanPostCast"},
    {"DA_Heavenscale19", TS_GUFENG, "HeavenscaleStats HeavenscaleHPPercent"},
    {"DA_Heartsteel19", TS_HEARTSTEEL, "NumBiases AluneAP ApheliosAS EzrealCritChance KSanteArmorMR KaynAD SettHealth YoneOmnivamp StanPercentIncrease EmblemDurability"},
    {"DA_Hitmaker19", TS_HITMAKER, "NumHitmakers BonusAD"},
    {"DA_GlitterBomb19", TS_HYPERPOP, "BaseHealth BaseAttackSpeed FlatHealthPerHypeLevel AttackSpeedPerHypeLevel"},
    {"DA_IonicSpark19", TS_IONIC, "LetterFrequency LetterHealPercent LetterASGain PersonalGiftAD PersonalGiftAP FanGroupsVisible"},
    {"DA_Jazz19", TS_JAZZ, "JazzHealthPercent JazzDamageAmp JazzChampionBonus"},
    {"DA_Juggernaut19", TS_JUGG, "MinFrontmanDurability MaxFrontmanDurability"},
    {"DA_KDA19", TS_KDA, "ManaReduction MaxHealthShield ShieldDuration DecayingAS ASDuration PreviousTraitBoost StunDuration PercentMaxHealthDamage DamageOverSeconds MidCombatTrigger"},
    {"DA_Manager19", TS_MANAGER, "ADAP Mana Interval Gold"},
    {"DA_Pentakill19", TS_PENTAKILL, "ExecuteThreshold NumGhouls"},
    {"DA_RnB19", TS_RNB, "AbilityDamageBlocked DamageRedirection MelGunblade"},
    {"DA_DemonVision19", TS_ROCK, "HealPercent DamageRepeatDuration DamageRepeatNumTargets DamageRepeatPercent"},
    {"DA_Mosher19", TS_SLAYER, "AttackSpeed Omnivamp"},
    {"DA_Swiftstriker19", TS_SWIFT, "SwiftieAS Period Stacks"},
    {"DA_Trickshot19", TS_TRICKSHOT, "NumRichochets RichochetDamage"},
    {"DA_TrueDamage19", TS_TRUEDMG, "SideB_BonusTDPercent"},
    {"DA_Illbeats19", TS_ILL, "Remix SelflessStatMult StatMult"},
    {"DA_Prodigy19", TS_PRODIGY, "PercentDamageAllyHeal"},
    {"DA_Bodyguard19", TS_BODYGUARD, "NonBodyguardDefenses"},
  };
  return B;
}

struct Camp { int stage, round; std::vector<std::pair<int, int>> who; };      // monsters of one round: index and cell
struct SetData {
  std::vector<UnitDef> units, npcs;
  std::vector<Camp> camps;
  std::vector<ItemDef> items;
  std::vector<TraitDef> traits;
  int traitOf[N_TS];
  std::vector<int> fullItems, emblems, radiants, artifacts, goldArtifacts;
  std::vector<char> isClass;                  // per trait: a class such as Slayer, not a band
  std::vector<std::array<int, 3>> ideal;      // best finished items per champion, from the fitted ratings

  // Resolve every named field once; a renamed field after a patch fails loudly here.
  void bind() {
    auto split = [](const char *s) { std::vector<std::string> v; std::string w; for (; ; s++) { if (*s == ' ' || !*s) { if (!w.empty()) v.push_back(w); w.clear(); if (!*s) break; } else w += *s; } return v; };
    for (int &t : traitOf) t = -1;
    for (UnitDef &u : units) for (const Bind &b : champBinds()) if (u.id == b.id) {
      u.script = b.script; int k = 0;
      for (auto &nm : split(b.params)) { auto it = u.par.find(nm); if (it == u.par.end()) fail(u.id + " has no field " + nm); for (int s = 0; s < 4; s++) u.p[k][s] = it->second[s]; k++; }
    }
    for (size_t t = 0; t < traits.size(); t++) for (const Bind &b : traitBinds()) if (traits[t].id == b.id) {
      traits[t].script = b.script; traitOf[b.script] = (int)t;
      for (auto &tt : traits[t].tiers) { int k = 0; for (auto &nm : split(b.params)) { auto it = tt.par.find(nm); if (it == tt.par.end()) fail(traits[t].id + " has no field " + nm); tt.p[k++] = it->second; } }
    }
    fullItems.clear();
    for (size_t i = 0; i < items.size(); i++) { if (items[i].kind == IK_FULL && items[i].proc != P_THIEF) fullItems.push_back((int)i); if (items[i].kind == IK_EMBLEM) emblems.push_back((int)i); if (items[i].kind == IK_RADIANT && items[i].proc != P_THIEF) radiants.push_back((int)i); if (items[i].kind == IK_ARTIFACT) { artifacts.push_back((int)i); if (items[i].proc == P_MOGUL || items[i].proc == P_COLLECTOR || items[i].proc == P_GAMBLER) goldArtifacts.push_back((int)i); } }
    for (ItemDef &a : items) if (a.kind == IK_RADIANT) for (size_t b = 0; b < items.size(); b++) if (items[b].kind == IK_FULL && a.id == "Radiant_" + items[b].id) a.base = (int)b;
    isClass.resize(traits.size(), 0);
    ideal.assign(units.size(), {fullItems[0], fullItems[1], fullItems[2]});
  }
};

struct Placed { int def = 0, star = 1, cell = 0; int items[3] = {-1, -1, -1}; bool collab = false, beast = false, contract = false; };   // cell 0..27, row 0 = own back row
// Combat effects that come from augments: a stat for some units (from t0 on), a stat that grows, or a special effect.
enum { CM_STAT, CM_GROW, CM_FX };
enum { FX_HEALKILL = 1, FX_MASSSTUN, FX_DROP, FX_ELECTRO, FX_CORRODE, FX_HUG, FX_VERTICAL, FX_DUMMY, FX_SKY, FX_PLOT, FX_COMEBACK, FX_MAD, FX_HOLDLINE, FX_BOXING, FX_PIT, FX_DUET, FX_DOUBLE, FX_ITEMHP, FX_TOWER, FX_OVERHEAL,
       FX_HERO, FX_STATUE, FX_RUNWILD, FX_MOREHEX, FX_ROWSHIELD, FX_ALONEROW, FX_SLAY, FX_SACRIFICE, FX_PINATA, FX_MOVEDUMMY,
       FX_TRUEBONUS, FX_GLASS, FX_FLIGHT, FX_MANAUP, FX_SERAPH, FX_REDEEM, FX_GUNHEAL, FX_HEARTS, FX_ROCKNITE, FX_IDOLGROW, FX_JAZZUP, FX_BIGSOLO, FX_SQUAD };
enum { CO_ALL, CO_BACK, CO_BACK2, CO_FRONT, CO_FRONT2, CO_BARE, CO_HOLDING, CO_FIVE, CO_MELEE, CO_CENTER, CO_EMBLEM3, CO_ONE, CO_UPTO4, CO_BOTTOMRIGHT, CO_TWINS, CO_BANDS, CO_PANS, CO_SAVED, CO_IDOL };      // 100+ a trait, 200+ holders of an item, 500+ once per copy held, 900+ once per component inside held items
// Illbeats mixer: ways to spend the Decibels, at most ten a channel. 0 three fifths damage and the rest health, 1 damage first, 2 health first, 3 gold then damage, 4 gold then health.
constexpr int NMIX = 5;
struct Mix { int dmg, hp, gold; bool operator==(const Mix &o) const { return dmg == o.dmg && hp == o.hp && gold == o.gold; } };
inline Mix mixOf(int total, int how) {
  int a = std::min(10, how == 0 ? (total * 3 + 4) / 5 : total), b = std::min(10, total - a);
  return how < 2 ? Mix{a, b, 0} : how == 2 ? Mix{b, a, 0} : how == 3 ? Mix{b, 0, a} : Mix{0, b, a};
}
struct CMod { int16_t kind, a; float v1, v2, v3; };
struct Team {
  int n = 0, stage = 4, level = 8, hp = 60, gold = 30, nm = 0, mix = 0; bool lucky = false; uint32_t prism = 0;
  float neeko = 0, viego = 0, hype = 0, cook = 0, dummy = 0, mundo = 0; int instruments = 0; bool sideB = false;      // permanent bonuses carried between fights
  uint8_t boost[6] = {0};                                         // stat boosters given to the best champion: health, attack speed, AD, AP, resists, mana regen
  Placed u[MAX_SIDE]; CMod m[40];
  void mod(int k, int a, float x, float y = 0, float z = 0) { if (nm < 40) m[nm++] = {(int16_t)k, (int16_t)a, x, y, z}; }
};

}  // namespace tft
