"""Write the trained network, ratings, set data and names for the browser page."""
import argparse, json, os, subprocess, sys
import numpy as np
import torch

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "train")); from net import ORDER, upgrade


def fitted(sd):
    """Weights saved by an older engine, widened to what this engine shows the network."""
    subprocess.run(["make", "-s", "build/libtft.so"], cwd=ROOT, check=True, stderr=subprocess.DEVNULL); from sim import Set
    S = Set(os.path.join(ROOT, "data", "set19.txt")); sd = upgrade(sd, S.D)
    for k, n in (("eu.weight", S.U), ("ei.weight", S.I), ("ea.weight", S.G)): assert sd[k].shape[0] == n + 1, f"{k}: the network knows {sd[k].shape[0] - 1}, the set data has {n}"
    assert sd["body.0.weight"].shape[1] == S.D + 5 * sd["slot.0.weight"].shape[0] + sd["eu.weight"].shape[1], "the network was trained on a newer engine than this one"
    return sd


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("--run", default=os.path.join(ROOT, "runs", "v1")); ap.add_argument("--out", default=os.path.join(ROOT, "web")); A = ap.parse_args()
    M = json.load(open(os.path.join(ROOT, "data", "set19.json"))); txt = open(os.path.join(ROOT, "data", "set19.txt")).read()
    z = torch.load(os.path.join(A.run, "last.pt"), weights_only=False, map_location="cpu"); n = fitted(z["net"]); w = np.concatenate([n[k].float().numpy().ravel() for k in ORDER])
    r = np.load(os.path.join(ROOT, "data", "ratings19.npz")); rt = np.concatenate([r["unit"].ravel(), r["trait"].ravel(), r["item"].ravel()]).astype(np.float32)
    w.astype(np.float16).tofile(os.path.join(A.out, "mind.bin")); rt.tofile(os.path.join(A.out, "rate.bin"))
    res = [json.loads(x) for x in open(os.path.join(A.run, "log.jsonl"))]; ev = [dict(m=x["minutes"], c=x["curve"][0], s=x["spend"][0], r=x["slowroll"][0]) for x in res if "curve" in x]
    # Comps keep their order: target code 1000 + position.
    name = {x["name"]: i for i, x in enumerate(M["items"])}; comps = [dict(c, items=[[int(u), [name[x] for x in its if x in name]] for u, its in c["items"].items()]) for c in M.get("comps", [])]
    pa = os.path.join(ROOT, "data", "compaug19.json"); aid = {a["id"]: i for i, a in enumerate(M["augments"])}      # what each augment adds to a finished comp, from tests/compare/compaug.py
    if os.path.exists(pa):
        for c, x in zip(comps, json.load(open(pa))): c["aug"] = dict(base=x["base"], top=[[[aid[a], v] for a, v in t] for t in x["top"]])
    info = dict(units=[[u["name"], u["cost"], u["role"], u["ability"], u["traits"]] for u in M["units"]], traits=[[t["name"], t["tiers"], int(t["stars"]), int(t["unique"])] for t in M["traits"]], items=[[i["name"], i["comp"], i["kind"]] for i in M["items"]], augments=[[a["name"], a["tier"], a["text"]] for a in M["augments"]], comps=comps, locked=M["locked"], hid=n["base.weight"].shape[1], k=n["slot.0.weight"].shape[0], decisions=int(z["total"]), minutes=round(z["spent"] / 60), evals=ev)
    fin = [x for x in res if "final" in x]; info["final"] = fin[-1]["final"] if fin else None
    json.dump([dict(info, data=txt)], open(os.path.join(A.out, "set.json"), "w"), ensure_ascii=False, separators=(",", ":")); print("weights", w.size, "comps", len(comps), "info", {k: info[k] for k in ("hid", "k", "decisions", "minutes")})


if __name__ == "__main__":
    main()
