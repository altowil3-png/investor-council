"""A made-up set, so the engine can be tested without any real game data."""
import random

RULES = """ODDS 100 0 0 0 0 100 0 0 0 0 75 25 0 0 0 55 30 15 0 0 45 33 20 2 0 30 40 25 5 0 19 30 40 10 1 15 20 32 30 3 10 17 25 33 15 5 10 20 40 25
COPIES 30 25 18 10 9
XP 2 2 6 10 20 36 60 68 68 999
DMG 0 2 6 7 10 12 17 150
STREAK 0 0 1 1 1 2 3 3
"""


def build(path, seed=0):
    r = random.Random(seed); out = [RULES]
    for t in range(12):
        out.append(f"TRAIT t{t} 0 3 " + " ".join(f"{n} 1 {r.choice([1, 2, 3, 4])} {0.08 * n:.2f} 0 0" for n in (2, 4, 6)))
    for cost, k in zip(range(1, 6), (14, 13, 13, 12, 8)):
        for i in range(k):
            role = (i % 6) if i % 6 != 5 else 1
            tank, rng = role == 0, 1 if role in (0, 1, 2) else 4
            hp, ad = (650 if tank else 500) + 90 * cost, 42 + 6 * cost
            tr = r.sample(range(12), 2)
            fx = {0: f"2 5 0 1 1 {300} {400} {600} {900} 2 1 4 0 1"}.get(role, f"0 {r.choice([0, 3])} {r.choice([0, 1, 3])} 1 1 " + " ".join(f"{(160 + 60 * cost) * m:.0f}" for m in (1, 1.5, 2.3, 4)) + " 2 1 0 0 0.6")
            out.append(f"UNIT u{cost}_{i} {cost} {role} {rng} {hp} {ad} 0.7 {40 if tank else 25} {40 if tank else 25} 0 {70 if tank else 50} 0.25 1.4 0.5 0 {ad} {ad * 1.5} {ad * 2.25} {ad * 3.4} 2 {tr[0]} {tr[1]} 1 {fx} 0")
    comp = [(2, .1), (3, .1), (4, .1), (9, 15), (5, 20), (6, 20), (0, 150), (7, .2)]
    for i, (s, v) in enumerate(comp):
        out.append(f"ITEM c{i} -1 -1 0 0 0 0 0 0 1 {s} {v}")
    for i in range(8):
        for j in range(i, 8):
            out.append(f"ITEM i{i}{j} {i} {j} 0 0 0 0 0 {2 if i in (4, 5, 6) else 1 if i == 1 else 0} 2 {comp[i][0]} {comp[i][1] * 1.5} {comp[j][0]} {comp[j][1] * 1.5}")
    open(path, "w").write("\n".join(out) + "\n")
    return path
