"""Compare plans for one planning phase by playing the rest of the game many times.

Every plan is followed for the current round only; after that the trained network
plays on. All plans start from the same table and the same random seeds.
"""
import argparse, json, os, sys
import numpy as np
import torch
from sim import *
from net import Net
from calibrate import load

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


class Brain:
    def __init__(self, setfile, ratings, ckpt):
        self.S = Set(setfile); load(self.S, ratings); z = torch.load(ckpt, weights_only=False, map_location="cpu")
        self.net = Net(self.S.U, self.S.D, self.S.F); self.net.load_state_dict(z["net"]); self.net.eval(); self.total = z["total"]
        self.M = json.load(open(os.path.splitext(setfile)[0] + ".json")); self.names = {u["name"].lower(): i for i, u in enumerate(self.M["units"])}; self.items = {i["name"].lower(): k for k, i in enumerate(self.M["items"])}

    @torch.no_grad()
    def logits(self, e, i):
        lg, v = self.net(*[torch.from_numpy(x[i]) for x in (e.obs, e.ids, e.sf, e.mask)]); return lg, v.numpy()

    def snapshots(self, want, games=64, seed=1):
        """Self-play tables frozen at the start of chosen rounds. want: list of (stage, round)."""
        e = Env(self.S, games, seed); keep = {w: Env(self.S, games, 1) for w in want}; got = {w: [] for w in want}; seen = set()
        while True:
            on = e.observe()
            if not on.any(): return {w: (keep[w], got[w]) for w in want}
            inf = e.info().reshape(games, 8, 12)
            for g in range(games):
                k = (int(inf[g, 0, 0]), int(inf[g, 0, 1]))
                if k in keep and (g, k) not in seen and not inf[g, 0, 10]: seen.add((g, k)); L.env_copy(keep[k].h, g, e.h, g, 0); got[k].append(g)
            a = np.zeros(e.N, np.int32); i = np.nonzero(on)[0]; lg, _ = self.logits(e, i); a[i] = torch.distributions.Categorical(logits=lg * 1.3).sample().numpy(); e.step(a, autoreset=False)

    def compare(self, src, g, seat, plans, n=200, seed=10):
        """plans: list of dicts(level=target level or None, floor=gold to stop rolling at, or None for no rolling)."""
        P = len(plans); e = Env(self.S, P * n, 1); hero = np.zeros(e.N, bool); start = None
        for p in range(P):
            for k in range(n): L.env_copy(e.h, p * n + k, src.h, g, seed + k)
        hero[np.arange(P * n) * 8 + seat] = True; pid = np.repeat(np.arange(P), n); place = np.zeros(P * n); first = e.info()[seat]; key = (first[0], first[1]); spent = np.zeros((P * n, 3))
        lvlto = np.array([p.get("level") or 0 for p in plans]); floor = np.array([p["floor"] if p.get("floor") is not None else 999 for p in plans])
        while True:
            on = e.observe()
            if not on.any(): break
            i = np.nonzero(on)[0]; lg, _ = self.logits(e, i); inf = e.info()
            h = np.nonzero(hero[i] & (inf[i, 0] == key[0]) & (inf[i, 1] == key[1]))[0]
            if len(h):
                q = i[h]; p = pid[q // 8]; lv, gold = inf[q, 2], inf[q, 3]; need = lv < lvlto[p]
                m = torch.zeros(len(h), lg.shape[1]); m[:, A_XP] = -1e9; m[:, A_ROLL] = -1e9
                lg[h] += m; lg[h[need & (gold >= 4)]] = -1e9; lg[h[need & (gold >= 4)], A_XP] = 0      # level first, then buy
                a = torch.distributions.Categorical(logits=lg * 1.3).sample().numpy()
                roll = (a[h] == A_END) & (gold - 2 >= floor[p]) & ~(need & (gold >= 4)); a[h[roll]] = A_ROLL
            else: a = torch.distributions.Categorical(logits=lg * 1.3).sample().numpy()
            act = np.zeros(e.N, np.int32); act[i] = a; e.step(act, autoreset=False); d = e.done.reshape(-1, 8)[:, seat] == 1; place[d] = e.place.reshape(-1, 8)[d, seat]
            if (place > 0).all(): break
        r = place.reshape(P, n); base = r - r.mean(0)     # paired by seed
        return [dict(plan=plans[p], place=float(r[p].mean()), se=float(base[p].std() / np.sqrt(n)), top4=float((r[p] <= 4).mean()), win=float((r[p] == 1).mean())) for p in range(P)]

    def set_position(self, e, g, seat, pos):
        """Overwrite one seat with a position described by names."""
        un = np.array([[self.names[u[0].lower()], u[1]] + ([self.items[x.lower()] for x in (u[2] if len(u) > 2 else [])] + [-1] * 3)[:3] for u in pos["units"]], np.int32).reshape(-1, 5)
        inv = np.array([self.items[x.lower()] for x in pos.get("items", [])], np.int32); sh = None
        if pos.get("shop"): sh = np.array(([self.names[x.lower()] if x else -1 for x in pos["shop"]] + [-1] * 5)[:5], np.int32)
        L.env_set_seat(e.h, g, seat, pos["hp"], pos["gold"], pos["level"], pos.get("xp", 0), pos.get("streak", 0), ptr(un), len(un), ptr(inv), len(inv), ptr(sh))


def plans_for(level, xp, gold, stage):
    """Reasonable choices at this point, with Thai names."""
    need = [0, 2, 2, 6, 10, 20, 36, 60, 68, 68, 9999][level] - xp; cost = 4 * int(np.ceil(need / 4)); P = [dict(name="เก็บเงิน ไม่สุ่มร้าน ไม่อัปเลเวล")]
    if level < 10 and cost <= gold: P.append(dict(name=f"อัปเป็นเลเวล {level + 1}", level=level + 1))
    for f in (50, 30, 10, 0):
        if gold - 2 >= f + (4 if f else 0): P.append(dict(name=f"สุ่มร้านจนเหลือ {f} เหรียญ" if f else "สุ่มร้านจนหมดเงิน", floor=f))
    if level < 10 and cost + 10 <= gold: P.append(dict(name=f"อัปเป็นเลเวล {level + 1} แล้วสุ่มจนเหลือ 10 เหรียญ" if gold - cost > 20 else f"อัปเป็นเลเวล {level + 1} แล้วสุ่มจนหมดเงิน", level=level + 1, floor=10 if gold - cost > 20 else 0))
    return P


def main():
    ap = argparse.ArgumentParser(description="Advice for one described position (JSON), by simulation.")
    ap.add_argument("position"); ap.add_argument("--run", default=os.path.join(ROOT, "runs", "v1")); ap.add_argument("--tables", type=int, default=6); ap.add_argument("--n", type=int, default=60); A = ap.parse_args()
    B = Brain(os.path.join(ROOT, "data", "set19.txt"), os.path.join(ROOT, "data", "ratings19.npz"), os.path.join(A.run, "last.pt")); pos = json.load(open(A.position)); st, rd = (int(x) for x in pos["round"].split("-"))
    src, got = B.snapshots([(st, rd)], 24, 7)[(st, rd)]; P = plans_for(pos["level"], pos.get("xp", 0), pos["gold"], st); acc = [[] for _ in P]
    for g in got[:A.tables]:
        B.set_position(src, g, 0, pos)
        for k, r in enumerate(B.compare(src, g, 0, P, A.n, 100 + g)): acc[k].append(r)
    R = sorted(((np.mean([r["place"] for r in a]), np.mean([r["top4"] for r in a]), np.sqrt(np.sum([r["se"] ** 2 for r in a])) / len(a), P[k]["name"]) for k, a in enumerate(acc)))
    for pl, t4, se, nm in R: print(f"อันดับเฉลี่ย {pl:.2f} (±{1.96 * se:.2f})  ติด 4 อันดับแรก {t4:.0%}  {nm}")


if __name__ == "__main__":
    main()
