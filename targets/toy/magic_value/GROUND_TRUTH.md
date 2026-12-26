# magic_value

- Source: `targets/toy/magic_value/target.cpp`
- Bug location: `target(const uint8_t*, size_t)`, `targets/toy/magic_value/target.cpp:21`
- Bug type: `stack-buffer-overflow`
- Trigger condition: Input length >= 23 bytes, bytes `[0..3]` equal `"FRAC"`, little-endian `uint16_t` length at `[4..5]` satisfies `len > 16` and `size >= 6 + len`.
- Expected difficulty: medium (hard for blind mutation without CmpLog/dict, fast for coverage-guided fuzzers with comparison instrumentation)
- Why this difficulty: Passing the 4-byte `"FRAC"` check requires guessing $2^{32}$ combinations without comparison feedback, though libFuzzer `trace-cmp` / AFL++ CmpLog solves it quickly.
- Minimal crashing input: Discovered 31-byte input `FRAC\x18\x00` + 25 payload bytes (`results/baseline_magic_value_libfuzzer/trial_4/crash-e9f37317bc8a08002a88ff658680707c30d7cf4f`); theoretical minimum is 23 bytes (`"FRAC\x11\x00"` + 17 bytes).
- Notes: Tests multi-byte magic constant barriers motivating CmpLog / Z3.
