"""Play one self-play game with a trained network and save it for the replay page."""
import argparse, base64, json, os, sys
import numpy as np
import torch
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "train"))
from sim import *
from net import Net
from calibrate import load


def frames_bytes(f, flip, n0, n1):
    """Five bytes per unit and frame: cell+2, health, mana, flags, target+1."""
    n = n0 + n1; cols = [i for i in range(32) if (f[:, 1 + i * 8] > -2).any()]
    order = cols if not flip else [i for i in cols if n0 <= i < n] + [i for i in cols if i < n0] + [i for i in cols if i >= n]
    back = {u: k for k, u in enumerate(order)}; out = np.zeros((len(f), len(order), 6), np.uint8)
    for k, i in enumerate(order):
        b = f[:, 1 + i * 8:9 + i * 8]; c = b[:, 0].copy(); live = c >= 0
        if flip: c[live] = 55 - c[live]
        out[:, k, 0] = (c + 2).astype(int); out[:, k, 1] = np.clip(np.ceil(b[:, 1] * 100), 0, 100); out[:, k, 2] = np.clip(b[:, 2] * 100, 0, 100)
        out[:, k, 3] = b[:, 3].astype(int) | b[:, 5].astype(int) << 1 | b[:, 6].astype(int) << 2
        out[:, k, 4] = [back.get(int(t), -1) + 1 if t >= 0 else 0 for t in b[:, 4]]; out[:, k, 5] = b[:, 7].astype(int)
    return base64.b64encode(out.tobytes()).decode(), out.shape


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("--set", required=True); ap.add_argument("--ratings"); ap.add_argument("--run", required=True)
    ap.add_argument("--seed", type=int, default=5); ap.add_argument("--out", default="game.json"); ap.add_argument("--label", default="")
    A = ap.parse_args(); S = Set(A.set); load(S, A.ratings) if A.ratings else None; M = json.load(open(os.path.splitext(A.set)[0] + ".json"))
    z = torch.load(os.path.join(A.run, "last.pt"), weights_only=False, map_location="cpu"); net = Net(S.U, S.D, S.F); net.load_state_dict(z["net"]); net.eval(); torch.set_num_threads(1); torch.manual_seed(A.seed)
    e = Env(S, 1, A.seed); e.trace(0); log = [{} for _ in range(8)]; place = [0] * 8
    while True:
        on = e.observe()
        if not on.any(): break
        i = np.nonzero(on)[0]; inf = e.info()
        with torch.no_grad(): lg, v = net(*[torch.from_numpy(x[i]) for x in (e.obs, e.ids, e.sf, e.mask)])
        act = torch.distributions.Categorical(logits=lg * 1.5).sample().numpy(); a = np.zeros(8, np.int32); a[i] = act; pend = []
        for q, s in enumerate(i):
            st, rd, lvl, gold, hp, streak, xp = (int(x) for x in inf[s, :7]); key = (st, rd); r = log[s].get(key)
            if r is None: r = log[s][key] = dict(r=f"{st}-{rd}", lvl=lvl, gold=gold, hp=hp, streak=streak, xp=xp, shop=e.shop(0, s).tolist(), v=round(float(v[q]), 2), a=[])
            own = e.units(0, s); k = int(act[q])
            if k == 1: pend.append((s, r, ["roll"]))
            elif k == 2: pend.append((s, r, ["xp"]))
            elif 3 <= k < 8: pend.append((s, r, ["buy", int(e.shop(0, s)[k - 3]), 1]))
            elif k >= 8: u = own[k - 8]; pend.append((s, r, ["sell", int(u[0]), int(u[1])]))
            else: r["end"] = gold; r["lvl2"] = lvl; r["bench"] = [[int(u[0]), int(u[1])] for u in own if not u[2]]
        before = {s: {int(u[0]): int(u[1]) for u in e.units(0, s)} for s, _, _ in pend}
        e.step(a, autoreset=False)
        for s, r, x in pend:
            if x[0] == "buy": x[2] = max([int(u[1]) for u in e.units(0, s) if u[0] == x[1]] or [1]); x.append(int(x[2] > before[s].get(x[1], 1)))
            if x[0] == "roll": x.append(e.shop(0, s).tolist())
            if x[0] == "xp": x.append(int(e.info()[s, 2]))
            r["a"].append(x)
        for s in range(8):
            if e.done[s]: place[s] = int(e.place[s])
    hero = place.index(1); fights = {}
    for k in range(e.trace_count()):
        h, t, f = e.traced(k)
        if hero not in (h[0], h[1]) or (h[2] and h[1] == hero): continue
        flip = h[1] == hero; b, sh = frames_bytes(f, flip, h[6], h[7]); teams = [[[int(x) for x in u] for u in side if u[0] >= 0] for side in (t[::-1] if flip else t)]
        win = -1 if h[5] < 0 else int((h[5] == 1) == flip); fights[(int(h[3]), int(h[4]))] = dict(opp=int(h[0] if flip else h[1]), ghost=int(h[2]), win=win, n=[int(h[7]), int(h[6])] if flip else [int(h[6]), int(h[7])], shape=list(sh), f=b, teams=teams)
    keys = sorted(log[hero]); rounds = []
    for q, k in enumerate(keys):
        r = log[hero][k]; r["hp2"] = log[hero][keys[q + 1]]["hp"] if q + 1 < len(keys) else r["hp"]; r["fight"] = fights.get(k); rounds.append(r)
    head = dict(head=1, label=A.label, decisions=int(z["total"]), minutes=round(z["spent"] / 60), places=place, hero=hero, units=[[u["name"], u["cost"], u["role"], u["ability"], u["traits"]] for u in M["units"]], items=[i["name"] for i in M["items"]], traits=[[t["name"], t["tiers"], int(t["stars"])] for t in M["traits"]])
    open(A.out, "w").write("[\n" + ",\n".join(json.dumps(x, ensure_ascii=False, separators=(",", ":")) for x in [head] + rounds) + "\n]\n")
    print("rounds", len(rounds), "fights", len(fights), "bytes", os.path.getsize(A.out))


if __name__ == "__main__":
    main()
