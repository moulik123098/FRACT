# callchain

- Source: `targets/toy/callchain/target.cpp`
- Bug location: `trigger_bug(const uint8_t*, size_t)`, `targets/toy/callchain/target.cpp:14`
- Bug type: `heap-use-after-free`
- Trigger condition: `size >= 8`, `data[0] == 'C'`, `data[1] == 'H'`, `data[2] == 'N'`, and `data[3] == 0x7f` across a 5-function call chain (`target -> stage_parse -> stage_validate -> stage_dispatch -> stage_process -> trigger_bug`).
- Expected difficulty: easy-medium
- Why this difficulty: Four guarded single-byte conditions across 5 call frames give clear edge-coverage feedback, while forcing call-graph distance tracking in later phases.
- Minimal crashing input: Discovered exact 8-byte minimal input `CHN\x7ftest` (`results/baseline_callchain_libfuzzer/trial_3/crash-af61ade4bbc4dfe5779a72ed9d443699f3d126f4`).
- Notes: Benchmark for interprocedural CFG/call-graph target distance.
