"""Turn augment descriptions into effects the game layer can run.

Each augment becomes a list of (when, arg, kind, a, b, c, d). Most are read from
the description text, so new numbers after a patch are picked up; effects that
need their own rule are listed in SPECIAL. Augments that are only partly
understood are left out of the offers rather than offered with a wrong effect.
"""
import re

WHEN = ["NOW", "ROUND", "STAGE", "AFTER_ROUNDS", "NEXT_ROUNDS", "LEVEL", "LEVELUP", "AFTER_COMBATS", "EVERY_COMBATS", "WIN", "LOSS", "COMBAT", "CAROUSEL", "NEXT_STAGES", "NEXT_WINS", "NEXT_LOSSES", "AT", "ELIMS", "BELOW", "AFTER_WINS", "ATTACKS", "PHYS", "TAKEN", "MANA", "SWIFTATK"]
KIND = ["GOLD", "XP", "ROLL", "HP", "COMP", "ITEM", "EMBLEM", "RADIANT", "RUNIT", "UNIT", "TUNIT", "DUP", "PACK", "AUGMENT", "TEAMSIZE", "CAP", "NOINTEREST", "XPBONUS", "XPCOST", "FREEROLL", "STREAK", "STAT", "GROW", "COMBAT_FX", "HP_PER_INTEREST", "DOUBLE_LOSS", "FAST_STREAK", "NEXT_TIER", "PERM", "RULE", "TABLE", "REMOVER", "REFORGER", "TALLY", "BANK"]
W, K = {k: i for i, k in enumerate(WHEN)}, {k: i for i, k in enumerate(KIND)}
# Who a combat stat applies to. 100+trait: units of a trait. 200+item: holders of an item. 500+item: once per copy held. 900+component: once per component inside held items.
COND = {k: i for i, k in enumerate(["ALL", "BACK", "BACK2", "FRONT", "FRONT2", "BARE", "HOLDING", "FIVE", "MELEE", "CENTER", "EMBLEM3", "ONE", "UPTO4", "BOTTOMRIGHT", "TWINS", "BANDS", "PANS", "SAVED", "IDOL"])}
FX = {k: i + 1 for i, k in enumerate(["HEAL_ON_KILL", "MASS_STUN", "DROP", "ELECTRO", "CORRODE", "HUG", "VERTICAL", "DUMMY", "SKY", "PLOT", "COMEBACK", "MAD", "HOLDLINE", "BOXING", "PIT", "DUET", "DOUBLE", "ITEMHP", "TOWER", "OVERHEAL", "HERO", "STATUE", "RUNWILD", "MOREHEX", "ROWSHIELD", "ALONEROW", "SLAY", "SACRIFICE", "PINATA", "MOVEDUMMY", "TRUEBONUS", "GLASS", "FLIGHT", "MANAUP", "SERAPH", "REDEEM", "GUNHEAL", "HEARTS", "ROCKNITE", "IDOLGROW", "JAZZUP", "BIGSOLO", "SQUAD"])}
# What a growing bonus counts.
TL = {k: i + 1 for i, k in enumerate(["COMBATS", "TAKEDOWNS", "LIVED", "GIFTS", "EXECUTES", "BLING", "LEVEL", "ITEMS", "IDOL"])}
# Special rules of the economy layer.
RULE = {k: i + 1 for i, k in enumerate(["INVESTED", "KINGSLAYER", "LUCKYGLOVES", "CRAFTROLL", "CLEARMIND", "CLUTTERED", "SLAMMIN", "NOSCOUT", "THREESTAR1", "SHROOMS", "CLONING", "SALVAGE", "VIRTUE", "GOLDENEGG", "SPREE", "MIXITEMS", "MIXBENCH", "RECOMB", "NO3STAR", "DICE", "CHAOS", "COOKPOT", "STATCONS", "AIMHIGH", "HIGHROLL", "STARPOWER", "LADDER", "WARPATH", "PILFER", "PYRAMID", "QUEST", "CHEAT", "SOLO", "WEIGHT", "BONUSORB", "BAREGOLD", "TIMESKIP", "EXPEDITION", "TREASURE", "REFORGE", "DUMMYSELF", "DANCE", "MGRGOLD", "ITSME", "SLICE", "NOPICK", "FIRSTPICK", "UNLOCK", "TWINCOPY", "DRAGON"])}
STAT = {"max health": "HP_PCT", "health": "HP", "attack damage": "AD", "ability power": "AP", "attack speed": "AS", "armor": "ARMOR", "magic resist": "MR", "critical strike chance": "CRIT", "critical strike damage": "CRITDMG", "mana regen": "REGEN", "durability": "DR", "damage amp": "AMP", "omnivamp": "VAMP", "mana": "MANA0", "precision": "PRECISION"}

SKIP = re.compile(r"PyramidScheme_Level")      # weaker copies handed to opponents, created by the first one


def special(n, e, ctx):
    """Effects that the text reader cannot express. Returns ops or None."""
    st, unit, item, trait = ctx["ST"], ctx["unit"], ctx["item"], ctx["trait"]; N = lambda k, *a: ("NOW", 0, k, *a); S = lambda cond, stat, v, t=0: N("STAT", COND[cond] if isinstance(cond, str) else cond, st[stat], v, t)
    fx = lambda k, *a: N("COMBAT_FX", FX[k], *a); rule = lambda k, *a: N("RULE", RULE[k], *a); TR = lambda t: 100 + trait[t]; HI = lambda i: 200 + item[i]; EACH = lambda i: 500 + item[i]; MADE = lambda c: 900 + c; tab = ctx["table"]; table = lambda k: N("TABLE", tab[k], 1); tally = lambda cond, stat, v, src, step=0: ("NOW", step, "TALLY", COND[cond] if isinstance(cond, str) else cond, st[stat], v, TL[src]); orb = lambda n: N("TABLE", -1, n); G = lambda v: N("GOLD", v)
    T = {
        "LevelUp": lambda: [N("XPBONUS", 2), N("XP", 8)], "HedgeFund": lambda: [G(22), N("CAP", 5)], "WorththeWait": lambda: [N("RUNIT", 1, 1, 1, -2), ("ROUND", 0, "RUNIT", 0, 1, 1, -3)], "WorththeWaitII": lambda: [N("RUNIT", 2, 1, 2, -2), ("ROUND", 0, "RUNIT", 0, 1, 1, -3)],
        "PatientStudy": lambda: [("WIN", 0, "XP", 2), ("LOSS", 0, "XP", 3)], "GlassCannon_Gold": lambda: [fx("GLASS", e["StartingHP_Gold"]), S("BACK", "AMP", e["DamageAmp_Gold"])], "GlassCannon_Silver": lambda: [fx("GLASS", e["StartingHP"]), S("BACK", "AMP", e["DamageAmp"])], "CalledShot": lambda: [N("STREAK", 4), G(4)],
        "InvestmentStrategy": lambda: [N("HP_PER_INTEREST", 10), N("CAP", 2), G(6)], "InvestmentStrategyI": lambda: [N("HP_PER_INTEREST", 8), G(3)], "InvestedPlus": lambda: [G(26), rule("INVESTED")], "InvestedPlusPlus": lambda: [G(45), rule("INVESTED")],
        "HealingOrbsI": lambda: [fx("HEAL_ON_KILL", 250)], "HealingOrbsII": lambda: [fx("HEAL_ON_KILL", 575)], "ShoppingSpree": lambda: [rule("SPREE"), G(7)], "SwordOverflow": lambda: [N("COMP", 0, 4), S(MADE(0), "AS", e["AttackSpeedPerSword"])], "BeltOverflow": lambda: [N("COMP", 6, 4), S(MADE(6), "HP", e["BonusHealthPerBelt"])], "WandOverflow": lambda: [N("COMP", 1, 4), S(MADE(1), "AS", e["AttackSpeedPerRod"])],
        "UpwardMobility": lambda: [N("XPCOST", 1), ("LEVELUP", 0, "HP", 2), ("LEVELUP", 0, "ROLL", 2)], "PrismaticTicket": lambda: [N("FREEROLL", .45)], "PatienceIsAVirtue": lambda: [N("ROLL", 5), rule("VIRTUE")], "Kingslayer": lambda: [rule("KINGSLAYER"), G(1)],
        "CaretakersFavor": lambda: [("LEVEL", l, "COMP", -2, 1) for l in (5, 6, 7, 8)], "YoungAndWildAndFree": lambda: [G(5), rule("FIRSTPICK")], "HardBargain": lambda: [rule("NOPICK"), ("CAROUSEL", 0, "HP", 6), ("CAROUSEL", 0, "GOLD", 8)], "FocusedFire": lambda: [S("ALL", "AD", .10), N("GROW", 0, st["AD"] + 100 * e["Timer"], e["StackAD"], 99)],
        "MakeshiftArmorI": lambda: [S("BARE", "ARMOR", 30), S("BARE", "MR", 30)], "MakeshiftArmorII": lambda: [S("BARE", "ARMOR", 55), S("BARE", "MR", 55)], "CryMeARiver": lambda: [N("COMP", 3, 1), S("ALL", "REGEN", 1), S("ALL", "REGEN", 2, 12)], "GroupHugI": lambda: [fx("HUG", 7)], "GroupHugII": lambda: [fx("HUG", 10)],
        "ExtraBuckles": lambda: [N("COMP", 6, 1), ("TAKEN", e["DamageTakenReq"], "COMP", 6, 2)], "BackupBows": lambda: [N("COMP", 2, 1), ("ATTACKS", e["AttackCount"], "COMP", 2, 2)], "CarveAPath": lambda: [N("COMP", 0, 1), ("PHYS", e["PhysicalDamageUntilCompletion"], "COMP", 0, 2)], "FlowingTears": lambda: [N("COMP", 3, 1), ("MANA", e["CompletionManaRequired"], "COMP", 3, 2)], "WovenMagic": lambda: [N("COMP", -1, 1)] + [("MANA", e["ManaPerComponent"] * (k + 1), "COMP", -1, 1) for k in range(int(e["NumberOfComponents"]))],
        "GoldenEgg": lambda: [rule("GOLDENEGG", 11)], "LuckyGloves": lambda: [rule("LUCKYGLOVES"), N("COMP", 7, 2), G(4)], "LuckyGlovesPlus": lambda: [rule("LUCKYGLOVES"), N("COMP", 7, 2), ("AFTER_COMBATS", 4, "COMP", 7, 1)], "Slammin": lambda: [G(3), rule("SLAMMIN", 2)], "SlamminPlus": lambda: [G(4), N("XP", 10), rule("SLAMMIN", 2)], "CraftedCrafting": lambda: [rule("CRAFTROLL", 2)],
        "SalvageBin": lambda: [N("ITEM", -1, 1, -2, -1), ("AFTER_COMBATS", 8, "COMP", -1, 1), rule("SALVAGE")], "SalvageBinPlus": lambda: [N("ITEM", -1, 1, -2, -1), ("AFTER_COMBATS", 4, "COMP", -1, 1), rule("SALVAGE")], "ClearMind": lambda: [rule("CLEARMIND", 3)], "ClutteredMind": lambda: [N("RUNIT", 1, 1, 4, -1), rule("CLUTTERED", 3)],
        "CelestialBlessingI": lambda: [S("ALL", "VAMP", .12), fx("OVERHEAL", 200)], "CelestialBlessingII": lambda: [S("ALL", "VAMP", .18), fx("OVERHEAL", 400)], "CelestialBlessingIII": lambda: [S("ALL", "VAMP", .25), fx("OVERHEAL", 1000)], "AdvancedLoan": lambda: [G(24), N("NEXT_TIER", -1)], "AdvancedLoanPlus": lambda: [G(33), N("NEXT_TIER", -1)], "AugmentedPower": lambda: [N("NEXT_TIER", 1)],
        "ForgeAFriend": lambda: [rule("THREESTAR1"), G(5)], "ConstructACompanion": lambda: [rule("THREESTAR1"), G(2)], "HoldTheLine": lambda: [fx("HOLDLINE", .11)], "FindYourCenter": lambda: [S("CENTER", "AMP", .15), S("CENTER", "HP_PCT", .25)], "LegionOfThrees": lambda: [N("EMBLEM", -1, 1), S("EMBLEM3", "HP", 150), S("EMBLEM3", "AS", .12)],
        "LateGameScaling": lambda: [("ROUND", 1, "XP", 2), S("FIVE", "HP_PCT", .12), S("FIVE", "AS", .12)], "BodyguardTraining": lambda: [S("ALL", "ARMOR", e["ArmorBonus"]), S("ALL", "MR", e["MRBonus"]), tally("ALL", "ARMOR", e["PlayerLevelBonus"], "LEVEL"), tally("ALL", "MR", e["PlayerLevelBonus"], "LEVEL")], "SpeedyDoubleKill": lambda: [N("ITEM", item["GuinsoosRageblade"], 1, -1, -1), ("ELIMS", e["NumEliminationsRequired"], "GOLD", e["GoldAmount"])], "ForgedInStrength": lambda: [N("ITEM", -2, 1, -2, -1), ("BELOW", e["Health"], "ITEM", -2, 1, -2, -1), ("BELOW", e["Health"], "ITEM", -1, 1, -2, -1), ("BELOW", e["Health"], "COMP", -1, 3)],
        "SoulAwakening": lambda: [N("GROW", 0, st["AD"], .015, 10), N("GROW", 0, st["AP"], .015, 10), fx("TRUEBONUS", e["MaxStacksNum"], e["TrueDamage"])], "PromisedProtection": lambda: [N("ITEM", item["ProtectorsVow"], 1, -1, -1), S(EACH("ProtectorsVow"), "HP", e["FlatHP"]), fx("MANAUP", item["ProtectorsVow"], e["IncomingManaIncreasePercentage"])], "SeraphimsStaff": lambda: [N("ITEM", item["ArchangelsStaff"], 1, -1, -1), fx("SERAPH", e["APThresholdMinusOne"], e["ManaPerSecond"])], "ArcaneViktory": lambda: [fx("MASS_STUN", 8, 18, 1.5)],
        "Hustler": lambda: [N("NOINTEREST"), ("ROUND", 1, "GOLD", 3), G(3)], "SliceOfLife": lambda: [rule("SLICE")], "WeStickTogether": lambda: [N("EMBLEM", -4, 1), N("ITEM", -1, 1, -1, -1), S("SAVED", "AS", e["AttackspeedMinusOne"])], "ElectrochargeI": lambda: [fx("ELECTRO", 25, 80)], "ElectrochargeII": lambda: [fx("ELECTRO", 55, 110)], "DoubleTrouble": lambda: [fx("DOUBLE", .3, 30), rule("TWINCOPY")],
        "EarlyLearnings": lambda: [S("ALL", "AD", .03), S("ALL", "AP", .03), S("ONE", "AD", .03), S("ONE", "AP", .03)] + [tally(w, s, e["Buff"], "COMBATS") for w in ("ALL", "ONE") for s in ("AD", "AP")], "BaronsLair": lambda: [N("ITEM", -1, 1, -1, 2), N("GROW", 0, st["AD"], e["Stats"], -e["StartSeconds"]), N("GROW", 0, st["AP"], e["Stats"], -e["StartSeconds"])], "HeartOfSteel": lambda: [N("ITEM", item["SteadfastHeart"], 1, -1, -1), tally(EACH("SteadfastHeart"), "HP", e["MaxHealthGain"], "LIVED")], "CursedCrown": lambda: [N("TEAMSIZE", 2), N("DOUBLE_LOSS")], "Corrosion": lambda: [fx("CORRODE", 3)], "BoxingLessons": lambda: [fx("BOXING", 30)],
        "Ascension": lambda: [S("ALL", "AMP", .35, 12)], "PartialAscension": lambda: [S("ALL", "AMP", .20, 12)], "NoScoutNoPivot": lambda: [rule("NOSCOUT"), tally("ALL", "HP_PCT", e["PostCombatHealthBoost"], "COMBATS"), tally("ALL", "AD", e["PostCombatAdBoost"], "COMBATS"), tally("ALL", "AP", e["PostCombatApBoost"], "COMBATS")], "GildedSteel": lambda: [N("RUNIT", 5, 1, 2, -1), S("UPTO4", "DR", .08)], "Replication": lambda: [N("COMP", -2, 1, 1), ("NEXT_ROUNDS", 2, "COMP", -2, 1, 2)], "DuoQueue": lambda: [N("RUNIT", 5, 1, 2, -1), N("COMP", -1, 2, 1)], "SweetTreats": lambda: [N("ITEM", -2, 1, -1, -1), fx("ITEMHP", 16)], "SpiritOfRedemption": lambda: [N("ITEM", item["SpiritVisage"], 1, -1, -1), fx("REDEEM", e["PercentMissingHealth"], e["TimeIntervalSeconds"])],
        "DeadlierBlades": lambda: [N("ITEM", item["Deathblade"], 1, -1, -1), tally(EACH("Deathblade"), "AD", e["AttackDamagePercent"], "TAKEDOWNS")], "DeadlierCaps": lambda: [N("ITEM", item["RabadonsDeathcap"], 1, -1, -1), tally(EACH("RabadonsDeathcap"), "AP", e["AbilityPowerPercent"], "TAKEDOWNS"), S(EACH("RabadonsDeathcap"), "REGEN", e["ManaGen"])], "FeelingLucky": lambda: [G(e["GoldUpFront"]), table("LUCKY")], "ComebackStory": lambda: [fx("COMEBACK", 4, .004)], "LuxurySubscription": lambda: [(w, a, *o) for w, a in (("NOW", 0), ("NEXT_STAGES", 2)) for o in (("RUNIT", 5, 1, 1, -1), ("RUNIT", 1, 2, 1, -1), ("GOLD", 5))],
        "ComponentQuest": lambda: [N("COMP", -3, 1), G(1), ("NEXT_WINS", 7, "COMP", -3, 1), ("AFTER_WINS", 7, "GOLD", 1)], "ThreeStepsAhead": lambda: [("NEXT_LOSSES", 3, "RUNIT", 5, 1, 1, -1), ("NEXT_LOSSES", 3, "COMP", -1, 2)], "VerticalityI": lambda: [fx("VERTICAL", .01, 1.5)], "VerticalityII": lambda: [fx("VERTICAL", .02, 2)], "VerticalityIII": lambda: [fx("VERTICAL", .035, 3)], **{"CapitalGains" + k: (lambda: [G(e["StartingGold"]), ("AT", 10 * e["Stage"] + e["Round"], "BANK", e["InterestRatio"])]) for k in ("I", "II")},
        "QuickStreaks": lambda: [N("FAST_STREAK"), G(2)], "BirthdayPresent": lambda: [("LEVELUP", 0, "RUNIT", -4, 2, 1, -1), ("LEVELUP", 0, "GOLD", 1)], "URF": lambda: [N("COMP", 8, 1), S("PANS", "AS", e["AS"]), S("PANS", "REGEN", e["ManaRegen"])], "MissedConnections": lambda: [N("RUNIT", 1, 1, 15, -4)], "PlotArmor": lambda: [fx("PLOT", 10, 40)], "ItsMeBaby": lambda: [S("BOTTOMRIGHT", "AMP", .15), S("BOTTOMRIGHT", "AS", .15), rule("ITSME", e["TakedownsPerGold"])],
        "CyberneticUplink_Gold": lambda: [S("HOLDING", "HP", 100), S("HOLDING", "REGEN", 2), N("COMP", 3, 1)], "CyberneticImplants_Gold": lambda: [S("HOLDING", "HP", 100), S("HOLDING", "AD", .15), N("COMP", 0, 1)], "MadScience": lambda: [fx("MAD")], "IonicSpark19_LightUpTheSky": lambda: [fx("SKY", .05, .01), N("UNIT", unit["Elise"], 1, 1), N("UNIT", unit["Yunara"], 1, 1), N("UNIT", unit["Annie"], 1, 1)],
        "IonicSpark19_ForeverBurningBrighter": lambda: [*[q for s in ("AD", "AP") for q in (S(TR("DA_IonicSpark19"), s, e["BaseBonusPercent"] / 100), tally(TR("DA_IonicSpark19"), s, e["BonusPercentPerStep"] / 100, "GIFTS", e["GiftsPerStep"]))], N("UNIT", unit["Elise"], 1, 1), N("UNIT", unit["Yunara"], 1, 1), N("UNIT", unit["Annie"], 1, 1)], "IonicSpark19_OurHeartsAligned": lambda: [fx("HEARTS", e["ManaPerShield"], e["ShieldPercentMaxHealth"], e["Duration"]), N("UNIT", unit["Elise"], 1, 1), N("UNIT", unit["Yunara"], 1, 1), N("UNIT", unit["Annie"], 1, 1)],
        "DemonVision19_RockAllNite": lambda: [S(TR("DA_DemonVision19"), "AD", e["ArrivalAttackDamage"] / 100), S(TR("DA_DemonVision19"), "AP", e["ArrivalAbilityPower"] / 100), fx("ROCKNITE", e["RampPercent"] / 100, e["RampIntervalSeconds"]), N("UNIT", unit["Varus"], 1, 1), N("UNIT", unit["Olaf"], 1, 1), N("UNIT", unit["Camille"], 1, 1)], "DemonVision19_Deathbringer": lambda: [tally("IDOL", "HP", e["HealthPerStack"], "IDOL", e["TakedownsPerStack"]), tally("IDOL", "AD", e["AttackDamagePerStack"] / 100, "IDOL", e["TakedownsPerStack"]), tally("IDOL", "AP", e["AttackDamagePerStack"] / 100, "IDOL", e["TakedownsPerStack"]), N("UNIT", unit["Varus"], 1, 1), N("UNIT", unit["Olaf"], 1, 1), N("UNIT", unit["Camille"], 1, 1)],
        "Pentakill19_GatheringStorm": lambda: [tally(TR("DA_Pentakill19"), "HP", e["HealthPerSummon"], "EXECUTES"), N("UNIT", unit["Olaf"], 1, 1), N("UNIT", unit["Gnar"], 1, 1), N("UNIT", unit["Karthus"], 1, 1)], "Jazz19_DigOnThis": lambda: [fx("JAZZUP", e["BonusPercent"]), N("UNIT", unit["Lucian"], 1, 1), N("UNIT", unit["Galio"], 1, 1)],
        "Augment19_Heartsteel_BigSolo": lambda: [fx("BIGSOLO", e["ActiveBonusPercentIncrease"]), N("UNIT", unit["Sett"], 1, 1), N("UNIT", unit["Kayn"], 1, 1), N("UNIT", unit["Ezreal"], 1, 1)], "Augment19_Heartsteel_SmallSquad": lambda: [fx("SQUAD", e["BonusPercentIncrease"], e["MaxHeartsteelChamps"]), N("UNIT", unit["Sett"], 1, 1), N("UNIT", unit["Ezreal"], 1, 1)],
        "Swiftstriker19_DeathByAThousandCuts": lambda: [N("UNIT", unit["Ziggs"], 1, 1), N("UNIT", unit["Yunara"], 1, 1), *[q for k in ("Threshold1", "Threshold2") for q in (("SWIFTATK", e[k], "ITEM", -1, 1, -1, -1), ("SWIFTATK", e[k], "GOLD", e["GoldPerCashout"]))]], "Choreographer19_DanceParty": lambda: [N("TUNIT", trait["DA_Choreographer19"], 2), rule("DANCE", e["BaseChance"], e["ChancePerChoreographer"])], "TrueDamage19_PainIntoPassion": lambda: [("LOSS", 1, "GOLD", 3), tally(TR("DA_TrueDamage19"), "AS", e["AttackSpeedPerStep"] / 100, "BLING", e["BlingPerStep"]), tally(TR("DA_TrueDamage19"), "HP", e["HealthPerStep"], "BLING", e["BlingPerStep"]), N("UNIT", unit["Kennen"], 1, 1), N("UNIT", unit["Qiyana"], 1, 1), N("UNIT", unit["Senna"], 1, 1)], "Glitterbomb19_RerollExe": lambda: [(w, 0, "ROLL", e["BaseRerolls"], e["HypePerBonusReroll"]) for w in ("NOW", "STAGE")] + [N("UNIT", unit["Ziggs"], 2, 1)],
        **{"Augment19_Manager_ManagementTrack" + k: (lambda: [rule("MGRGOLD", e["GoldChance"], e["GoldReq"], item["WarmogsArmor"]), N("EMBLEM", trait["DA_Manager19"], 1), N("UNIT", unit["Leona"], 1, 1)]) for k in ("", "Plus")}, "SubmitToThePit": lambda: [fx("PIT", .025)], "ArmedAndGenerous": lambda: [N("ITEM", item["HextechGunblade"], 1, -1, -1), fx("GUNHEAL", e["EffectivenessMultiplier"])], "BattleOfTheBands": lambda: [S("BANDS", "AD", e["AttackDamageAndAbilityPower"]), S("BANDS", "AP", e["AttackDamageAndAbilityPower"])], "ThatsThatEspresso": lambda: [N("COMP", 2, 1), S("ALL", "AS", .10), S("ALL", "AS", .20, 12)],
        "StarOfTheShow": lambda: [N("RUNIT", 1, 2, 1, 1), N("EMBLEM", -3, 1), ("AT", 31, "RUNIT", 0, 1, 6, -3)], "FrontlineFoundation": lambda: [N("RUNIT", 1, 2, 1, 0), N("EMBLEM", -2, 1)], "BacklineBlueprint": lambda: [N("RUNIT", 3, 1, 1, 1), N("EMBLEM", -2, 1)], "DangerousDuet": lambda: [fx("DUET", .03, .05)], "DangerousDuetII": lambda: [fx("DUET", .05, .08)], "DangerousDuetIII": lambda: [fx("DUET", .08, .14)],
        "18_FOURcing": lambda: [N("RUNIT", 4, 1, 1, -1), tally("ALL", "HP", e["Health"], "ITEMS")], "CaretakersAlly": lambda: [N("RUNIT", 2, 1, 1, -2), ("LEVELUP", 0, "RUNIT", 0, 1, 1, -3)], "FighterFlight": lambda: [fx("FLIGHT", e["AttackSpeed"])], "FighterFlightII": lambda: [fx("FLIGHT", e["AttackSpeed"])], "ReunionShowI": lambda: [N("PACK", 10, 1)], "ReunionShowII": lambda: [N("PACK", 16, 1)], "BundleOShrooms": lambda: [rule("SHROOMS", e["NumShrooms"], e["GuaranteedNonHealthShrooms"], e["LargeShroomChance"])], "BoosterPack": lambda: [table("PACK1")], "BoosterPackPlus": lambda: [table("PACK2")], "BoosterPackPlusPlus": lambda: [table("PACK3")], "IronAssets": lambda: [N("COMP", -2, 1), G(3)], "TheDrop": lambda: [fx("DROP", .12, .08, 12)], "TheDropGold": lambda: [fx("DROP", .16, .12, 12)],
        # --- dummies
        "TheTower": lambda: [fx("TOWER", .05)], "ArmorStand": lambda: [fx("DUMMY")], "Pinata": lambda: [fx("PINATA", 700)], "Omelas": lambda: [fx("SACRIFICE", .6)], "Dummify": lambda: [rule("DUMMYSELF", .75, 1150), N("RUNIT", 2, 2, 1, 1)],
        # --- champions that change role
        **{k + "19_HeroAugment": (lambda u=k: [fx("HERO", unit[u]), N("UNIT", unit[u], 1, 1)] + ([rule("UNLOCK", unit["Tibbers"])] if u == "Annie" else [])) for k in ("Olaf", "Sett", "Lillia", "Renekton", "Annie", "Elise", "Kennen")},
        # --- prismatic quests
        "19_HeartsteelPrismaticTour": lambda: [rule("QUEST", trait["DA_Heartsteel19"], 7, 8), N("TUNIT", trait["DA_Heartsteel19"], 3), N("ITEM", -1, 1, -1, -1), G(7)], "19_HeartsteelPrismaticTourPlus": lambda: [rule("QUEST", trait["DA_Heartsteel19"], 7, 8), N("TUNIT", trait["DA_Heartsteel19"], 3), N("COMP", -1, 3), G(2)],
        "19_IonicSparkPrismaticTour": lambda: [rule("QUEST", trait["DA_IonicSpark19"], 7, 10), N("TUNIT", trait["DA_IonicSpark19"], 3), N("ITEM", -1, 1, -1, -1), G(7)], "19_IonicSparkPrismaticTourPlus": lambda: [rule("QUEST", trait["DA_IonicSpark19"], 7, 10), N("TUNIT", trait["DA_IonicSpark19"], 3), N("COMP", -1, 2), G(10)],
        "19_KDAPrismaticTour": lambda: [rule("QUEST", trait["DA_KDA19"], 21, 1), N("TUNIT", trait["DA_KDA19"], 3), N("DUP", 1, 2), N("DUP", 3, 1), G(10)], "19_KDAPrismaticTourPlus": lambda: [rule("QUEST", trait["DA_KDA19"], 21, 1), N("TUNIT", trait["DA_KDA19"], 3), N("DUP", 3, 1), N("ROLL", 8)],
        "19_PentakillPrismaticTour": lambda: [rule("QUEST", trait["DA_Pentakill19"], 7, 6), N("TUNIT", trait["DA_Pentakill19"], 3), N("ITEM", -1, 1, -1, -1), G(7)], "19_PentakillPrismaticTourPlus": lambda: [rule("QUEST", trait["DA_Pentakill19"], 7, 6), N("TUNIT", trait["DA_Pentakill19"], 3), N("COMP", -1, 2), G(6)], "19_TrueDamagePrismaticTour": lambda: [rule("QUEST", trait["DA_TrueDamage19"], 5, 7), N("TUNIT", trait["DA_TrueDamage19"], 3), N("COMP", -1, 3), G(2)],
        # --- rules of their own
        "CheatCode": lambda: [rule("CHEAT", 6)], "CheatCodeGold": lambda: [rule("CHEAT", 11)], "CheatCodePrismatic": lambda: [rule("CHEAT", 20)], "SoloLeveling": lambda: [rule("SOLO", 5), ("AFTER_COMBATS", 5, "COMP", -1, 2)], "Expedition": lambda: [rule("EXPEDITION", 33), N("RUNIT", 3, 1, 1, -1)], "TimeSkip": lambda: [rule("TIMESKIP", 3, 32)], "Recombobulator": lambda: [rule("RECOMB"), N("REMOVER", 2), N("ROLL", 3)], "PandorasBox": lambda: [rule("RECOMB"), rule("REFORGE"), N("AUGMENT", 1), N("ITEM", -1, 1, -2, -1)],
        "PandorasBench": lambda: [rule("MIXBENCH"), G(1)], "PandorasItemsI": lambda: [rule("MIXITEMS"), N("COMP", -1, 1)], "PandorasItemsIIPlus": lambda: [rule("MIXITEMS"), N("COMP", -1, 2), G(4)], "PandorasItemsIIMinus": lambda: [rule("MIXITEMS"), N("COMP", -1, 2), G(1)], "PandorasItemsIIPlusPlus": lambda: [rule("MIXITEMS"), N("COMP", -1, 2), G(7)], "PandorasItemsIII": lambda: [rule("MIXITEMS"), N("RADIANT", -1, 1)],
        "DuplicatorDeal": lambda: [N("DUP", 5, 3), rule("NO3STAR")], "MagicRoll": lambda: [rule("DICE", 3, 1)], "SlightlyMagicRoll": lambda: [rule("DICE", 1, 1)], "ExpectedUnexpectedness": lambda: [rule("DICE", 3, 3)], "CallToChaos": lambda: [rule("CHAOS")], "CookingPot": lambda: [rule("COOKPOT", 70), N("COMP", 9, 1)], "StatsOnStats": lambda: [rule("STATCONS", 2)], "StatsOnStatsII": lambda: [rule("STATCONS", 3)], "GoodFOURtune": lambda: [N("RUNIT", 4, 2, 1, -1), G(16)],
        "19_AimHigh": lambda: [rule("AIMHIGH", 2, 7)], "Renegade19_HighRolling": lambda: [rule("HIGHROLL", .15, trait["DA_Renegade19"]), N("UNIT", unit["Qiyana"], 1, 1)], "Augment19_Manager_StakeholderMeeting": lambda: [fx("MOREHEX", 2, .5), ("AFTER_ROUNDS", 4, "UNIT", unit["Leona"], 1, 1), ("AFTER_ROUNDS", 4, "TUNIT", trait["DA_Prodigy19"], 2)], "Augment19_Manager_StakeholderMeetingLate": lambda: [fx("MOREHEX", 2, .5), N("UNIT", unit["Leona"], 1, 1), N("TUNIT", trait["DA_Prodigy19"], 2)],
        "KDA19_RunningWild": lambda: [fx("RUNWILD", 2, 30), N("UNIT", unit["Neeko"], 1, 1), N("UNIT", unit["Lillia"], 1, 1)], "KDA19_StarPower": lambda: [rule("STARPOWER"), N("UNIT", unit["Lillia"], 1, 1), N("UNIT", unit["Neeko"], 1, 1)], "BoosterBox": lambda: [table("PACK1"), ("NEXT_STAGES", 2, "TABLE", tab["PACK1"], 1)], "TraitLadder": lambda: [N("EMBLEM", -1, 1), rule("LADDER", 2)], "Warpath": lambda: [N("RUNIT", 2, 2, 1, -1), rule("WARPATH", 80)], "Pilfer": lambda: [rule("PILFER", 21)], "19_PyramidScheme": lambda: [rule("PYRAMID", 1, 10)],
        "Oceansong19_EconAugment": lambda: [rule("TREASURE", .45), N("UNIT", unit["Taric"], 1, 1), N("UNIT", unit["Zoe"], 1, 1), N("UNIT", unit["Renekton"], 1, 1)], "Classical19_CombatAugment": lambda: [fx("STATUE", 3, 4), N("UNIT", unit["Katarina"], 1, 1), N("UNIT", unit["Renata Glasc"], 1, 1)], "19_HundredPercentChanceOfSlay": lambda: [fx("SLAY", .03, .12), N("UNIT", unit["Kai'Sa"], 1, 1), N("UNIT", unit["Evelynn"], 1, 1)],
        "InfinityProtection": lambda: [G(5), ("AT", 10 * e["UnlockStage"] + e["UnlockRound"], "ITEM", item["Artifact_InfinityForce"], 1, -1, -1), fx("ROWSHIELD", item["Artifact_InfinityForce"], .15)], "TheGoldenDragon": lambda: [N("ITEM", item["Artifact_MogulsMail"], 1, -1, -1), rule("DRAGON", item["Artifact_MogulsMail"]), S(HI("Artifact_MogulsMail"), "HP", 600), S(HI("Artifact_MogulsMail"), "DR", .15)], "SoloPlate": lambda: [N("ITEM", item["GargoyleStoneplate"], 1, -1, -1), fx("ALONEROW", item["GargoyleStoneplate"], .17)],
        "ShimmerscaleEssence": lambda: [N("ITEM", item["Artifact_GamblersBlade"], 1, -1, -1), ("AFTER_COMBATS", 6, "ITEM", item["Artifact_MogulsMail"], 1, -1, -1)], "18_WeightTheWorth": lambda: [rule("WEIGHT"), N("DUP", 3, 1)], "GoodForSomethingI": lambda: [rule("BAREGOLD", .45)], "BonusGift": lambda: [rule("BONUSORB", e["Chance"], e["NonPVEChance"]), orb(1)], "BonusGiftPlus": lambda: [rule("BONUSORB", e["Chance"], .18), orb(2)], "FutureFocused": lambda: [N("HP", -20), ("AFTER_COMBATS", 5, "RUNIT", 4, 1, 3, -1), ("AFTER_COMBATS", 5, "GOLD", 5)],
        **{k + "Destiny" + p: (lambda t=t, g=g: [N("AUGMENT", t), G(g)]) for k, t, v in (("Silver", 0, (2, 4, 7)), ("Gold", 1, (3, 5)), ("Prismatic", 2, (2, 7))) for p, g in zip(("", "Plus", "PlusPlus"), v)}, **{k: (lambda t=t, g=g: [N("AUGMENT", t), G(-g)]) for k, t, g in (("VIPAccess", 1, 5), ("VIPAccessPlus", 1, 8), ("VIPAccessPlusPlus", 1, 14), ("VIPAccessII", 2, 8), ("VIPAccessIIPlus", 2, 12))},
        "PortableForge": lambda: [N("ITEM", -2, 1, -1, -1)], "RadiantRelic": lambda: [N("RADIANT", -1, 1), N("REMOVER", 1)], "BandOfThievesII": lambda: [N("ITEM", item["ThiefsGloves"], 2, -1, -1), ("AFTER_COMBATS", 5, "ITEM", item["ThiefsGloves"], 1, -1, -1)], "BandOfThievesIIPlus": lambda: [N("ITEM", item["ThiefsGloves"], 2, -1, -1), ("AFTER_COMBATS", 5, "ITEM", item["ThiefsGloves"], 1, -1, -1)], "BandOfThievesIIPlusPlus": lambda: [N("ITEM", item["ThiefsGloves"], 2, -1, -1), ("AFTER_COMBATS", 3, "ITEM", item["ThiefsGloves"], 1, -1, -1)],
        "TeamBuilding": lambda: [N("DUP", 3, 1), ("AFTER_COMBATS", 5, "DUP", 3, 1)], "CommerceCore": lambda: [N("ROLL", 16), ("ROUND", 0, "ROLL", 3)], "GiantAndMighty": lambda: [S("ALL", "HP", 225), S("ALL", "HP_PCT", .10)], "NestingAnvils": lambda: [N("ITEM", -2, 1, -1, -1), N("COMP", -2, 1), G(6)], "NestingAnvilsPlus": lambda: [N("ITEM", -2, 1, -1, -1), N("COMP", -2, 1), G(8)], **{"ChampDelivery" + p: (lambda c=c: [N("RUNIT", c, 1, 3, -1), ("AFTER_ROUNDS", 6, "RUNIT", c, 1, 3, -1)]) for p, c in (("", 2), ("Plus", 3), ("PlusPlus", 4))},
        "Heavenscale19_TheImmortalJourney": lambda: [N("UNIT", unit["Xayah"], 1, 1), N("ITEM", item["SpearOfShojin"], 1, -1, -1), G(10)], "SpreadingRoots": lambda: [N("EMBLEM", -1, 1), ("AFTER_COMBATS", 3, "EMBLEM", -1, 1)], "JeweledLotus_I": lambda: [S("ALL", "CRIT", .15), S("ALL", "PRECISION", 1)], "JeweledLotus_II": lambda: [S("ALL", "CRIT", .25), S("ALL", "CRITDMG", .10), S("ALL", "PRECISION", 1)],
        "RadiantRascal": lambda: [N("ITEM", item["Radiant_ThiefsGloves"], 1, -1, -1)], "Cloning": lambda: [rule("CLONING")], "TwinGuardians": lambda: [S("TWINS", "HP", e["BonusHealth"]), S("TWINS", "ARMOR", e["ArmorInstant"]), S("TWINS", "MR", e["MagicResistInstant"])], "MoneyHungry_NotBroken": lambda: [G(7), ("STAGE", 0, "GOLD", 7)], "MoneyHungryPlus": lambda: [G(13), ("STAGE", 0, "GOLD", 7)], "Royalties": lambda: [N("TEAMSIZE", 1), G(2), ("ROUND", 0, "GOLD", 2)], "TacticiansKitchen": lambda: [N("EMBLEM", -1, 1), ("AFTER_ROUNDS", 3, "TEAMSIZE", 1)],
        "Flexible": lambda: [N("EMBLEM", -1, 1), ("STAGE", 0, "EMBLEM", -1, 1), fx("ITEMHP", e["Health"], 1)], **{"GoldenGamble" + k: (lambda: [G(e["Gold"]), table("GAMBLE")]) for k in ("", "Plus", "PlusPlus")}, "ChampionAirdrop": lambda: [N("RUNIT", 2, 1, e["Champions_0"], -1)] + [("AFTER_ROUNDS", sum(e[f"Delay_{j}"] for j in range(1, k + 1)), "RUNIT", 2, 1, e[f"Champions_{k}"], -1) for k in range(1, 7)], "AllThatShimmers": lambda: [N("ITEM", -3, 1, -1, -1), N("REMOVER", 1)], "AllThatShimmers+": lambda: [N("ITEM", -3, 1, -1, -1), N("REMOVER", 1), G(4)],
        "OneBuffTwoBuff": lambda: [N("ITEM", item["RedBuff"], 1, -1, -1), N("ITEM", item["BlueBuff"], 1, -1, -1), N("DUP", 5, 1)], "LateGameSpecialist": lambda: [("LEVEL", 9, "GOLD", 27)], "BirthdayReunion": lambda: [N("RUNIT", 2, 2, 1, -1), ("LEVEL", 6, "COMP", -1, 1), ("LEVEL", 9, "RUNIT", 5, 2, 1, -1)], "MaxBuild": lambda: [N("ROLL", 10), ("LEVEL", 9, "ROLL", 3), ("LEVEL", 9, "DUP", 5, 1)], "CalculatedLoss": lambda: [("LOSS", 0, "GOLD", 2), ("LOSS", 0, "ROLL", 1)],
    }
    f = T.get(n); return f() if f else None


NUM = {"a": 1, "an": 1, "the": 1, "one": 1, "two": 2, "three": 3}


def reward(p, ctx):
    """One phrase from a 'Gain ...' list -> ops without timing, [] if harmless, None if not understood."""
    p = p.strip().strip(".").strip(); q = re.match(r"(?:(\d+(?:\.\d+)?)|(a|an|the|one|two|three)\b)?\s*(.*)", p, re.I); n = float(q[1]) if q[1] else NUM.get((q[2] or "a").lower(), 1); r = q[3].strip(); low = r.lower()
    if re.fullmatch(r"(more )?gold", low): return [("GOLD", n)]
    if low == "xp": return [("XP", n)]
    if re.fullmatch(r"(additional |more )?(free )?(shop )?(rerolls?|refreshes)", low): return [("ROLL", n)]
    if low in ("player health", "tactician health"): return [("HP", n)]
    if re.fullmatch(r"(random )?(different )?(item )?components?( anvils?)?", low): return [("COMP", -2 if "anvil" in low else -1, n)]      # an anvil offers a choice, the rest is random
    if re.fullmatch(r"(random )?(completed items?( anvils?)?|lucky item chests?)", low): return [("ITEM", -1, n, -2 if "random" in low else -1, -1)]
    if re.fullmatch(r"(random )?artifacts?( anvils?)?", low): return [("ITEM", -2, n, -2 if "random" in low else -1, -1)]
    if re.fullmatch(r"(random )?(radiant items?|radiant lucky item chests?)", low): return [("RADIANT", -1, n)]
    if re.fullmatch(r"(random )?emblems?( of a random trait)?", low): return [("EMBLEM", -1, n)]
    if re.fullmatch(r"(lesser )?champion duplicators?", low): return [("DUP", 3 if "lesser" in low else 5, n)]
    if re.fullmatch(r"(magnetic|item|golden item) removers?", low): return [("REMOVER", 99 if "golden" in low else n)]
    if re.fullmatch(r"reforgers?", low): return [("REFORGER", n)]
    if re.fullmatch(r"tiny duplicators?", low): return [("DUP", 1, n)]
    if low in ("spatula", "frying pan"): return [("COMP", 8 if low == "spatula" else 9, n)]
    m = re.fullmatch(r"random completed item that builds from (.+)", low)
    if m: c = next((i for k, i in ctx["compname"].items() if k.lower() == m[1].strip()), None); return None if c is None else [("ITEM", -1, n, c, -1)]
    m = re.fullmatch(r"(?:random )?(?:(\d)-star )?(?:random )?(\d)-cost (non-tank |tank )?champions?", low)
    if m: return [("RUNIT", int(m[2]), int(m[1] or 1), n, {None: -1, "tank ": 0, "non-tank ": 1}[m[3]])]
    m = re.fullmatch(r"gold of random champions", low)
    if m: return [("PACK", n, 0)]
    for suf, tab, k in ((" emblem", ctx["traitname"], "EMBLEM"),):
        if low.endswith(suf) and low[:-len(suf)] in tab: return [(k, tab[low[:-len(suf)]], n)]
    m = re.fullmatch(r"(.+?) champions?", low)
    if m and m[1] in ctx["traitname"]: return [("TUNIT", ctx["traitname"][m[1]], n)]
    for nm, i in ctx["compname"].items():
        if low in (nm.lower(), nm.lower() + "s"): return [("COMP", i, n)]
    for nm, i in ctx["itemname"].items():
        if low == nm.lower(): return [("ITEM", i, n, -1, -1)]
    m = re.fullmatch(r"(?:(\d)-star )?(.+)", low)
    if not m: return None
    nm = m[2]
    for c, i in ctx["unit"].items():
        if nm in (c.lower(), c.lower() + "s", c.lower().split()[0]): return [("UNIT", i, int(m[1] or 1), n)]
    return None


def stats(body, cond, t, ctx):
    out = []
    for p in re.split(r",? and |, ", body):
        p = p.strip().lower().replace("&", "and")
        m = re.fullmatch(r"(?:(\d+(?:\.\d+)?)(%)?\s*)?(?:bonus )?([a-z ]+?)", p)
        if not m or m[3] not in STAT: return None
        k = STAT[m[3]]; v = float(m[1] or 1); pct = bool(m[2])
        if k == "HP" and pct: k = "HP_PCT"
        out.append(("NOW", 0, "STAT", cond, ctx["ST"][k], v / 100 if pct else v, t))
    return out


def read(text, ctx):
    """Returns (ops, sentences that were not understood)."""
    text = text.replace("B.F. Sword", "BF Sword").replace("’", "'").replace("…", "."); text = re.sub(r"(?<=[a-z.)])(?=[A-Z][a-z']+ (?:&|[A-Z]|[a-z]+ [A-Z]).*(?:20\d\d)$)", " ", text); text = re.sub(r"\.(?=[A-Z])", ". ", text)
    ops, bad = [], []
    for s in re.split(r"(?<=[^\d])\.\s+|(?<=\d)\.\s+|\.$", text.strip()):
        s = s.strip()
        if not s or re.search(r"20\d\d$", s) or re.match(r"(Artifacts are|This (item|equips|effect)|Component anvils|Interest is|Precision:|Picking up|Mogul|Then reforge|Infinity Force|\(At least|Gain more|Armor anvils|Your Tactician|Shimmer|When you do not)", s): continue
        whens = [("NOW", 0)]; t = s
        for pat, w in ((r"^Now,? and at the start of every stage,? ", [("NOW", 0), ("STAGE", 0)]), (r"^At the start of every stage, including this one,? ", [("NOW", 0), ("STAGE", 0)]), (r"^Now and at the start of the next (\d+) stages,? ", [("NOW", 0), ("NEXT_STAGES", None)]), (r"^At the start of the next (\d+) stages,? ", [("NEXT_STAGES", None)]),
                       (r"^At the start of (?:every|each) stage,? ", [("STAGE", 0)]), (r"^(?:At the start of (?:every|each) round|Each round|Every round(?: for the rest of the game)?),? ", [("ROUND", 0)]), (r"^After every (\d+) player combats,? ", [("EVERY_COMBATS", None)]), (r"^(?:Then )?[Aa]fter (\d+) (?:player )?combats,? ", [("AFTER_COMBATS", None)]), (r"^(?:After|In) (\d+) rounds,? ", [("AFTER_ROUNDS", None)]),
                       (r"^(?:When you reach|At) level (\d+),? ", [("LEVEL", None)]), (r"^(?:After losing (?:your|player) combat),? ", [("LOSS", 0)]), (r"^(?:After winning player combat),? ", [("WIN", 0)]), (r"^(?:After (?:each )?player combat),? ", [("COMBAT", 0)]), (r"^Whenever you level up,? ", [("LEVELUP", 0)]), (r"^The next (\d+) times you lose a player combat,? ", [("NEXT_LOSSES", None)])):
            m = re.match(pat, t, re.I)
            if m: whens = [(k, a if a is not None else int(m[1])) for k, a in w]; t = t[m.end():]; break
        m = re.match(r"^your team gains (.+)$", t, re.I)
        if m and whens == [("NOW", 0)]:
            r = stats(m[1], 0, 0, ctx)
            if r is None: bad.append(s)
            else: ops += r
            continue
        m = re.match(r"^(?:you )?gain (.+)$", t, re.I)
        if not m: bad.append(s); continue
        body = m[1]; parts = [(whens, body)]
        for pat, w in ((r"^(.+?) now,? and every round for the rest of the game$", [("NOW", 0), ("ROUND", 0)]), (r"^(.+?) now,? and at the start of the next (\d+) rounds$", [("NOW", 0), ("NEXT_ROUNDS", None)]), (r"^(.+?) every round(?: for the rest of the game)?$", [("ROUND", 0)])):
            q = re.match(pat, body)
            if q and " now and " not in q[1]: parts = [([(k, a if a is not None else int(q[2])) for k, a in w], q[1])]; break
        else:
            for pat, w in ((r"^(.+?) now,? and (.+?) every round(?: for the rest of the game)?$", "ROUND"), (r"^(.+?) now,? and another in (\d+) rounds?$", "AGAIN"), (r"^(.+?) now,? and (.+?) after (\d+) player combats$", "AFTER_COMBATS"), (r"^(.+?) now,? then another after (\d+) player combats$", "AGAINC"), (r"^(.+?) now,? then (.+?) at the start of every stage$", "STAGE"), (r"^(.+?) now,? and (.+?) in (\d+) rounds$", "AFTER_ROUNDS"), (r"^(.+?) now(?:,? and after every (\d+) player combats)?$", "EVERY")):
                q = re.match(pat, body)
                if not q: continue
                if w in ("ROUND", "STAGE"): parts = [([("NOW", 0)], q[1]), ([(w, 0)], q[2])]
                elif w == "AGAIN": parts = [([("NOW", 0), ("AFTER_ROUNDS", int(q[2]))], q[1])]
                elif w == "AGAINC": parts = [([("NOW", 0), ("AFTER_COMBATS", int(q[2]))], q[1])]
                elif w in ("AFTER_COMBATS", "AFTER_ROUNDS"): parts = [([("NOW", 0)], q[1]), ([(w, int(q[3]))], q[2])]
                else: parts = [([("NOW", 0)] + ([("EVERY_COMBATS", int(q[2]))] if q[2] else []), q[1])]
                break
        ok, got = True, []
        for ws, b in parts:
            b = re.sub(r" each (?:of|round).*$", "", b); last = None
            for ph in re.split(r",\s+and\s+|,\s+|\s+and\s+(?=(?:a|an|\d|one|two|three)\b)|\s+and a free ", b):
                r = last if last and re.fullmatch(r"another|\d+ more( again)?", ph.strip()) else reward(ph, ctx)
                if r is None: ok = False; break
                last = r or last; got += [(w, a) + o for w, a in ws for o in r]
            if not ok: break
        if ok: ops += got
        else: bad.append(s)
    return ops, bad


def build(items, ctx, clean):
    """items: augment entries. Returns list of dict(id, name, tier, ops, text) plus the ones left out."""
    out, left, seen = [], [], set()
    for it in items:
        n = it["apiName"].replace("DA_", ""); tier = {"Silver": 0, "Gold": 1, "Prismatic": 2}.get(it.get("tier"))
        if n in seen or tier is None: continue
        seen.add(n)
        if SKIP.search(n): left.append((n, "not modelled")); continue
        text = clean(it["desc"], it["effects"]); ops = special(n, it["effects"], ctx); bad = []
        if ops is None: ops, bad = read(text, ctx)
        if bad or not ops: left.append((n, "; ".join(bad) or "no effect found")); continue
        out.append(dict(id=it["apiName"], name=it["name"], tier=tier, text=text, ops=[(W[o[0]], o[1], K[o[2]]) + tuple(list(o[3:]) + [0] * (4 - len(o[3:]))) for o in ops]))
    return out, left
