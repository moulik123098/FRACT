# checksum

- Source: `targets/toy/checksum/target.cpp`
- Bug location: `target(const uint8_t*, size_t)`, `targets/toy/checksum/target.cpp:28`
- Bug type: `heap-buffer-overflow`
- Trigger condition: `data[0]` (`len`) > 12, `size >= 2 + len`, and `data[1]` equals `0x5A ^ sum_i(payload[i] + i)`.
- Expected difficulty: medium-hard
- Why this difficulty: Checksum ties `data[1]` to all `len` payload bytes; random byte mutations break the checksum unless the fuzzer happens to match the 1-byte (1/256) checksum on a >12-byte payload, and multi-byte checksums block fuzzers completely without solver/bypass.
- Minimal crashing input: Discovered 22-byte input `\x13\x13J\x00\x00\x00...` (`len=19`, `checksum=0x13`, `results/baseline_checksum_libfuzzer/trial_5/crash-6b6b79d63b9f0ba031af3fcd26e437bf495b2375`); theoretical minimum is 15 bytes (`len=13`, valid 1-byte checksum, 13-byte payload).
- Notes: Benchmark for checksum barriers in fuzzing and symbolic reasoning.
