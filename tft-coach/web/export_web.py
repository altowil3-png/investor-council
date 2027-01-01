"""Write the trained network, ratings, set data and names for the browser page."""
import argparse, json, os
import numpy as np
import torch

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ORDER = ["eu.weight", "ei.weight", "ea.weight", "slot.0.weight", "slot.0.bias", "body.0.weight", "body.0.bias", "body.1.weight", "body.1.bias", "body.3.weight", "body.3.bias", "body.4.weight", "body.4.bias", "base.weight", "base.bias", "key.weight", "key.bias", "bias.weight", "bias.bias", "val.0.weight", "val.0.bias", "val.2.weight", "val.2.bias"]


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("--run", default=os.path.join(ROOT, "runs", "v1")); ap.add_argument("--out", default=os.path.join(ROOT, "web")); A = ap.parse_args()
    z = torch.load(os.path.join(A.run, "last.pt"), weights_only=False, map_location="cpu"); n = z["net"]; w = np.concatenate([n[k].float().numpy().ravel() for k in ORDER])
    r = np.load(os.path.join(ROOT, "data", "ratings19.npz")); rt = np.concatenate([r["unit"].ravel(), r["trait"].ravel(), r["item"].ravel()]).astype(np.float32)
    w.astype(np.float16).tofile(os.path.join(A.out, "mind.bin")); rt.tofile(os.path.join(A.out, "rate.bin"))
    M = json.load(open(os.path.join(ROOT, "data", "set19.json"))); txt = open(os.path.join(ROOT, "data", "set19.txt")).read()
    res = [json.loads(x) for x in open(os.path.join(A.run, "log.jsonl"))]; ev = [dict(m=x["minutes"], c=x["curve"][0], s=x["spend"][0], r=x["slowroll"][0]) for x in res if "curve" in x]
    info = dict(units=[[u["name"], u["cost"], u["role"], u["ability"], u["traits"]] for u in M["units"]], traits=[[t["name"], t["tiers"], int(t["stars"]), int(t["unique"])] for t in M["traits"]], items=[[i["name"], i["comp"], i["kind"]] for i in M["items"]], augments=[[a["name"], a["tier"], a["text"]] for a in M["augments"]], locked=M["locked"], hid=n["base.weight"].shape[1], k=n["slot.0.weight"].shape[0], decisions=int(z["total"]), minutes=round(z["spent"] / 60), evals=ev)
    fin = [x for x in res if "final" in x]; info["final"] = fin[-1]["final"] if fin else None
    json.dump([dict(info, data=txt)], open(os.path.join(A.out, "set.json"), "w"), ensure_ascii=False, separators=(",", ":")); print("weights", w.size, "info", {k: info[k] for k in ("hid", "k", "decisions", "minutes")})


if __name__ == "__main__":
    main()
