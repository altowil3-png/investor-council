"""Run the study tool for normal play and for each habit, then print what matters for writing lessons.

usage: python train/lessons.py [--games 600] [--procs 4] [--rules base,randaug,...]
Uses the exported network in web/, so run web/export_web.py first. Results go to runs/study/RULE.json.
"""
import argparse, json, os, subprocess
from concurrent.futures import ThreadPoolExecutor

R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
RULES = ["base", "econ", "save50", "spend", "rush", "noxp", "noroll", "noroll32", "noroll41", "randaug", "randmake", "randgive", "holditems", "randcar", "randgoal", "stay", "noform"]


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("--games", type=int, default=600); ap.add_argument("--procs", type=int, default=4); ap.add_argument("--rules", default=",".join(RULES)); ap.add_argument("--web", default=os.path.join(R, "web")); ap.add_argument("--set", default=os.path.join(R, "data", "set19.txt")); A = ap.parse_args()
    I = json.load(open(os.path.join(A.web, "set.json")))[0]; out = os.path.join(R, "runs", "study"); os.makedirs(out, exist_ok=True); per = 100

    def run(job):
        rule, k = job; n = A.games * (3 if rule == "base" else 1)
        if k * per >= n: return rule, None
        return rule, json.loads(subprocess.run([os.path.join(R, "build", "study"), A.set, os.path.join(A.web, "rate.bin"), os.path.join(A.web, "mind.bin"), str(I["hid"]), str(I["k"]), str(per), str(1000 + k * per), rule], capture_output=True, text=True, check=True).stdout)

    D = {}
    with ThreadPoolExecutor(A.procs) as ex:
        for rule, d in ex.map(run, [(r, k) for r in A.rules.split(",") for k in range(max(1, 3 * A.games // per))]):
            if d: D.setdefault(rule, []).append(d)
    for rule, L in D.items(): D[rule] = merge(L); json.dump(D[rule], open(os.path.join(out, rule + ".json"), "w"))
    report(I, out)


def merge(L):
    n = sum(d["games"] for d in L); o = dict(rule=L[0]["rule"], games=n); o.update({k: sum(d[k] * d["games"] for d in L) / n for k in ("place", "top4", "win", "switched")})
    o["se"] = (sum((d["se"] ** 2 + (d["place"] - o["place"]) ** 2 / max(1, d["games"])) * d["games"] ** 2 for d in L)) ** .5 / n
    add = lambda a, b: [a[0] + b[0]] + [(x * a[0] + y * b[0]) / max(1, a[0] + b[0]) for x, y in zip(a[1:], b[1:])]
    o["rounds"] = {b: {} for b in ("all", "top", "bottom")}; o["offered"] = {}
    for d in L:
        for b in o["rounds"]:
            for k, x in d["rounds"][b].items(): o["rounds"][b][k] = add(o["rounds"][b][k], x) if k in o["rounds"][b] else x
        for k, x in d["offered"].items(): o["offered"][k] = o["offered"].get(k, 0) + x
        for t, v in d.items():
            if isinstance(v, dict) and t not in ("rounds", "offered"):
                q = o.setdefault(t, {})
                for k, x in v.items(): q[k] = add(q[k], x) if k in q else x
    return o


def report(I, out):
    D = {f[:-5]: json.load(open(os.path.join(out, f))) for f in os.listdir(out) if f.endswith(".json") and f != "all.json"}; b = D["base"]; un, tn, an, it = [u[0] for u in I["units"]], [t[0] for t in I["traits"]], I["augments"], [i[0] for i in I["items"]]
    print("habit: average place against the same field (base %.2f, %d games)" % (b["place"], b["games"]))
    for r, d in sorted(D.items(), key=lambda x: x[1]["place"]): print("  %-10s %.2f  costs %+.2f ± %.2f  top4 %.0f%%" % (r, d["place"], d["place"] - b["place"], 1.96 * (d["se"] ** 2 + b["se"] ** 2) ** .5, 100 * d["top4"]))
    print("round: level/gold kept/health, top two then bottom three"); print("  " + " | ".join("%s %.1f/%.0f/%.0f vs %.1f/%.0f/%.0f" % (k, *b["rounds"]["top"][k][1:4], *b["rounds"]["bottom"][k][1:4]) for k in b["rounds"]["top"] if k in b["rounds"]["bottom"] and k < "6"))
    tot = 8 * b["games"]; tab = lambda t, name, lo, n=14: print(t + ": " + ", ".join("%s %.0f%% %.2f" % (name(k), 100 * x[0] / tot, x[1]) for k, x in sorted(b[t].items(), key=lambda q: q[1][1]) if x[0] >= lo * tot)[:1800])
    gn = lambda k: "-" if int(k) < 0 else tn[int(k)] if int(k) < 1000 else "meta " + str(I["comps"][int(k) - 1000].get("name") or I["comps"][int(k) - 1000].get("title"))
    tab("goal", gn, .002); tab("carry", lambda k: un[int(k)], .008); tab("unlocks", str, 0); tab("locked", lambda k: un[int(k)], .003); tab("level", str, 0); tab("form", str, 0)
    tab("trait", lambda k: tn[int(k) // 10] + " " + str(I["traits"][int(k) // 10][1][int(k) % 10]), .02)
    hit = sum(x[0] for x in b.get("reached", {}).values()); print("finished with the target trait active: %.0f%%; by target: %s" % (100 * hit / tot, ", ".join("%s %.0f%%" % (gn(k), 100 * b.get("reached", {}).get(k, [0])[0] / x[0]) for k, x in sorted(b["goal"].items(), key=lambda q: -b.get("reached", {}).get(q[0], [0])[0] / q[1][0]) if int(k) >= 0)))
    print("switched target between 2-1 and 4-1: %.0f%%" % (100 * b["switched"]))
    pick = [(b["aug"][k][0] / x, b["aug"][k][1], k, x) for k, x in b["offered"].items() if k in b["aug"] and x >= 25]
    for z in range(3): q = sorted([p for p in pick if an[int(p[2])][1] == z], reverse=True); print("augments tier %d most picked: %s\n   least: %s" % (z, ", ".join("%s %.0f%% %.2f" % (an[int(k)][0], 100 * p, pl) for p, pl, k, x in q[:12]), ", ".join("%s %.0f%%" % (an[int(k)][0], 100 * p) for p, pl, k, x in q[-8:])))
    by = {}
    for k, x in b["item"].items(): by.setdefault(int(k) // 1000, []).append((x[0], it[int(k) % 1000]))
    print("items on carries: " + " | ".join("%s: %s" % (un[int(u)], ", ".join(n for _, n in sorted(by[int(u)], reverse=True)[:4])) for u, x in sorted(b["carry"].items(), key=lambda q: -q[1][0])[:16] if int(u) in by))


if __name__ == "__main__":
    main()
