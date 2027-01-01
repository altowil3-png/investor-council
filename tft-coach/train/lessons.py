"""What the trained AI does, and what happens when one seat is forced to break a habit."""
import argparse, json, os
import numpy as np
import torch
from sim import *
from coach import Brain

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def rules():
    """name -> function(info rows) giving (forbidden actions, forced action or -1). Applied to seat 0 only."""
    I = {k: i for i, k in enumerate(INFO)}; st = lambda x: x[:, I["stage"]] * 10 + x[:, I["round"]]; g = lambda x: x[:, I["gold"]]; none = lambda x: np.full(len(x), -1)
    def forbid(f, acts): return lambda x: ([(a, f(x)) for a in acts], none(x))
    def spend(x): r = none(x); r[(st(x) >= 21) & (g(x) >= 12)] = A_ROLL; return [], r                # roll every coin instead of saving
    def rush(x): r = none(x); r[(st(x) >= 21) & (g(x) >= 4) & (x[:, I["level"]] < 10)] = A_XP; return [], r
    return {"base": lambda x: ([], none(x)), "norollbefore32": forbid(lambda x: st(x) < 32, [A_ROLL]), "norollbefore41": forbid(lambda x: st(x) < 41, [A_ROLL]), "noroll": forbid(lambda x: st(x) > 0, [A_ROLL]), "noxp": forbid(lambda x: st(x) > 0, [A_XP]),
            "save50": forbid(lambda x: (st(x) >= 31) & (g(x) < 54), [A_ROLL, A_XP]), "spend": spend, "rush": rush}


def play(B, games, seed, rule=None, temp=1.3, record=False):
    e = Env(B.S, games, seed); place = np.zeros((games, 8)); rec = {}; last = None; hero = np.arange(e.N) % 8 == 0
    while True:
        on = e.observe()
        if not on.any(): break
        inf = e.info(); i = np.nonzero(on)[0]; lg, _ = B.logits(e, i)
        if rule:
            h = np.nonzero(hero[i])[0]
            if len(h):
                fb, forced = rule(inf[i[h]])
                for a, m in fb: lg[h[m], a] = -1e9
                k = np.nonzero(forced >= 0)[0]; k = k[e.mask[i[h[k]], forced[k]] > 0]
        a = torch.distributions.Categorical(logits=lg * temp).sample().numpy()
        if rule and len(h) and len(k): f = h[k]; end = (a[f] == A_END) | (forced[k] == A_XP); a[f[end]] = forced[k[end]]
        if record:
            key = inf[i, 0] * 10 + inf[i, 1]
            for q in np.nonzero(a == A_END)[0]: rec[(int(i[q]), int(key[q]))] = (inf[i[q], 2], inf[i[q], 3], inf[i[q], 4], inf[i[q], 8])
            if (inf[:, 0] * 10 + inf[:, 1]).max() > 0: last = {int(s): e.units(int(s) // 8, int(s) % 8) for s in i if a[np.searchsorted(i, s)] == A_END}; B.boards.update(last)
        act = np.zeros(e.N, np.int32); act[i] = a; e.step(act, autoreset=False); d = e.done.reshape(-1, 8) == 1; place[d] = e.place.reshape(-1, 8)[d]
    return place, rec


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("--run", default=os.path.join(ROOT, "runs", "v1")); ap.add_argument("--games", type=int, default=400); ap.add_argument("--out", default=os.path.join(ROOT, "runs", "stats.json")); A = ap.parse_args()
    B = Brain(os.path.join(ROOT, "data", "set19.txt"), os.path.join(ROOT, "data", "ratings19.npz"), os.path.join(A.run, "last.pt")); B.boards = {}; torch.manual_seed(0); M = B.M; out = dict(decisions=int(B.total), games=A.games)
    place, rec = play(B, A.games, 501, record=True); pl = place.ravel(); rounds = sorted({k[1] for k in rec}); R = {}
    for r in rounds:
        v = np.array([(pl[s],) + tuple(x) for (s, k), x in rec.items() if k == r]); top, bot = v[:, 0] <= 2, v[:, 0] >= 6
        R[f"{r // 10}-{r % 10}"] = dict(n=len(v), **{f"{nm}_{g}": float(v[m, c].mean()) for g, m in (("top", top), ("bot", bot), ("all", v[:, 0] > 0)) if m.sum() > 20 for nm, c in (("level", 1), ("gold", 2), ("hp", 3), ("rolls", 4))})
    out["rounds"] = R
    tr, ca, un = {}, {}, {}
    for s, u in B.boards.items():
        b = u[u[:, 2] == 1]; p = pl[s]; best = {}
        for d, st, *_ in b: best[d] = max(best.get(d, 0), st)
        cnt = {}
        for d, st in best.items():
            un.setdefault(d, []).append(p)
            for t in M["units"][d]["traits"]: cnt[t] = cnt.get(t, 0) + (st if M["traits"][t]["stars"] else 1)
        for t, c in cnt.items():
            k = [n for n in M["traits"][t]["tiers"] if c >= n]
            if k and not M["traits"][t]["unique"]: tr.setdefault((M["traits"][t]["name"], k[-1]), []).append(p)
        it = (b[:, 3:] >= 0).sum(1); dmg = [i for i in range(len(b)) if not M["units"][b[i, 0]]["role"].endswith("Tank")]
        if dmg: i = max(dmg, key=lambda i: (it[i], b[i, 1], M["units"][b[i, 0]]["cost"])); ca.setdefault(M["units"][b[i, 0]]["name"], []).append(p)
    tab = lambda D, lo: sorted([[" ".join(map(str, k)) if isinstance(k, tuple) else str(k), len(v), float(np.mean(v)), float(np.mean(np.array(v) <= 4))] for k, v in D.items() if len(v) >= lo], key=lambda x: x[2])
    N = len(B.boards); out["traits"], out["carries"], out["units"] = tab(tr, N * .01), tab(ca, N * .01), tab({M["units"][k]["name"]: v for k, v in un.items()}, N * .02)
    out["tests"] = {}
    for nm, f in rules().items(): p, _ = play(B, A.games, 901, f); h = p[:, 0]; out["tests"][nm] = [float(h.mean()), float(h.std() / np.sqrt(len(h))), float((h <= 4).mean())]; print(nm, [round(x, 3) for x in out["tests"][nm]], flush=True)
    json.dump(out, open(A.out, "w"), ensure_ascii=False, indent=1)
    print(json.dumps({k: {q: round(v, 1) for q, v in x.items() if q.startswith(("level", "gold"))} for k, x in R.items() if k in ("2-1", "2-5", "3-2", "3-5", "4-1", "4-2", "5-1")})); print("traits", out["traits"][:10]); print("carries", out["carries"][:10])


if __name__ == "__main__":
    main()
