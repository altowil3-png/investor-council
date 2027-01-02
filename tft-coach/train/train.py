"""Self-play training with PPO. Resumable: checkpoints are written every few minutes."""
import argparse, json, os, time
import numpy as np
import torch
from torch.distributions import Categorical
from sim import *
from net import make, mind, upgrade
from goals import Goals
from calibrate import load

EVERY = float(os.environ.get("TFT_EVAL_EVERY", 480))
BOTS = {"spend": 2, "curve": 3, "slowroll": 4}


def knobs(prog):
    """Share of saving seats, whose choices the network imitates (gone by 43% of the plan: by then the network manages gold better than the rule does) and the reward for following the target trait (halved by the end, so every team stays playable)."""
    return 0.3 * max(0., min(1., (0.43 - prog) / 0.03)), 0.04 + 0.04 * max(0., min(1., (0.85 - prog) / 0.35))


def evaluate(net, S, GL, kind, games=200, seed=77, net_seats=1):
    """Average finish of the network when the other seats are scripted bots (4.5 = no better than them)."""
    net = mind(S, net); e = Env(S, games, seed); k = np.full(e.N, kind, np.int32); k.reshape(games, 8)[:, :net_seats] = 0; pl = np.zeros(e.N)
    while True:
        on = e.observe()
        if not on.any(): break
        a = np.zeros(e.N, np.int32); i = np.nonzero(on & (k == 0))[0]; new = None
        if len(i): a[i] = net.act(e, i)[0]; d = np.nonzero(on & (k == 0) & GL.due(e, e.info()))[0]; new = GL.choose(net, e, d, None, 0) if len(d) else None
        e.step(a, k, autoreset=False)
        if new is not None: e.set_goal(new)
        pl = np.where(e.done == 1, e.place, pl)
    p = pl[k == 0]; return float(p.mean()), float((p <= 4).mean()), float((p == 1).mean())


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--set", required=True); ap.add_argument("--ratings"); ap.add_argument("--out", required=True)
    ap.add_argument("--minutes", type=float, default=60); ap.add_argument("--device", default="", help="cuda, mps or cpu; empty picks cuda when present"); ap.add_argument("--final", type=int, default=600, help="games in the closing evaluation"); ap.add_argument("--total", type=float, default=0, help="planned length over all runs, for the learning schedule"); ap.add_argument("--games", type=int, default=256)
    ap.add_argument("--steps", type=int, default=128); ap.add_argument("--lr", type=float, default=4e-4)
    ap.add_argument("--seed", type=int, default=0); ap.add_argument("--epochs", type=int, default=2); ap.add_argument("--batch", type=int, default=4096)
    A = ap.parse_args(); os.makedirs(A.out, exist_ok=True); torch.manual_seed(A.seed); np.random.seed(A.seed)
    S = Set(A.set)
    if A.ratings: load(S, A.ratings)
    dev = torch.device(A.device or ("cuda" if torch.cuda.is_available() else "cpu")); snap = lambda: {k: v.detach().cpu().clone() for k, v in net.state_dict().items()}; net = make(S).to(dev); GL = Goals(S, A.set); rng = np.random.default_rng(A.seed); opt = torch.optim.Adam(net.parameters(), A.lr, eps=1e-5, fused=dev.type != "mps" or None); ck = os.path.join(A.out, "last.pt")
    names = [u["name"] for u in json.load(open(os.path.splitext(A.set)[0] + ".json"))["units"]]; share, car = np.zeros(S.U, np.float32), np.zeros(S.U, np.int32)
    it = total = games = 0; spent = 0.0; past = []
    if os.path.exists(ck):
        z = torch.load(ck, weights_only=False, map_location="cpu"); same = z["net"]["body.0.weight"].shape == net.body[0].weight.shape; net.load_state_dict(upgrade(z["net"], S.D)); "opt" in z and same and opt.load_state_dict(z["opt"]); [g.update(fused=dev.type != "mps" or None, foreach=None) for g in opt.param_groups]; it, total, spent, past = z["it"], z["total"], z["spent"], [upgrade(q, S.D) for q in z.get("past", [])] or [snap()]; games = z.get("games", 0); share = z.get("share", share)
        print("resumed at", it, flush=True)
    else: past = [snap()]
    L.tft_vary(1); L.tft_tune(*knobs(spent / 60 / max(A.total, spent / 60 + A.minutes))); e = Env(S, A.games, A.seed + 1000 * it + 1); old = make(S)
    # Seat plan: most seats learn; some are earlier versions, and a few are scripted, so play stays varied.
    kind = np.zeros((A.games, 8), np.int32); isold = np.zeros((A.games, 8), bool)
    isold[:A.games // 2, 6:] = True; kind[-A.games // 8:, 5:] = [3, 4, 2]; kind, isold = kind.ravel(), isold.ravel()
    learn = (kind == 0) & ~isold; N, T, t0 = e.N, A.steps, time.time(); log = open(os.path.join(A.out, "log.jsonl"), "a")
    free = np.arange(N) % 8 == 1         # one seat a table picks its own target, but not one of its last five, so every team gets tried in the same conditions
    picked = np.full((N, 5), -9)
    last_eval = last_save = t0 - 1e9; halted = False
    while (time.time() - t0) / 60 < A.minutes:
        old.load_state_dict(past[np.random.randint(len(past))]); me, them = mind(S, net), mind(S, old)
        prog = min(1, (spent + time.time() - t0) / 60 / max(A.total, spent / 60 + A.minutes)); ent = 0.01 * (1 - prog) + 0.002
        sv, gw = knobs(prog); L.tft_tune(sv, gw); L.tft_vary(1); L.tft_carries(ptr(car), S.U)
        for g in opt.param_groups: g["lr"] = A.lr * (1 - 0.8 * prog)
        buf = []; R, Dn, On = np.zeros((T, N), np.float32), np.zeros((T, N), bool), np.zeros((T, N), bool)
        V, Act, LP = np.zeros((T + 1, N), np.float32), np.zeros((T, N), np.int64), np.zeros((T, N), np.float32); pl = []; Held = np.zeros((T, N), bool)
        for t in range(T):
            on = e.observe(); a = np.zeros(N, np.int32); i = np.nonzero(on & learn)[0]; j = np.nonzero(on & isold)[0]
            if len(i):
                a[i], LP[t, i], V[t, i] = me.act(e, i); mk = e.mask[i].copy(); wm, fl = e.wide(); fl = fl[i] & (a[i] == A_END); mk[fl] = wm[i[fl]]; Held[t, i] = fl;      # only the choice to stop spending is copied
                On[t, i] = True; Act[t, i] = a[i]
                buf.append((t, i, e.obs[i].copy(), e.ids[i].copy(), e.sf[i].copy(), mk))
            if len(j): a[j] = them.act(e, j)[0]
            d = np.nonzero(on & free & GL.due(e, e.info()))[0]; new = GL.choose(me, e, d, rng, 0.06, avoid=picked) if len(d) else None; was = e.goal().copy()
            e.step(a, kind); R[t], Dn[t] = e.rew, e.done == 1; games += float(e.done.sum()) / 8; pl += list(e.place[(e.done == 1) & learn])
            z = (e.done == 1) & free; picked[z] = np.concatenate([was[z, None], picked[z, :-1]], 1)
            if new is not None: new[e.done == 1] = -2; e.set_goal(new)
        L.tft_carries(ptr(car), S.U); share = ((.9 * share if share.any() else 0) + (.1 if share.any() else 1) * car / max(1, car.sum())).astype(np.float32)      # who ends games as the carry
        # Value of each seat's next decision; seats waiting for others are bridged over.
        on = e.observe(); i = np.nonzero(on & learn)[0]; boot = np.zeros(N, np.float32); known = np.zeros(N, bool)
        if len(i): boot[i] = me.act(e, i)[2]; known[i] = True
        adv, ok = np.zeros((T, N), np.float32), np.zeros((T, N), bool); nv, na, pr, pd = boot, np.zeros(N, np.float32), np.zeros(N, np.float32), np.zeros(N, bool)
        for t in range(T - 1, -1, -1):
            pr = pr + R[t]; 
            # A finished game cuts the chain: later values belong to a new game.
            d = Dn[t]; nv = np.where(d, 0, nv); na = np.where(d, 0, na); known = known | d; pr = np.where(d, R[t], pr)
            o = On[t]; end = Act[t] == A_END; g = np.where(end, 0.995, 1.0); lam = np.where(end, 0.94, 0.995)      # credit fades by rounds, not by clicks, so interest is seen
            delta = pr + g * nv - V[t]; x = delta + g * lam * na
            adv[t] = np.where(o & known, x, 0); ok[t] = o & known
            na = np.where(o, np.where(known, x, 0), na); nv = np.where(o, V[t], nv); pr = np.where(o, 0, pr); known = known | o
        I = [np.concatenate([b[q] for b in buf]) for q in range(2, 6)]; tt = np.concatenate([np.full(len(b[1]), b[0]) for b in buf]); ss = np.concatenate([b[1] for b in buf])
        k = ok[tt, ss]; X = [torch.from_numpy(x[k]).to(dev) for x in I]; tt, ss = tt[k], ss[k]; ad = torch.from_numpy(adv[tt, ss]).to(dev); v0 = torch.from_numpy(V[tt, ss]).to(dev); ret = ad + v0
        ac, lp = torch.from_numpy(Act[tt, ss]).to(dev), torch.from_numpy(LP[tt, ss]).to(dev); hd = torch.from_numpy(Held[tt, ss].astype(np.float32)).to(dev); n = len(ac); total += n; kl = 0.0; nb = 0
        for ep in range(A.epochs):
            p = torch.randperm(n, device=dev)[:n if ep == 0 else n // 2]          # the second pass revisits half
            for q in range(0, len(p), A.batch):
                m = p[q:q + A.batch]
                if len(m) < min(256, len(p)): continue          # a tiny leftover has no usable spread: one sample alone would turn the network into NaN
                lg, v = net(*(x[m] for x in X)); D = Categorical(logits=lg, validate_args=False); nl = D.log_prob(ac[m]); r = (nl - lp[m]).exp()
                g = ad[m]; g = (g - g.mean()) / (g.std() + 1e-6)
                h = hd[m]; pi = -((1 - h) * torch.min(r * g, r.clamp(.8, 1.2) * g) + h * 0.3 * g.exp().clamp(max=3) * nl).mean()      # seats held by the saving rule are copied, more so when it went well
                vl = (v - ret[m]).pow(2).mean(); en = D.entropy().mean()
                loss = pi + .5 * vl - ent * en; opt.zero_grad(); loss.backward(); nn = torch.nn.utils.clip_grad_norm_(net.parameters(), .5)
                if not torch.isfinite(nn): print("skipped a bad step at", it, flush=True); continue
                opt.step(); kl += ((1 - h) * (lp[m] - nl)).mean().item(); nb += 1
            if kl / max(1, nb) > 0.03: break
        it += 1; ev = 1 - ((ret - v0).var() / ret.var()).item()
        if it % 25 == 0: past.append(snap()); past = past[:1] + past[1:][-19:]
        stop = os.path.join(A.out, "stop"); halted = os.path.exists(stop)          # create this file to save and leave early
        now = time.time(); rec = dict(it=it, minutes=round((spent + now - t0) / 60, 2), decisions=total, sps=int(total / (spent + now - t0)), games=round(games), saver=round(sv, 2), goal=round(gw, 3), entropy=round(en.item(), 3), explained=round(ev, 3), kl=round(kl / max(1, nb), 4))
        if now - last_eval > EVERY:
            last_eval = now
            rec["carries"] = {names[u]: round(float(share[u]), 2) for u in np.argsort(-share)[:10]}; L.tft_tune(0, gw); L.tft_vary(0)
            for name, b in BOTS.items(): rec[name] = [round(x, 3) for x in evaluate(net, S, GL, b)]
        if "curve" in rec or it % 10 == 0: log.write(json.dumps(rec) + "\n"); log.flush(); print(rec, flush=True)
        if halted: os.remove(stop); break
        if now - last_save > 180: last_save = now; torch.save(dict(net=net.state_dict(), opt=opt.state_dict(), it=it, total=total, games=games, share=share, spent=spent + now - t0, past=past), ck + ".tmp"); os.replace(ck + ".tmp", ck)
    torch.save(dict(net=net.state_dict(), opt=opt.state_dict(), it=it, total=total, games=games, share=share, spent=spent + time.time() - t0, past=past), ck)
    if halted: print("stopped at", it, flush=True); return
    L.tft_vary(0); L.tft_tune(0, 0.04); fin = {name: evaluate(net, S, GL, b, A.final, 991) for name, b in BOTS.items()}; print("final", fin, flush=True); log.write(json.dumps(dict(final=fin, it=it, decisions=total)) + "\n")


if __name__ == "__main__":
    main()
