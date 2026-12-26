#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
OUT="$ROOT/build/targets"
mkdir -p "$OUT"

CXX="${CXX:-clang++}"
COMMON="$ROOT/targets/toy/common"

# Detect libFuzzer-capable clang++
LIBFUZZER_CXX=""
for cand in "$CXX" "/opt/homebrew/opt/llvm/bin/clang++" "/usr/local/opt/llvm/bin/clang++"; do
    if command -v "$cand" >/dev/null 2>&1; then
        if echo 'extern "C" int LLVMFuzzerTestOneInput(const unsigned char*, unsigned long){return 0;}' \
            | "$cand" -x c++ - -fsanitize=fuzzer -o "$OUT/.probe_lf" >/dev/null 2>&1; then
            LIBFUZZER_CXX="$cand"
            rm -f "$OUT/.probe_lf"
            break
        fi
    fi
done

# Detect AFL++ compiler
AFL_CXX=""
for cand in afl-clang-fast++ afl-clang-lto++ afl-c++ /opt/homebrew/opt/aflplusplus/bin/afl-clang-fast++; do
    if command -v "$cand" >/dev/null 2>&1; then
        AFL_CXX="$cand"
        break
    fi
done

echo "Building toy targets into $OUT"
for name in magic_value checksum nested callchain; do
    SRC="$ROOT/targets/toy/$name/target.cpp"

    # Standalone ASan binary (always built for verification)
    "$CXX" -std=c++17 -O1 -g -fno-omit-frame-pointer -Wall -Wextra -fsanitize=address \
        "$SRC" "$COMMON/harness_afl.cpp" -o "$OUT/${name}_asan"

    if [ -n "$LIBFUZZER_CXX" ]; then
        "$LIBFUZZER_CXX" -std=c++17 -O1 -g -fno-omit-frame-pointer -fsanitize=fuzzer,address \
            "$SRC" "$COMMON/harness_libfuzzer.cpp" -o "$OUT/${name}_libfuzzer"
    fi

    if [ -n "$AFL_CXX" ]; then
        AFL_USE_ASAN=1 "$AFL_CXX" -std=c++17 -O1 -g -fno-omit-frame-pointer \
            "$SRC" "$COMMON/harness_afl.cpp" -o "$OUT/${name}_afl"
    fi
done

# Week 1 packet parser (3 switchable bug modes)
for mode in 1 2 3; do
    "$CXX" -std=c++17 -O1 -g -fno-omit-frame-pointer -Wall -Wextra -fsanitize=address \
        -DBUG_MODE="$mode" \
        "$ROOT/Week1/task6/packet_parser.cpp" "$ROOT/Week1/task6/afl_harness.cpp" \
        -o "$OUT/packet_parser_bug${mode}_asan"

    if [ -n "$LIBFUZZER_CXX" ]; then
        "$LIBFUZZER_CXX" -std=c++17 -O1 -g -fno-omit-frame-pointer -fsanitize=fuzzer,address \
            -DBUG_MODE="$mode" \
            "$ROOT/Week1/task5/packet_parser.cpp" "$ROOT/Week1/task5/fuzz_harness.cpp" \
            -o "$OUT/packet_parser_bug${mode}_libfuzzer"
    fi

    if [ -n "$AFL_CXX" ]; then
        AFL_USE_ASAN=1 "$AFL_CXX" -std=c++17 -O1 -g -fno-omit-frame-pointer \
            -DBUG_MODE="$mode" \
            "$ROOT/Week1/task6/packet_parser.cpp" "$ROOT/Week1/task6/afl_harness.cpp" \
            -o "$OUT/packet_parser_bug${mode}_afl"
    fi
done

echo "Done. Standalone ASan builds: OK"
[ -n "$LIBFUZZER_CXX" ] && echo "libFuzzer builds: OK ($LIBFUZZER_CXX)" || echo "libFuzzer builds: skipped (runtime not installed)"
[ -n "$AFL_CXX" ] && echo "AFL++ builds: OK ($AFL_CXX)" || echo "AFL++ builds: skipped (afl++ not installed)"
