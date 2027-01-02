"""Which augments help each real comp in a fight. Writes data/compaug19.json, read by web/export_web.py.

usage: python tests/compare/compaug.py [--reps 40] [--procs 4] [--web web]
Only fighting strength is measured: augments that give gold, items, champions or rolls change no fight here and are left out.
"""
import argparse, json, os, subprocess
from concurrent.futures import ThreadPoolExecutor

R = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "..")); D = lambda *p: os.path.join(R, *p)


def boards(M, comps):
    uid = {u["id"]: i for i, u in enumerate(M["units"])}; iid = {x["name"]: i for i, x in enumerate(M["items"])}; out = []
    for c in comps:
        k, b = 0, []
        for u, its in c["units"]:
            n = M["units"][uid[u]]["cost"]; star = 1 if n == 7 else 2
            if its and k < 3: k += 1; star = 3 if c["reroll"] and n <= 3 else star
            b += [uid[u], star] + ([iid[x] for x in its] + [-1] * 3)[:3]
        out.append(f"{len(b) // 5} " + " ".join(map(str, b)))
    return f"{len(out)}\n" + "\n".join(out)


def top(M, rows, keep=(3, 4, 4)):
    base = rows[-1]; A = M["augments"]; L = []
    for t, n in enumerate(keep): L.append([[A[a]["id"], round(100 * (w - base))] for w, a in sorted(((w, a) for a, w in rows.items() if a >= 0 and A[a]["tier"] == t), reverse=True)[:n] if w - base >= .02])
    return dict(base=round(100 * base), top=L)


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("--reps", type=int, default=40); ap.add_argument("--procs", type=int, default=4); ap.add_argument("--web", default=D("web")); ap.add_argument("--raw", help="folder with results already measured, one file per comp"); A = ap.parse_args()
    M = json.load(open(D("data", "set19.json"))); C = json.load(open(D("data", "meta19.json"))); os.makedirs(D("build"), exist_ok=True); bf, exe = D("build", "boards.txt"), D("build", "augfight"); open(bf, "w").write(boards(M, C))

    def run(k):
        if A.raw: txt = open(os.path.join(A.raw, f"{k}.txt")).read()
        else: txt = subprocess.run([exe, D("data", "set19.txt"), os.path.join(A.web, "rate.bin"), os.path.join(A.web, "mind.bin"), bf, str(k), "5", str(A.reps), "0", str(len(M["augments"]))], capture_output=True, text=True, check=True).stdout
        return {int(x[0]): float(x[1]) for x in map(str.split, txt.splitlines())}

    if not A.raw: subprocess.run(["g++", "-std=c++17", "-O3", "-march=native", "-ffast-math", "-Wno-attributes", "-o", exe, D("tests", "compare", "augfight.cpp")], check=True)
    with ThreadPoolExecutor(A.procs) as ex: rows = list(ex.map(run, range(len(C))))
    assert all(len(r) == len(M["augments"]) + 1 for r in rows), "a comp is missing results"
    out = [dict(title=c["title"], **top(M, r)) for c, r in zip(C, rows)]; json.dump(out, open(D("data", "compaug19.json"), "w"), ensure_ascii=False, separators=(",", ":"))
    nm = {a["id"]: a["name"] for a in M["augments"]}
    for o in out: print("%3d%% %-44s %s" % (o["base"], o["title"][:44], " | ".join(", ".join(f"{nm[a]} +{v}" for a, v in t) for t in o["top"])))


main()
