"""Turn the public TFT data file into the compact text file the engine loads.

    python data/build_set.py                 download the live patch and rebuild
    python data/build_set.py --json FILE     use a file already on disk

Numbers (stats, ability values, trait and item values) come straight from the
data file, so a balance patch only needs this script to be run again.
"""
import argparse, json, os, re, urllib.request
from collections import OrderedDict

URL = "https://raw.communitydragon.org/latest/cdragon/tft/en_us.json"
HERE = os.path.dirname(os.path.abspath(__file__))
STATS = ["HP", "HP_PCT", "AD", "AP", "AS", "ARMOR", "MR", "CRIT", "CRITDMG", "MANA0", "REGEN", "DR", "AMP", "VAMP", "RANGE", "PRECISION", "SHIELD_PCT", "MANA_ATK", "AD_MULT", "AP_MULT", "HEALPOWER"]
ST = {k: i for i, k in enumerate(STATS)}
PROCS = ["NONE", "ARCHANGEL", "TITANS", "BT", "STERAKS", "BURN", "STEADFAST", "VISAGE", "LW", "RAGEBLADE", "CROWNGUARD", "HOJ", "GUNBLADE", "DCLAW", "VOID", "PROTECTOR", "BRAMBLE", "KRAKEN", "SUNFIRE", "QSS", "IONIC", "EVENSHROUD", "GARGOYLE", "THIEF", "HELM", "EDGE", "GSLAYER", "STRIKER", "NASHOR",
         "DEATHS", "MITTENS", "RFC", "MOGUL", "COLLECTOR", "GAMBLER", "HORIZON", "LICH", "INDOM", "DAWNCORE", "FLICKER", "CREST", "LUDEN", "FISHBONES", "SEEKER", "STATIKK", "WITSEND", "ZHONYA", "SILVERMERE", "HYDRA", "TALISMAN", "HULL", "BLIGHT", "CAPPA", "VOIDG", "DAWN", "DUSK", "PACT", "HATCHET", "ZEKE", "RANDUIN", "CHALICE", "ZZROT", "IDOL", "MANAZANE", "EMB_FRONT", "EMB_SWIFT", "EMB_SLAYER", "EMB_RENEGADE", "EMB_JUGG", "EMB_CHOREO", "EMB_BODY", "EMB_CLASSIC", "EMB_ARCANIST", "EMB_HEART", "EMB_MANAGER", "EMB_PRODIGY"]
PR = {k: i for i, k in enumerate(PROCS)}
ROLE = {"Tank": 0, "Fighter": 1, "Reaper": 2, "Carry": 3, "Caster": 4, "Specialist": 5}

# Rules. Odds, streak gold and player damage match the game's map file (patch 16.24). Copies, XP and
# income are from Set 19 community tables (checked January 2027).
RULES = """ODDS 100 0 0 0 0 100 0 0 0 0 75 25 0 0 0 55 30 15 0 0 45 33 20 2 0 30 40 25 5 0 19 30 40 10 1 15 20 32 30 3 10 17 25 33 15 5 10 20 40 25
COPIES 30 25 18 10 9
XP 2 2 6 10 20 36 60 68 68 9999
DMG 0 2 6 7 10 12 17 150
STREAK 0 0 1 1 1 2 3 3"""

# Monsters: script, health, attack damage, attack speed, armor, magic resist, range. Character records of the game files (patch 19.2).
MONSTERS = [("TFT_ChaosMinionMelee", 0, 250, 20, 0.8, 10, 10, 1), ("TFT_ChaosMinionRanged", 0, 150, 40, 0.8, 10, 10, 3), ("TFT_Krug", 1, 1200, 110, 0.8, 50, 25, 1), ("TFT_Murkwolf", 2, 1300, 230, 1, 15, 15, 1), ("TFT_MurkwolfMini", 2, 550, 135, 1, 15, 15, 1),
            ("TFT_Razorbeak", 3, 2400, 230, 0.8, 25, 25, 1), ("TFT_RazorbeakMini", 3, 1450, 180, 0.8, 25, 25, 1), ("TFT16_PVE_Dragon", 4, 8000, 750, 0.8, 50, 50, 2), ("TFT_RiftHerald", 5, 10000, 600, 1, 100, 100, 1),
            ("TFT9_SLIME_Crab", 0, 0, 20, 0.8, 10, 10, 1)]      # last: the crab of Scuttle Party, which takes the health of the monster it replaces (a guess)
# Who stands where: stage, round, then (monster, cell) with cell 0-27 counted from that side's back row. The order of rounds is that of Set 18, the newest in the files;
# counts are from the game's wiki. Cells of the first two rounds are in the files, the others are guesses. The last camp repeats in later stages.
CAMPS = [(1, 2, [(0, 16), (0, 18)]), (1, 3, [(0, 16), (0, 18), (1, 8)]), (1, 4, [(0, 16), (0, 18), (1, 8), (1, 12)]), (2, 7, [(2, 22), (2, 24), (2, 26)]), (3, 7, [(3, 24), (4, 22), (4, 23), (4, 25), (4, 26)]), (4, 7, [(5, 24), (6, 22), (6, 23), (6, 25), (6, 26)]), (5, 7, [(7, 24)]), (6, 7, [(8, 24)])]
# Carousels (tftflow.com and littlebuddybot.com, patch 19.2): stage, weight, and the costs of the nine champions. The last stage repeats.
CAROUSELS = [(2, 92, "122223333"), (2, 5, "222233333"), (2, 3, "333333333"), (3, 90, "122233344"), (3, 10, "333344444"), (4, 80, "122334455"), (4, 10, "334455555"), (4, 5, "554444455"), (4, 5, "444444444"), (5, 80, "333444555"), (5, 10, "334455555"), (5, 5, "554444455"), (5, 5, "444444444")]
# What they carry: stage, weight, components (-1: one of each, then random), Spatulas or Pans, finished items, emblems, Tactician's items, and whether the finished items share a component.
# Half and half on stage 6 is read as five finished items and four components.
CAR_ITEMS = [(2, 82, -1, 0, 0, 0, 0, 0), (2, 15, -1, 1, 0, 0, 0, 0), (2, 3, 6, 3, 0, 0, 0, 0), (5, 50.4, 0, 0, 9, 0, 0, 0), (5, 24, 0, 0, 8, 1, 0, 1), (5, 15, 0, 0, 7, 2, 0, 0), (5, 10, 0, 0, 6, 3, 0, 0), (5, 0.6, 0, 0, 0, 0, 9, 0), (6, 50, 4, 0, 5, 0, 0, 0), (6, 25, 0, 0, 9, 0, 0, 0), (6, 15, 0, 0, 7, 2, 0, 0), (6, 10, 0, 0, 6, 3, 0, 0)]

# Health values missing from the data file, from published champion pages.
HP_FIX = {"DA_Locke19": 1000, "DA_Sona19": 1000, "DA_Shyvana19": 1000, "DA_Tibbers19": 1000}

# Unlock quests: unit, level, kind, need, a, b, c   (kinds are listed at struct Lock in engine/game.hpp).
# Most follow published Set 19 quests; a few count combats in place of something the game measures differently.
LOCKS = [    # quests as of patch 19.2
    ("DA_Kobuko19", 0, 4, 1, "DA_Ziggs19", 0, 0), ("DA_Ashe19", 0, 7, 2, "DA_OceanSong19", "DA_OceanSong19", "DA_OceanSong19"), ("DA_Lulu19", 0, 21, 10, "DA_GlitterBomb19", 1, 0), ("DA_Samira19", 0, 7, 2, "DA_Virtuosos19", "DA_Renegade19", "DA_Trickshot19"), ("DA_Seraphine19_Indie", 0, 8, 4, 0, 0, 0), ("DA_Tristana19", 0, 22, 5, "DA_GlitterBomb19", 2, 0),
    ("DA_Evelynn19", 0, 0, 3, "DA_KDA19", "DA_Renegade19", 0), ("DA_Tibbers19", 0, 4, 1, "DA_Annie19", 0, 0), ("DA_Alistar19", 7, 20, 1, 4, 0, 0), ("DA_Alune19", 7, 0, 4, "DA_Heartsteel19", "DA_Prodigy19", 0), ("DA_Jinx19", 7, 7, 3, "DA_IonicSpark19", "DA_Hitmaker19", "DA_Hitmaker19"), ("DA_Kayle19", 7, 0, 4, "DA_Pentakill19", "DA_Swiftstriker19", 0),
    ("DA_Thresh19", 0, 23, 275, 0, 3, 0), ("DA_Vayne19", 7, 1, 5, "DA_DemonVision19", "DA_Trickshot19", 0), ("DA_Wukong19", 0, 13, 25000, "DA_Xayah19", 4, 0), ("DA_Yasuo19", 7, 1, 6, "DA_TrueDamage19", "DA_Mosher19", 0), ("DA_Zac19", 7, 0, 5, "DA_OceanSong19", "DA_Juggernaut19", 0), ("DA_AkaliKDA19", 0, 1, 12, "DA_KDA19", "DA_KDA19", 0), ("DA_Akali_TrueDamage19", 0, 15, 320, 0, 0, 0),
    ("DA_Aphelios19", 0, 6, 1, "DA_Alune19", "DA_Yone19", 0), ("DA_Gwen19", 0, 24, 250, "DA_IonicSpark19", 5, 0), ("DA_Janna19", 0, 12, 25, "DA_Xayah19", 6, 0), ("DA_LeeSin19", 0, 14, 40, "DA_Xayah19", 7, 0), ("DA_Mordekaiser19", 0, 1, 9, "DA_Pentakill19", "DA_Pentakill19", 0), ("DA_Pyke19", 7, 3, 85, 0, 0, 0), ("DA_Taliyah19", 0, 18, 5, "DA_OceanSong19", 0, 0), ("DA_Teemo19", 0, 9, 900, 0, 0, 0), ("DA_Vladimir19", 8, 25, 1, 0, 0, 0),
    ("DA_Rakan19", 8, 16, 1, 0, 0, 0), ("DA_Smeech19", 9, 17, 9, 0, 0, 0), ("DA_Sona19", 10, 26, 20, 0, 8, 0), ("DA_BaronNashor19", 0, 19, 60000, "DA_Malzahar19", 9, 5)]

# Traits that are plain stats: (stat, field) for holders, then for the whole team.
TRAIT = {
    "DA_Arcanist19": ([("AP", "ArcanistAP", "-NonArcanistAP")], [("AP", "NonArcanistAP")]),
    "DA_Bodyguard19": ([("ARMOR", "TooltipBodyguardExtraDefenses"), ("MR", "TooltipBodyguardExtraDefenses")], [("ARMOR", "NonBodyguardDefenses"), ("MR", "NonBodyguardDefenses")]),
    "DA_Frontman19": ([], [("HP", "AllyMaxHealth")]),
    "DA_Virtuosos19": ([("AMP", "VirtuosoDA")], []),
    "DA_Hitmaker19": ([("AD", "BaseAD")], []),
    "DA_IonicSpark19": ([("HP", "BonusHealth")], []),
    "DA_Pentakill19": ([("AD", "ADAP"), ("AP", "ADAP")], []),
    "DA_Prodigy19": ([("REGEN", "ProdigyBonusManaRegen")], [("REGEN", "AllyBonusManaRegen")]),
    "DA_Renegade19": ([("CRIT", "CritChance"), ("CRITDMG", "CritDamage"), ("PRECISION", 1), ("DR", "Durability")], []),
    "DA_Mosher19": ([("AS", "AttackSpeed"), ("VAMP", "Omnivamp")], []),
    "DA_Swiftstriker19": ([], [("AS", "TeamAS")]),
}

P = lambda *a: a
ITEMS = {   # stats as (stat, field), then effect and the fields it reads; fit 0 attack, 1 ability, 2 tank, 3 bruiser
    "RabadonsDeathcap": ([("AP", "AbilityPower"), ("AP_MULT", "APMultiplierMinusOne")], None, [], 1),
    "ArchangelsStaff": ([("AP", "Base_AP"), ("REGEN", "Base_ManaPerSecond")], "ARCHANGEL", [("APStack", .01), "Period"], 1),
    "WarmogsArmor": ([("HP", "Base_Health"), ("HP_PCT", "HealthMaxMultiplierMinusOne")], None, [], 2),
    "TitansResolve": ([("ARMOR", "Base_Armor"), ("AS", "Base_AttackSpeedMinusOne")], "TITANS", ["ADAPPerStack", "MaxStacks", "MaxHPFullStacksMinusOne"], 3),
    "Bloodthirster": ([("AD", "BaseAD"), ("AP", "BaseAP"), ("MR", "BaseMagicResist"), ("VAMP", "BaseOmnivamp")], "BT", ["ShieldMaxHealthRatio", "ThresholdMaxHealthRatio", "AdditionalOmnivamp"], 3),
    "SpearOfShojin": ([("AD", "AttackDamage"), ("AP", "AbilityPower"), ("REGEN", "ManaPerSecond"), ("MANA_ATK", "ManaPerAttack")], None, [], 1),
    "SteraksGage": ([("AD", "BaseAD"), ("HP", "BaseHealth")], "STERAKS", ["ShieldMaxHealthRatio", "MaxHealthProcThreshold", "Duration"], 3),
    "Morellonomicon": ([("AP", "BaseAP"), ("HP", "BaseHealth"), ("REGEN", "BaseManaRegen")], "BURN", ["BurnAndWoundDuration", ("BurnPercent", .01)], 1),
    "SteadfastHeart": ([("ARMOR", "Base_Armor"), ("CRIT", "Base_CritChance"), ("HP", "Base_Health")], "STEADFAST", [("HighHealthIncomingDmgMod", .01), ("LowHealthIncDmgMod", .01)], 2),
    "SpiritVisage": ([("HP", "BaseHealth"), ("REGEN", "BaseManaRegen")], "VISAGE", [("MissingHealthRegen", .01)], 2),
    "LastWhisper": ([("AD", "AttackDamage"), ("AS", "AttackSpeedMinusOne"), ("CRIT", "CritChance")], "LW", [("SunderPercent", .01), "SunderDuration"], 0),
    "GuinsoosRageblade": ([("AP", "BaseAP"), ("AS", "BaseASMinusOne")], "RAGEBLADE", [("ASCounter", .01)], 0),
    "Crownguard": ([("AP", "AbilityPower"), ("ARMOR", "Armor"), ("HP", "Health"), ("HEALPOWER", "HealingShieldingMultiplier")], "CROWNGUARD", [("MaxHealthShieldPercent", .01), "ShieldDuration"], 2),
    "HandOfJustice": ([("AD", "ADBase"), ("AP", "APBase"), ("CRIT", "CritChanceBase"), ("REGEN", "ManaRegenBase")], "HOJ", ["ADBase", "OmnivampBase"], 3),
    "HextechGunblade": ([("AD", "BaseAD"), ("AP", "BaseAP"), ("REGEN", "BaseManaRegen"), ("VAMP", "BaseOmnivamp")], "GUNBLADE", ["DamageToHealRatio"], 1),
    "InfinityEdge": ([("AD", "AttackDamage"), ("CRIT", "CriticalStrikeChance"), ("PRECISION", 1)], None, [], 0),
    "JeweledGauntlet": ([("AP", "Base_AP"), ("CRIT", "Base_CritChance"), ("PRECISION", 1)], None, [], 1),
    "Deathblade": ([("AD", "AttackDamage"), ("AD_MULT", "ADMultiplierMinusOne")], None, [], 0),
    "DragonsClaw": ([("MR", "MagicResist"), ("HP_PCT", "MaxHealthMultiplierMinusOne")], "DCLAW", ["PercentHealthHeal"], 2),
    "VoidStaff": ([("AP", "Base_AP"), ("AS", "Base_AttackSpeedMinusOne"), ("REGEN", "Base_ManaPerSecond")], "VOID", [("ShredPercent", .01), "ShredDuration"], 1),
    "BlueBuff": ([("AD", "Base_AD"), ("AP", "Base_AP"), ("REGEN", "ManaRegen"), ("MANA0", "StartingMana")], None, [], 1),
    "ProtectorsVow": ([("ARMOR", "Armor"), ("MR", "MR"), ("REGEN", "ManaRegen"), ("MANA0", "StartingMana")], "PROTECTOR", ["ProcShield%MaxHealth", "Proc%HealthThreshold", "ProcGainMana"], 2),
    "BrambleVest": ([("ARMOR", "ArmorBase"), ("HP_PCT", "MaxHealthMultiplierMinusOne")], "BRAMBLE", ["MagicDamageWhenHit", "Cooldown", "AADamageReductionInverted"], 2),
    "KrakensFury": ([("AD", "Base_AD"), ("AS", "Base_ASMinusOne"), ("MR", "Base_MR")], "KRAKEN", [("ADCounter", .01), "Bonus_AS", "MaxStacks"], 0),
    "SunfireCape": ([("ARMOR", "Armor"), ("HP", "MaxHealth"), ("HP_PCT", "MaxHealthMultiplierMinusOne")], "SUNFIRE", ["BurnWoundDuration", "BurnWoundFrequency", ("BurnPercent", .01)], 2),
    "Quicksilver": ([("AS", "Base_AttackSpeedMinusOne"), ("CRIT", "Base_CritChance"), ("MR", "Base_MagicResist")], "QSS", ["EffectDuration", "StacksToAtkSpdMinusOne"], 0),
    "IonicSpark": ([("AP", "Base_AP"), ("HP", "Base_Health"), ("MR", "Base_MR")], "IONIC", ["ShredPercent", "EnemyCastManaAsDamagePercent"], 2),
    "Evenshroud": ([("HP", "HealthMax"), ("MR", "MagicResist")], "EVENSHROUD", [("SunderPercent", .01), "ArmorOnBattleStart", "OnBattleStartEffectDuration", "HexRange"], 2),
    "GargoyleStoneplate": ([("ARMOR", "Armor"), ("MR", "MagicResist"), ("HP", "HealthMax")], "GARGOYLE", ["ArmorPerTargetingEnemy"], 2),
    "ThiefsGloves": ([("CRIT", "Base_CritChance"), ("HP", "Base_Health")], "THIEF", [], 3),
    "AdaptiveHelm": ([("MR", "MagicResistBase"), ("REGEN", "ManaRegenBase")], "HELM", ["ManaMultiplierFromAllSources", "ArmorForTanksandFighters", "ADForOthers"], 1),
    "EdgeOfNight": ([("AD", "AttackDamage"), ("AP", "AbilityPower"), ("ARMOR", "Armor"), ("AS", "AttackSpeedMinusOne")], "EDGE", ["HPPercentageToProcAt", "MissingHPHeal", "UntargetableDuration"], 3),
    "GiantSlayer": ([("AD", "AttackDamage"), ("AP", "AbilityPower"), ("AS", "AttackSpeedMinusOne")], "GSLAYER", ["AmpRatioAgainstTanks"], 0),
    "StrikersFlail": ([("AS", "Base_AttackSpeedMinusOne"), ("CRIT", "Base_CritChance"), ("AMP", "Base_DamageAmp"), ("HP", "Base_Health")], "STRIKER", ["DABuff", "MaxStacks"], 0),
    "NashorsTooth": ([("AP", "AbilityPowerBase"), ("AS", "AttackSpeedBaseMinusOne"), ("CRIT", "CritChance"), ("HP", "HealthBase")], "NASHOR", ["ManaPerAttack", "ManaPerAttack_BonusOnCrit"], 1),
    "RedBuff": ([("AS", "Base_AttackSpeedMinusOne"), ("AMP", "Base_DamageAmp")], "BURN", ["Duration", ("Burn", .01)], 0),
}
ARTI = {   # artifacts and support items
    "Artifact_DeathsDefiance": ([("ARMOR", "Armor"), ("AD", "AttackDamage"), ("AS", "AttackSpeedMinusOne"), ("VAMP", "Omnivamp")], "DEATHS", ["DamageToDefer", "DamageOverTimeDuration"], 3), "Artifact_Mittens": ([("AS", "AttackSpeedMinusOne"), ("AMP", "DamageAmp")], "MITTENS", [], 0), "Artifact_RapidFireCannon": ([("AS", "AttackSpeedMinusOne"), ("AMP", "DamageAmpMinusOne"), ("RANGE", "BaseRangeIncrease")], "RFC", ["RangeIncreaseOnKill"], 0),
    "Artifact_InfinityForce": ([("AP", "AbilityPower"), ("ARMOR", "Armor"), ("AD", "AttackDamage"), ("AS", "AttackSpeedMinusOne"), ("HP", "Health"), ("MR", "MagicResist")], None, [], 3), "Artifact_MogulsMail": ([("HP", "Health")], "MOGUL", ["MaxStacks", "HealthPerStack", "GoldFrequency", "ArmorPerStack"], 2), "Artifact_GoldCollector": ([("AD", "AttackDamage"), ("CRIT", "CriticalStrikeChance")], "COLLECTOR", ["ExecuteThreshold", "GoldDropChance"], 0), "Artifact_GamblersBlade": ([("AS", "AttackSpeedMinusOne")], "GAMBLER", ["ScalingAttackSpeed", "MaxCoinScaling", "ChanceToDropCoin"], 0),
    "Artifact_HorizonFocus": ([("ARMOR", "Base_Armor"), ("HP", "Base_Health"), ("MR", "Base_MagicResist"), ("REGEN", "Base_ManaPerSecond")], "HORIZON", ["HealthPercentDamage"], 2), "Artifact_LichBane": ([("AP", "AbilityPower"), ("AS", "AttackSpeedMinusOne")], "LICH", ["ProcDamage"], 1), "Artifact_TheIndomitable": ([("ARMOR", "ArmorBasE"), ("MR", "MagicResistBase"), ("HP", "HealthMaxBase"), ("HP_PCT", "HealthMaxPercentMinusOne")], "INDOM", [], 2), "Artifact_Dawncore": ([("AP", "AbilityPower"), ("AD", "AttackDamage"), ("REGEN", "ManaRegen")], "DAWNCORE", ["FlatMaxManaReduction", ("ReductionOnSpellcastPercent", .01), "MinimumMana"], 1),
    "Artifact_NavoriFlickerblade": ([("AP", "AbilityPower"), ("AS", "AttackSpeedMinusOne")], "FLICKER", ["StackingAttackSpeedMinusOne", "StackingAttackDamage", "AttacksPerADAPBuff"], 0), "Artifact_LightshieldCrest": ([("ARMOR", "Armor"), ("MR", "MagicResist")], "CREST", ["ShieldFrequency", "PercentHealthShield", "AllyShieldDuration"], 2), "Artifact_LudensTempest": ([("AP", "AbilityPower"), ("AD", "AttackDamage")], "LUDEN", ["OverkillDamageRatio", "BonusFlatDamage"], 1), "Artifact_Fishbones": ([("AD", "AttackDamage"), ("AS", "AttackSpeedMinusOne"), ("RANGE", "BaseRangeIncrease")], "FISHBONES", [], 0),
    "Artifact_SeekersArmguard": ([("AP", "AbilityPower"), ("ARMOR", "Armor"), ("MR", "MagicResist"), ("VAMP", "Omnivamp")], "SEEKER", ["TakedownArmor", "TakedownAbilityPower"], 1), "Artifact_StatikkShiv": ([("AP", "AbilityPower"), ("AS", "AttackSpeedMinusOne")], "STATIKK", ["BaseDamage", "APScalar", "NumTargets"], 1), "Artifact_WitsEnd": ([("ARMOR", "Armor"), ("AS", "AttackSpeedMinusOne"), ("HP", "Health"), ("MR", "MagicResist")], "WITSEND", ["OnHitDamage", ("MagicVampPercent", .01)], 3), "Artifact_ZhonyasParadox": ([("AP", "AbilityPower"), ("ARMOR", "Armor"), ("MR", "MagicResist")], "ZHONYA", ["HealthRatioThreshold", "InvulnerableDuration"], 1),
    "Artifact_SilvermereDawn": ([("ARMOR", "Armor"), ("AD", "AttackDamage"), ("MR", "MagicResist"), ("VAMP", "Omnivamp")], "SILVERMERE", ["AttackSpeedCap", "StunDuration"], 3), "Artifact_TitanicHydra": ([("AD", "AttackDamage"), ("AS", "AttackSpeedMinusOne"), ("HP", "HealthMax")], "HYDRA", ["PercentHealthBonusDamage", "PercentADBonusDamage"], 3), "Item_Artifact_TalismanOfAscension": ([("AD", "ADBase"), ("AP", "APBase"), ("HP", "HealthBase")], "TALISMAN", ["DelayBeforeBuff", "HealthMultiplierBuff", "DamageAmpBuff", "ManaGen"], 3), "Artifact_Hullcrusher": ([("ARMOR", "ArmorBase"), ("MR", "MRBase")], "HULL", ["HealthBonus", "ADBonus"], 2),
    "Artifact_BlightingJewel": ([("AP", "AbilityPowerMultiplier"), ("REGEN", "ManaRegenBase")], "BLIGHT", ["MagicResistShred", "ManaGain", "DOTCooldown"], 1), "Artifact_CappaJuice": ([("AD", "Base_AD"), ("AP", "Base_AP"), ("AS", "Base_ASMinusOne")], "CAPPA", ["ADPerStack"], 0), "Artifact_VoidGauntlet": ([("DR", "DurabilityBaseInverted"), ("HP", "HealthBase")], "VOIDG", ["HealthStoreInitial", "HealthStoreTickAmount"], 2), "Artifact_AegisOfDawn": ([("ARMOR", "BaseArmor"), ("HP", "BaseHealth")], "DAWN", ["AOEFrequency", "ArmorSteal", "StageScalingMultiplier"], 2), "Artifact_AegisOfDusk": ([("MR", "BaseMR"), ("HP", "BaseHealth")], "DUSK", ["Frequency", "MRSteal", "MRDamagePercent"], 2),
    "Artifact_EternalPact": ([("AP", "Base_AP"), ("REGEN", "Base_ManaPerSecond")], "PACT", ["Frequency", "ShieldPercentOfAP", "ManaRegenOnDeath", "APOnDeath"], 1), "Artifact_HellfireHatchet": ([("HP", "BaseHP"), ("VAMP", "BaseOmnivamp")], "HATCHET", ["PercentHPDamage", "AttackSpeedPerMissingHealthPercent"], 3), "Artifact_ForbiddenIdol": ([("HP", "Health"), ("REGEN", "ManaRegen")], "IDOL", ["ShieldConversionPercent"], 2), "Artifact_Manazane": ([("AD", "AttackDamage"), ("AP", "AbilityPower"), ("REGEN", "ManaRegen")], "MANAZANE", ["CastManaGain", "CastManaGainDuration"], 1),
    "ZekesHerald": ([("HP", "Health")], "ZEKE", ["AllyASMinusOne"], 2), "RanduinsOmen": ([("HP", "Health")], "RANDUIN", ["AllyResists"], 2), "ChaliceOfPower": ([("HP", "Health")], "CHALICE", ["AllyAP", "AllyMana"], 2), "ZZRotPortal": ([("HP", "Health")], "ZZROT", [], 2),
}
EMB_EXTRA = {"DA_Frontman19": ("EMB_FRONT", ["EmpoweredAttackCadence", "PercentHealthDamage"]), "DA_Swiftstriker19": ("EMB_SWIFT", ["OnHitTrueDamage"]), "DA_Mosher19": ("EMB_SLAYER", ["EnemyHealthBasedDamageIncrease"]), "DA_Renegade19": ("EMB_RENEGADE", ["EmpoweredCritDamageChance", "EmpoweredAdditionalCritDamage"]), "DA_Juggernaut19": ("EMB_JUGG", ["DamageAmpPer1000Health"]), "DA_Choreographer19": ("EMB_CHOREO", ["IncomingHealShieldBonus", "BackAttackSpeedMultiplierMinusOne"]), "DA_Bodyguard19": ("EMB_BODY", ["ResistConversionRatio"]), "DA_Virtuosos19": ("EMB_CLASSIC", ["CaptivateDuration"]), "DA_Arcanist19": ("EMB_ARCANIST", ["ManaOnKill"]), "DA_Heartsteel19": ("EMB_HEART", ["BiasStatPercentage"]), "DA_Manager19": ("EMB_MANAGER", ["EmblemMaxManaPercent"]), "DA_Prodigy19": ("EMB_PRODIGY", ["HealthGainPercent", "PerXManaSpent"])}
# Radiant items that spell a field differently, and one effect only their text gives (Edge of Night heals all missing health).
RAD_NAMES = {"HighHealthIncomingDmgMod": "HighHealthIncDmgMod", "ArmorForTanksandFighters": "ArmorForTanksAndFighters", "ManaPerAttack_BonusOnCrit": "ManaPerAttack_BonusCritical"}
RAD_TEXT = {"EdgeOfNight": {"MissingHPHeal": 1}}
EMB_STAT = [("AD", "EmblemAD"), ("AP", "EmblemAP"), ("AS", "EmblemAS"), ("ARMOR", "EmblemArmor"), ("CRIT", "EmblemCritChance"), ("AMP", "EmblemDA"), ("DR", "EmblemDR"), ("HP", "EmblemHealth"), ("MR", "EmblemMR"), ("REGEN", "EmblemManaRegen"), ("VAMP", "EmblemOmnivamp")]
# The traits that are classes; every other trait is a band or belongs to one champion.
CLASSES = ["Arcanist", "Renegade", "Hitmaker", "Bodyguard", "Frontman", "Choreographer", "Encore", "Juggernaut", "Manager", "Mosher", "Prodigy", "Swiftstriker", "Trickshot"]
CROWNS = ["TacticiansCrown", "TacticiansShield", "TacticiansCape"]
COMPS = [("BFSword", "AD", "AD%"), ("NeedlesslyLargeRod", "AP", "AP"), ("RecurveBow", "AS", "ASMinusOne"), ("TearOfTheGoddess", "REGEN", "ManaRegen"), ("ChainVest", "ARMOR", "Armor"), ("NegatronCloak", "MR", "MR"), ("GiantsBelt", "HP", "Health"), ("SparringGloves", "CRIT", "CritChance"), ("Spatula", None, None), ("FryingPan", None, None)]


def num(x):
    return f"{float(x):.6g}"


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("--json"); ap.add_argument("--set", default="TFTSet19"); ap.add_argument("--out", default=os.path.join(HERE, "set19.txt")); A = ap.parse_args()
    raw = open(A.json, "rb").read() if A.json else urllib.request.urlopen(URL, timeout=180).read()
    d = json.loads(raw); s = next(x for x in d["setData"] if x["mutator"] == A.set); by = {i["apiName"]: i for i in d["items"]}
    # Mana stays locked for at least one second after a cast; longer for channels and shields.
    FIT = json.load(open(os.path.join(HERE, "fit19.json")))["fit"] if os.path.exists(os.path.join(HERE, "fit19.json")) else {}
    CAST = json.load(open(os.path.join(HERE, "cast19.json"))); TAB = json.load(open(os.path.join(HERE, "tables19.json"))); WHENS = json.load(open(os.path.join(HERE, "augment_rounds19.json")))
    out, meta = [RULES], dict(units=[], traits=[], items=[])

    used = {t for c in s["champions"] for t in c["traits"]}; tid = {}
    for t in s["traits"]:
        if t["name"] not in used or not t["effects"]: continue
        tiers = OrderedDict()
        for e in t["effects"]:
            if t["apiName"] == "DA_KDA19" and e["minUnits"] >= 21: continue    # turns units into four-stars; not modelled
            if e["minUnits"] > 0: tiers.setdefault(e["minUnits"], e["variables"] or {})
        if not tiers: continue
        tid[t["name"]] = len(meta["traits"]); own, team = TRAIT.get(t["apiName"], ([], []))
        ln = [f"TRAIT {t['apiName']} {int(t['apiName'] == 'DA_KDA19')} {len(tiers)}"]
        for need, v in tiers.items():
            # The 19.2 hotfix raised this from 120% to 140%; the file has the new text but the old number.
            if t["apiName"] == "DA_Heartsteel19" and v["StanPercentIncrease"]: v["StanPercentIncrease"] = max(v["StanPercentIncrease"], v["StanIncreaseTooltip1"])
            def val(spec):
                f = spec[1]; x = f if isinstance(f, (int, float)) else v[f]
                if len(spec) > 2: x -= v[spec[2][1:]]
                return x
            o = [(ST[q[0]], val(q)) for q in own]; m = [(ST[q[0]], val(q)) for q in team]
            par = [(re.sub(r"\s", "_", k), x) for k, x in v.items() if isinstance(x, (int, float))]
            ln.append(f"{need} {len(o)} " + " ".join(f"{a} {num(b)}" for a, b in o) + f" {len(m)} " + " ".join(f"{a} {num(b)}" for a, b in m) + f" {len(par)} " + " ".join(f"{a} {num(b)}" for a, b in par))
        out.append(" ".join(ln)); meta["traits"].append(dict(id=t["apiName"], name=t["name"], tiers=list(tiers), stars=t["apiName"] == "DA_KDA19", unique=list(tiers) == [1]))

    uid = {}
    for c in sorted(s["champions"], key=lambda c: (c.get("price", c["cost"]), c["name"], c["apiName"])):
        st, cost = c["stats"], c.get("price") or c["cost"]; role = next(v for k, v in ROLE.items() if c["role"].endswith(k)); hp = st["hp"] or HP_FIX[c["apiName"]]
        pars = OrderedDict()
        for v in c["ability"]["variables"]:
            if v["value"] and all(x is not None for x in v["value"][1:5]): pars.setdefault(re.sub(r"\s", "_", v["name"].strip()), v["value"][1:5])
        aa = pars.get("AutoAttackDamage") or [st["damage"] * k for k in (1, 1.5, 2.25, 3.375)]
        ts = [tid[t] for t in c["traits"] if t in tid]; uid[c["apiName"]] = len(meta["units"])
        t = CAST[c["apiName"]]; anim = t["anim"]; cast = t["effect"] if t["effect"] is not None else anim * 0.45
        out.append(" ".join(["UNIT", c["apiName"], str(cost), str(role), str(int(st["range"]))] + [num(x) for x in (hp, st["damage"], st["attackSpeed"], st["armor"], st["magicResist"], st["initialMana"] or 0, st["mana"] or 0, st["critChance"], st["critMultiplier"], max(0.05, cast), 0, anim, max(1.0, t["lock"]), int(t["shield"]), FIT.get(c["apiName"], 0))] + [num(x) for x in aa] + [str(len(ts))] + [str(x) for x in ts] + ["0", str(len(pars))] + [f"{k} " + " ".join(num(x) for x in v) for k, v in pars.items()]))
        nm = c["name"] + (" (K/DA)" if c["apiName"] == "DA_AkaliKDA19" else " (True Damage)" if c["apiName"] == "DA_Akali_TrueDamage19" else "")
        meta["units"].append(dict(id=c["apiName"], name=nm, cost=cost, role=c["role"], range=int(st["range"]), traits=ts, ability=c["ability"]["name"]))

    cid, iid = {}, {}
    def item(n, a, b, kind, trait, proc, pv, fit, sv, name):
        # kind: 0 component, 1 finished, 2 emblem, 3 radiant, 4 artifact, 5 crown
        iid[n] = len(meta["items"]); pv = list(pv) + [0] * (4 - len(pv)); sv = [(k, v) for k, v in sv if v]
        out.append(f"ITEM {n} {a} {b} {kind} {trait} {PR[proc or 'NONE']} " + " ".join(num(x) for x in pv) + f" {fit} {len(sv)} " + " ".join(f"{k} {num(v)}" for k, v in sv)); meta["items"].append(dict(id=n, name=name, comp=[a, b] if a >= 0 else None, kind=kind, trait=trait))
    def spec(e, stats, fields):
        pick = lambda f: (e[f[0]] or 0) * f[1] if isinstance(f, tuple) else (e[f] or 0)
        return [(ST[k], f if isinstance(f, (int, float)) else (e[f] or 0)) for k, f in stats], [pick(f) for f in fields]
    for i, (n, stat, f) in enumerate(COMPS):
        e = by["DA_Component_" + n]["effects"]; cid[n] = i; item(n, -1, -1, 0, -1, None, [], 1 if stat in ("AP", "REGEN") else 2 if stat in ("HP", "ARMOR", "MR") else 0, [(ST[stat], e[f])] if stat else [], by["DA_Component_" + n]["name"])
    pair = lambda it: [cid[re.sub(r".*_", "", q)] for q in it["composition"]]
    for n, (stats, pr, fields, fit) in ITEMS.items():
        it = by["DA_" + n]; sv, pv = spec(it["effects"], stats, fields); item(n, *pair(it), 1, -1, pr, pv, fit, sv, it["name"])
    assert len(ITEMS) == 36, len(ITEMS)
    for n in CROWNS: it = by["DA_" + n]; item(n, *pair(it), 5, -1, None, [], 3, [], it["name"])
    tapi = {t["id"]: i for i, t in enumerate(meta["traits"])}; alias = {"IllBeats": "Illbeats", "Oceansong": "OceanSong"}
    for n in s["items"]:
        m = re.fullmatch(r"DA_(\w+)19_Emblem|TFT_Emblem_CHANGEME", n)
        if not m or n not in by: continue
        it = by[n]; tr = "DA_Prodigy19" if n.startswith("TFT_") else "DA_" + alias.get(m[1], m[1]) + "19"
        if tr not in tapi: print("no trait for", n); continue
        e = it["effects"]; pr, fields = EMB_EXTRA.get(tr, (None, [])); c = it.get("composition") or []; item("Emblem_" + tr[3:-2], *(pair(it) if len(c) == 2 else (-1, -1)), 2, tapi[tr], pr, [e.get(f) or 0 for f in fields], 3, [(ST[k], e.get(f) or 0) for k, f in EMB_STAT], it["name"])
    for n, (stats, pr, fields, fit) in ITEMS.items():
        it = by.get("DA_" + n + "Radiant") or by.get("DA_" + n + "_Radiant")
        if not it: print("no radiant", n); continue
        e, base = dict(it["effects"]), by["DA_" + n]["effects"]
        e.update(RAD_TEXT.get(n, {}))
        for k, v in base.items():
            if e.get(k) is None: e[k] = v if e.get(RAD_NAMES.get(k)) is None else e[RAD_NAMES[k]]                     # fields the radiant version does not restate keep the normal value
        sv, pv = spec(e, stats, fields); item("Radiant_" + n, -1, -1, 3, -1, pr, pv, fit, sv, it["name"])
    for n, (stats, pr, fields, fit) in ARTI.items():
        it = by["DA_" + n]; sv, pv = spec(it["effects"], stats, fields); item(n, -1, -1, 4, -1, pr, pv, fit, sv, it["name"])

    ref = lambda x: x if isinstance(x, int) else uid.get(x, tapi.get(x))
    for u, lvl, kind, need, a, b, c in LOCKS: out.append(f"LOCK {uid[u]} {lvl} {kind} {need} {ref(a)} {ref(b)} {ref(c)}")
    import augments
    def clean(t, e):
        t = re.sub(r"<br\s*/?>", " ", t or ""); t = re.sub(r"<[^>]+>", "", t).replace("&nbsp;", " "); t = re.sub(r"%i:[A-Za-z]+%", "", t); t = re.sub(r"\{[^}]*\}", "", t)
        def r(m):
            k, mul = m[1], 1.0
            if "*" in k: k, q = k.split("*"); mul = float(q)
            v = e.get(k); return ("%.6g" % (v * mul)) if isinstance(v, (int, float)) else "?"
        return re.sub(r"\s+", " ", re.sub(r"@([^@]+)@", r, t)).strip()
    cname = {"BF Sword": 0, "Needlessly Large Rod": 1, "Recurve Bow": 2, "Tear Of The Goddess": 3, "Chain Vest": 4, "Negatron Cloak": 5, "Giant's Belt": 6, "Sparring Gloves": 7}
    ctx = dict(ST=ST, unit={u["name"]: i for i, u in enumerate(meta["units"])}, item=iid, itemname={x["name"]: i for i, x in enumerate(meta["items"]) if x["kind"] in (1, 4)}, trait=tapi, traitname={t["name"].lower(): i for i, t in enumerate(meta["traits"])}, compname=cname, table={k: i for i, k in enumerate(TAB["tables"])})
    augs, left = augments.build([by[a] for a in s["augments"] if a in by], ctx, clean); meta["augments"] = [dict(id=a["id"], name=a["name"], tier=a["tier"], text=a["text"]) for a in augs]
    for a in augs:          # rounds it can appear in (bits for 2-1, 3-2, 4-2) and a trait that must already be active
        w = WHENS.get(a["id"], {}); mask = sum(1 << ["2-1", "3-2", "4-2"].index(r) for r in w.get("rounds", []) if r in ("2-1", "3-2", "4-2")) or 7; m = re.match(r"the (.+?) trait active \(at least (\d+)", w.get("need", "")); t = ctx["traitname"].get(m[1].lower(), -1) if m else -1; k = int(m[2]) if m and t >= 0 else 0
        for s, c, v in (("holding no items", -2, 4), ("sharing one trait", -3, 4), ("not being low on Health", -4, 30)):      # other conditions; 30 health as low is a guess
            if s in w.get("need", ""): t, k = c, v
        out.append(f"AUG {a['id']} {a['tier']} {mask} {t} {k} {len(a['ops'])} " + " ".join(" ".join(num(x) for x in o) for o in a["ops"]))
    at = {a["id"]: i for i, a in enumerate(augs)}
    for a in augs:          # opening events that rule it out (bits), and augments it never appears together with
        w = WHENS.get(a["id"], {}); no = [at[x] for x in w.get("never_with", []) if x in at]; ev = sum(1 << e for e in w.get("not_in_events", []))
        if no or ev: out.append(f"CLASH {at[a['id']]} {ev} {len(no)} " + " ".join(map(str, no)))
    cl = [tapi[f"DA_{t}19"] for t in CLASSES]; out.append(f"CLASS {len(cl)} " + " ".join(map(str, cl)))
    W0, KI = augments.W["NOW"], augments.K; names = {}; tabs = list(TAB["tables"])
    for u in meta["units"]: names.setdefault(u["name"].split(" (")[0], uid[u["id"]])
    names["Akali"] = uid["DA_Akali_TrueDamage19"]
    def op(w):
        q = re.fullmatch(r"([a-z]+)(\d+)", w); f = lambda k, *v: [(W0, 0, KI[k], *(list(v) + [0] * (4 - len(v))))]
        if w == "x": return []
        if w == "golem": return f("HP", 10)
        if ":" in w: k, r = w.split(":", 1); r, _, n = r.partition("*"); n = int(n or 1); return f("TABLE", tabs.index("ORB_" + r), n) if k == "orb" else f("UNIT", names[r], 1, n) if k == "n" else f("ITEM", iid[r], n, -1, -1) if k == "i" else f("EMBLEM", tapi[[t for t in tapi if meta["traits"][tapi[t]]["name"] == r][0]], 1)
        if "*" in w:
            k, n = w.split("*"); n = int(n)
            if k[0] == "d": return f("DUP", int(k[1]), n)
            if k[0] == "t": return f("TUNIT", tapi["DA_TrueDamage19"], n)
            return f("RUNIT", int(k[1]), int(k[3]), n, -1)
        k, n = q[1], int(q[2]); return {"g": lambda: f("GOLD", n), "c": lambda: f("COMP", -1, n), "cu": lambda: f("COMP", -2, n), "ci": lambda: f("ITEM", -1, n, -1, -1), "rad": lambda: f("RADIANT", -1, n), "art": lambda: f("ITEM", -2, n, -1, -1), "em": lambda: f("EMBLEM", -1, n), "crown": lambda: f("TEAMSIZE", n), "spat": lambda: f("COMP", 8, n), "pan": lambda: f("COMP", 9, n), "roll": lambda: f("ROLL", n), "rm": lambda: f("REMOVER", n), "rf": lambda: f("REFORGER", n), "xp": lambda: f("XP", n)}[k]()
    for k, rows in TAB["tables"].items(): out.append(f"TABLE {k} {len(rows)} " + " ".join((lambda o: f"{r[0]} {r[1]} {len(o)} " + " ".join(" ".join(num(x) for x in z) for z in o))([z for w in r[2] for z in op(w)]) for r in rows))
    for g in TAB["collab"]: ids = [names[x] for x in g if x in names]; out.append(f"COLLAB {len(ids)} " + " ".join(map(str, ids)))
    # Comps real players finish with (op.gg, patch 19.2b): main trait, level to hold while rolling (0 for none), champions, then how many of the first ones carry items.
    R = json.load(open(os.path.join(HERE, "meta19.json"))); GO = {t["name"]: i for i, t in enumerate(meta["traits"])}; inm = {x["name"]: i for i, x in enumerate(meta["items"])}; seen = set(); meta["comps"] = []
    for c in R:
        us = [uid[u] for u, _ in c["units"] if u in uid]; key = tuple(sorted(us))
        if key in seen or c["games"] < 5000: continue
        seen.add(key); cnt = {}
        for u in us:
            for t in meta["units"][u]["traits"]:
                if len(meta["traits"][t]["tiers"]) > 1 and meta["traits"][t]["name"] not in ("Jazz", "R&B", "Manager", "EDM", "Collab"): cnt[t] = cnt.get(t, 0) + 1
        named = [i for n, i in GO.items() if n in c["title"] and i in cnt]; main = named[0] if named else max(cnt, key=cnt.get); hold = int(re.search(r"Reroll (\d)", c["title"])[1]) if c["reroll"] else 0
        out.append(f"META {main} {hold} {len(us)} " + " ".join(map(str, us)) + " " + (lambda w: f"{len(w)} " + " ".join(f"{u} {i}" for u, i in w))([(uid[u], inm[x]) for u, its in c["units"] for x in its if x in inm])); meta["comps"].append(dict(name=re.sub(r"^\[\] | (Reroll|Fast leveling) \d+$", "", c["title"]), main=main, hold=hold, units=us, place=c["place"], win=c["win"], top4=c["top4"], games=c["games"], items={str(uid[u]): i for u, i in c["units"] if i}))
    out += ["NPC " + " ".join(map(str, x)) for x in MONSTERS] + [f"CAMP {st} {rd} {len(ms)} " + " ".join(f"{u} {c}" for u, c in ms) for st, rd, ms in CAMPS]
    out += [f"CAR {st} {w} " + " ".join(cs) for st, w, cs in CAROUSELS] + ["CARITEM " + " ".join(map(str, x)) for x in CAR_ITEMS]
    print(len(augs), "augments;", "not used:", [x[0] for x in left])
    meta["locked"] = [uid[l[0]] for l in LOCKS]
    open(A.out, "w").write("\n".join(out) + "\n"); json.dump(meta, open(os.path.splitext(A.out)[0] + ".json", "w"), ensure_ascii=False, indent=0)
    print(f"{len(meta['units'])} champions, {len(meta['traits'])} traits, {len(meta['items'])} items -> {A.out}")


if __name__ == "__main__":
    main()
