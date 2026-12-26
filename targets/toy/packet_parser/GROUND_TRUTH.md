# packet_parser (Week 1)

- Source: `Week1/task5/packet_parser.cpp` (and `Week1/task6/packet_parser.cpp`)
- Bug locations:
  - `BUG_MODE=1`: `handle_type_1`, `Week1/task5/packet_parser.cpp:15`
  - `BUG_MODE=2`: `handle_type_2`, `Week1/task5/packet_parser.cpp:35`
  - `BUG_MODE=3`: `handle_type_3`, `Week1/task5/packet_parser.cpp:52`
- Bug types:
  - `BUG_MODE=1`: `stack-buffer-overflow`
  - `BUG_MODE=2`: `heap-use-after-free`
  - `BUG_MODE=3`: `heap-buffer-overflow`
- Trigger conditions: Packet starts with `"PK"`, `actual_len >= data[3]`, and:
  - `type == 0x01`: payload starts with `"ST"` and `actual_len > 16`
  - `type == 0x02`: payload starts with `"FRE"` (`actual_len >= 3`)
  - `type == 0x03`: payload starts with `"HP"` and `actual_len > 16`
- Expected difficulty: easy
- Why this difficulty: Initial seeds already cover `"PK"` and packet types `1..3`; only 2–3 payload prefix bytes + length mutation are required.
- Minimal crashing input: Discovered 21-byte Bug 1 input `PK\x01\x04ST...` (`results/parser_bug1_libfuzzer/trial_1/crash-4a70b1ef0f7ff7b09b1b64eb3296fbbd2bc77d5a`), plus Bug 1–3 crash artifacts under `Week1/task5/crashes/` and `Week1/task6/crashes/`.
- Notes: Reused from Week 1 Tasks 5 & 6.
