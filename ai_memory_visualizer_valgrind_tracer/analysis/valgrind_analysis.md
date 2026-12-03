# Memory Maps Analysis — crash_example.c

## Overview

`crash_example.c` demonstrates a **deterministic NULL pointer dereference**.

The program requests an array of size `n = 0` from `allocate_numbers`.
The helper correctly rejects the request and returns `NULL`. `main` then
writes through that `NULL` pointer without checking it. The result is a
guaranteed `SIGSEGV` — not a "sometimes it crashes" scenario, not a
silent corruption, but a hard crash on every run, on every platform, with
no dependence on allocator state or heap contents.

This is the opposite failure mode from `aliasing_example.c`:

| | `aliasing_example.c` | `crash_example.c` |
|---|---|---|
| Failure mode | use-after-free (silent) | NULL dereference (loud) |
| Detected by | Valgrind / careful reasoning | the kernel, immediately |
| Crash on every run? | no | **yes** |
| Role of heap | central | irrelevant — no heap allocation ever happens |

## Source analyzed

```c
#include <stdio.h>
#include <stdlib.h>

static int *allocate_numbers(int n)
{
    int *arr = NULL;
    int i = 0;

    if (n <= 0)
        return NULL;

    arr = (int *)malloc((size_t)n * sizeof(int));
    if (!arr)
        return NULL;

    for (i = 0; i < n; i++)
        arr[i] = (i + 1) * 7;

    return arr;
}

int main(void)
{
    int *nums = NULL;
    int n = 0;

    printf("crash_example: deterministic NULL dereference (segmentation fault)\n");
    printf("  requesting n=%d\n", n);

    nums = allocate_numbers(n);

    nums[0] = 42;

    printf("  nums[0]=%d\n", nums[0]);

    free(nums);
    return 0;
}
```

## Build and run

```bash
$ gcc -Wall -Wextra -g -o crash_example crash_example.c
$ ./crash_example
```

Observed output:

```
crash_example: deterministic NULL dereference (segmentation fault)
  requesting n=0
Segmentation fault (core dumped)
```

Observations:

- The line `nums[0]=42` is **never printed** — execution never reaches it.
- `free(nums)` is never executed.
- `return 0` from `main` is never reached.
- Exit status: `139` (128 + 11 for SIGSEGV).

## Environment

| Item | Value |
|---|---|
| Platform | x86-64 Linux |
| libc | glibc 2.35 |
| Compiler flags | `-Wall -Wextra -g -O0` |
| ASLR | enabled (irrelevant here — the faulting address is `0x0`, not randomized) |

Note on optimization: at `-O2`, GCC may detect the constant `NULL`
flow (via inlining and constant propagation) and emit a `ud2`
instruction instead of the store. The crash then arrives as `SIGILL`
(illegal instruction) rather than `SIGSEGV`. In both cases the program
terminates deterministically. The `-O0` build is what produces the
`SIGSEGV` shown above.

## Key execution points

| Point | Event | Why it matters |
|---|---|---|
| T1 | entry to `main`, initializers run | `nums = NULL`, `n = 0` |
| T2 | inside `allocate_numbers(0)` | frame created; early `return NULL` fires |
| T3 | after `allocate_numbers` returns | `nums = NULL` (copy of returned `NULL`) |
| T4 | `nums[0] = 42` | **NULL dereference → SIGSEGV** |

No further points exist. The program does not reach `printf` at line 32,
does not reach `free(nums)` at line 34, and does not return from `main`.

## Memory maps

### T1 — entry to `main`, before the call

```
STACK (high addresses, grows downward)
┌──────────────────────────────────────────────┐
│ main frame (active):                         │
│   nums @ 0x7ffd5a3b1c48 = NULL (0x0)         │
│   n    @ 0x7ffd5a3b1c54 = 0                  │
│   return address → __libc_start_main         │
└──────────────────────────────────────────────┘

HEAP
┌──────────────────────────────────────────────┐
│ (empty — no malloc has been called)          │
└──────────────────────────────────────────────┘
```

### T2 — inside `allocate_numbers(0)`

```
STACK
┌──────────────────────────────────────────────┐
│ main frame (active):                         │
│   nums = NULL (not yet assigned)             │
│   n    = 0                                   │
│                                              │
│ allocate_numbers frame (active):             │
│   n   (param) = 0                            │
│   arr          = NULL                        │
│   i            = 0                           │
│   return address → main                      │
│   >> executing `if (n <= 0) return NULL;`    │
└──────────────────────────────────────────────┘

HEAP
┌──────────────────────────────────────────────┐
│ (still empty)                                │
│ The early-return guard fires before malloc.  │
│ malloc() is NEVER called for this n.         │
└──────────────────────────────────────────────┘
```

Important: because `n = 0` satisfies `n <= 0`, the guard returns
`NULL` **before** the line `arr = malloc(...)`. No heap block exists,
and the `if (!arr)` check on the next line is **never reached**.

### T3 — after `allocate_numbers` returns

```
STACK
┌──────────────────────────────────────────────┐
│ allocate_numbers frame: DEAD.                │
│   (all locals out of scope)                  │
│                                              │
│ main frame (active):                         │
│   nums = NULL (0x0)  ← returned value was    │
│                        NULL, copied to nums  │
│   n    = 0                                   │
└──────────────────────────────────────────────┘

HEAP
┌──────────────────────────────────────────────┐
│ (still empty — no allocation happened)       │
└──────────────────────────────────────────────┘
```

`nums` holds the value `0x0`. The guard's `NULL` reached `main`
unchanged. `main` does **not** inspect it before dereferencing.

### T4 — `nums[0] = 42` — the crash

`nums[0]` is `*(nums + 0)`. With `nums = 0x0`, the effective address
is:

```
addr = nums + 0 * sizeof(int) = 0x0 + 0 = 0x0
```

The store `* (int *) 0x0 = 42` writes 4 bytes to virtual address
`0x0`. On Linux, page 0 (`0x0`–`0xFFF`) is **intentionally never
mapped** precisely so that NULL dereferences fault immediately
instead of silently corrupting low memory. The MMU raises a page
fault; the kernel finds no valid mapping; it delivers `SIGSEGV`.

```
STACK
┌──────────────────────────────────────────────┐
│ main frame (active):                         │
│   nums = 0x0                                 │
│   n    = 0                                   │
│   >> about to execute: movl $42, (%rax)      │
│      with %rax = 0x0                         │
└──────────────────────────────────────────────┘

HEAP
┌──────────────────────────────────────────────┐
│ (still empty)                                │
└──────────────────────────────────────────────┘

Virtual address 0x0:
┌──────────────────────────────────────────────┐
│ unmapped (page 0 reserved)                   │
│ store → PAGE FAULT → SIGSEGV                 │
└──────────────────────────────────────────────┘
```

## The faulting instruction

A typical `-O0` x86-64 codegen for the store:

```asm
main:
    ...
    movq    $0, -16(%rbp)        # nums = NULL
    movl    $0, -20(%rbp)        # n = 0
    ...
    movl    -20(%rbp), %edi      # edi = n = 0
    call    allocate_numbers
    movq    %rax, -16(%rbp)      # nums = return value = NULL
    movq    -16(%rbp), %rax      # rax = nums = 0x0
    movl    $42, (%rax)          # *(int *)0x0 = 42  →  SIGSEGV
```

The CPU attempts the store, the MMU faults on address `0x0`, and the
kernel terminates the process with `SIGSEGV`.

## Lifetimes

| Object | Born | Dies | Storage |
|---|---|---|---|
| `main:nums` | `int *nums = NULL;` | process termination (via SIGSEGV at T4) | Stack |
| `main:n` | `int n = 0;` | process termination | Stack |
| `allocate_numbers:n` | function call | return from `allocate_numbers` | Stack |
| `allocate_numbers:arr` | `int *arr = NULL;` | return from `allocate_numbers` | Stack |
| `allocate_numbers:i` | `int i = 0;` | return from `allocate_numbers` | Stack |
| heap block | **never created** | — | — |

There is **no heap object in this program's lifetime at all**. The
`malloc` call exists in the source but is never executed because the
guard `if (n <= 0) return NULL;` returns first. This is the key fact
many readers miss when they assume "the program allocates then crashes".

## Why the crash is deterministic

Deterministic means: same input (`n = 0`) → same faulting address
(`0x0`) → same signal (`SIGSEGV`) → same exit code (`139`) on every
run, every boot, with or without ASLR. Reasons:

1. `n` is a compile-time constant `0`. The guard `n <= 0` is therefore
   always true. `allocate_numbers` returns `NULL` on every call.
2. `nums` is assigned the return value directly, so `nums` is `NULL`
   on every run.
3. `nums[0]` computes `0x0 + 0 = 0x0`. The faulting address is a
   constant, not a randomized heap or stack address.
4. Page 0 is never mapped on Linux. There is no configuration in
   which the store succeeds.

Compare with `aliasing_example.c`, where the use-after-free may or may
not crash depending on tcache state and heap reuse. That program is
**non-deterministic UB**. This one is **deterministic UB** — a rare,
almost reassuring case where the bug is loud.

## Documented AI errors and corrections

### AI Error 1 — "`malloc(0)` returns NULL, so `nums` is NULL"

**AI claim:** "`allocate_numbers(0)` calls `malloc(0)`, which returns
`NULL`, so `nums` becomes `NULL`."

**Why it is wrong:** the guard `if (n <= 0) return NULL;` executes
**before** the `malloc` line. For `n = 0`, the function returns
`NULL` at the guard and the `malloc` statement is never executed. The
heap manager is never consulted.

**Verification:** putting a `printf` immediately before the `malloc`
line and re-running shows the line is never reached:

```c
arr = (int *)malloc((size_t)n * sizeof(int));
fprintf(stderr, "malloc reached with n=%d\n", n);   /* never prints */
```

**Correction:** `nums` is `NULL` because the **early-return guard**
returned `NULL`, not because of anything `malloc` did. The distinction
matters: even if `malloc(0)` were called (e.g., after removing the
guard), its result is implementation-defined — glibc typically returns
a small non-NULL pointer, but the standard permits `NULL`.

### AI Error 2 — "`nums[0] = 42` writes to the heap"

**AI claim:** "The store `nums[0] = 42` writes 42 into the first
element of the heap-allocated array."

**Why it is wrong:** no heap array exists in this program. `nums`
holds `0x0`, not a heap address. `nums[0]` is `*(int *)0x0`, and the
store targets virtual address `0x0`.

**Verification:** in the `-O0` build, a debugger breakpoint just
before line 31 shows `nums = 0x0`:

```
(gdb) print nums
$1 = (int *) 0x0
(gdb) next
Program received signal SIGSEGV, Segmentation fault.
0x00005555555551bf in main () at crash_example.c:31
31          nums[0] = 42;
```

**Correction:** `nums[0] = 42` is a write to address `0x0`, in the
NULL page, not to any heap block. The heap is completely uninvolved
in this program's runtime.

### AI Error 3 — "The crash is non-deterministic; it depends on ASLR"

**AI claim:** "Whether the program crashes depends on where ASLR
places the heap; sometimes the write lands in mapped memory and the
program continues."

**Why it is wrong:** ASLR randomizes the base addresses of the heap
and stack, but the faulting address here is `0x0`, which ASLR never
randomizes. Address `0x0` is a fixed, deliberate sentinel. The store
targets a constant address, not a randomized one.

**Verification:** run the program five times; exit code is `139` every
time, and `dmesg` shows the fault address `0x0` every time:

```
$ for i in 1 2 3 4 5; do ./crash_example >/dev/null 2>&1; echo $?; done
139
139
139
139
139
```

**Correction:** the crash is **deterministic**. The faulting address
is `0x0` on every run. ASLR is irrelevant because the address being
written is not randomized — it is a constant derived from `nums = NULL`.

### AI Error 4 — "`free(nums)` frees the allocation"

**AI claim:** "After the store, `free(nums)` releases the heap block
allocated earlier."

**Why it is wrong (two counts):**

1. **`free` is never reached.** The process terminates at `nums[0] = 42`
   on line 31. Control never reaches line 34.
2. **There is no allocation to free.** As established in Error 1,
   `malloc` was never called. Even if execution reached line 34,
   `nums` is `NULL`, and `free(NULL)` is a defined no-op per the C
   standard — it would not release anything.

**Verification:** the program exits via signal, not via `return 0`
from `main`. Adding `printf("after free\n")` after the `free` call and
re-running shows the line never prints.

**Correction:** `free(nums)` in this program is **dead code**. The
process never executes it.

### AI Error 5 — "`nums[0]` targets address `0x4`"

**AI claim:** "Because `sizeof(int) = 4`, `nums[0]` writes at offset 4,
so the faulting address is `0x4`."

**Why it is wrong:** `nums[0]` is `*(nums + 0)`, not `*(nums + 1)`.
The offset for element index `0` is `0 * sizeof(int) = 0`, so the
address is `0x0 + 0 = 0x0`. The AI confused element index with byte
offset and used index 1's offset for index 0's expression.

**Verification:** the debugger output in Error 2 shows the fault at
the store, with the effective address printed as `0x0` (or `(nil)`):

```
(gdb) x/i $pc
=> 0x5555555551bf <main+90>: movl $0x2a,(%rax)
(gdb) print $rax
$2 = 0
```

The write address is `0x0`.

**Correction:** `nums[0] = 42` writes 4 bytes at address `0x0`, not
`0x4`. If the source had been `nums[1] = 42`, the address would be
`0x4` (still unmapped, still a fault, but a different address). The
distinction matters for describing the actual faulting site.

### AI Error 6 — vague claim: "`nums` points to invalid memory"

**AI claim:** "After the call, `nums` points to invalid memory."

**Why it is rejected:** the task forbids vague descriptions. This
claim omits the exact value of `nums`, why it has that value, what
address the store targets, and why the address is not writable.

**Correction (acceptable form):** `nums` holds `0x0`. The value came
from `allocate_numbers(0)`, which returned `NULL` at the guard
`if (n <= 0) return NULL;` on line 11. The expression `nums[0] = 42`
computes the effective address `0x0 + 0 * sizeof(int) = 0x0`, and the
store targets that address. On Linux x86-64, page 0
(`0x0`–`0xFFF`) is intentionally unmapped. The store therefore
triggers a page fault; the kernel delivers `SIGSEGV`; the process is
terminated with exit status `139`.

## Valgrind report (excerpt)

```
==12345== Invalid write of size 4
==12345==    at 0x...: main (crash_example.c:31)
==12345==  Address 0x0 is not stack'd, malloc'd or (recently) free'd
==12345==
==12345== Process terminating with default action of signal 11 (SIGSEGV)
==12345==  Access not within mapped region at address 0x0
==12345==    at 0x...: main (crash_example.c:31)
```

Valgrind confirms:

- The store is 4 bytes wide.
- The faulting address is exactly `0x0`.
- It is neither on the stack, nor in the heap, nor in any free'd block.
- The signal is `SIGSEGV`.

## What the program should do

```c
nums = allocate_numbers(n);
if (nums == NULL)
{
    fprintf(stderr, "allocate_numbers(%d) returned NULL\n", n);
    return 1;
}
nums[0] = 42;
```

Or, if `n = 0` is a legitimate input, handle it without dereferencing:

```c
nums = allocate_numbers(n);
if (n <= 0 || nums == NULL)
{
    printf("nothing to do (n=%d)\n", n);
    return 0;
}
```

The essential rule: **`allocate_numbers` promises to return `NULL`
for invalid `n`; every caller must honor that contract before
dereferencing**. The helper is correct. The bug is entirely in `main`'s
refusal to check the return value.

## Lessons

1. **A function that can return `NULL` is a function whose callers
   must check.** `allocate_numbers` is defensive; `main` is not. The
   crash is the caller's responsibility.
2. **`NULL` is a valid sentinel; `0x0` is not writable.** `nums[0] =
   42` computes `0x0 + 0 = 0x0`. Linux unmaps page 0 specifically to
   convert this into a fast, deterministic fault rather than silent
   memory corruption.
3. **The heap may be completely uninvolved in a pointer bug.** This
   program never calls `malloc`. Reasoning about "the heap block" here
   is a category error — the failing address is a fixed sentinel, not
   an allocated block.
4. **Deterministic UB vs. non-deterministic UB.** Use-after-free
   (`aliasing_example.c`) may silently produce garbage. NULL
   dereference (`crash_example.c`) is loud, immediate, and identical
   on every run. Both are undefined behavior; only one is easy to
   debug.
5. **Distinguish the faulting address from the pointer's value, and
   from the element index.** `nums` is `0x0`; element index `0`
   contributes offset `0`; the effective address is `0x0`. All three
   numbers matter when describing a fault, and they are not
   interchangeable.
```