import json, os, sys, tempfile, time
import numpy as np
sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "train"))
from sim import *

REAL = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "data", "set19")
S = Set(REAL + ".txt"); META = json.load(open(REAL + ".json")); COSTS = np.array([u["cost"] for u in META["units"]])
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


def choose(e, act):
    """Random legal actions, but not too many per round so games move along."""
    m = e.mask * rng.random(e.mask.shape); m[:, 0] += 0.25 * e.mask[:, 0]; return np.where(act, m.argmax(1), 0)


def play(kinds, n=64, seed=3, check=None):
    e = Env(S, n, seed); kind = np.tile(np.array(kinds, np.int32), n); pl = np.zeros(e.N, int)
    for it in range(6000):
        act = e.observe()
        if check: check(e)
        if not act.any(): break
        e.step(choose(e, act), kind, autoreset=False); pl = np.where(e.done == 1, e.place, pl)
    return pl.reshape(n, 8), e


def test_every_game_ends_with_places_1_to_8():
    def check(e):
        i = e.info(); live = i[:, 7] == 1
        assert (i[live, 3] >= 0).all() and (i[:, 2] <= 10).all() and (i[live, 4] > 0).all() and np.isfinite(e.obs).all() and np.isfinite(e.sf).all()
    pl, _ = play([0, 0, 0, 0, 1, 2, 3, 4], check=check)
    assert (np.sort(pl, 1) == np.arange(1, 9)).all()


def test_pool_is_conserved():
    """Every copy is in the pool, in a shop, or owned, whatever augments hand out. Copies beyond the pool size are allowed as debt."""
    e = Env(S, 6, 1); copies = {1: 30, 2: 25, 3: 18, 4: 10, 5: 9, 7: 9}; total = np.array([copies[c] for c in COSTS]); o = 110 + 3 * S.U
    for it in range(900):
        act = e.observe()
        if not act.any(): break
        inf = e.info()
        for g in range(6):
            live = [s for s in range(8) if act[g * 8 + s]]
            if not live: continue
            left = np.rint(e.obs[g * 8 + live[0], o:o + S.U] * total).astype(int); held = np.zeros(S.U, int)
            for s in range(8):
                if not inf[g * 8 + s, 7]: continue
                for u in e.units(g, s): held[u[0]] += 3 ** (u[1] - 1)
                for d in e.shop(g, s): held[d] += d >= 0
            bad = (left + held != total) & ~((left == 0) & (held >= total)); assert not bad.any(), (it, g, np.nonzero(bad)[0], (left + held - total)[bad])
        e.step(choose(e, act), autoreset=False)


def test_all_augments_run():
    """Each augment is picked many times across random games without breaking them."""
    seen = set(); e = Env(S, 200, 11)
    for it in range(2500):
        act = e.observe()
        if not act.any(): break
        e.step(choose(e, act), autoreset=False)
        if it % 60 == 0: seen |= {int(a) for g in range(200) for s in range(8) for a in e.augs(g, s)}
    print("augments seen:", len(seen), "of", S.G); assert len(seen) > 0.75 * S.G


def test_sensible_bots_beat_random():
    pl, _ = play([1, 1, 2, 2, 3, 3, 4, 4], n=200)
    m = pl.reshape(-1, 4, 2).mean((0, 2)); print("mean place random/spend/curve/slowroll:", m.round(2))
    assert m[0] > 5.8 and m[1:].max() < 5.5


if __name__ == "__main__":
    for k, f in list(globals().items()):
        if k.startswith("test_"):
            t = time.time(); f(); print("ok", k, f"{time.time() - t:.1f}s")
    t = np.stack([np.stack([rand_team(8, 2), rand_team(8, 2)]) for _ in range(40000)])
    a = time.time(); r = S.fights(t); d = time.time() - a
    print(f"{len(t) / d:,.0f} fights/s, mean length {r[3].mean():.1f}s, draws {(r[0] == -1).mean():.3f}")
    a = time.time(); play([2, 3, 4, 3, 2, 3, 4, 3], n=400); print(f"{400 / (time.time() - a):.0f} full games/s with scripted bots")
