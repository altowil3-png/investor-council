"""Keep a small copy of the brain (weights only) in the repository. usage: backup.py RUN_DIR OUT.pt"""
import os, sys, torch

z = torch.load(os.path.join(sys.argv[1], "last.pt"), weights_only=False, map_location="cpu"); os.makedirs(os.path.dirname(os.path.abspath(sys.argv[2])), exist_ok=True)
torch.save({k: z[k] for k in ("net", "it", "total", "games", "spent", "share") if k in z}, sys.argv[2]); print("%.1f MB, minute %.0f, %d games" % (os.path.getsize(sys.argv[2]) / 1e6, z["spent"] / 60, z.get("games", 0)))
