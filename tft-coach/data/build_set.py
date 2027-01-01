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
PROCS = ["NONE", "ARCHANGEL", "TITANS", "BT", "STERAKS", "BURN", "STEADFAST", "VISAGE", "LW", "RAGEBLADE", "CROWNGUARD", "HOJ", "GUNBLADE", "DCLAW", "VOID", "PROTECTOR", "BRAMBLE", "KRAKEN", "SUNFIRE", "QSS", "IONIC", "EVENSHROUD", "GARGOYLE", "THIEF", "HELM", "EDGE", "GSLAYER", "STRIKER", "NASHOR"]
PR = {k: i for i, k in enumerate(PROCS)}
ROLE = {"Tank": 0, "Fighter": 1, "Reaper": 2, "Carry": 3, "Caster": 4, "Specialist": 5}

# Rules. Odds match the drop table in the game's map file (patch 16.24). Copies, XP, income,
# streaks and player damage are from Set 19 community tables (checked January 2027).
RULES = """ODDS 100 0 0 0 0 100 0 0 0 0 75 25 0 0 0 55 30 15 0 0 45 33 20 2 0 30 40 25 5 0 19 30 40 10 1 15 20 32 30 3 10 17 25 33 15 5 10 20 40 25
COPIES 30 25 18 10 9
XP 2 2 6 10 20 36 60 68 68 9999
DMG 0 2 6 7 10 12 17 150
STREAK 0 0 1 1 1 2 3 3"""

# Health values missing from the data file. Locke and Sona are published; the other two are estimates from peers.
HP_FIX = {"DA_Locke19": 1000, "DA_Sona19": 1000, "DA_Shyvana19": 1300, "DA_Tibbers19": 1100}

# Unlock quests that could be confirmed or closely approximated. Others are treated as always available.
LOCKS = [  # unit, level, kind, need, a, b   (see struct Lock in engine/game.hpp)
    ("DA_Tibbers19", 0, 4, 1, "DA_Annie19", 0), ("DA_Evelynn19", 0, 0, 3, "DA_KDA19", "DA_Renegade19"),
    ("DA_Syndra19", 0, 1, 5, "DA_OceanSong19", "DA_Choreographer19"), ("DA_Alune19", 7, 0, 4, "DA_Heartsteel19", "DA_Prodigy19"),
    ("DA_Kayle19", 7, 0, 4, "DA_Pentakill19", "DA_Swiftstriker19"), ("DA_Vayne19", 7, 1, 5, "DA_DemonVision19", "DA_Trickshot19"),
    ("DA_Yasuo19", 7, 1, 6, "DA_TrueDamage19", "DA_Mosher19"), ("DA_Zac19", 7, 0, 5, "DA_OceanSong19", "DA_Juggernaut19"),
    ("DA_Jinx19", 7, 5, 0, 0, 0), ("DA_Thresh19", 7, 1, 8, "DA_Virtuosos19", "DA_Virtuosos19"),
    ("DA_Aphelios19", 0, 6, 1, "DA_Alune19", "DA_Yone19"), ("DA_Mordekaiser19", 0, 1, 10, "DA_Pentakill19", "DA_Pentakill19"),
    ("DA_AkaliKDA19", 0, 1, 12, "DA_KDA19", "DA_KDA19"), ("DA_Akali_TrueDamage19", 0, 1, 10, "DA_TrueDamage19", "DA_TrueDamage19"),
    ("DA_Pyke19", 7, 3, 85, 0, 0), ("DA_Wukong19", 0, 2, 2, "DA_Xayah19", 0), ("DA_Janna19", 0, 2, 5, "DA_Xayah19", 1),
    ("DA_LeeSin19", 0, 2, 4, "DA_Xayah19", 2), ("DA_Vladimir19", 8, 5, 0, 0, 0)]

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
# The mixer trait's per-point values are not in the data; 2% attack and ability power per point is an estimate.
ILLBEATS = {2: 0.20, 3: 0.32, 4: 0.54}

P = lambda *a: a
ITEMS = {   # stats as (stat, field), then effect and the fields it reads; fit 0 attack, 1 ability, 2 tank, 3 bruiser
    "RabadonsDeathcap": ([("AP", "AbilityPower"), ("AP_MULT", "APMultiplierMinusOne")], None, [], 1),
    "ArchangelsStaff": ([("AP", "Base_AP"), ("REGEN", "Base_ManaPerSecond")], "ARCHANGEL", [("APStack", .01), "Period"], 1),
    "WarmogsArmor": ([("HP", "Base_Health"), ("HP_PCT", "HealthMaxMultiplierMinusOne")], None, [], 2),
    "TitansResolve": ([("ARMOR", "Base_Armor"), ("AS", "Base_AttackSpeedMinusOne")], "TITANS", ["ADAPPerStack", "MaxStacks", "MaxHPFullStacksMinusOne"], 3),
    "Bloodthirster": ([("AD", "BaseAD"), ("AP", "BaseAP"), ("MR", "BaseMagicResist"), ("VAMP", "BaseOmnivamp")], "BT", ["ShieldMaxHealthRatio", "ThresholdMaxHealthRatio", "AdditionalOmnivamp"], 3),
    "SpearOfShojin": ([("AD", "AttackDamage"), ("AP", "AbilityPower"), ("REGEN", "ManaPerSecond"), ("MANA_ATK", "ManaPerAttack")], None, [], 1),
    "SteraksGage": ([("AD", "BaseAD"), ("HP", "BaseHealth")], "STERAKS", ["ShieldMaxHealthRatio", "MaxHealthProcThreshold", "Duration"], 3),
    "Morellonomicon": ([("AP", "BaseAP"), ("HP", "BaseHealth"), ("REGEN", "BaseManaRegen")], "BURN", ["BurnAndWoundDuration"], 1),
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
    "BrambleVest": ([("ARMOR", "ArmorBase"), ("HP_PCT", "MaxHealthMultiplierMinusOne")], "BRAMBLE", ["MagicDamageWhenHit", "Cooldown"], 2),
    "KrakensFury": ([("AD", "Base_AD"), ("AS", "Base_ASMinusOne"), ("MR", "Base_MR")], "KRAKEN", [("ADCounter", .01), "Bonus_AS", "MaxStacks"], 0),
    "SunfireCape": ([("ARMOR", "Armor"), ("HP", "MaxHealth"), ("HP_PCT", "MaxHealthMultiplierMinusOne")], "SUNFIRE", ["BurnWoundDuration", "BurnWoundFrequency"], 2),
    "Quicksilver": ([("AS", "Base_AttackSpeedMinusOne"), ("CRIT", "Base_CritChance"), ("MR", "Base_MagicResist")], "QSS", ["EffectDuration", "StacksToAtkSpdMinusOne"], 0),
    "IonicSpark": ([("AP", "Base_AP"), ("HP", "Base_Health"), ("MR", "Base_MR")], "IONIC", ["ShredPercent", "EnemyCastManaAsDamagePercent"], 2),
    "Evenshroud": ([("HP", "HealthMax"), ("MR", "MagicResist")], "EVENSHROUD", [("SunderPercent", .01), "ArmorOnBattleStart", "OnBattleStartEffectDuration"], 2),
    "GargoyleStoneplate": ([("ARMOR", "Armor"), ("MR", "MagicResist"), ("HP", "HealthMax")], "GARGOYLE", ["ArmorPerTargetingEnemy"], 2),
    "ThiefsGloves": ([("CRIT", "Base_CritChance"), ("HP", "Base_Health")], "THIEF", [], 3),
    "AdaptiveHelm": ([("MR", "MagicResistBase"), ("REGEN", "ManaRegenBase")], "HELM", ["ManaMultiplierFromAllSources", "ArmorForTanksandFighters", "ADForOthers"], 1),
    "EdgeOfNight": ([("AD", "AttackDamage"), ("AP", "AbilityPower"), ("ARMOR", "Armor"), ("AS", "AttackSpeedMinusOne")], "EDGE", ["HPPercentageToProcAt", "MissingHPHeal", "UntargetableDuration"], 3),
    "GiantSlayer": ([("AD", "AttackDamage"), ("AP", "AbilityPower"), ("AS", "AttackSpeedMinusOne")], "GSLAYER", ["AmpRatioAgainstTanks"], 0),
    "StrikersFlail": ([("AS", "Base_AttackSpeedMinusOne"), ("CRIT", "Base_CritChance"), ("AMP", "Base_DamageAmp"), ("HP", "Base_Health")], "STRIKER", ["DABuff", "MaxStacks"], 0),
    "NashorsTooth": ([("AP", "AbilityPowerBase"), ("AS", "AttackSpeedBaseMinusOne"), ("CRIT", "CritChance"), ("HP", "HealthBase")], "NASHOR", ["ManaPerAttack", "ManaPerAttack_BonusOnCrit"], 1),
    "RedBuff": ([("AS", "Base_AttackSpeedMinusOne"), ("AMP", "Base_DamageAmp")], "BURN", ["Duration"], 0),
}
COMPS = [("BFSword", "AD", "AD%"), ("NeedlesslyLargeRod", "AP", "AP"), ("RecurveBow", "AS", "ASMinusOne"), ("TearOfTheGoddess", "REGEN", "ManaRegen"), ("ChainVest", "ARMOR", "Armor"), ("NegatronCloak", "MR", "MR"), ("GiantsBelt", "HP", "Health"), ("SparringGloves", "CRIT", "CritChance")]


def num(x):
    return f"{float(x):.6g}"


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("--json"); ap.add_argument("--set", default="TFTSet19"); ap.add_argument("--out", default=os.path.join(HERE, "set19.txt")); A = ap.parse_args()
    raw = open(A.json, "rb").read() if A.json else urllib.request.urlopen(URL, timeout=180).read()
    d = json.loads(raw); s = next(x for x in d["setData"] if x["mutator"] == A.set); by = {i["apiName"]: i for i in d["items"]}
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
            def val(spec):
                f = spec[1]; x = f if isinstance(f, (int, float)) else v[f]
                if len(spec) > 2: x -= v[spec[2][1:]]
                return x
            o = [(ST[q[0]], val(q)) for q in own]; m = [(ST[q[0]], val(q)) for q in team]
            if t["apiName"] == "DA_Illbeats19": k = ILLBEATS[need]; o = [(ST["AD"], k / 2), (ST["AP"], k / 2)]; m = [(ST["AD"], k / 2), (ST["AP"], k / 2)]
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
        cast = 0.25 if c["apiName"] in ("DA_Lucian19", "DA_Ashe19", "DA_Kaisa19", "DA_Yunara19", "DA_Jax19", "DA_Senna19") else 0.5
        out.append(" ".join(["UNIT", c["apiName"], str(cost), str(role), str(int(st["range"]))] + [num(x) for x in (hp, st["damage"], st["attackSpeed"], st["armor"], st["magicResist"], st["initialMana"] or 0, st["mana"] or 0, st["critChance"], st["critMultiplier"], cast, 0)] + [num(x) for x in aa] + [str(len(ts))] + [str(x) for x in ts] + ["0", str(len(pars))] + [f"{k} " + " ".join(num(x) for x in v) for k, v in pars.items()]))
        nm = c["name"] + (" (K/DA)" if c["apiName"] == "DA_AkaliKDA19" else " (True Damage)" if c["apiName"] == "DA_Akali_TrueDamage19" else "")
        meta["units"].append(dict(id=c["apiName"], name=nm, cost=cost, role=c["role"], range=int(st["range"]), traits=ts, ability=c["ability"]["name"]))

    cid = {}
    for i, (n, stat, f) in enumerate(COMPS):
        e = by["DA_Component_" + n]["effects"]; cid[n] = i
        out.append(f"ITEM {n} -1 -1 0 0 0 0 0 {1 if stat in ('AP', 'REGEN') else 2 if stat in ('HP', 'ARMOR', 'MR') else 0} 1 {ST[stat]} {num(e[f])}"); meta["items"].append(dict(id=n, name=by["DA_Component_" + n]["name"], comp=None))
    for n, (stats, pr, fields, fit) in ITEMS.items():
        it = by["DA_" + n]; e = it["effects"]; a, b = (cid[re.sub(r".*_", "", q)] for q in it["composition"]); pv = []
        for f in fields: pv.append(e[f[0]] * f[1] if isinstance(f, tuple) else e[f])
        pv += [0] * (4 - len(pv)); sv = [(ST[k], f if isinstance(f, (int, float)) else e[f]) for k, f in stats]
        out.append(f"ITEM {n} {a} {b} {PR[pr or 'NONE']} " + " ".join(num(x) for x in pv) + f" {fit} {len(sv)} " + " ".join(f"{k} {num(v)}" for k, v in sv)); meta["items"].append(dict(id=n, name=it["name"], comp=[a, b]))
    assert len(ITEMS) == 36, len(ITEMS)

    tapi = {t["id"]: i for i, t in enumerate(meta["traits"])}; ref = lambda x: x if isinstance(x, int) else uid.get(x, tapi.get(x))
    for u, lvl, kind, need, a, b in LOCKS: out.append(f"LOCK {uid[u]} {lvl} {kind} {need} {ref(a)} {ref(b)}")
    meta["locked"] = [uid[l[0]] for l in LOCKS]
    open(A.out, "w").write("\n".join(out) + "\n"); json.dump(meta, open(os.path.splitext(A.out)[0] + ".json", "w"), ensure_ascii=False, indent=0)
    print(f"{len(meta['units'])} champions, {len(meta['traits'])} traits, {len(meta['items'])} items -> {A.out}")


if __name__ == "__main__":
    main()
