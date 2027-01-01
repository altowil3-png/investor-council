"""Policy and value network.

Shop slots, owned units, craftable items, offered augments and carousel picks are
"tokens": each is scored on its own by comparing it with the player's situation.
"""
import torch
from torch import nn

GROUPS = (5, 20, 12, 3, 9)            # shop, owned, items, augments, carousel
PHASE_GIVE = 49                       # position of the "placing an item" flag in the observation


class Net(nn.Module):
    def __init__(self, U, I, G, D, F=10, emb=32, hid=320, k=64):
        super().__init__()
        self.k, self.ntok = k, sum(GROUPS)
        self.eu, self.ei, self.ea = nn.Embedding(U + 1, emb), nn.Embedding(I + 1, emb), nn.Embedding(G + 1, emb)
        self.slot = nn.Sequential(nn.Linear(emb + F, k), nn.ReLU())
        self.body = nn.Sequential(nn.Linear(D + len(GROUPS) * k + emb, hid), nn.LayerNorm(hid), nn.ReLU(), nn.Linear(hid, hid), nn.LayerNorm(hid), nn.ReLU())
        self.base = nn.Linear(hid, 12)            # end, roll, level, three augment rerolls, six formations
        self.key = nn.Linear(hid, 6 * k)          # buy, sell, give, item, augment, carousel
        self.bias = nn.Linear(k, 6)
        self.val = nn.Sequential(nn.Linear(hid, 128), nn.ReLU(), nn.Linear(128, 1))
        for e in (self.eu, self.ei, self.ea): nn.init.normal_(e.weight, 0, 0.5); e.weight.data[0] = 0
        nn.init.orthogonal_(self.base.weight, 0.01); self.base.bias.data = torch.tensor([0., 0, 0, -1, -1, -1] + [-3.] * 6)
        nn.init.orthogonal_(self.key.weight, 0.05); nn.init.zeros_(self.key.bias); nn.init.zeros_(self.bias.weight); self.bias.bias.data = torch.tensor([0., -2, 0, 1, 0, 0])

    def forward(self, obs, ids, tf, mask):
        n = obs.shape[0]; t3 = ids[:, :self.ntok * 3].reshape(n * self.ntok, 3)
        w = (t3.sum(1) > 0).nonzero().squeeze(1); x = t3[w]                # most slots are empty, so only the filled ones are computed
        e = self.slot(torch.cat([self.eu(x[:, 0]) + self.ei(x[:, 1]) + self.ea(x[:, 2]), tf.reshape(n * self.ntok, -1)[w]], 1))
        s = torch.zeros(n * self.ntok, self.k, dtype=e.dtype).index_copy(0, w, e).view(n, self.ntok, self.k); pooled = [x.sum(1) * 0.3 for x in s.split(GROUPS, 1)]
        h = self.body(torch.cat([obs, *pooled, self.ea(ids[:, self.ntok * 3:]).sum(1)], 1)); b0 = self.base(h)
        q = self.key(h).view(n, 6, self.k); z = torch.bmm(s, q.transpose(1, 2)) / 8 + self.bias(s)           # every token against every query
        give = obs[:, PHASE_GIVE, None] > 0
        lg = torch.cat([b0[:, :3], z[:, :5, 0], torch.where(give, z[:, 5:25, 2], z[:, 5:25, 1]), z[:, 25:37, 3], z[:, 37:40, 4], b0[:, 3:6], z[:, 40:49, 5], b0[:, 6:12]], 1)
        return lg.masked_fill(mask == 0, -1e9), self.val(h).squeeze(1)


def make(S, **k):
    return Net(S.U, S.I, S.G, S.D, S.F, **k)
