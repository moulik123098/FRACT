# FRACT — Week 1 Task 5: Explore libFuzzer

Simple packet-parsing target, libFuzzer harness, seed corpus, and multi-trial runner.

## Files
- [packet_parser.hpp](packet_parser.hpp) / [packet_parser.cpp](packet_parser.cpp): Binary packet parser (`['P','K', type, declared_len, payload...]`) with three independently toggleable bugs (`-DBUG_MODE=1` stack overflow, `2` use-after-free, `3` heap overflow, `0` all).
- [fuzz_harness.cpp](fuzz_harness.cpp): `LLVMFuzzerTestOneInput` entry point.
- `corpus/`: Initial valid seeds (`seed_type1.bin`, `seed_type2.bin`, `seed_type3.bin`).
- [run_experiments.sh](run_experiments.sh): Compiles each bug independently with `-fsanitize=fuzzer,address`, runs multiple trials, prints discovery times, and preserves crashing inputs under `crashes/`.

## Build & Run
On macOS, Apple CommandLineTools `clang++` omits `libclang_rt.fuzzer_osx.a`, so Homebrew LLVM is required for `-fsanitize=fuzzer`:
```bash
brew install llvm
chmod +x run_experiments.sh
./run_experiments.sh 5
```

Or compile and run a single bug manually:
```bash
/opt/homebrew/opt/llvm/bin/clang++ -std=c++17 -O1 -g -fsanitize=fuzzer,address \
  -DBUG_MODE=1 packet_parser.cpp fuzz_harness.cpp -o /tmp/fuzz_stack
/tmp/fuzz_stack corpus/
```
