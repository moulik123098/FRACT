# FRACT — Week 1: Basic Mutation-Based Fuzzer

## Components
- **`target_program`** (`src/target_main.cpp`, `src/target.hpp`, `src/target.cpp`): Configurable target program that checks whether an input (from `--input`, `--file`, or `stdin`) starts with a specified byte prefix (`--seq`, `--hex`, or `FRACT_TARGET_SEQ`). Exits `1` on match (`SIGABRT` if `--crash` is passed) and `0` otherwise.
- **`Mutator`** (`src/mutator.hpp`, `src/mutator.cpp`): Implements the four byte-level mutation strategies:
  1. **Bit flip** (`flip_bit`)
  2. **Byte replacement** (`replace_byte`)
  3. **Byte insertion** (`insert_byte`)
  4. **Byte deletion** (`delete_byte`)
- **`Fuzzer`** (`src/fuzzer.hpp`, `src/fuzzer.cpp`, `src/fuzzer_main.cpp`): Runs single-target or multi-length scaling experiments across multiple trials and records discovery times, iterations, throughput, and per-strategy counts (with optional CSV export).
- **`week1_tests`** (`tests/week1_tests.cpp`): Unit tests covering prefix matching, all four mutation operators, length bounds, and end-to-end fuzzer discovery.

## Build & Test
```bash
cmake -S Week1 -B Week1/build -DCMAKE_BUILD_TYPE=Release
cmake --build Week1/build -j4
ctest --test-dir Week1/build --output-on-failure
```

## Usage Examples
Run the standalone target program:
```bash
./Week1/build/target_program --seq "FRACT" --input "FRACT_test"
./Week1/build/target_program --hex "deadbeef" --input "nope"
```

Run multiple trials for a specific target sequence:
```bash
./Week1/build/fuzzer --seq "FR" --trials 10 --timeout 5
```

Run the length-scaling experiment and export CSV:
```bash
./Week1/build/fuzzer --experiment --base-seq "FRACT" --lengths 1,2,3,4 --trials 5 --timeout 4 --rng-seed 2026 --csv Week1/experiment_results.csv
```

## Observed Scaling Results (`--rng-seed 2026`, `--trials 5`, `--timeout 4`, `len_bounds=[1,16]`)
| Length | Target | Success | Mean Time (ms) | Median Time (ms) | Mean Iterations | Throughput (exec/s) |
|---:|---|---|---:|---:|---:|---:|
| 1 | `"F"` | 5/5 | 0.085 | 0.082 | 1,916.0 | ~22.6M |
| 2 | `"FR"` | 5/5 | 6.690 | 8.049 | 153,610.8 | ~23.0M |
| 3 | `"FRA"` | 5/5 | 1,764.800 | 2,253.909 | 40,883,875.4 | ~23.2M |
| 4 | `"FRAC"` | 0/5 | Timeout (>4,000 ms) | N/A | >87M / trial | ~21.9M |

### Key Observation
Without coverage or branch-comparison feedback, matching a prefix of length $L$ requires guessing all $L$ bytes simultaneously ($O(256^L)$ search space). Each additional byte increases expected discovery iterations and wall-clock time by roughly two orders of magnitude (~80× from length 1→2, ~266× from length 2→3), motivating coverage-guided fuzzing (Phase 2) and selective symbolic solving (Phase 4).
