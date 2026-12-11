# FRACT — Week 1 Task 4: AddressSanitizer & UBSan Experiments

Small C++17 programs demonstrating memory-safety bugs with AddressSanitizer (`-fsanitize=address`) and undefined behavior with UndefinedBehaviorSanitizer (`-fsanitize=undefined`).

## Build & Run
```bash
# ASan examples (01..06)
clang++ -std=c++17 -O1 -g -fno-omit-frame-pointer -fsanitize=address 01_heap_overflow.cpp -o /tmp/01_heap_overflow
/tmp/01_heap_overflow

# UBSan example (07)
clang++ -std=c++17 -O1 -g -fno-omit-frame-pointer -fsanitize=undefined 07_ubsan_demo.cpp -o /tmp/07_ubsan_demo
/tmp/07_ubsan_demo
```

## Observed Results

| File | Bug | Sanitizer Output | Key Diagnostic Info |
|---|---|---|---|
| [01_heap_overflow.cpp](01_heap_overflow.cpp) | Heap buffer overflow | `heap-buffer-overflow` (exit 134) | `WRITE of size 4`, `0 bytes after 16-byte region`, write stack + `allocated by` stack, shadow `fa` (heap redzone) |
| [02_stack_overflow.cpp](02_stack_overflow.cpp) | Stack buffer overflow | `stack-buffer-overflow` (exit 134) | Frame offset `[32, 48) 'arr'`, access at offset `48`, shadow `f3` (stack right redzone) |
| [03_global_overflow.cpp](03_global_overflow.cpp) | Global buffer overflow | `global-buffer-overflow` (exit 134) | `0 bytes after global variable 'g_arr'` of size 16, shadow `f9` (global redzone) |
| [04_use_after_free.cpp](04_use_after_free.cpp) | Use-after-free | `heap-use-after-free` (exit 134) | `READ of size 4`, access stack + `freed by` stack + `previously allocated by` stack, shadow `fd` (freed heap) |
| [05_double_free.cpp](05_double_free.cpp) | Double-free | `attempting double-free` (exit 134) | Second `free` stack + first `freed by` stack + `previously allocated by` stack |
| [06_struct_intra_overflow.cpp](06_struct_intra_overflow.cpp) | Intra-struct overflow | **Not detected** (exit 0) | Prints `is_admin = 1`: ASan places redzones around whole allocations/objects, not between adjacent struct members (`name` -> `is_admin`) |
| [07_ubsan_demo.cpp](07_ubsan_demo.cpp) | Signed overflow & bad shift | `UndefinedBehaviorSanitizer` | Reports exact source file/line/column for `2147483647 + 1` signed overflow and `1 << 35` invalid shift |

## Key Takeaways
- **How ASan works:** Instruments loads/stores and surrounds heap (`fa`), stack (`f1`/`f2`/`f3`), and global (`f9`) objects with poisoned redzones tracked in shadow memory (1 shadow byte per 8 application bytes), plus quarantines freed heap blocks (`fd`) to catch UAF and double-free with full allocation/deallocation call stacks.
- **ASan limitation (intra-struct overflow):** Because C/C++ struct layout requires members to be contiguous, ASan does not insert redzones between fields of the same struct, so `memcpy` overflowing `User::name` into `User::is_admin` goes undetected.
- **UBSan's purpose:** Detects language-level undefined behavior (signed integer overflow, invalid bit shifts, division by zero, misaligned/null pointers, etc.) via compile-time checks at the operation itself, complementing ASan's memory-safety checks.
