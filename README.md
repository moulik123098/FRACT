# FRACT

**Fuzzing and Runtime-guided Analysis for Control-flow Targeting**

## Layout
- `Week1/` — Week 1 exploratory tasks (`task2`–`task6`)
- `src/common/` — Shared C++ utilities
- `eval/stats/` — Statistical analysis library (`fract_stats`)
- `eval/runner/` — Evaluation runner (`fract-exp`) and fuzzer adapters (`aflpp`, `libfuzzer`)
- `eval/configs/` — Experiment JSON configurations
- `targets/toy/` — Controlled benchmark targets with `GROUND_TRUTH.md`
- `targets/fuzzer_test_suite/` — Real-world targets
- `tests/` — Unit tests
- `scripts/` — Build glue scripts
- `plots/` — Plotting scripts
- `docs/decisions/` — Design decisions and study notes
- `results/` — Experiment CSVs and logs (git-ignored)

## Build
```bash
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```
