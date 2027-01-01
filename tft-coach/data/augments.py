"""Turn augment descriptions into effects the game layer can run.

Each augment becomes a list of (when, arg, kind, a, b, c, d). Most are read from
the description text, so new numbers after a patch are picked up; effects that
need their own rule are listed in SPECIAL. Augments that are only partly
understood are left out of the offers rather than offered with a wrong effect.
"""
import re

WHEN = ["NOW", "ROUND", "STAGE", "AFTER_ROUNDS", "NEXT_ROUNDS", "LEVEL", "LEVELUP", "AFTER_COMBATS", "EVERY_COMBATS", "WIN", "LOSS", "COMBAT", "CAROUSEL", "NEXT_STAGES", "NEXT_WINS", "NEXT_LOSSES"]
KIND = ["GOLD", "XP", "ROLL", "HP", "COMP", "ITEM", "EMBLEM", "RADIANT", "RUNIT", "UNIT", "TUNIT", "DUP", "PACK", "AUGMENT", "TEAMSIZE", "CAP", "NOINTEREST", "XPBONUS", "XPCOST", "FREEROLL", "STREAK", "STAT", "GROW", "COMBAT_FX", "HP_PER_INTEREST", "DOUBLE_LOSS", "FAST_STREAK", "NEXT_TIER", "PERM", "RULE", "TABLE", "REMOVER", "REFORGER"]
W, K = {k: i for i, k in enumerate(WHEN)}, {k: i for i, k in enumerate(KIND)}
# Who a combat stat applies to. 100+trait: units of a trait. 200+item: holders of an item.
COND = {k: i for i, k in enumerate(["ALL", "BACK", "BACK2", "FRONT", "FRONT2", "BARE", "HOLDING", "FIVE", "MELEE", "CENTER", "EMBLEM3", "ONE", "UPTO4", "BOTTOMRIGHT", "TWINS", "BIGSMALL"])}
FX = {k: i + 1 for i, k in enumerate(["HEAL_ON_KILL", "MASS_STUN", "DROP", "ELECTRO", "CORRODE", "HUG", "VERTICAL", "DUMMY", "SKY", "PLOT", "COMEBACK", "MAD", "HOLDLINE", "BOXING", "PIT", "DUET", "DOUBLE", "ITEMHP", "TOWER", "OVERHEAL", "HERO", "STATUE", "RUNWILD", "MOREHEX", "ROWSHIELD", "ALONEROW", "SLAY", "SACRIFICE", "PINATA", "MOVEDUMMY"])}
# Special rules of the economy layer.
RULE = {k: i + 1 for i, k in enumerate(["INVESTED", "KINGSLAYER", "LUCKYGLOVES", "CRAFTROLL", "CLEARMIND", "CLUTTERED", "SLAMMIN", "NOSCOUT", "THREESTAR1", "EARLY", "CLONING", "SALVAGE", "VIRTUE", "GOLDENEGG", "SPREE", "MIXITEMS", "MIXBENCH", "RECOMB", "NO3STAR", "DICE", "CHAOS", "COOKPOT", "STATCONS", "AIMHIGH", "HIGHROLL", "STARPOWER", "LADDER", "WARPATH", "PILFER", "PYRAMID", "QUEST", "CHEAT", "SOLO", "WEIGHT", "BONUSORB", "BAREGOLD", "TIMESKIP", "EXPEDITION", "TREASURE", "REFORGE", "DUMMYSELF", "REDEEMGOLD"])}
STAT = {"max health": "HP_PCT", "health": "HP", "attack damage": "AD", "ability power": "AP", "attack speed": "AS", "armor": "ARMOR", "magic resist": "MR", "critical strike chance": "CRIT", "critical strike damage": "CRITDMG", "mana regen": "REGEN", "durability": "DR", "damage amp": "AMP", "omnivamp": "VAMP", "mana": "MANA0", "precision": "PRECISION"}

SKIP = re.compile(r"PyramidScheme_Level")      # weaker copies handed to opponents, created by the first one


def special(n, e, ctx):
    """Effects that the text reader cannot express. Returns ops or None."""
    st, unit, item, trait = ctx["ST"], ctx["unit"], ctx["item"], ctx["trait"]; N = lambda k, *a: ("NOW", 0, k, *a); S = lambda cond, stat, v, t=0: N("STAT", COND[cond] if isinstance(cond, str) else cond, st[stat], v, t)
    fx = lambda k, *a: N("COMBAT_FX", FX[k], *a); rule = lambda k, *a: N("RULE", RULE[k], *a); TR = lambda t: 100 + trait[t]; HI = lambda i: 200 + item[i]; G = lambda v: N("GOLD", v)
    T = {
        "LevelUp": lambda: [N("XPBONUS", 2), N("XP", 8)], "HedgeFund": lambda: [G(22), N("CAP", 5)], "WorththeWait": lambda: [N("RUNIT", 1, 1, 1, -2), ("ROUND", 0, "RUNIT", 0, 1, 1, -3)], "WorththeWaitII": lambda: [N("RUNIT", 2, 1, 2, -2), ("ROUND", 0, "RUNIT", 0, 1, 1, -3)],
        "PatientStudy": lambda: [("WIN", 0, "XP", 2), ("LOSS", 0, "XP", 3)], "GlassCannon_Gold": lambda: [S("BACK", "HP_PCT", -.2), S("BACK", "AMP", .25)], "GlassCannon_Silver": lambda: [S("BACK", "HP_PCT", -.2), S("BACK", "AMP", .16)], "CalledShot": lambda: [N("STREAK", 4), G(4)],
        "InvestmentStrategy": lambda: [N("HP_PER_INTEREST", 10), N("CAP", 2), G(6)], "InvestmentStrategyI": lambda: [N("HP_PER_INTEREST", 8), G(3)], "InvestedPlus": lambda: [G(26), rule("INVESTED")], "InvestedPlusPlus": lambda: [G(45), rule("INVESTED")],
        "HealingOrbsI": lambda: [fx("HEAL_ON_KILL", 250)], "HealingOrbsII": lambda: [fx("HEAL_ON_KILL", 575)], "ShoppingSpree": lambda: [rule("SPREE"), G(7)], "SwordOverflow": lambda: [N("COMP", 0, 4)], "BeltOverflow": lambda: [N("COMP", 6, 4)], "WandOverflow": lambda: [N("COMP", 1, 4)],
        "UpwardMobility": lambda: [N("XPCOST", 1), ("LEVELUP", 0, "HP", 2), ("LEVELUP", 0, "ROLL", 2)], "PrismaticTicket": lambda: [N("FREEROLL", .45)], "PatienceIsAVirtue": lambda: [N("ROLL", 5), rule("VIRTUE")], "Kingslayer": lambda: [rule("KINGSLAYER"), G(1)],
        "CaretakersFavor": lambda: [("LEVEL", l, "COMP", -2, 1) for l in (5, 6, 7, 8)], "YoungAndWildAndFree": lambda: [G(5)], "HardBargain": lambda: [("CAROUSEL", 0, "HP", 6), ("CAROUSEL", 0, "GOLD", 8)], "FocusedFire": lambda: [S("ALL", "AD", .10), N("GROW", 0, st["AD"], .008, 30)],
        "MakeshiftArmorI": lambda: [S("BARE", "ARMOR", 30), S("BARE", "MR", 30)], "MakeshiftArmorII": lambda: [S("BARE", "ARMOR", 55), S("BARE", "MR", 55)], "CryMeARiver": lambda: [N("COMP", 3, 1), S("ALL", "REGEN", 1), S("ALL", "REGEN", 2, 12)], "GroupHugI": lambda: [fx("HUG", 7)], "GroupHugII": lambda: [fx("HUG", 10)],
        "ExtraBuckles": lambda: [N("COMP", 6, 1), ("AFTER_COMBATS", 6, "COMP", 6, 2)], "BackupBows": lambda: [N("COMP", 2, 1), ("AFTER_COMBATS", 6, "COMP", 2, 2)], "CarveAPath": lambda: [N("COMP", 0, 1), ("AFTER_COMBATS", 6, "COMP", 0, 2)], "FlowingTears": lambda: [N("COMP", 3, 1), ("AFTER_COMBATS", 6, "COMP", 3, 2)], "WovenMagic": lambda: [N("COMP", -1, 1), ("AFTER_COMBATS", 3, "COMP", -1, 1), ("AFTER_COMBATS", 6, "COMP", -1, 1), ("AFTER_COMBATS", 9, "COMP", -1, 1)],
        "GoldenEgg": lambda: [rule("GOLDENEGG", 11)], "LuckyGloves": lambda: [rule("LUCKYGLOVES"), N("COMP", 7, 2), G(4)], "LuckyGlovesPlus": lambda: [rule("LUCKYGLOVES"), N("COMP", 7, 2), ("AFTER_COMBATS", 4, "COMP", 7, 1)], "Slammin": lambda: [G(3), rule("SLAMMIN", 2)], "SlamminPlus": lambda: [G(4), N("XP", 10), rule("SLAMMIN", 2)], "CraftedCrafting": lambda: [rule("CRAFTROLL", 2)],
        "SalvageBin": lambda: [N("ITEM", -1, 1, -2, -1), ("AFTER_COMBATS", 8, "COMP", -1, 1), rule("SALVAGE")], "SalvageBinPlus": lambda: [N("ITEM", -1, 1, -2, -1), ("AFTER_COMBATS", 4, "COMP", -1, 1), rule("SALVAGE")], "ClearMind": lambda: [rule("CLEARMIND", 3)], "ClutteredMind": lambda: [N("RUNIT", 1, 1, 4, -1), rule("CLUTTERED", 3)],
        "CelestialBlessingI": lambda: [S("ALL", "VAMP", .12), fx("OVERHEAL", 200)], "CelestialBlessingII": lambda: [S("ALL", "VAMP", .18), fx("OVERHEAL", 400)], "CelestialBlessingIII": lambda: [S("ALL", "VAMP", .25), fx("OVERHEAL", 1000)], "AdvancedLoan": lambda: [G(24), N("NEXT_TIER", -1)], "AdvancedLoanPlus": lambda: [G(33), N("NEXT_TIER", -1)], "AugmentedPower": lambda: [N("NEXT_TIER", 1)],
        "ForgeAFriend": lambda: [rule("THREESTAR1"), G(5)], "ConstructACompanion": lambda: [rule("THREESTAR1"), G(2)], "HoldTheLine": lambda: [fx("HOLDLINE", .11)], "FindYourCenter": lambda: [S("CENTER", "AMP", .15), S("CENTER", "HP_PCT", .25)], "LegionOfThrees": lambda: [N("EMBLEM", -1, 1), S("EMBLEM3", "HP", 150), S("EMBLEM3", "AS", .12)],
        "LateGameScaling": lambda: [("COMBAT", 0, "XP", 2), S("FIVE", "HP_PCT", .12), S("FIVE", "AS", .12)], "BodyguardTraining": lambda: [S("ALL", "ARMOR", 29), S("ALL", "MR", 29)], "SpeedyDoubleKill": lambda: [N("ITEM", item["GuinsoosRageblade"], 1, -1, -1), ("AFTER_ROUNDS", 14, "GOLD", 40)], "ForgedInStrength": lambda: [N("ITEM", -2, 1, -2, -1), ("AFTER_COMBATS", 12, "ITEM", -2, 1, -2, -1), ("AFTER_COMBATS", 12, "ITEM", -1, 1, -2, -1), ("AFTER_COMBATS", 12, "COMP", -1, 3)],
        "SoulAwakening": lambda: [N("GROW", 0, st["AD"], .015, 10), N("GROW", 0, st["AP"], .015, 10), S("ALL", "AMP", .08, 10)], "PromisedProtection": lambda: [N("ITEM", item["ProtectorsVow"], 1, -1, -1), S(HI("ProtectorsVow"), "HP", 175), S(HI("ProtectorsVow"), "REGEN", 1.5)], "SeraphimsStaff": lambda: [N("ITEM", item["ArchangelsStaff"], 1, -1, -1), S(HI("ArchangelsStaff"), "REGEN", 2)], "ArcaneViktory": lambda: [fx("MASS_STUN", 8, 18, 1.5)],
        "Hustler": lambda: [N("NOINTEREST"), ("ROUND", 1, "GOLD", 3), G(3)], "SliceOfLife": lambda: [("NEXT_ROUNDS", 14, "RUNIT", -1, 1, .34, -1)], "WeStickTogether": lambda: [N("EMBLEM", -1, 1), N("ITEM", -1, 1, -1, -1), S("EMBLEM3", "AS", .25)], "ElectrochargeI": lambda: [fx("ELECTRO", 25, 80)], "ElectrochargeII": lambda: [fx("ELECTRO", 55, 110)], "DoubleTrouble": lambda: [fx("DOUBLE", .3, 30)],
        "EarlyLearnings": lambda: [S("ALL", "AD", .03), S("ALL", "AP", .03), S("ONE", "AD", .03), S("ONE", "AP", .03), rule("EARLY", .01)], "BaronsLair": lambda: [N("ITEM", -1, 1, -1, 2), N("GROW", 0, st["AD"], .025, 30), N("GROW", 0, st["AP"], .025, 30)], "HeartOfSteel": lambda: [N("ITEM", item["SteadfastHeart"], 1, -1, -1), S(HI("SteadfastHeart"), "HP", 180)], "CursedCrown": lambda: [N("TEAMSIZE", 2), N("DOUBLE_LOSS")], "Corrosion": lambda: [fx("CORRODE", 3)], "BoxingLessons": lambda: [fx("BOXING", 30)],
        "Ascension": lambda: [S("ALL", "AMP", .35, 12)], "PartialAscension": lambda: [S("ALL", "AMP", .20, 12)], "NoScoutNoPivot": lambda: [rule("NOSCOUT"), rule("EARLY", .01)], "GildedSteel": lambda: [N("RUNIT", 5, 1, 2, -1), S("UPTO4", "DR", .08)], "Replication": lambda: [N("COMP", -1, 1), ("NEXT_ROUNDS", 2, "COMP", -1, 1)], "SweetTreats": lambda: [N("ITEM", -2, 1, -1, -1), fx("ITEMHP", 16)], "SpiritOfRedemption": lambda: [N("ITEM", item["SpiritVisage"], 1, -1, -1)], "TheTower": lambda: [fx("TOWER", .05, 1500)], "ArmorStand": lambda: [fx("DUMMY", 1600)],
        "DeadlierBlades": lambda: [N("ITEM", item["Deathblade"], 1, -1, -1), S(HI("Deathblade"), "AD", .15)], "DeadlierCaps": lambda: [N("ITEM", item["RabadonsDeathcap"], 1, -1, -1), S(HI("RabadonsDeathcap"), "AP", .15), S(HI("RabadonsDeathcap"), "REGEN", 1)], "FeelingLucky": lambda: [G(14)], "ComebackStory": lambda: [fx("COMEBACK", 4, .004)], "LuxurySubscription": lambda: [(w, a, *o) for w, a in (("NOW", 0), ("NEXT_STAGES", 2)) for o in (("RUNIT", 5, 1, 1, -1), ("RUNIT", 1, 2, 1, -1), ("GOLD", 5))],
        "ComponentQuest": lambda: [N("COMP", -1, 1), G(1), ("NEXT_WINS", 7, "COMP", -1, 1)], "ThreeStepsAhead": lambda: [("NEXT_LOSSES", 3, "RUNIT", 5, 1, 1, -1), ("NEXT_LOSSES", 3, "COMP", -1, 2)], "VerticalityI": lambda: [fx("VERTICAL", .01, 1.5)], "VerticalityII": lambda: [fx("VERTICAL", .02, 2)], "VerticalityIII": lambda: [fx("VERTICAL", .035, 3)], "CapitalGainsI": lambda: [G(1), ("AFTER_ROUNDS", 8, "GOLD", 15)], "CapitalGainsII": lambda: [G(3), ("AFTER_ROUNDS", 8, "GOLD", 19)],
        "QuickStreaks": lambda: [N("FAST_STREAK"), G(2)], "BirthdayPresent": lambda: [("LEVELUP", 0, "RUNIT", -4, 2, 1, -1), ("LEVELUP", 0, "GOLD", 1)], "URF": lambda: [N("COMP", 8, 1)], "MissedConnections": lambda: [N("RUNIT", 1, 1, 15, -4)], "TonsOfStatsI": None, "TonsOfStatsII": None, "PlotArmor": lambda: [fx("PLOT", 10, 40)], "ItsMeBaby": lambda: [S("BOTTOMRIGHT", "AMP", .15), S("BOTTOMRIGHT", "AS", .15), ("COMBAT", 0, "GOLD", 1)],
        "CyberneticUplink_Gold": lambda: [S("HOLDING", "HP", 100), S("HOLDING", "REGEN", 2), N("COMP", 3, 1)], "CyberneticImplants_Gold": lambda: [S("HOLDING", "HP", 100), S("HOLDING", "AD", .15), N("COMP", 0, 1)], "MadScience": lambda: [fx("MAD", .14, .08)], "IonicSpark19_LightUpTheSky": lambda: [fx("SKY", .05, .01), N("UNIT", unit["Elise"], 1, 1), N("UNIT", unit["Yunara"], 1, 1), N("UNIT", unit["Annie"], 1, 1)],
        "IonicSpark19_ForeverBurningBrighter": lambda: [S(TR("DA_IonicSpark19"), "AD", .10), S(TR("DA_IonicSpark19"), "AP", .10), N("UNIT", unit["Elise"], 1, 1), N("UNIT", unit["Yunara"], 1, 1), N("UNIT", unit["Annie"], 1, 1)], "IonicSpark19_OurHeartsAligned": lambda: [S(TR("DA_IonicSpark19"), "SHIELD_PCT", .15), N("UNIT", unit["Elise"], 1, 1), N("UNIT", unit["Yunara"], 1, 1), N("UNIT", unit["Annie"], 1, 1)],
        "DemonVision19_RockAllNite": lambda: [S(TR("DA_DemonVision19"), "AD", .15), S(TR("DA_DemonVision19"), "AP", .15), N("UNIT", unit["Varus"], 1, 1), N("UNIT", unit["Olaf"], 1, 1), N("UNIT", unit["Camille"], 1, 1)], "DemonVision19_Deathbringer": lambda: [S(TR("DA_DemonVision19"), "HP", 60), N("UNIT", unit["Varus"], 1, 1), N("UNIT", unit["Olaf"], 1, 1), N("UNIT", unit["Camille"], 1, 1)],
        "Pentakill19_GatheringStorm": lambda: [S(TR("DA_Pentakill19"), "HP", 110), N("UNIT", unit["Olaf"], 1, 1), N("UNIT", unit["Gnar"], 1, 1), N("UNIT", unit["Karthus"], 1, 1)], "Jazz19_DigOnThis": lambda: [S(TR("DA_Jazz19"), "HP_PCT", .12), S(TR("DA_Jazz19"), "AMP", .12), N("UNIT", unit["Lucian"], 1, 1), N("UNIT", unit["Galio"], 1, 1)],
        "Augment19_Heartsteel_BigSolo": lambda: [S(TR("DA_Heartsteel19"), "AD", .10), S(TR("DA_Heartsteel19"), "HP", 90), N("UNIT", unit["Sett"], 1, 1), N("UNIT", unit["Kayn"], 1, 1), N("UNIT", unit["Ezreal"], 1, 1)], "Augment19_Heartsteel_SmallSquad": lambda: [S("ALL", "AD", .08), S("ALL", "HP", 80), N("UNIT", unit["Sett"], 1, 1), N("UNIT", unit["Ezreal"], 1, 1)],
        "Swiftstriker19_DeathByAThousandCuts": lambda: [N("UNIT", unit["Ziggs"], 1, 1), N("UNIT", unit["Yunara"], 1, 1), ("AFTER_COMBATS", 4, "ITEM", -1, 1, -1, -1), ("AFTER_COMBATS", 4, "GOLD", 7), ("AFTER_COMBATS", 12, "ITEM", -1, 1, -1, -1), ("AFTER_COMBATS", 12, "GOLD", 7)], "Choreographer19_DanceParty": lambda: [N("TUNIT", trait["DA_Choreographer19"], 2), ("WIN", 0, "GOLD", 2)], "TrueDamage19_PainIntoPassion": lambda: [("LOSS", 0, "GOLD", 3), S(TR("DA_TrueDamage19"), "HP", 60), N("UNIT", unit["Kennen"], 1, 1), N("UNIT", unit["Qiyana"], 1, 1), N("UNIT", unit["Senna"], 1, 1)], "Glitterbomb19_RerollExe": lambda: [N("ROLL", 2), ("STAGE", 0, "ROLL", 3), N("UNIT", unit["Ziggs"], 2, 1)],
        "Augment19_Manager_ManagementTrack": lambda: [N("EMBLEM", trait["DA_Manager19"], 1), N("UNIT", unit["Leona"], 1, 1), ("COMBAT", 0, "GOLD", 2)], "Augment19_Manager_ManagementTrackPlus": lambda: [N("EMBLEM", trait["DA_Manager19"], 1), N("UNIT", unit["Leona"], 1, 1), ("COMBAT", 0, "GOLD", 2)], "SubmitToThePit": lambda: [fx("PIT", .025)], "ArmedAndGenerous": lambda: [N("ITEM", item["HextechGunblade"], 1, -1, -1)], "BattleOfTheBands": lambda: [S("ALL", "AD", .12), S("ALL", "AP", .12)], "ThatsThatEspresso": lambda: [N("COMP", 2, 1), S("ALL", "AS", .10), S("ALL", "AS", .20, 12)],
        "StarOfTheShow": lambda: [N("RUNIT", 1, 2, 1, -2), N("EMBLEM", -1, 1), ("AFTER_ROUNDS", 6, "RUNIT", 0, 1, 6, -3)], "FrontlineFoundation": lambda: [N("RUNIT", 1, 2, 1, 0), N("EMBLEM", -1, 1)], "BacklineBlueprint": lambda: [N("RUNIT", 3, 1, 1, 1), N("EMBLEM", -1, 1)], "DangerousDuet": lambda: [fx("DUET", .03, .05)], "DangerousDuetII": lambda: [fx("DUET", .05, .08)], "DangerousDuetIII": lambda: [fx("DUET", .08, .14)],
        "18_FOURcing": lambda: [N("RUNIT", 4, 1, 1, -1), S("ALL", "HP", 240)], "CaretakersAlly": lambda: [N("RUNIT", 2, 1, 1, -2), ("LEVELUP", 0, "RUNIT", 0, 1, 1, -3)], "FighterFlight": lambda: [S("MELEE", "AS", .15)], "FighterFlightII": lambda: [S("MELEE", "AS", .27)], "ReunionShowI": lambda: [N("PACK", 10, 0)], "ReunionShowII": lambda: [N("PACK", 16, 0)], "BundleOShrooms": lambda: [N("ROLL", 2), N("XP", 4), N("HP", 6)], "TheDrop": lambda: [fx("DROP", .12, .08, 12)], "TheDropGold": lambda: [fx("DROP", .16, .12, 12)],
        # --- dummies
        "TheTower": lambda: [fx("TOWER", .05, 2500)], "ArmorStand": lambda: [fx("DUMMY", 1, 0)], "Pinata": lambda: [fx("PINATA", 700)], "Omelas": lambda: [fx("SACRIFICE", .6)], "Dummify": lambda: [rule("DUMMYSELF", .75, 1150), N("RUNIT", 2, 2, 1, 1)],
        # --- champions that change role
        **{k + "19_HeroAugment": (lambda u=k: [fx("HERO", unit[u]), N("UNIT", unit[u], 1, 1)]) for k in ("Olaf", "Sett", "Lillia", "Renekton", "Annie", "Elise", "Kennen")},
        # --- prismatic quests
        "19_HeartsteelPrismaticTour": lambda: [rule("QUEST", trait["DA_Heartsteel19"], 7, 8), N("TUNIT", trait["DA_Heartsteel19"], 3), N("ITEM", -1, 1, -1, -1), G(7)], "19_HeartsteelPrismaticTourPlus": lambda: [rule("QUEST", trait["DA_Heartsteel19"], 7, 8), N("TUNIT", trait["DA_Heartsteel19"], 3), N("COMP", -1, 3), G(2)],
        "19_IonicSparkPrismaticTour": lambda: [rule("QUEST", trait["DA_IonicSpark19"], 7, 10), N("TUNIT", trait["DA_IonicSpark19"], 3), N("ITEM", -1, 1, -1, -1), G(7)], "19_IonicSparkPrismaticTourPlus": lambda: [rule("QUEST", trait["DA_IonicSpark19"], 7, 10), N("TUNIT", trait["DA_IonicSpark19"], 3), N("COMP", -1, 2), G(10)],
        "19_KDAPrismaticTour": lambda: [rule("QUEST", trait["DA_KDA19"], 21, 1), N("TUNIT", trait["DA_KDA19"], 3), N("DUP", 1, 2), N("DUP", 3, 1), G(10)], "19_KDAPrismaticTourPlus": lambda: [rule("QUEST", trait["DA_KDA19"], 21, 1), N("TUNIT", trait["DA_KDA19"], 3), N("DUP", 3, 1), N("ROLL", 8)],
        "19_PentakillPrismaticTour": lambda: [rule("QUEST", trait["DA_Pentakill19"], 7, 6), N("TUNIT", trait["DA_Pentakill19"], 3), N("ITEM", -1, 1, -1, -1), G(7)], "19_PentakillPrismaticTourPlus": lambda: [rule("QUEST", trait["DA_Pentakill19"], 7, 6), N("TUNIT", trait["DA_Pentakill19"], 3), N("COMP", -1, 2), G(6)], "19_TrueDamagePrismaticTour": lambda: [rule("QUEST", trait["DA_TrueDamage19"], 5, 7), N("TUNIT", trait["DA_TrueDamage19"], 3), N("COMP", -1, 3), G(2)],
        # --- rules of their own
        "CheatCode": lambda: [rule("CHEAT", 6)], "CheatCodeGold": lambda: [rule("CHEAT", 11)], "CheatCodePrismatic": lambda: [rule("CHEAT", 20)], "SoloLeveling": lambda: [rule("SOLO", 5), ("AFTER_COMBATS", 5, "COMP", -1, 2)], "Expedition": lambda: [rule("EXPEDITION", 33), N("RUNIT", 3, 1, 1, -1)], "TimeSkip": lambda: [rule("TIMESKIP", 3, 32)], "Recombobulator": lambda: [rule("RECOMB"), N("ROLL", 3)], "PandorasBox": lambda: [rule("RECOMB"), rule("REFORGE"), N("AUGMENT", 1), N("ITEM", -1, 1, -2, -1)],
        "PandorasBench": lambda: [rule("MIXBENCH"), G(1)], "PandorasItemsI": lambda: [rule("MIXITEMS"), N("COMP", -1, 1)], "PandorasItemsIIPlus": lambda: [rule("MIXITEMS"), N("COMP", -1, 2), G(4)], "PandorasItemsIIMinus": lambda: [rule("MIXITEMS"), N("COMP", -1, 2), G(1)], "PandorasItemsIIPlusPlus": lambda: [rule("MIXITEMS"), N("COMP", -1, 2), G(7)], "PandorasItemsIII": lambda: [rule("MIXITEMS"), N("RADIANT", -1, 1)],
        "DuplicatorDeal": lambda: [N("DUP", 5, 3), rule("NO3STAR")], "MagicRoll": lambda: [rule("DICE", 3, 1)], "SlightlyMagicRoll": lambda: [rule("DICE", 1, 1)], "ExpectedUnexpectedness": lambda: [rule("DICE", 3, 3)], "CallToChaos": lambda: [rule("CHAOS")], "CookingPot": lambda: [rule("COOKPOT", 70), N("COMP", 9, 1)], "StatsOnStats": lambda: [rule("STATCONS", 2)], "StatsOnStatsII": lambda: [rule("STATCONS", 3)], "GoodFOURtune": lambda: [N("RUNIT", 4, 2, 1, -1), G(16)],
        "19_AimHigh": lambda: [rule("AIMHIGH", 2, 7)], "Renegade19_HighRolling": lambda: [rule("HIGHROLL", .15), N("UNIT", unit["Qiyana"], 1, 1)], "Augment19_Manager_StakeholderMeeting": lambda: [fx("MOREHEX", 2, .5), ("AFTER_ROUNDS", 4, "UNIT", unit["Leona"], 1, 1), ("AFTER_ROUNDS", 4, "TUNIT", trait["DA_Prodigy19"], 2)], "Augment19_Manager_StakeholderMeetingLate": lambda: [fx("MOREHEX", 2, .5), N("UNIT", unit["Leona"], 1, 1), N("TUNIT", trait["DA_Prodigy19"], 2)],
        "KDA19_RunningWild": lambda: [fx("RUNWILD", 2, 30), N("UNIT", unit["Neeko"], 1, 1), N("UNIT", unit["Lillia"], 1, 1)], "KDA19_StarPower": lambda: [rule("STARPOWER"), N("UNIT", unit["Lillia"], 1, 1), N("UNIT", unit["Neeko"], 1, 1)], "BoosterBox": lambda: [N("PACK", 12, 0), ("NEXT_STAGES", 2, "PACK", 14, 0)], "TraitLadder": lambda: [N("EMBLEM", -1, 1), rule("LADDER", 2)], "Warpath": lambda: [N("RUNIT", 2, 2, 1, -1), rule("WARPATH", 80)], "Pilfer": lambda: [rule("PILFER", 21)], "19_PyramidScheme": lambda: [rule("PYRAMID", 1, 10)],
        "Oceansong19_EconAugment": lambda: [rule("TREASURE", .45), N("UNIT", unit["Taric"], 1, 1), N("UNIT", unit["Zoe"], 1, 1), N("UNIT", unit["Renekton"], 1, 1)], "Classical19_CombatAugment": lambda: [fx("STATUE", 3, 4), N("UNIT", unit["Katarina"], 1, 1), N("UNIT", unit["Renata Glasc"], 1, 1)], "19_HundredPercentChanceOfSlay": lambda: [fx("SLAY", .03, .12), N("UNIT", unit["Kai'Sa"], 1, 1), N("UNIT", unit["Evelynn"], 1, 1)],
        "InfinityProtection": lambda: [G(5), ("AFTER_ROUNDS", 6, "ITEM", item["Artifact_InfinityForce"], 1, -1, -1), fx("ROWSHIELD", item["Artifact_InfinityForce"], .15)], "TheGoldenDragon": lambda: [N("ITEM", item["Artifact_MogulsMail"], 1, -1, -1), N("TEAMSIZE", -1), S(HI("Artifact_MogulsMail"), "HP", 600), S(HI("Artifact_MogulsMail"), "DR", .15)], "SoloPlate": lambda: [N("ITEM", item["GargoyleStoneplate"], 1, -1, -1), fx("ALONEROW", item["GargoyleStoneplate"], .17)],
        "ShimmerscaleEssence": lambda: [N("ITEM", item["Artifact_GamblersBlade"], 1, -1, -1), ("AFTER_COMBATS", 6, "ITEM", item["Artifact_MogulsMail"], 1, -1, -1)], "18_WeightTheWorth": lambda: [rule("WEIGHT"), N("DUP", 3, 1)], "GoodForSomethingI": lambda: [rule("BAREGOLD", .45)], "BonusGift": lambda: [G(2), rule("BONUSORB", .35)], "BonusGiftPlus": lambda: [G(4), rule("BONUSORB", .35)], "FutureFocused": lambda: [N("HP", -20), ("AFTER_COMBATS", 5, "RUNIT", 4, 1, 3, -1), ("AFTER_COMBATS", 5, "GOLD", 5)],
        **{k + "Destiny" + p: (lambda t=t, g=g: [N("AUGMENT", t), G(g)]) for k, t, v in (("Silver", 0, (2, 4, 7)), ("Gold", 1, (3, 5)), ("Prismatic", 2, (2, 7))) for p, g in zip(("", "Plus", "PlusPlus"), v)}, **{k: (lambda t=t, g=g: [N("AUGMENT", t), G(-g)]) for k, t, g in (("VIPAccess", 1, 5), ("VIPAccessPlus", 1, 8), ("VIPAccessPlusPlus", 1, 14), ("VIPAccessII", 2, 8), ("VIPAccessIIPlus", 2, 12))},
        "PortableForge": lambda: [N("ITEM", -2, 1, -1, -1)], "RadiantRelic": lambda: [N("RADIANT", -1, 1)], "BandOfThievesII": lambda: [N("ITEM", item["ThiefsGloves"], 2, -1, -1), ("AFTER_COMBATS", 5, "ITEM", item["ThiefsGloves"], 1, -1, -1)], "BandOfThievesIIPlus": lambda: [N("ITEM", item["ThiefsGloves"], 2, -1, -1), ("AFTER_COMBATS", 5, "ITEM", item["ThiefsGloves"], 1, -1, -1)], "BandOfThievesIIPlusPlus": lambda: [N("ITEM", item["ThiefsGloves"], 2, -1, -1), ("AFTER_COMBATS", 3, "ITEM", item["ThiefsGloves"], 1, -1, -1)],
        "TeamBuilding": lambda: [N("DUP", 3, 1), ("AFTER_COMBATS", 5, "DUP", 3, 1)], "CommerceCore": lambda: [N("ROLL", 16), ("ROUND", 0, "ROLL", 3)], "GiantAndMighty": lambda: [S("ALL", "HP", 225), S("ALL", "HP_PCT", .10)], "NestingAnvils": lambda: [N("ITEM", -2, 1, -1, -1), N("COMP", -2, 1), G(6)], "NestingAnvilsPlus": lambda: [N("ITEM", -2, 1, -1, -1), N("COMP", -2, 1), G(8)], **{"ChampDelivery" + p: (lambda c=c: [N("RUNIT", c, 1, 3, -1), ("AFTER_ROUNDS", 6, "RUNIT", c, 1, 3, -1)]) for p, c in (("", 2), ("Plus", 3), ("PlusPlus", 4))},
        "Heavenscale19_TheImmortalJourney": lambda: [N("UNIT", unit["Xayah"], 1, 1), N("ITEM", item["SpearOfShojin"], 1, -1, -1), G(10)], "SpreadingRoots": lambda: [N("EMBLEM", -1, 1), ("AFTER_COMBATS", 3, "EMBLEM", -1, 1)], "DuoQueue": lambda: [N("RUNIT", 5, 1, 2, -1), N("COMP", -1, 2)], "JeweledLotus_I": lambda: [S("ALL", "CRIT", .15), S("ALL", "PRECISION", 1)], "JeweledLotus_II": lambda: [S("ALL", "CRIT", .25), S("ALL", "CRITDMG", .10), S("ALL", "PRECISION", 1)],
        "RadiantRascal": lambda: [N("ITEM", item["ThiefsGloves"], 1, -1, -1), S(HI("ThiefsGloves"), "HP", 250), S(HI("ThiefsGloves"), "AD", .2), S(HI("ThiefsGloves"), "AP", .2)], "Cloning": lambda: [rule("CLONING")], "TwinGuardians": lambda: [S("FRONT", "HP", 70), S("FRONT", "ARMOR", 25), S("FRONT", "MR", 25)], "MoneyHungry_NotBroken": lambda: [G(7), ("STAGE", 0, "GOLD", 7)], "MoneyHungryPlus": lambda: [G(13), ("STAGE", 0, "GOLD", 7)], "Royalties": lambda: [N("TEAMSIZE", 1), G(2), ("ROUND", 0, "GOLD", 2)], "TacticiansKitchen": lambda: [N("EMBLEM", -1, 1), ("AFTER_ROUNDS", 3, "TEAMSIZE", 1)],
        "Flexible": lambda: [N("EMBLEM", -1, 1), ("STAGE", 0, "EMBLEM", -1, 1), S("ALL", "HP", 45)], "GoldenGamble": lambda: [G(2), N("ITEM", -1, 2, -1, -1)], "GoldenGamblePlus": lambda: [G(3), N("ITEM", -1, 2, -1, -1)], "GoldenGamblePlusPlus": lambda: [G(6), N("ITEM", -1, 2, -1, -1)], "ChampionAirdrop": lambda: [N("RUNIT", 2, 1, 3, -1), ("AFTER_ROUNDS", 5, "RUNIT", 2, 1, 4, -1), ("AFTER_ROUNDS", 11, "RUNIT", 2, 1, 5, -1)], "19_ChoreographerCirclet": None, "ShimmerscaleEssence": lambda: [N("ITEM", -1, 1, -1, 0), ("COMBAT", 0, "GOLD", 1), ("AFTER_COMBATS", 6, "ITEM", -1, 1, -1, 2)], "AllThatShimmers": lambda: [N("ITEM", item["Artifact_GoldCollector"], 1, -1, -1)], "AllThatShimmers+": lambda: [N("ITEM", item["Artifact_GoldCollector"], 1, -1, -1), G(4)],
        "OneBuffTwoBuff": lambda: [N("ITEM", item["RedBuff"], 1, -1, -1), N("ITEM", item["BlueBuff"], 1, -1, -1), N("DUP", 5, 1)], "PandorasItemsIII": lambda: [N("RADIANT", -1, 1)], "LateGameSpecialist": lambda: [("LEVEL", 9, "GOLD", 27)], "BirthdayReunion": lambda: [N("RUNIT", 2, 2, 1, -1), ("LEVEL", 6, "COMP", -1, 1), ("LEVEL", 9, "RUNIT", 5, 2, 1, -1)], "MaxBuild": lambda: [N("ROLL", 10), ("LEVEL", 9, "ROLL", 3), ("LEVEL", 9, "DUP", 5, 1)], "CalculatedLoss": lambda: [("LOSS", 0, "GOLD", 2), ("LOSS", 0, "ROLL", 1)], "19_RenegadeCrown": None,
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
