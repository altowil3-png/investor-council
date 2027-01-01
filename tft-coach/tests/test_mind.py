"""The C++ copy of the network used in self-play must match PyTorch: action probabilities, values and target-trait values."""
import os, sys, time
import numpy as np
import torch
R = os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."); sys.path.insert(0, os.path.join(R, "train"))
from sim import *
from net import make, mind, upgrade
from goals import Goals
from calibrate import load

f = os.path.join(R, "data", "set19.txt"); S = load(Set(f), os.path.join(R, "data", "ratings19.npz")); torch.manual_seed(1); net = make(S)
if len(sys.argv) > 1: net.load_state_dict(upgrade(torch.load(sys.argv[1], weights_only=False, map_location="cpu")["net"], S.D))
M, GL, e = mind(S, net), Goals(S, f), Env(S, 24, 3); worst = [0, 0, 0]; n = 0; tc = tt = 0
for t in range(260):
    on = e.observe(); i = np.nonzero(on)[0]; a = np.zeros(e.N, np.int32); z = time.time(); a[i], lp, v = M.act(e, i); tc += time.time() - z; assert (e.mask[i, a[i]] > 0).all()
    if t % 5 == 0:
        z = time.time()
        with torch.no_grad(): lg, w = net(*[torch.from_numpy(x[i]) for x in (e.obs, e.ids, e.sf, e.mask)])
        tt += time.time() - z; n += len(i); q = torch.distributions.Categorical(logits=lg).log_prob(torch.from_numpy(a[i])).numpy(); worst[0] = max(worst[0], np.abs(q - lp).max()); worst[1] = max(worst[1], np.abs(w.numpy() - v).max())
    if t % 65 == 0: j = i[::9]; worst[2] = max(worst[2], np.abs(GL.values(net, e, j)[:, :GL.nt] - GL.values(M, e, j)[:, :GL.nt]).max())
    e.step(a)
print("largest difference: log-probability %.1e, value %.1e, team values %.1e over %d positions; time per batch %.2f ms against %.2f ms" % (*worst, n, 1e3 * tc / 260, 1e3 * tt / 52)); assert max(worst) < 2e-3
