"""Fight real Set 19 comps (op.gg, patch 19.2b) against each other and compare with their real results."""
import json, os, sys
import numpy as np
R = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."); sys.path.insert(0, os.path.join(R, "train"))
from sim import *

S = Set(os.path.join(R, "data", "set19.txt")); M = json.load(open(os.path.join(R, "data", "set19.json"))); Z = np.load(os.path.join(R, "data", "ratings19.npz")); S.ratings(Z["unit"], Z["trait"], Z["item"])
uid = {u["id"]: i for i, u in enumerate(M["units"])}; iid = {x["name"]: i for i, x in enumerate(M["items"])}; cost = [u["cost"] for u in M["units"]]; nm = [u["name"] for u in M["units"]]
RC = json.load(open(os.path.join(R, "tests", "compare", "realcomps.json"))); reps = int(sys.argv[1]) if len(sys.argv) > 1 else 40


def board(c):
    b, k = [], 0
    for u, its in c["units"]:
        u = uid[u]; n = cost[u]; star = 1 if n == 7 else 2
        if its and k < 3: k += 1; star = 3 if c["reroll"] and n <= 3 else star
        b.append((u, star, -1, [iid[x] for x in its]))
    return team(b)


B = [board(c) for c in RC]; n = len(B); pr = [(i, j) for i in range(n) for j in range(i)]; T = np.array([(B[i], B[j]) for i, j in pr for _ in range(reps)])
meta = None; w, s, d, tm = S.fights(T, 5, meta); w = w.reshape(-1, reps); win = np.zeros((n, n)); dealt = np.zeros((n, SIDE)); d = d.reshape(len(pr), reps, 2, SIDE).mean(1)
for k, (i, j) in enumerate(pr): a = (w[k] == 0).mean(); win[i, j], win[j, i] = a, (w[k] == 1).mean(); dealt[i] += d[k, 0]; dealt[j] += d[k, 1]
p = win.sum(1) / (n - 1); real = np.array([c["place"] for c in RC]); wr = np.array([c["win"] for c in RC]); rk = lambda x: np.argsort(np.argsort(x))
print("fight length: mean %.1fs, quartiles %s, overtime %.0f%%" % (tm.mean(), np.percentile(tm, [25, 50, 75]).round(1), (tm > 30).mean() * 100))
print("rank agreement with real placement %.2f, with real win rate %.2f" % (-np.corrcoef(rk(p), rk(real))[0, 1], np.corrcoef(rk(p), rk(wr))[0, 1]))
for i in np.argsort(-p): print("%3.0f%% real %.2f  %-44s top damage: %s" % (p[i] * 100, real[i], RC[i]["title"][:44], ", ".join("%s %.0f%%" % (nm[B[i][k, 0]], 100 * dealt[i, k] / dealt[i].sum()) for k in np.argsort(-dealt[i])[:3])))
full = [i for i, x in enumerate(M["items"]) if x["kind"] == 1]; pc = {}
for c in RC:
    for u, its in c["units"]:
        for x in its:
            i = iid[x]
            if i in full: pc.setdefault(x, []).append((Z["item"][uid[u]][full] < Z["item"][uid[u]][i]).mean())
v = np.concatenate([np.array(x) for x in pc.values()]); print("real item choices sit at percentile %.0f of the simulator's ranking (50 = no agreement), %d choices" % (v.mean() * 100, len(v)))
print(" ".join("%s:%.0f(%d)" % (k, 100 * np.mean(x), len(x)) for k, x in sorted(pc.items(), key=lambda q: np.mean(q[1]))))

# Expensive boards are stronger but harder to reach, so compare after removing board size and cost.
X = np.array([[1, len(c["units"]), sum(cost[uid[u]] * (3 if s == 3 else 1) for (u, _), s in zip(c["units"], b[:, 1])), c["reroll"]] for c, b in zip(RC, B)], float); res = lambda y: y - X @ np.linalg.lstsq(X, y, rcond=None)[0]
rp = res(p); print("after removing size and cost: agreement with real placement %.2f, with win rate %.2f; group means: reroll %.0f%%, others %.0f%%" % (-np.corrcoef(rp, res(real))[0, 1], np.corrcoef(rp, res(wr))[0, 1], 100 * p[X[:, 3] == 1].mean(), 100 * p[X[:, 3] == 0].mean()))
J = [(nm[u], np.mean([rp[i] for i in range(n) if u in B[i][:, 0]]), np.mean([res(real)[i] for i in range(n) if u in B[i][:, 0]]), sum(u in b[:, 0] for b in B)) for u in range(S.U)]; J = [x for x in J if x[3] >= 3]; J.sort(key=lambda x: x[1])
print("weaker here than expected:", ", ".join("%s %+.0f%% (real %+.2f, %d)" % (a, 100 * b, c, k) for a, b, c, k in J[:14])); print("stronger here:", ", ".join("%s %+.0f%% (real %+.2f, %d)" % (a, 100 * b, c, k) for a, b, c, k in J[-14:]))
