"""Train for some hours on a home computer: picks the faster device, prints progress in Thai, and keeps a result file ready to send."""
import ast, os, signal, subprocess, sys, time, zipfile

K = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); RUN = os.path.join(K, "runs", "home"); PY = sys.executable


def cores():
    for key in ("hw.perflevel0.physicalcpu", "hw.physicalcpu"):
        try: return int(subprocess.run(["sysctl", "-n", key], capture_output=True, text=True, check=True).stdout)
        except Exception: pass
    return os.cpu_count() or 4


BENCH = r"""
import sys, time, torch; sys.path.insert(0, sys.argv[1] + "/train")
from sim import Set; from net import make
S = Set(sys.argv[1] + "/data/set19.txt"); torch.set_num_threads(int(sys.argv[3])); d = sys.argv[2]; net = make(S).to(d); n = 4096
x = [torch.zeros(n, S.D), torch.randint(0, 3, (n, S.K)), torch.rand(n, S.tok, S.F), torch.ones(n, S.A, dtype=torch.uint8)]; x = [q.to(d) for q in x]
def step():
    l, v = net(*x); (l.logsumexp(1).mean() + v.pow(2).mean()).backward(); return v.sum().item()
step(); t = time.time(); [step() for _ in range(6)]; print(6 * n / (time.time() - t))
"""


def pick(n):
    """Fastest device that works here."""
    import torch
    L = ["cpu"] + (["cuda"] if torch.cuda.is_available() else []) + (["mps"] if getattr(torch.backends, "mps", None) and torch.backends.mps.is_available() else []); best, top = "cpu", 0
    for d in L:
        r = subprocess.run([PY, "-c", BENCH, K, d, str(n)], capture_output=True, text=True)
        try: v = float(r.stdout.split()[-1])
        except Exception: print("ใช้", d, "ไม่ได้ ข้ามไป"); continue
        print("ความเร็วเรียนรู้ด้วย %s: %s ต่อวินาที" % ({"cpu": "ซีพียู", "mps": "การ์ดจอ Apple", "cuda": "การ์ดจอ NVIDIA"}[d], format(int(v), ","))); best, top = (d, v) if v > top else (best, top)
    return best


def pack():
    subprocess.run([PY, os.path.join(K, "web", "export_web.py"), "--run", RUN, "--out", RUN], capture_output=True); f = os.path.join(K, "tft_result.zip")
    with zipfile.ZipFile(f + ".new", "w", zipfile.ZIP_DEFLATED) as z:
        for n in ("mind.bin", "log.jsonl"):
            if os.path.exists(os.path.join(RUN, n)): z.write(os.path.join(RUN, n), n)
    os.replace(f + ".new", f); return f


def main():
    hours = float(sys.argv[1]) if len(sys.argv) > 1 else 24; n = cores(); dev = pick(n); print("ใช้ซีพียู %d แกน ฝึก %g ชั่วโมง หยุดด้วย Control+C แล้วรันใหม่ได้ มันจะฝึกต่อจากเดิม" % (n, hours), flush=True)
    env = dict(os.environ, OMP_NUM_THREADS=str(n), OMP_WAIT_POLICY="passive", PYTHONUNBUFFERED="1", PYTORCH_ENABLE_MPS_FALLBACK="1")
    t0, tries, halted = time.time(), 0, []
    def halt(*_): halted.append(1); open(os.path.join(RUN, "stop"), "w").close(); print("\nกำลังบันทึกแล้วหยุด รอไม่เกินหนึ่งนาที…", flush=True)
    signal.signal(signal.SIGINT, halt); signal.signal(signal.SIGTERM, halt)
    while not halted:
        left = hours * 60 - (time.time() - t0) / 60; code = run(dev, left, n, env)
        if code == 0 or halted or left < 2 or tries >= 5: break
        tries += 1; dev = "cpu"; print("สะดุด ลองใหม่ด้วยซีพียู ครั้งที่ %d" % tries, flush=True); time.sleep(5)      # keep going while nobody is watching
    print("หยุดแล้ว ส่งไฟล์นี้ให้ Claude ในแชทเดิม:", pack(), "" if code == 0 else "\nมีข้อผิดพลาด ส่งข้อความด้านบนมาด้วย")


def run(dev, minutes, n, env):
    p = subprocess.Popen([PY, os.path.join(K, "train", "train.py"), "--set", os.path.join(K, "data", "set19.txt"), "--ratings", os.path.join(K, "data", "ratings19.npz"), "--out", RUN, "--minutes", str(minutes), "--device", dev, "--games", "384" if n >= 8 else "256", "--batch", "4096" if dev == "cpu" else "8192", "--final", os.environ.get("TFT_FINAL", "200")], env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, start_new_session=True)
    first, kept = None, time.time()
    for line in p.stdout:
        if not line.startswith("{"): print(line, end="", flush=True); continue
        r = ast.literal_eval(line)
        if first is None: first = r; print("เริ่มแล้ว บรรทัดถัดไปจะบอกความเร็ว", flush=True); continue
        m = r["minutes"] - first["minutes"]; s = "ผ่านไป %.0f นาที | เล่นเพิ่ม %s ตา | %.0f ตาต่อนาที" % (m, format(r["games"] - first["games"], ","), (r["games"] - first["games"]) / max(m, .1))
        if "curve" in r: s += " | เจอบอทสูตร 7 ตัว อันดับเฉลี่ย %.2f ติด 4 อันดับแรก %.0f%%" % (r["curve"][0], 100 * r["curve"][1])
        print(s, flush=True)
        if time.time() - kept > 1200: kept = time.time(); pack()
    return p.wait()


if __name__ == "__main__":
    main()
