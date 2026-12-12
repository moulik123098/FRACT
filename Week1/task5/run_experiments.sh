#!/usr/bin/env bash
set -euo pipefail

DIR="$(cd "$(dirname "$0")" && pwd)"
TRIALS="${1:-5}"
OUT_DIR="/tmp/fract_task5"
CRASH_DIR="$DIR/crashes"
mkdir -p "$OUT_DIR" "$CRASH_DIR"

# Locate a clang++ that includes libFuzzer (Homebrew LLVM on macOS).
CXX=""
for candidate in \
    "${CXX:-}" \
    "/opt/homebrew/opt/llvm/bin/clang++" \
    "/usr/local/opt/llvm/bin/clang++" \
    "$(command -v clang++ || true)"; do
    if [ -n "$candidate" ] && [ -x "$candidate" ]; then
        if echo 'extern "C" int LLVMFuzzerTestOneInput(const unsigned char*, unsigned long){return 0;}' \
            | "$candidate" -x c++ - -fsanitize=fuzzer -o "$OUT_DIR/probe" >/dev/null 2>&1; then
            CXX="$candidate"
            break
        fi
    fi
done

if [ -z "$CXX" ]; then
    echo "Error: No clang++ with libFuzzer runtime found." >&2
    echo "On macOS, install Homebrew LLVM: brew install llvm" >&2
    exit 1
fi

echo "Using compiler: $CXX"
echo "Trials per bug: $TRIALS"
echo

compile_bug() {
    local name="$1"
    local mode="$2"
    "$CXX" -std=c++17 -O1 -g -fno-omit-frame-pointer \
        -fsanitize=fuzzer,address -DBUG_MODE="$mode" \
        "$DIR/packet_parser.cpp" "$DIR/fuzz_harness.cpp" \
        -o "$OUT_DIR/fuzz_${name}"
}

compile_bug stack 1
compile_bug uaf 2
compile_bug heap 3

for bug in stack uaf heap; do
    echo "=== Bug: $bug ==="
    mkdir -p "$CRASH_DIR/$bug"
    for t in $(seq 1 "$TRIALS"); do
        work_corpus="$OUT_DIR/corpus_${bug}_${t}"
        rm -rf "$work_corpus"
        cp -r "$DIR/corpus" "$work_corpus"

        start_ns=$(python3 -c 'import time; print(time.perf_counter_ns())')
        set +e
        "$OUT_DIR/fuzz_${bug}" "$work_corpus" \
            -seed="$((1000 + t))" \
            -max_total_time=30 \
            -artifact_prefix="$CRASH_DIR/${bug}/trial${t}_" \
            >"$OUT_DIR/${bug}_trial${t}.log" 2>&1
        rc=$?
        set -e
        end_ns=$(python3 -c 'import time; print(time.perf_counter_ns())')
        elapsed_ms=$(python3 -c "print(f'{($end_ns - $start_ns)/1e6:.2f}')")

        if [ "$rc" -ne 0 ]; then
            echo "  Trial $t: CRASHED in ${elapsed_ms} ms (artifact saved under crashes/${bug}/)"
        else
            echo "  Trial $t: NO CRASH within 30s (${elapsed_ms} ms)"
        fi
    done
    echo
done
