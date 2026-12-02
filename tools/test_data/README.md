# tools/test_data: SYNTHETIC, NOT REAL

Everything in this folder is **fake data** made by `make_synthetic.py` (an ideal
second-order response with added noise). It exists only to check that the
scripts in `tools/` run and produce sensible numbers.

- Never copy these numbers into the README or any results.
- `analyze_step.py` refuses to write stats to the README from a file whose
  header says `SYNTHETIC`, unless you pass `--allow-synthetic`. If you do, run
  `python tools/analyze_step.py --reset` straight afterwards.
- Real measurements go in `data/`.
