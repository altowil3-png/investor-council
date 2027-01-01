These scripts compare the simulator with published Set 19 numbers (tftraits.com champion pages, patch 19.2, read 1 January 2027) and with real comps (op.gg, patch 19.2b).

- `summary.py`: one short table of everything below, for before-and-after checks. Run it after `make` and after building `build/dps`.
- `dps.py`: damage per second against three dummies, two stars, no items. 50 of 65 champions within 20% of the median ratio. Most of the rest are explained by what the calculator leaves out: Smeech's Beats, Jhin from his fourth sequence on, Lucian's second shot, Akali's bonus against tanks.
- `items.py`: what each item adds on its own. Typical difference under 10% of base damage.
- `tanks.py`: raw damage absorbed at 600 per second. 23 of 29 tanks within 20% of the median ratio; the others cast once more or less than in the calculator. Kennen's flat reduction depends on the size of each hit, so this steady stream flatters him.
- `comps.py`, `meta.py`: real comps against each other, and how close the AI's boards come to them.

Build the measuring tool with `g++ -std=c++17 -O2 -march=native -ffast-math -o build/dps tests/dps.cpp`, then

```sh
build/dps data/set19.txt > build/dps.txt
build/dps data/set19.txt raw > build/dps_raw.txt
build/dps data/set19.txt tank > build/tank.txt
build/dps data/set19.txt items > build/dpsi.txt
```

It copies the calculator's conditions: no starting mana, mana locked only while the cast runs, dummies with 20 resistances and 1800 health that never move or die, and abilities that hit as many of them as their shape allows. The scripts read saved copies of the pages, so the path at the top needs changing before running elsewhere.
