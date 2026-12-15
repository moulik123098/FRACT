# FRACT — Week 1 Task 6: Explore AFL++

AFL++ setup and harness for the same 3-bug packet-parsing target used in [Task 5](../task5/README.md).

## How AFL++ Works (vs. libFuzzer)
| Aspect | AFL++ | libFuzzer |
|---|---|---|
| **Architecture** | Out-of-process (`afl-fuzz` orchestrator + forkserver / `__AFL_LOOP` persistent mode) | In-process library linked directly into target (`LLVMFuzzerTestOneInput`) |
| **Instrumentation** | `afl-clang-fast++` / `afl-clang-lto++` inserts edge-coverage tracking into a 64 KB shared-memory hit-count bitmap | `-fsanitize=fuzzer` (SanitizerCoverage `trace-pc-guard` / inline 8-bit counters) |
| **Mutation & Corpus** | Power schedules (`fast`, `explore`, etc.), deterministic/havoc byte/bit/arith/interesting-value mutations, splicing, and on-disk `queue/` + `crashes/` | Coverage-guided in-memory + directory corpus with havoc, dictionary/CMP feedback (`trace-cmp`), and crash minimization |
| **Isolation** | Process-level crash isolation by default; stops or keeps fuzzing after crashes | Stops on the first sanitizer crash unless forked (`-fork=N`) |

## Files
- [packet_parser.hpp](packet_parser.hpp) / [packet_parser.cpp](packet_parser.cpp): Same packet parser (`['P', 'K', type, declared_len, payload...]`) with `-DBUG_MODE=1` (stack overflow), `2` (use-after-free), `3` (heap overflow), `0` (all).
- [afl_harness.cpp](afl_harness.cpp): Uses AFL++ shared-memory persistent mode (`__AFL_LOOP(10000)`) when built with `afl-clang-fast++`, with a file/`stdin` fallback.
- `corpus/`: Same initial seeds (`seed_type1.bin`, `seed_type2.bin`, `seed_type3.bin`) as Task 5.
- [run_experiments.sh](run_experiments.sh): Builds `afl_stack`, `afl_uaf`, and `afl_heap` with `AFL_USE_ASAN=1`, runs multiple `afl-fuzz` trials, records time-to-first-crash, and saves crash files under `crashes/`.

## Build & Run
Install AFL++ (and LLVM for Task 5 comparison) on macOS:
```bash
brew install aflplusplus llvm
chmod +x run_experiments.sh
./run_experiments.sh 5
```

Manual single-bug test:
```bash
AFL_USE_ASAN=1 afl-clang-fast++ -std=c++17 -O1 -g -DBUG_MODE=1 \
  packet_parser.cpp afl_harness.cpp -o /tmp/afl_stack
ASAN_OPTIONS=abort_on_error=1:detect_leaks=0:symbolize=0 \
  afl-fuzz -i corpus -o /tmp/afl_out -- /tmp/afl_stack @@
```
