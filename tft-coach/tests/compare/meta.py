"""How close are the AI's final boards to real comps? usage: meta.py RUN_DIR [games]"""
import json, os, sys, collections
import numpy as np, torch
R = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."); sys.path.insert(0, os.path.join(R, "train"))
from sim import *
from net import make, mind, upgrade
from goals import Goals
from calibrate import load
run = sys.argv[1]; n = int(sys.argv[2]) if len(sys.argv) > 2 else 60; f = os.path.join(run, "set.txt"); S = load(Set(f), os.path.join(run, "ratings.npz")); M = json.load(open(os.path.join(run, "set.json"))); ids = [u["id"] for u in M["units"]]; nm = [u["name"] for u in M["units"]]
net = make(S); net.load_state_dict(upgrade(torch.load(os.path.join(run, "last.pt"), weights_only=False, map_location="cpu")["net"], S.D)); B = mind(S, net); GL = Goals(S, f); RC = json.load(open(os.path.join(R, "tests", "compare", "realcomps.json"))); T = sum(c["games"] for c in RC)
sets = [{ids.index(u) for u, _ in c["units"]} for c in RC]; rng = np.random.default_rng(0)
def boards(free):
    e = Env(S, n, 7); pl = np.zeros(e.N)
    while True:
        on = e.observe()
        if not on.any(): break
        i = np.nonzero(on)[0]; a = np.zeros(e.N, np.int32); a[i] = B.act(e, i)[0]; new = None
        if free: d = np.nonzero(on & GL.due(e, e.info()))[0]; new = GL.choose(B, e, d, rng, .06) if len(d) else None
        e.step(a, autoreset=False); new is not None and e.set_goal(np.where(e.done == 1, -2, new)); pl = np.where(e.done == 1, e.place, pl)
    return [(pl[s], {int(u[0]) for u in e.units(s // 8, s % 8) if u[2] == 1}) for s in range(e.N)]
for name, free in (("free choice", True), ("dealt teams", False)):
    L = boards(free); best = [max((len(b & c) / len(c), k) for k, c in enumerate(sets)) for _, b in L]; x = np.array([v for v, _ in best]); p = np.array([a for a, _ in L]); rnd = np.mean([max(len(set(rng.choice(len(ids), 8, False)) & c) / len(c) for c in sets) for _ in range(300)])
    print("%s: %d boards share %.0f%% of their closest real comp on average (random boards %.0f%%); %.0f%% of boards share half or more, %.0f%% share 70%% or more; place %.2f when half or more, %.2f otherwise" % (name, len(L), 100 * x.mean(), 100 * rnd, 100 * (x >= .5).mean(), 100 * (x >= .7).mean(), p[x >= .5].mean() if (x >= .5).any() else 0, p[x < .5].mean()))
    print("  closest comps:", ", ".join("%s %.0f%%" % (RC[k]["title"][:34], 100 * v / len(L)) for k, v in collections.Counter(k for (v, k) in best if v >= .5).most_common(8)))
    use = collections.Counter(u for _, b in L for u in b); real = collections.Counter(); [real.update({u: c["games"] / T for u in s}) for c, s in zip(RC, sets)]; d = sorted(((use[u] / len(L) - real[u]), nm[u], use[u] / len(L), real[u]) for u in range(len(ids)))
    print("  used more than real:", ", ".join("%s %.0f/%.0f" % (b, 100 * c, 100 * r) for _, b, c, r in d[::-1][:12])); print("  used less:", ", ".join("%s %.0f/%.0f" % (b, 100 * c, 100 * r) for _, b, c, r in d[:12]))
