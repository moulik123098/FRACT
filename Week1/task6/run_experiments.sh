#!/usr/bin/env bash
set -euo pipefail

DIR="$(cd "$(dirname "$0")" && pwd)"
TRIALS="${1:-5}"
TIMEOUT_SEC=30
OUT_DIR="/tmp/fract_task6"
CRASH_DIR="$DIR/crashes"
mkdir -p "$OUT_DIR" "$CRASH_DIR"

# Locate AFL++ compiler and afl-fuzz.
AFL_CXX=""
for candidate in \
    "${AFL_CXX:-}" \
    "$(command -v afl-clang-fast++ || true)" \
    "$(command -v afl-clang-lto++ || true)" \
    "$(command -v afl-c++ || true)" \
    "/opt/homebrew/opt/aflplusplus/bin/afl-clang-fast++" \
    "/opt/homebrew/bin/afl-clang-fast++" \
    "/usr/local/bin/afl-clang-fast++"; do
    if [ -n "$candidate" ] && [ -x "$candidate" ]; then
        AFL_CXX="$candidate"
        break
    fi
done

AFL_FUZZ="$(command -v afl-fuzz || true)"
if [ -z "$AFL_FUZZ" ] && [ -x "/opt/homebrew/bin/afl-fuzz" ]; then
    AFL_FUZZ="/opt/homebrew/bin/afl-fuzz"
fi

if [ -z "$AFL_CXX" ] || [ -z "$AFL_FUZZ" ]; then
    echo "Error: AFL++ (afl-clang-fast++ / afl-fuzz) not found." >&2
    echo "On macOS, install via Homebrew: brew install aflplusplus" >&2
    exit 1
fi

echo "Using AFL++ compiler: $AFL_CXX"
echo "Using afl-fuzz:       $AFL_FUZZ"
echo "Trials per bug:       $TRIALS"
echo

export AFL_USE_ASAN=1
export AFL_I_DONT_CARE_ABOUT_MISSING_CRASHES=1
export AFL_SKIP_CPUFREQ=1
export ASAN_OPTIONS="abort_on_error=1:detect_leaks=0:symbolize=0"

compile_bug() {
    local name="$1"
    local mode="$2"
    "$AFL_CXX" -std=c++17 -O1 -g -fno-omit-frame-pointer \
        -DBUG_MODE="$mode" \
        "$DIR/packet_parser.cpp" "$DIR/afl_harness.cpp" \
        -o "$OUT_DIR/afl_${name}"
}

compile_bug stack 1
compile_bug uaf 2
compile_bug heap 3

for bug in stack uaf heap; do
    echo "=== Bug: $bug ==="
    mkdir -p "$CRASH_DIR/$bug"
    for t in $(seq 1 "$TRIALS"); do
        run_out="$OUT_DIR/out_${bug}_${t}"
        rm -rf "$run_out"

        start_ns=$(python3 -c 'import time; print(time.perf_counter_ns())')
        "$AFL_FUZZ" -i "$DIR/corpus" -o "$run_out" -s "$((1000 + t))" -V "$TIMEOUT_SEC" \
            -- "$OUT_DIR/afl_${bug}" @@ >"$OUT_DIR/${bug}_trial${t}.log" 2>&1 &
        fuzz_pid=$!

        found_crash=""
        while kill -0 "$fuzz_pid" 2>/dev/null; do
            crash_file="$(find "$run_out/default/crashes" -maxdepth 1 -name 'id:*' 2>/dev/null | head -n 1 || true)"
            if [ -n "$crash_file" ]; then
                found_crash="$crash_file"
                kill "$fuzz_pid" 2>/dev/null || true
                wait "$fuzz_pid" 2>/dev/null || true
                break
            fi
            sleep 0.05
        done
        wait "$fuzz_pid" 2>/dev/null || true

        end_ns=$(python3 -c 'import time; print(time.perf_counter_ns())')
        elapsed_ms=$(python3 -c "print(f'{($end_ns - $start_ns)/1e6:.2f}')")

        if [ -z "$found_crash" ]; then
            found_crash="$(find "$run_out/default/crashes" -maxdepth 1 -name 'id:*' 2>/dev/null | head -n 1 || true)"
        fi

        if [ -n "$found_crash" ]; then
            cp "$found_crash" "$CRASH_DIR/${bug}/trial${t}_crash"
            echo "  Trial $t: CRASHED in ${elapsed_ms} ms (saved crashes/${bug}/trial${t}_crash)"
        else
            echo "  Trial $t: NO CRASH within ${TIMEOUT_SEC}s (${elapsed_ms} ms)"
        fi
    done
    echo
done
