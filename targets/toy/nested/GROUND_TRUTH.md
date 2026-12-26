# nested

- Source: `targets/toy/nested/target.cpp`
- Bug location: `target(const uint8_t*, size_t)`, `targets/toy/nested/target.cpp:27`
- Bug type: `stack-buffer-overflow`
- Trigger condition: `size >= 15` and `data[0..5]` equals `{'F', 'U', 'Z', 'Z', '!', 0x42}`, overflowing the 8-byte `buf` with `size - 6 > 8` bytes.
- Expected difficulty: easy (for coverage-guided fuzzers) / hard (for blind fuzzing)
- Why this difficulty: Six sequential branches give coverage feedback one guard per byte, making edge-guided fuzzing solve it linearly while blind mutation stalls exponentially.
- Minimal crashing input: Discovered 16-byte input `FUZZ!BCFFUZZ!BCF` (`results/baseline_nested_libfuzzer/trial_5/crash-0485414be690dc851a4baaadd617a8badb54d70d`); theoretical minimum is 15 bytes (`"FUZZ!\x42"` + 9 bytes).
- Notes: Tests sequential path depth and directed scheduling.
