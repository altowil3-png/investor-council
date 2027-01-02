"""Choosing which trait to build around, by asking the value network about each option."""
import json, os
import numpy as np
import torch

STICK = 0.12                          # a new direction after stage 2 must look clearly better (as in engine/mind.hpp)
GLOBAL, ACTS = 110, 19                 # layout of the observation (engine/observe.hpp)
ROUNDS = ((2, 1), (3, 1), (4, 1))     # when a player may change direction


class Goals:
    def __init__(self, S, setfile):
        self.S, (self.ids, self.need) = S, S.goals(); M = json.load(open(os.path.splitext(setfile)[0] + ".json"))
        self.nt = int((self.ids < 1000).sum()); self.names = [M["traits"][t]["name"] if t < 1000 else M["comps"][t - 1000]["name"] for t in self.ids]; self.ut = np.zeros((S.U + 1, S.T), np.float32); self.it = np.full(S.I + 1, -1)
        for u, x in enumerate(M["units"]): self.ut[u + 1, x["traits"]] = 1
        for i, x in enumerate(M["items"]): self.it[i + 1] = x["trait"]
        self.tc = GLOBAL + 4 * S.U; self.gl = self.tc + 2 * S.T; self.ex = self.gl + S.T + 2 + S.ncomp + 2 * len(M["locked"])      # counted from the front, so later blocks can be added at the end

    def due(self, e, inf):
        """Seats at the very start of a round where the direction can change."""
        return np.array([(inf[:, 0] == s) & (inf[:, 1] == r) for s, r in ROUNDS]).any(0) & (e.obs[:, ACTS] == 0) & (inf[:, 7] == 1)

    @torch.no_grad()
    def values(self, net, e, i):
        """Value of each seat for every target trait: [seats, goals]."""
        if not isinstance(net, torch.nn.Module): return net.goal_values(e, i, len(self.ids))
        n, T = len(i), self.S.T; out = np.zeros((n, len(self.ids)), np.float32); ids = torch.from_numpy(e.ids[i]); mask = torch.from_numpy(e.mask[i]); tok = e.ids[i][:, :self.S.tok * 3].reshape(n, self.S.tok, 3)
        for k, t in enumerate(self.ids[:self.nt]):       # the PyTorch path covers traits only; it exists to check the C++ one
            o, f = e.obs[i].copy(), e.sf[i].copy(); o[:, self.gl:self.gl + T + 2] = 0; o[:, self.gl + t] = 1; o[:, self.gl + T] = o[:, self.tc + t] * 8 / self.need[k]; o[:, self.ex + 5] = o[:, self.ex + 6 + t]
            fit = self.ut[tok[:, :, 0], t]; f[:, :25, 4] = fit[:, :25]; f[:, 40:49, 4] = fit[:, 40:49]; f[:, 25:37, 4] = self.it[tok[:, 25:37, 1]] == t
            out[:, k] = net(torch.from_numpy(o), ids, torch.from_numpy(f), mask)[1].numpy()
        return out

    def choose(self, net, e, i, rng, temp=0.06, keep=None, avoid=None):
        """New target traits for seats i, favouring high values. Returns an array for Env.set_goal. avoid: [all seats, n] targets of each seat's last games, not to be picked again yet."""
        g = np.full(e.N, -2, np.int32)
        # In training most seats keep the trait they were dealt, so every team gets played to the end.
        if len(i) and keep: i = i[rng.random(len(i)) >= np.where(e.info()[i, 0] == 2, *keep)]
        if not len(i): return g
        v = self.values(net, e, i); v += STICK * ((self.ids[None] == e.goal()[i, None]) & (e.info()[i, 0] > 2)[:, None])
        if avoid is not None: v[(self.ids[None, :, None] == avoid[i][:, None]).any(2) & (self.ids[None] != np.where(e.info()[i, 0] > 2, e.goal()[i], -1)[:, None])] = -1e9
        if temp <= 0: g[i] = self.ids[v.argmax(1)]; return g
        p = np.exp((v - v.max(1, keepdims=True)) / temp); p /= p.sum(1, keepdims=True); g[i] = self.ids[(p.cumsum(1) > rng.random((len(i), 1))).argmax(1)]; return g
