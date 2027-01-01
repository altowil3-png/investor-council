"""Policy and value network.

Shop slots, owned units, craftable items, offered augments and carousel picks are
"tokens": each is scored on its own by comparing it with the player's situation.
"""
import torch
from torch import nn

GROUPS = (5, 20, 12, 3, 9)            # shop, owned, items, augments, carousel
# Order in which the C++ copy (engine/mind.hpp) reads the weights.
ORDER = ["eu.weight", "ei.weight", "ea.weight", "slot.0.weight", "slot.0.bias", "body.0.weight", "body.0.bias", "body.1.weight", "body.1.bias", "body.3.weight", "body.3.bias", "body.4.weight", "body.4.bias", "base.weight", "base.bias", "key.weight", "key.bias", "bias.weight", "bias.bias", "val.0.weight", "val.0.bias", "val.2.weight", "val.2.bias"]
OFFER_F, PLACE_F = 15, 82             # the last two blocks of the observation: choose-one offers, then placement (engine/observe.hpp)
PHASE_GIVE, PHASE_PICK = 49, -PLACE_F - OFFER_F      # positions of the "placing an item" and "choosing an offer" flags in the observation
MOVING = 12                           # token flag: this champion can be picked to move, or is being moved
NACT, FORM0 = 98, 55                  # actions, and the first formation (engine/game.hpp)
FIXED = [0, 1, 2, 43, 44, 45] + list(range(FORM0, NACT))      # actions scored from the whole situation: end, roll, level, augment rerolls, formations, lock, remover, reforger, five offers, move, 28 hexes
BASE, KEYS = len(FIXED), 8            # outputs of the base layer, and queries matched against tokens


class Net(nn.Module):
    def __init__(self, U, I, G, D, F=13, emb=32, hid=320, k=64):
        super().__init__()
        self.k, self.ntok = k, sum(GROUPS)
        self.eu, self.ei, self.ea = nn.Embedding(U + 1, emb), nn.Embedding(I + 1, emb), nn.Embedding(G + 1, emb)
        self.slot = nn.Sequential(nn.Linear(emb + F, k), nn.ReLU())
        self.body = nn.Sequential(nn.Linear(D + len(GROUPS) * k + emb, hid), nn.LayerNorm(hid), nn.ReLU(), nn.Linear(hid, hid), nn.LayerNorm(hid), nn.ReLU())
        self.base = nn.Linear(hid, BASE)          # see FIXED
        self.key = nn.Linear(hid, KEYS * k)       # buy, sell, give, item, augment, carousel, offered item, move
        self.bias = nn.Linear(k, KEYS)
        self.val = nn.Sequential(nn.Linear(hid, 128), nn.ReLU(), nn.Linear(128, 1))
        g = torch.repeat_interleave(torch.arange(len(GROUPS)), torch.tensor(GROUPS)); t = torch.arange(self.ntok); self.nact = NACT
        for name, v in dict(group=g, query=torch.tensor([0, 1, 3, 4, 5])[g], action=torch.where(g < 4, t + 3, t + 6), fixed=torch.tensor(FIXED)).items(): self.register_buffer(name, v, persistent=False)
        for e in (self.eu, self.ei, self.ea): nn.init.normal_(e.weight, 0, 0.5); e.weight.data[0] = 0
        nn.init.orthogonal_(self.base.weight, 0.01); self.base.bias.data = torch.tensor([0., 0, 0, -1, -1, -1] + [-3.] * (BASE - 6))
        nn.init.orthogonal_(self.key.weight, 0.05); nn.init.zeros_(self.key.bias); nn.init.zeros_(self.bias.weight); self.bias.bias.data = torch.tensor([0., -2, 0, 1, 0, 0, 0, 0])

    def forward(self, obs, ids, tf, mask):
        # Only filled slots are touched: each is scored against the one query that fits its group, then written to its action.
        n, K = obs.shape[0], self.k; t3 = ids[:, :self.ntok * 3].reshape(n * self.ntok, 3); w = (t3.sum(1) > 0).nonzero().squeeze(1); x = t3[w]; row, slot = w // self.ntok, w % self.ntok
        e = self.slot(torch.cat([self.eu(x[:, 0]) + self.ei(x[:, 1]) + self.ea(x[:, 2]), tf.reshape(n * self.ntok, -1)[w]], 1))
        pooled = torch.zeros(n * len(GROUPS), K, device=obs.device).index_add(0, row * len(GROUPS) + self.group[slot], e, alpha=0.3).view(n, -1)
        h = self.body(torch.cat([obs, pooled, self.ea(ids[:, self.ntok * 3:]).sum(1)], 1))
        pick = (self.group[slot] == 2) & (obs[row, PHASE_PICK] > 0)          # item slots show an offer: another query, and the offer's own actions
        qi = self.query[slot] + ((self.group[slot] == 1) & (obs[row, PHASE_GIVE] > 0)) + 3 * pick; qi = torch.where((self.group[slot] == 1) & (tf.reshape(n * self.ntok, -1)[w, MOVING] > 0), 7, qi); z = (e * self.key(h).view(n * KEYS, K)[row * KEYS + qi]).sum(1) / 8 + self.bias(e).gather(1, qi[:, None]).squeeze(1)
        lg = torch.zeros(n, self.nact, device=obs.device).index_copy(1, self.fixed, self.base(h)).view(-1).index_add(0, row * self.nact + self.action[slot] + 36 * pick, z).view(n, self.nact)
        return lg.masked_fill(mask == 0, -1e9), self.val(h).squeeze(1)


def upgrade(sd, D, F=13):
    """Fit weights saved by an older version: new inputs start ignored, new actions start rare and equal to each other."""
    w, b = sd["body.0.weight"], sd["base.weight"]; new = D - (w.shape[1] - len(GROUPS) * sd["slot.0.weight"].shape[0] - sd["eu.weight"].shape[1])
    if new > 0: old = D - new; sd = dict(sd); sd["body.0.weight"] = torch.cat([w[:, :old], w.new_zeros(w.shape[0], new), w[:, old:]], 1)
    if b.shape[0] < BASE: k = BASE - b.shape[0]; sd = dict(sd); sd["base.weight"] = torch.cat([b, b.new_zeros(k, b.shape[1])]); sd["base.bias"] = torch.cat([sd["base.bias"], b.new_full((k,), -3.)])
    q = sd["bias.weight"]; k = KEYS - q.shape[0]
    if k > 0: sd = dict(sd); K = q.shape[1]; w = sd["key.weight"]; sd.update({"key.weight": torch.cat([w, w.new_zeros(k * K, w.shape[1])]), "key.bias": torch.cat([sd["key.bias"], w.new_zeros(k * K)]), "bias.weight": torch.cat([q, q.new_zeros(k, K)]), "bias.bias": torch.cat([sd["bias.bias"], q.new_zeros(k)])})
    s = sd["slot.0.weight"]; k = F - (s.shape[1] - sd["eu.weight"].shape[1])
    if k > 0: sd = dict(sd); sd["slot.0.weight"] = torch.cat([s, s.new_zeros(s.shape[0], k)], 1)
    return sd


def make(S, **k):
    return Net(S.U, S.I, S.G, S.D, S.F, **k)


def mind(S, net):
    """Copy the current weights into the simulator."""
    from sim import Mind
    return Mind(S, torch.cat([dict(net.named_parameters())[k].detach().reshape(-1) for k in ORDER]).cpu().numpy(), net.base.in_features, net.k)
