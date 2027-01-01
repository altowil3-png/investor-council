"""Pack everything needed to train on a Mac (or any Linux machine). usage: make_kit.py RUN_DIR OUT.zip"""
import io, os, sys, zipfile
import torch

R = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))); sys.path.insert(0, os.path.join(R, "train"))
from sim import Set
from net import upgrade

run, out = sys.argv[1], sys.argv[2]; z = torch.load(os.path.join(run, "last.pt"), weights_only=False, map_location="cpu"); z["net"] = upgrade(z["net"], Set(os.path.join(R, "data", "set19.txt")).D); b = io.BytesIO(); torch.save({k: z[k] for k in ("net", "it", "total", "games", "spent", "share") if k in z}, b)
with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED) as f:
    for d, names in (("engine", None), ("train", ["sim.py", "net.py", "goals.py", "calibrate.py", "train.py", "loop.py"]), ("web", ["export_web.py"]), ("data", ["set19.txt", "set19.json", "ratings19.npz"]), ("", ["Makefile"])):
        for n in names or sorted(os.listdir(os.path.join(R, d))): f.write(os.path.join(R, d, n), os.path.join("tft", d, n))
    f.write(os.path.join(R, "train", "mac", "start.sh"), "tft/start.sh"); f.writestr("tft/runs/home/last.pt", b.getvalue())
print("%.1f MB, starts at minute %.0f" % (os.path.getsize(out) / 1e6, z["spent"] / 60))
