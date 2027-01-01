"""Policy and value network. Shop slots and owned units are scored individually."""
import torch
from torch import nn


class Net(nn.Module):
    def __init__(self, U, D, F=4, emb=32, hid=320, k=64):
        super().__init__()
        self.emb = nn.Embedding(U + 1, emb)
        self.body = nn.Sequential(nn.Linear(D + 5 * emb, hid), nn.LayerNorm(hid), nn.ReLU(), nn.Linear(hid, hid), nn.LayerNorm(hid), nn.ReLU())
        self.base = nn.Linear(hid, 3)
        self.key = nn.Linear(hid, 2 * k)                     # one query for buying, one for selling
        self.slot = nn.Sequential(nn.Linear(emb + F, k), nn.ReLU())
        self.bias = nn.Linear(k, 2)
        self.val = nn.Sequential(nn.Linear(hid, 128), nn.ReLU(), nn.Linear(128, 1)); self.k = k
        nn.init.orthogonal_(self.base.weight, 0.01); nn.init.zeros_(self.base.bias)
        nn.init.orthogonal_(self.key.weight, 0.05); nn.init.zeros_(self.key.bias)
        nn.init.zeros_(self.bias.weight); self.bias.bias.data = torch.tensor([0.0, -2.0])   # random selling early on wrecks boards

    def forward(self, obs, ids, sf, mask):
        e = self.emb(ids)
        h = self.body(torch.cat([obs, e[:, :5].flatten(1)], 1))
        q = self.key(h).view(-1, 2, self.k); s = self.slot(torch.cat([e, sf], 2)); b = self.bias(s)
        buy = (s[:, :5] @ q[:, 0, :, None]).squeeze(2) / 8 + b[:, :5, 0]
        sell = (s[:, 5:] @ q[:, 1, :, None]).squeeze(2) / 8 + b[:, 5:, 1]
        lg = torch.cat([self.base(h), buy, sell], 1)
        return lg.masked_fill(mask == 0, -1e9), self.val(h).squeeze(1)
