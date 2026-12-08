# FRACT — Week 1 Task 3

Simple C++17 comparison of a basic mutation fuzzer vs. a SanitizerCoverage-guided fuzzer on sequential conditional checks.

## Files
- [target.hpp](target.hpp) / [target.cpp](target.cpp): Target checking `num_conditions` sequential byte conditions (`SEQ_CHECK`), compiled with `-fsanitize-coverage=trace-pc-guard`.
- [fuzzer.cpp](fuzzer.cpp): Implements SanitizerCoverage hooks, corpus maintenance, the 4 mutation strategies, and side-by-side trials for `basic` vs. `coverage_guided`.

## Build & Run
```bash
clang++ -std=c++17 -O2 -fsanitize-coverage=trace-pc-guard -c target.cpp -o /tmp/t3_target.o
clang++ -std=c++17 -O2 -c fuzzer.cpp -o /tmp/t3_fuzzer.o
clang++ -std=c++17 -O2 /tmp/t3_target.o /tmp/t3_fuzzer.o -o /tmp/t3_fuzzer
/tmp/t3_fuzzer
```

## Observed Output (5 trials each, 2.5s timeout, 99 guards)
```text
Conditions  Mode              Success   MeanTime(ms)  MeanIters     AvgMaxDepth
------------------------------------------------------------------------------
1           basic             5/5       0.037         546.8         1.00
1           coverage_guided   5/5       0.262         3561.8        1.00
2           basic             5/5       5.243         75574.6       2.00
2           coverage_guided   5/5       0.594         9192.0        2.00
3           basic             3/5       1528.283      44949822.3    2.60
3           coverage_guided   5/5       1.302         25576.4       3.00
4           basic             0/5       TIMEOUT       -             2.60
4           coverage_guided   5/5       1.506         29226.6       4.00
5           basic             0/5       TIMEOUT       -             2.60
5           coverage_guided   5/5       3.891         67201.0       5.00
6           basic             0/5       TIMEOUT       -             2.40
6           coverage_guided   5/5       5.989         109827.6      6.00
8           basic             0/5       TIMEOUT       -             3.00
8           coverage_guided   5/5       18.237        176110.0      8.00
```
