"""Python access to the C++ simulator."""
import ctypes as C
import os
import numpy as np

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SEATS, SIDE, SHOP, OWN = 8, 16, 5, 20
A_END, A_ROLL, A_XP, A_BUY0, A_UNIT0, A_ITEM0, A_AUG0, A_AUGR0, A_CAR0, A_FORM0, A_LOCK, A_PICK0, A_MOVE, A_HEX0, N_ACT = 0, 1, 2, 3, 8, 28, 40, 43, 46, 55, 61, 64, 69, 70, 98
INFO = ["stage", "round", "level", "gold", "hp", "streak", "xp", "alive", "rolls", "strength", "over", "place"]
L = C.CDLL(os.environ.get("TFT_LIB", os.path.join(ROOT, "build", "libtft.so")))
P = C.c_void_p
L.tft_error.restype = C.c_char_p
L.tft_load.restype = P; L.tft_load.argtypes = [C.c_char_p]
L.env_new.restype = P; L.env_new.argtypes = [P, C.c_int, C.c_uint64]
L.env_fights.restype = C.c_long
L.tft_fights.argtypes = [P, P, P, C.c_int, C.c_uint64, P, P, P, P]; L.tft_tiers.argtypes = [P, P, C.c_int, P]
L.tft_replay.argtypes = [P, P, C.c_uint64, P, C.c_int, P]
L.tft_dims.argtypes = [P, P]; L.tft_set_ratings.argtypes = [P, P, P, P]
L.env_obs.argtypes = [P] * 6; L.env_step.argtypes = [P] * 6 + [C.c_int]
L.env_info.argtypes = [P, P]; L.env_free.argtypes = [P]; L.env_fights.argtypes = [P]
L.env_units.argtypes = [P, C.c_int, C.c_int, P]; L.env_shop.argtypes = [P, C.c_int, C.c_int, P]
L.env_copy.argtypes = [P, C.c_int, P, C.c_int, C.c_uint64]
L.env_set_seat.argtypes = [P] + [C.c_int] * 7 + [P, C.c_int, P, C.c_int, P]


L.env_wide.argtypes = [P, P, P]; L.env_set_goal.argtypes = [P, P]; L.env_get_goal.argtypes = [P, P]; L.tft_goals.argtypes = [P, P, P]; L.env_augs.argtypes = [P, C.c_int, C.c_int, P]; L.env_open.argtypes = [P, C.c_int, C.c_int]; L.env_open.restype = C.c_longlong
L.mind_new.restype = P; L.mind_new.argtypes = [P] + [C.c_int] * 6; L.mind_free.argtypes = [P]; L.mind_free.restype = None; L.mind_act.argtypes = [P, C.c_int, P, P, P, P, P, C.c_uint64, P, P, P]; L.mind_act.restype = None; L.env_goal_values.argtypes = [P, P, C.c_int, P, P]; L.env_goal_values.restype = None
L.tft_vary.argtypes = [C.c_int]; L.tft_vary.restype = None; L.tft_carries.argtypes = [P, C.c_int]; L.tft_carries.restype = None
L.tft_tune.argtypes = [C.c_float, C.c_float]; L.tft_tune.restype = None
L.env_trace.argtypes = [P, C.c_int]; L.env_trace_get.argtypes = [P, C.c_int, P, P, P, C.c_int]; L.env_inv.argtypes = [P, C.c_int, C.c_int, P]


def ptr(a):
    return None if a is None else a.ctypes.data_as(P)


class Set:
    def __init__(self, path):
        self.h = L.tft_load(str(path).encode())
        if not self.h:
            raise RuntimeError(L.tft_error().decode())
        d = np.zeros(10, np.int32); L.tft_dims(self.h, ptr(d))
        self.U, self.T, self.I, self.ncomp, self.D, self.A, self.K, self.F, self.G, self.tok = map(int, d)

    def goals(self):
        o, n = np.zeros(256, np.int32), np.zeros(256, np.int32); k = L.tft_goals(self.h, ptr(o), ptr(n)); return o[:k], n[:k]

    def ratings(self, unit=None, trait=None, item=None):
        c = lambda a: None if a is None else np.ascontiguousarray(a, np.float32)
        u, t, i = c(unit), c(trait), c(item)
        L.tft_set_ratings(self.h, ptr(u), ptr(t), ptr(i))

    def tiers(self, teams):
        t = np.ascontiguousarray(teams, np.int32); o = np.zeros((len(t), self.T), np.int32); L.tft_tiers(self.h, ptr(t), len(t), ptr(o)); return o

    def fights(self, teams, seed=1, meta=None):
        t = np.ascontiguousarray(teams, np.int32); m = len(t); meta = None if meta is None else np.ascontiguousarray(meta, np.int32)
        w, s, d, tm = np.zeros(m, np.int32), np.zeros((m, 2), np.float32), np.zeros((m, 2, SIDE), np.float32), np.zeros(m, np.float32)
        L.tft_fights(self.h, ptr(t), ptr(meta), m, seed, ptr(w), ptr(s), ptr(d), ptr(tm))
        return w, s, d, tm

    def replay(self, pair, seed=1, maxf=400):
        t = np.ascontiguousarray(pair, np.int32); f = np.zeros((maxf, 1 + 32 * 4), np.float32); w = np.zeros(1, np.int32)
        n = L.tft_replay(self.h, ptr(t), seed, ptr(f), maxf, ptr(w))
        return f[:n], int(w[0])


def team(units):
    """units: list of (def, star, cell, [items]); cell -1 = automatic placement."""
    t = np.full((SIDE, 6), -1, np.int32)
    for i, (d, s, c, *it) in enumerate(units[:SIDE]):
        t[i, :3] = d, s, c
        for k, q in enumerate((it[0] if it else [])[:3]):
            t[i, 3 + k] = q
    return t


class Env:
    def __init__(self, st, n, seed=0):
        self.S, self.n, self.N = st, n, n * SEATS
        self.h = L.env_new(st.h, n, seed)
        N = self.N
        self.obs = np.zeros((N, st.D), np.float32); self.ids = np.zeros((N, st.K), np.int32)
        self.sf = np.zeros((N, st.tok, st.F), np.float32); self.mask = np.zeros((N, st.A), np.uint8)
        self.active = np.zeros(N, np.uint8); self.rew = np.zeros(N, np.float32)
        self.done = np.zeros(N, np.uint8); self.place = np.zeros(N, np.int32)

    def __del__(self):
        if getattr(self, "h", None):
            L.env_free(self.h); self.h = None

    def observe(self):
        L.env_obs(self.h, ptr(self.obs), ptr(self.ids), ptr(self.sf), ptr(self.mask), ptr(self.active))
        return self.active.astype(bool)

    def step(self, a, kind=None, autoreset=True):
        a = np.ascontiguousarray(a, np.int32)
        k = None if kind is None else np.ascontiguousarray(kind, np.int32)
        L.env_step(self.h, ptr(a), ptr(k), ptr(self.rew), ptr(self.done), ptr(self.place), int(autoreset))

    def info(self):
        o = np.zeros((self.N, 12), np.int32); L.env_info(self.h, ptr(o)); return o

    def units(self, g, s):
        o = np.zeros((OWN, 6), np.int32); n = L.env_units(self.h, g, s, ptr(o)); return o[:n]

    def shop(self, g, s):
        o = np.zeros(SHOP, np.int32); L.env_shop(self.h, g, s, ptr(o)); return o

    def set_goal(self, g):
        g = np.ascontiguousarray(g, np.int32); L.env_set_goal(self.h, ptr(g))

    def wide(self):
        """Masks without the saving rule, and which seats it holds back now."""
        m, f = np.zeros((self.N, self.mask.shape[1]), np.uint8), np.zeros(self.N, np.uint8); L.env_wide(self.h, ptr(m), ptr(f)); return m, f.astype(bool)

    def goal(self):
        g = np.zeros(self.N, np.int32); L.env_get_goal(self.h, ptr(g)); return g

    def augs(self, g, s):
        o = np.zeros(8, np.int32); n = L.env_augs(self.h, g, s, ptr(o)); return o[:n]

    def opened(self, g, s):
        return int(L.env_open(self.h, g, s)) & (1 << 64) - 1

    def fights(self):
        return L.env_fights(self.h)

    def inv(self, g, s):
        o = np.zeros(16, np.int32); n = L.env_inv(self.h, g, s, ptr(o)); return o[:n]

    def trace(self, g=0):
        L.env_trace(self.h, g)

    def traced(self, k, maxf=260):
        h, t, f = np.zeros(8, np.int32), np.zeros((2, SIDE, 6), np.int32), np.zeros((maxf, 1 + 32 * 8), np.float32)
        n = L.env_trace_get(self.h, k, ptr(h), ptr(t), ptr(f), maxf); return h, t, f[:n]

    def trace_count(self):
        return L.env_trace_count()


class Mind:
    """The network copied into the simulator, for fast self-play."""
    def __init__(self, st, weights, hid, k):
        w = np.ascontiguousarray(weights, np.float32); self.S, self.seed = st, int(np.random.randint(1 << 30)); self.h = L.mind_new(ptr(w), st.U, st.I, st.G, st.D, hid, k)

    def __del__(self):
        if getattr(self, "h", None): L.mind_free(self.h); self.h = None

    def act(self, e, i):
        i = np.ascontiguousarray(i, np.int32); n = len(i); a, lp, v = np.zeros(n, np.int32), np.zeros(n, np.float32), np.zeros(n, np.float32); self.seed += 1
        L.mind_act(self.h, n, ptr(i), ptr(e.obs), ptr(e.ids), ptr(e.sf), ptr(e.mask), self.seed, ptr(a), ptr(lp), ptr(v)); return a, lp, v

    def goal_values(self, e, i, goals):
        i = np.ascontiguousarray(i, np.int32); o = np.zeros((len(i), goals), np.float32); L.env_goal_values(e.h, self.h, len(i), ptr(i), ptr(o)); return o
