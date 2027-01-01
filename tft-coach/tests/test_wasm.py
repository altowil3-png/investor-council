"""The browser build must give the same answers as the trained PyTorch network."""
import json, os, subprocess, sys, tempfile
import numpy as np
import torch
R = os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."); sys.path.insert(0, os.path.join(R, "train"))
from net import Net, NACT

run = sys.argv[1] if len(sys.argv) > 1 else os.path.join(R, "runs", "v1"); f = os.path.join(tempfile.mkdtemp(), "e.json"); subprocess.run(["node", os.path.join(R, "tests", "wasm_eval.js"), f], check=True, stdout=subprocess.DEVNULL)
rows = json.load(open(f)); z = np.fromfile(os.path.join(R, "web", "mind.bin"), np.float16).astype(np.float32); info = json.load(open(os.path.join(R, "web", "set.json")))[0]
sys.path.insert(0, os.path.join(R, "web")); from export_web import ORDER
U, I, G = len(info["units"]), len(info["items"]), len(info["augments"]); x = np.array([r["f"] for r in rows], np.float32); ids = np.array([r["i"] for r in rows]); F = 13; D = x.shape[1] - 49 * F - NACT - 1
net = Net(U, I, G, D, F, hid=info["hid"], k=info["k"]); sd = net.state_dict(); p = 0
for k in ORDER: n = sd[k].numel(); sd[k] = torch.from_numpy(z[p:p + n].reshape(sd[k].shape).copy()); p += n
assert p == z.size; net.load_state_dict(sd); lg = x[:, D + 49 * F:D + 49 * F + NACT]; mask = lg > -1e8
with torch.no_grad(): a, v = net(torch.from_numpy(x[:, :D]), torch.from_numpy(ids), torch.from_numpy(x[:, D:D + 49 * F].reshape(-1, 49, F)), torch.from_numpy(mask.astype(np.uint8)))
e1, e2 = np.abs(a.numpy() - lg)[mask].max(), np.abs(v.numpy() - x[:, -1]).max(); print("largest difference: choices %.1e, value %.1e over %d positions" % (e1, e2, len(rows))); assert e1 < 2e-3 and e2 < 1e-3
