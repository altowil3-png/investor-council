"""Policy and value network. Shop slots and owned units are scored individually."""
import torch
from torch import nn


class Net(nn.Module):
    def __init__(self, U, D, F=4, emb=32, hid=256):
        super().__init__()
        self.emb = nn.Embedding(U + 1, emb)
        self.body = nn.Sequential(nn.Linear(D + 5 * emb, hid), nn.LayerNorm(hid), nn.ReLU(), nn.Linear(hid, hid), nn.LayerNorm(hid), nn.ReLU())
        self.base = nn.Linear(hid, 3)
        self.key = nn.Linear(hid, 64)
        self.buy = nn.Sequential(nn.Linear(64 + emb + F, 64), nn.ReLU(), nn.Linear(64, 1))
        self.sell = nn.Sequential(nn.Linear(64 + emb + F, 64), nn.ReLU(), nn.Linear(64, 1))
        self.val = nn.Sequential(nn.Linear(hid, 128), nn.ReLU(), nn.Linear(128, 1))
        for m in (self.base, self.buy[-1], self.sell[-1]):
            nn.init.orthogonal_(m.weight, 0.01); nn.init.zeros_(m.bias)
        nn.init.constant_(self.sell[-1].bias, -2.0)   # selling at random early on destroys boards

    def forward(self, obs, ids, sf, mask):
        e = self.emb(ids)
        h = self.body(torch.cat([obs, e[:, :5].flatten(1)], 1))
        k = self.key(h)[:, None].expand(-1, ids.shape[1], -1)
        z = torch.cat([k, e, sf], 2)
        lg = torch.cat([self.base(h), self.buy(z[:, :5]).squeeze(2), self.sell(z[:, 5:]).squeeze(2)], 1)
        return lg.masked_fill(mask == 0, -1e9), self.val(h).squeeze(1)
