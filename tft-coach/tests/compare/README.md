These scripts compare the simulator with published Set 19 numbers (tftraits.com champion pages, patch 19.2, read 1 January 2027).

- `dps.py`: damage per second against three dummies, two stars, no items. 48 of 65 champions within 20% of the median ratio.
- `items.py`: what each item adds on its own. Typical difference under 10% of base damage.
- `tanks.py`: raw damage absorbed at 600 per second. 26 of 29 tanks within 20% of the median ratio.

They read saved copies of the pages and the output of `build/dps`, so the paths at the top need changing before running elsewhere.
