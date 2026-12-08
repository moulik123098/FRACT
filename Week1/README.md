
# FRACT — Week 1

Simple C++17 implementation for Week 1:

- [target.cpp](target.cpp): Standalone target program that checks whether input (`stdin` or CLI arg) begins with a configurable byte sequence (`argv[1]` or `FRACT_SEQ`).
- [fuzzer.cpp](fuzzer.cpp): Mutation-based fuzzer implementing bit flips, byte replacement, byte insertion, and byte deletion, plus multi-trial timing across increasing sequence lengths.

## Build & Run

```bash
clang++ -std=c++17 -O2 target.cpp -o target
clang++ -std=c++17 -O2 fuzzer.cpp -o f<cat Week1/README.md
<<<<<<< HEAD

<<<<<<< HEAD
=======
=======
>>>>>>> afda927 (Task 3)
# FRACT — Week 1

Simple C++17 implementation for Week 1:
- [target.cpp](target.cpp): Standalone target program that checks whether input (`stdin` or CLI arg) begins with a configurable byte sequence (`argv[1]` or `FRACT_SEQ`).
- [fuzzer.cpp](fuzzer.cpp): Mutation-based fuzzer implementing bit flips, byte replacement, byte insertion, and byte deletion, plus multi-trial timing across increasing sequence lengths.

## Build & Run
```bash
clang++ -std=c++17 -O2 target.cpp -o target
clang++ -std=c++17 -O2 fuzzer.cpp -o fuzzer

# Test standalone target
./target FRACT FRACT123

# Run default multi-length experiment ("F", "FR", "FRA", "FRAC", 5 trials each, 3s timeout)
./fuzzer

# Or test a custom sequence / trial count / timeout
./fuzzer "AB" 10 5.0
```

## Observed Trial Results (5 trials each, 3s timeout)
| Target | Length | Success | Mean Time |
|---|---:|---|---:|
| `"F"` | 1 | 5/5 | 0.098 ms |
| `"FR"` | 2 | 5/5 | 10.995 ms |
| `"FRA"` | 3 | 5/5 | 1,917.880 ms |
| `"FRAC"` | 4 | 0/5 | Timed out (3,000 ms) |
<<<<<<< HEAD
=======
>>>>>>> 82fdf72 (week 1 task 2)
>>>>>>> afda927 (Task 3)
moulikbansal@Mac FRACT % 
<<<<< HEAD

<<<<<<< HEAD
=======
=======
>>>>>>> afda927 (Task 3)
# FRACT — Week 1

Simple C++17 implementation for Week 1:
- [target.cpp](target.cpp): Standalone target program that checks whether input (`stdin` or CLI arg) begins with a configurable byte sequence (`argv[1]` or `FRACT_SEQ`).
- [fuzzer.cpp](fuzzer.cpp): Mutation-based fuzzer implementing bit flips, byte replacement, byte insertion, and byte deletion, plus multi-trial timing across increasing sequence lengths.

## Build & Run
```bash
clang++ -std=c++17 -O2 target.cpp -o target
clang++ -std=c++17 -O2 fuzzer.cpp -o fuzzer

# Test standalone target
./target FRACT FRACT123

# Run default multi-length experiment ("F", "FR", "FRA", "FRAC", 5 trials each, 3s timeout)
./fuzzer

# Or test a custom sequence / trial count / timeout
./fuzzer "AB" 10 5.0
```

## Observed Trial Results (5 trials each, 3s timeout)
| Target | Length | Success | Mean Time |
|---|---:|---|---:|
| `"F"` | 1 | 5/5 | 0.098 ms |
| `"FR"` | 2 | 5/5 | 10.995 ms |
| `"FRA"` | 3 | 5/5 | 1,917.880 ms |
| `"FRAC"` | 4 | 0/5 | Timed out (3,000 ms) |
<<<<<<< HEAD
=======
>>>>>>> 82fdf72 (week 1 task 2)
>>>>>>> afda927 (Task 3)
