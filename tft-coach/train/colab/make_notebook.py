"""Pack the simulator, the current network and a training loop into one Colab notebook. usage: make_notebook.py RUN_DIR OUT.ipynb"""
import base64, io, json, os, sys, tarfile
import torch

R = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))); run, out = sys.argv[1], sys.argv[2]
sys.path.insert(0, os.path.join(R, "train"))
from sim import Set
from net import upgrade

z = torch.load(os.path.join(run, "last.pt"), weights_only=False, map_location="cpu"); z["net"] = upgrade(z["net"], Set(os.path.join(run, "set.txt")).D); start = io.BytesIO(); torch.save({k: z[k] for k in ("net", "it", "total", "games", "spent", "share") if k in z}, start)
buf = io.BytesIO()
with tarfile.open(fileobj=buf, mode="w:xz") as t:
    for d, names in (("engine", None), ("train", ["sim.py", "net.py", "goals.py", "calibrate.py", "train.py"]), ("web", ["export_web.py"]), ("", ["Makefile"])):
        for n in names or sorted(os.listdir(os.path.join(R, d))): t.add(os.path.join(R, d, n), os.path.join("tft", d, n))
    for a, b in (("set.txt", "data/set19.txt"), ("set.json", "data/set19.json"), ("ratings.npz", "data/ratings19.npz")): t.add(os.path.join(run, a), "tft/" + b)
    i = tarfile.TarInfo("tft/runs/colab/last.pt"); i.size = start.tell(); start.seek(0); t.addfile(i, start)
blob = base64.b64encode(buf.getvalue()).decode()

INTRO = f"""# ฝึก AI เล่น TFT ต่อบน Colab

เริ่มจากสมองที่ฝึกมาแล้ว {z['spent'] / 60:.0f} นาที

1. เมนู **รันไทม์ → เปลี่ยนประเภทรันไทม์** เลือก **L4** (ถ้าไม่มี เลือก T4) แล้วเปิด **RAM สูง** ถ้ามีให้เลือก
2. เมนู **รันไทม์ → เรียกใช้ทั้งหมด** แล้วกดอนุญาตให้เข้าถึง Google Drive เพื่อเก็บผลไม่ให้หาย
3. เปิดแท็บนี้ทิ้งไว้ ถ้าหลุดกลางทาง กดเรียกใช้ทั้งหมดอีกครั้ง มันจะฝึกต่อจากที่บันทึกไว้ใน Drive
4. อยากหยุดเมื่อไร กดปุ่มหยุดที่ช่อง "ฝึก" แล้วรันช่องสุดท้ายเพื่อรับไฟล์ผล"""
SETUP = '''#@title เตรียมเครื่อง
HOURS = 8  #@param {type:"number"}
import base64, io, os, shutil, subprocess, sys, tarfile
HERE = "/content" if os.path.isdir("/content") else os.getcwd(); K = os.path.join(HERE, "tft"); SAVE = None
try:
    from google.colab import drive
    drive.mount("/content/drive"); SAVE = "/content/drive/MyDrive/tft-coach"; os.makedirs(SAVE, exist_ok=True)
except Exception as e: print("ไม่ได้ต่อ Google Drive ผลจะอยู่ในเครื่องนี้เท่านั้น ถ้าหลุดจะหาย:", e)
if not os.path.isdir(K): tarfile.open(fileobj=io.BytesIO(base64.b64decode(BLOB)), mode="r:xz").extractall(HERE)
RUN = os.path.join(K, "runs", "colab")
if SAVE and os.path.exists(SAVE + "/last.pt") and not os.path.exists(RUN + "/log.jsonl"): shutil.copy(SAVE + "/last.pt", RUN + "/last.pt"); print("ฝึกต่อจากที่บันทึกไว้ใน Drive")
b = subprocess.run(["make", "-C", K, "build/libtft.so"], capture_output=True, text=True)
if b.returncode: print(b.stderr[-3000:]); raise SystemExit("สร้างตัวเกมไม่สำเร็จ ส่งข้อความด้านบนให้ Claude ดู")
import torch
CORES, GPU = os.cpu_count(), torch.cuda.is_available()
print("ซีพียู", CORES, "แกน |", "การ์ดจอ " + torch.cuda.get_device_name(0) if GPU else "ไม่มีการ์ดจอ ใช้ได้แต่ช้ากว่า")'''
TRAIN = '''#@title ฝึก
import ast, signal, time
def save():
    subprocess.run([sys.executable, K + "/web/export_web.py", "--run", RUN, "--out", RUN], capture_output=True)
    if SAVE:
        for f in ("last.pt", "log.jsonl", "mind.bin"):
            if os.path.exists(RUN + "/" + f): shutil.copy(RUN + "/" + f, SAVE + "/" + f + ".new"); os.replace(SAVE + "/" + f + ".new", SAVE + "/" + f)
env = dict(os.environ, OMP_NUM_THREADS=str(CORES), OMP_WAIT_POLICY="passive", PYTHONUNBUFFERED="1")
cmd = [sys.executable, K + "/train/train.py", "--set", K + "/data/set19.txt", "--ratings", K + "/data/ratings19.npz", "--out", RUN, "--minutes", str(HOURS * 60), "--games", str(512 if CORES >= 8 else 256), "--batch", str(8192 if GPU else 4096), "--final", "200"]
p = subprocess.Popen(cmd, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True); first = None; kept = time.time()
try:
    for line in p.stdout:
        if not line.startswith("{"): print(line, end=""); continue
        r = ast.literal_eval(line)
        if first is None: first = r; continue
        m = r["minutes"] - first["minutes"]; note = "นาทีที่ %.0f | เล่นแล้ว %s ตา | %.0f ตาต่อนาที" % (m, format(r["games"], ","), (r["games"] - first["games"]) / max(m, .1))
        if "curve" in r: note += " | เจอบอทสูตร 7 ตัว อันดับเฉลี่ย %.2f ติด 4 อันดับแรก %.0f%%" % (r["curve"][0], 100 * r["curve"][1])
        print(note, flush=True)
        if time.time() - kept > 900: kept = time.time(); save(); print("บันทึกผลแล้ว", flush=True)
except KeyboardInterrupt: open(RUN + "/stop", "w").close(); print("กำลังบันทึกแล้วหยุด รอสักครู่…"); p.wait()
save(); print("จบ รหัส", p.wait(), "| ผลอยู่ที่", SAVE or RUN)'''
GET = '''#@title รับไฟล์ผล แล้วส่งให้ Claude ในแชทเดิม
import zipfile
f = os.path.join(HERE, "tft_result.zip")
with zipfile.ZipFile(f, "w", zipfile.ZIP_DEFLATED) as z:
    for n in ("mind.bin", "log.jsonl"):
        if os.path.exists(RUN + "/" + n): z.write(RUN + "/" + n, n)
print("ขนาด %.1f MB" % (os.path.getsize(f) / 1e6))
try:
    from google.colab import files
    files.download(f)
except Exception: print(f)'''
code = lambda s, hide=True: dict(cell_type="code", metadata=dict(cellView="form") if hide else {}, execution_count=None, outputs=[], source=s.splitlines(True))
nb = dict(nbformat=4, nbformat_minor=0, metadata=dict(accelerator="GPU", colab=dict(name="tft_train_colab.ipynb", machine_shape="hm", gpuType="L4"), kernelspec=dict(name="python3", display_name="Python 3")),
          cells=[dict(cell_type="markdown", metadata={}, source=INTRO.splitlines(True)), code("#@title ตัวเกมและสมองเริ่มต้น (ไม่ต้องแก้)\nBLOB = '" + blob + "'"), code(SETUP), code(TRAIN), code(GET)])
json.dump(nb, open(out, "w"), ensure_ascii=False); print("notebook %.1f MB, starts at minute %.0f" % (os.path.getsize(out) / 1e6, z["spent"] / 60))
