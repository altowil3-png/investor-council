"""One short table: how the simulator agrees with published damage, toughness and real comps. usage: summary.py [fights per pair]"""
import glob, html, json, os, re, statistics as st, subprocess, sys
import numpy as np
R = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."); sys.path.insert(0, os.path.join(R, "train"))
from sim import *

M = json.load(open(os.path.join(R, "data", "set19.json"))); W = os.environ.get("PAGES", "/tmp/claude-0/s/076394375056/scratchpad/web/ch/"); txt = os.path.join(R, "data", "set19.txt")
uid = {u["id"]: i for i, u in enumerate(M["units"])}; iid = {x["name"]: i for i, x in enumerate(M["items"])}; cost = [u["cost"] for u in M["units"]]; nm = [u["name"] for u in M["units"]]; ix = [u["id"] for u in M["units"]]
RC = json.load(open(os.path.join(R, "tests", "compare", "realcomps.json"))); reps = int(sys.argv[1]) if len(sys.argv) > 1 else 40
alias = {"K/DA Akali": "DA_AkaliKDA19", "True Damage Akali": "DA_Akali_TrueDamage19"}; names = {}
for u in M["units"]: names.setdefault(u["name"].split(" (")[0], u["id"])
dps, ehp = {}, {}
for f in glob.glob(W + "*.html"):
    s = re.sub(r"\s+", " ", html.unescape(re.sub(r"<[^>]+>", " ", re.sub(r"(?is)<(script|style|svg)\b.*?</\1>", " ", open(f).read())))); n = re.search(r"Champions / (.+?) \1", s)
    for d, p in ((dps, r"([\d,]+) DPS ?★"), (ehp, r"([\d,]+) effective health ?★")):
        q = re.search(p, s)
        if n and q: d[alias.get(n[1]) or names.get(n[1])] = int(q[1].replace(",", ""))
run = lambda *a: subprocess.run([os.path.join(R, "build", "dps"), txt, *a], capture_output=True, text=True).stdout.split("\n")
md = {l.split()[0]: float(l.split()[1]) for l in run() if l}; mt = {l.split()[0]: float(l.split()[2]) for l in run("tank") if l and l.split()[1] == "-"}
rel = lambda m, p: {i: m[i] / v for i, v in p.items() if i in m}
for name, r in (("damage", rel(md, dps)), ("toughness", rel(mt, ehp))):
    med = st.median(r.values()); print("%s: %d champions, median ratio %.2f, within 20%%: %d, median gap %.0f%%; furthest: %s" % (name, len(r), med, sum(abs(v / med - 1) < .2 for v in r.values()), 100 * st.median(abs(np.log(v / med)) for v in r.values()), ", ".join("%s %.2f" % (nm[uid[i]], v) for i, v in sorted(r.items(), key=lambda q: -abs(np.log(q[1] / med)))[:12])))

S = Set(txt); rk = lambda x: np.argsort(np.argsort(x)); real = np.array([c["place"] for c in RC]); wr = np.array([c["win"] for c in RC]); n = len(RC); pr = [(i, j) for i in range(n) for j in range(i)]
def star(c, u, its, k, mode):      # listed: up to three item holders of a reroll comp have three stars; full: every champion of up to the rolled-for cost does
    if cost[u] == 7: return 1
    low = cost[u] <= 3 if mode == "listed" else cost[u] <= (3 if "Reroll 7" in c["title"] else 2)
    return 3 if c["reroll"] and low and (mode == "full" or (its and k < 3)) else 2
out = {}
for mode in ("listed", "full"):
    B, gold = [], []
    for c in RC:
        b, k = [], 0
        for a, its in c["units"]: u = uid[a]; b.append((u, star(c, u, its, k, mode), -1, [iid[x] for x in its])); k += bool(its)
        B.append(team(b)); gold.append(sum(cost[u[0]] * (3 if u[1] == 3 else 1) for u in b))
    w = S.fights(np.array([(B[i], B[j]) for i, j in pr for _ in range(reps)]), 5)[0].reshape(-1, reps); win = np.zeros((n, n))
    for k, (i, j) in enumerate(pr): win[i, j], win[j, i] = (w[k] == 0).mean(), (w[k] == 1).mean()
    p = win.sum(1) / (n - 1); X = np.array([[1, len(c["units"]), g, c["reroll"]] for c, g in zip(RC, gold)], float); res = lambda y: y - X @ np.linalg.lstsq(X, y, rcond=None)[0]; g = np.array([c["games"] for c in RC]) > 2e4
    cor = lambda a, b, m=slice(None): np.corrcoef(rk(a[m]), rk(b[m]))[0, 1]; rp = res(p)
    print("%-6s comps: rank agreement with placement %+.2f, win rate %+.2f; comps with 20000+ games %+.2f, %+.2f; after removing size and cost %+.2f, %+.2f; reroll win %.0f%%, others %.0f%%; spread %.0f%%" % (mode, -cor(p, real), cor(p, wr), -cor(p, real, g), cor(p, wr, g), -np.corrcoef(rp, res(real))[0, 1], np.corrcoef(rp, res(wr))[0, 1], 100 * p[X[:, 3] == 1].mean(), 100 * p[X[:, 3] == 0].mean(), 100 * p.std()))
    J = sorted((np.mean([rp[i] for i in range(n) if u in B[i][:, 0]]), nm[u], sum(u in b[:, 0] for b in B)) for u in range(S.U) if sum(u in b[:, 0] for b in B) >= 3); show = lambda L: ", ".join("%s %+.0f" % (a, 100 * v) for v, a, _ in L)
    print("   weaker:", show(J[:14])); print("   stronger:", show(J[::-1][:14])); print("   order:", ", ".join("%s %.0f" % (re.sub(r"(Fast leveling|Reroll) ", "", RC[i]["title"]), 100 * p[i]) for i in np.argsort(-p)))
