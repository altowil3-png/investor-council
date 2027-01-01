"""Measure how strong each unit, trait tier and item is by simulating fights.

The ratings drive lineup choice and itemisation in the game layer, and are
teaching material in their own right.
"""
import json, os, sys
import numpy as np
import torch
from sim import *


def parse(path):
    """Names and traits come from the JSON written next to the engine file."""
    m = json.load(open(os.path.splitext(path)[0] + ".json"))
    return m["units"], m["traits"], m["items"]


def sample_team(rng, units, by_trait, pool, n, star_p):
    """Random lineup biased toward sharing a trait, like a real board."""
    picks = []
    for t in rng.permutation(len(by_trait))[:rng.integers(0, 3)]:
        c = [u for u in by_trait[t] if u in pool and u not in picks]
        k = int(rng.integers(2, 7)); picks += list(rng.permutation(c)[:k])
    rest = [u for u in rng.permutation(list(pool)) if u not in picks]
    picks = (picks + rest)[:n]
    return [(int(u), int(rng.choice([1, 2, 3], p=star_p))) for u in picks]


def run(path, out, fights=400_000, item_fights=160, seed=0):
    S = Set(path); units, tiers, items = parse(path); rng = np.random.default_rng(seed)
    U, T = S.U, S.T; by_trait = [[i for i, u in enumerate(units) if t in u["traits"]] for t in range(T)]
    playable = {i for i, u in enumerate(units) if u["cost"] <= 5}
    full = [i for i, it in enumerate(items) if it["comp"]]
    F = U * 3 + T * 8

    base = 40_000; teams, lineups, levels = [], [], []
    for _ in range(base):
        n = int(rng.integers(4, 10)); p = [[.7, .3, 0], [.4, .55, .05], [.15, .7, .15]][rng.integers(3)]
        tm = sample_team(rng, units, by_trait, playable, n, p); lineups.append(tm); levels.append(n); teams.append(team([(u, s, -1) for u, s in tm]))
    teams = np.stack(teams); tr = S.tiers(teams); X = np.zeros((base, F), np.float32); stage = np.clip(np.array(levels) - 3, 2, 6)
    for i, tm in enumerate(lineups):
        for u, s in tm: X[i, u * 3 + s - 1] += 1
    solo = np.array([t["unique"] for t in tiers]); q, t = np.nonzero((tr >= 0) & ~solo); X[q, U * 3 + t * 8 + tr[q, t]] = 1   # a one-unit trait is part of that unit
    lv = np.array(levels)
    a, b = rng.integers(base, size=fights), rng.integers(base, size=fights)
    # Close matchups carry the most information, so re-pair by a first fit.
    w = torch.zeros(F, requires_grad=True); Xt = torch.tensor(X)
    for rnd in range(3):
        if rnd:
            s = X @ w.detach().numpy(); o = np.argsort(s + rng.normal(0, 1.0, base)); pos = rng.integers(0, base - 1, size=fights)
            a, b = o[pos], o[np.minimum(base - 1, pos + rng.integers(1, 2000, size=fights))]
        mt = np.stack([np.stack([stage[a], lv[a]], 1), np.stack([stage[a], lv[b]], 1)], 1)
        y = S.fights(np.stack([teams[a], teams[b]], 1), seed + rnd, mt)[0]; keep = y >= 0
        A, B, Y = torch.tensor(a[keep]), torch.tensor(b[keep]), torch.tensor((y[keep] == 0).astype(np.float32))
        cut = int(len(A) * .95); opt = torch.optim.Adam([w], 0.03)
        for it in range(1500):
            j = torch.randint(0, cut, (8192,)); z = (Xt[A[j]] - Xt[B[j]]) @ w
            loss = torch.nn.functional.binary_cross_entropy_with_logits(z, Y[j]) + 1e-4 * (w ** 2).sum()
            opt.zero_grad(); loss.backward(); opt.step()
            if it == 1000: opt.param_groups[0]["lr"] = 0.005
        with torch.no_grad():
            z = (Xt[A[cut:]] - Xt[B[cut:]]) @ w; acc = ((z > 0).float() == Y[cut:]).float().mean().item()
        print(f"round {rnd}: predicts unseen fights {acc:.3f}", flush=True)
    w = w.detach().numpy(); ur = np.zeros((U, 4), np.float32); ur[:, :3] = w[:U * 3].reshape(U, 3)
    ur[:, 1] = np.maximum(ur[:, 1], ur[:, 0] + .2); ur[:, 2] = np.maximum(ur[:, 2], ur[:, 1] + .3); ur[:, 3] = ur[:, 2] * 1.6
    ur -= min(0, ur[:, 0].min()) - .3
    tr = w[U * 3:].reshape(T, 8).copy(); seen = X[:, U * 3:].sum(0).reshape(T, 8)
    for t in range(T):          # rarely seen top tiers build on the tier below, and more is never worse
        for k in range(1, len(tiers[t]["tiers"])):
            if seen[t, k] < 150: tr[t, k] = tr[t, k - 1] * 1.25 + 0.1
            tr[t, k] = max(tr[t, k], tr[t, k - 1])

    # Items: same team with and without the item on one two-star unit.
    ir = np.zeros((U, S.I), np.float32); rows, key = [], []
    for u in sorted(playable):
        mates = [sample_team(rng, units, by_trait, playable - {u}, 6, [.3, .7, 0]) for _ in range(item_fights)]
        for it in full:
            for m in mates:
                x = [(q, s, -1) for q, s in m]; rows.append((x + [(u, 2, -1, [it])], x + [(u, 2, -1)])); key.append((u, it))
    wins, cnt = np.zeros((U, S.I)), np.zeros((U, S.I))
    for i in range(0, len(rows), 100_000):
        t = np.stack([np.stack([team(p), team(q)]) for p, q in rows[i:i + 100_000]]); y = S.fights(t, seed + 99 + i)[0]
        k = np.array(key[i:i + 100_000]); np.add.at(wins, (k[:, 0], k[:, 1]), np.where(y == 0, 1, np.where(y < 0, .5, 0))); np.add.at(cnt, (k[:, 0], k[:, 1]), 1)
    p = (wins + 2) / (cnt + 4); ir = np.where(cnt > 0, np.log(p / (1 - p)), 0).astype(np.float32)
    gl = next((i for i, x in enumerate(items) if x["id"] == "ThiefsGloves"), None)
    if gl is not None: ir[:, gl] *= 0.5      # takes three slots for two random items
    np.savez(out, unit=ur, trait=tr, item=ir, accuracy=acc)
    return ur, tr, ir


def load(S, npz):
    z = np.load(npz); S.ratings(z["unit"], z["trait"], z["item"]); return S


if __name__ == "__main__":
    run(sys.argv[1], sys.argv[2], *(int(x) for x in sys.argv[3:5]))
