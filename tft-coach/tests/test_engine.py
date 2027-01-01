import json, os, sys, tempfile, time
import numpy as np
sys.path[:0] = [os.path.join(os.path.dirname(__file__), "..", "train"), os.path.dirname(__file__)]
from sim import *
from synthetic import build

REAL = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "data", "set19")
if os.environ.get("TFT_SYN"):
    S = Set(build(os.path.join(tempfile.mkdtemp(), "syn.txt"))); COSTS = np.array([1] * 14 + [2] * 13 + [3] * 13 + [4] * 12 + [5] * 8)
else:
    S = Set(REAL + ".txt"); COSTS = np.array([u["cost"] for u in json.load(open(REAL + ".json"))["units"]])
FIELD = np.nonzero(COSTS <= 5)[0]
rng = np.random.default_rng(0)


def rand_team(n=7, star=1):
    return team([(int(d), star, -1) for d in rng.choice(FIELD, n, replace=False)])


def test_mirror_is_fair():
    t = np.stack([np.stack([x, x]) for x in (rand_team() for _ in range(8000))])
    w = S.fights(t)[0]
    a, b = (w == 0).sum(), (w == 1).sum()
    assert abs(a - b) < 4 * np.sqrt(a + b), (a, b)
    assert (w == -1).mean() < 0.05


def test_stars_and_numbers_win():
    t2 = np.stack([np.stack([rand_team(5, 2), rand_team(5, 1)]) for _ in range(2000)])
    assert (S.fights(t2)[0] == 0).mean() > 0.85
    t3 = np.stack([np.stack([rand_team(8), rand_team(5)]) for _ in range(2000)])
    assert (S.fights(t3)[0] == 0).mean() > 0.8


def test_units_never_overlap_and_move_one_hex():
    for k in range(50):
        f, _ = S.replay(np.stack([rand_team(), rand_team()]), seed=k)
        cells = f[:, 1::4].astype(int)
        for row in cells:
            live = row[row >= 0]
            assert len(set(live)) == len(live)
        assert (f[:, 2::4] <= 1.0001).all()


def test_fights_repeat_with_same_seed():
    t = np.stack([np.stack([rand_team(), rand_team()]) for _ in range(500)])
    assert (S.fights(t, 5)[0] == S.fights(t, 5)[0]).all()


def play(kinds, n=64, seed=3, check=None):
    e = Env(S, n, seed); kind = np.tile(np.array(kinds, np.int32), n); pl = np.zeros(e.N, int)
    for it in range(4000):
        act = e.observe()
        if check: check(e)
        if not act.any(): break
        m = e.mask * rng.random(e.mask.shape); e.step(np.where(act, m.argmax(1), 0), kind, autoreset=False)
        pl = np.where(e.done == 1, e.place, pl)
    return pl.reshape(n, 8), e


def test_every_game_ends_with_places_1_to_8():
    def check(e):
        i = e.info(); live = i[:, 7] == 1
        assert (i[live, 3] >= 0).all() and (i[:, 2] <= 10).all() and (i[live, 4] > 0).all()
    pl, _ = play([0, 0, 0, 0, 1, 2, 3, 4], check=check)
    assert (np.sort(pl, 1) == np.arange(1, 9)).all()


def test_pool_is_conserved():
    e = Env(S, 8, 1); copies = {1: 30, 2: 25, 3: 18, 4: 10, 5: 9, 7: 0}
    total = np.array([copies[c] for c in COSTS])
    for it in range(600):
        act = e.observe()
        if not act.any(): break
        for g in range(8):
            live = [s for s in range(8) if act[g * 8 + s]]
            if not live: continue
            left = np.rint(e.obs[g * 8 + live[0], 48 + 3 * S.U:48 + 4 * S.U] * total).astype(int); held = np.zeros(S.U, int)
            inf = e.info()
            for s in range(8):
                if not inf[g * 8 + s, 7]: continue
                for u in e.units(g, s): held[u[0]] += 3 ** (u[1] - 1)
                for d in e.shop(g, s):
                    if d >= 0: held[d] += 1
            assert (left + held == total).all(), (it, g, np.nonzero(left + held - total), (left + held - total)[left + held != total])
        m = e.mask * rng.random(e.mask.shape); e.step(np.where(act, m.argmax(1), 0), autoreset=False)


def test_sensible_bots_beat_random():
    pl, _ = play([1, 1, 2, 2, 3, 3, 4, 4], n=200)
    m = pl.reshape(-1, 4, 2).mean((0, 2)); print("mean place random/spend/curve/slowroll:", m.round(2))
    assert m[0] > 6 and m[1:].max() < 5.5


if __name__ == "__main__":
    for k, f in list(globals().items()):
        if k.startswith("test_"):
            t = time.time(); f(); print("ok", k, f"{time.time() - t:.1f}s")
    t = np.stack([np.stack([rand_team(8, 2), rand_team(8, 2)]) for _ in range(40000)])
    a = time.time(); r = S.fights(t); d = time.time() - a
    print(f"{len(t) / d:,.0f} fights/s, mean length {r[3].mean():.1f}s, draws {(r[0] == -1).mean():.3f}")
    a = time.time(); play([2, 3, 4, 3, 2, 3, 4, 3], n=400); print(f"{400 / (time.time() - a):.0f} full games/s with scripted bots")
