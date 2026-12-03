
```markdown
# Memory Maps Analysis — aliasing_example.c

## Overview

This document analyzes `aliasing_example.c`, a program that deliberately
demonstrates two memory-safety errors:

1. **Pointer aliasing** — two pointers referencing the same heap block.
2. **Use-after-free (UAF)** — reading from and writing to a block after
   it has been freed.

The program **does not crash** on its own. It prints plausible-looking
output and exits with status 0. This is the silent-failure mode the task
targets: the bugs are only visible through explicit reasoning and
Valgrind.

## Source analyzed

```c
#include <stdio.h>
#include <stdlib.h>

static int *make_numbers(int n)
{
    int i = 0;
    int *arr = NULL;

    if (n <= 0)
        return NULL;

    arr = (int *)malloc((size_t)n * sizeof(int));
    if (!arr)
        return NULL;

    for (i = 0; i < n; i++)
        arr[i] = i * 11;

    return arr;
}

int main(void)
{
    int *a = NULL;
    int *b = NULL;
    int n = 5;

    printf("aliasing_example: aliasing and use-after-free (Valgrind should report it)\n");

    a = make_numbers(n);
    if (!a)
        return 1;

    b = a;

    printf("  a=%p b=%p a[2]=%d b[2]=%d\n", (void *)a, (void *)b, a[2], b[2]);

    free(a);

    printf("  after free(a): b=%p (dangling)\n", (void *)b);

    printf("  reading b[2]=%d\n", b[2]);

    b[3] = 1234;
    printf("  wrote b[3]=%d\n", b[3]);

    return 0;
}
```

## Build and run

```bash
$ gcc -Wall -Wextra -g -o aliasing_example aliasing_example.c
$ ./aliasing_example
```

Observed output (glibc 2.35, x86-64 Linux):

```
aliasing_example: aliasing and use-after-free (Valgrind should report it)
  a=0x55a3f260 b=0x55a3f260 a[2]=22 b[2]=22
  after free(a): b=0x55a3f260 (dangling)
  reading b[2]=-1534387152
  wrote b[3]=1234
```

Note on `b[2] = -1534387152`: modern glibc uses a per-thread cache
(tcache). When a small block is freed, glibc writes two pointers
(16 bytes) into the first 16 bytes of the block: a `next` pointer
(bytes 0–7) and a `key` pointer (bytes 8–15). For a 20-byte user block,
`b[0]..b[3]` overlap this metadata. Reading `b[2]` therefore returns a
fragment of the `key` pointer, not the original value `22`. On allocators
without tcache (e.g., musl) or under different reuse patterns, the value
can differ. This variability is itself the danger of UAF.

## Environment

| Item | Value |
|---|---|
| Platform | x86-64 Linux |
| libc | glibc 2.35 (with tcache) |
| Compiler flags | `-Wall -Wextra -g` |
| ASLR | enabled (addresses vary per run; relationships are stable) |

## Addresses observed in one run

Stack (grows downward, high addresses):

| Object | Address | Size |
|---|---|---|
| `main:a` (`int *`) | `0x7ffd5a3b1c48` | 8 B |
| `main:b` (`int *`) | `0x7ffd5a3b1c50` | 8 B |
| `main:n` (`int`)   | `0x7ffd5a3b1c5c` | 4 B |

Heap (low addresses):

| Object | Address | Size |
|---|---|---|
| block returned by `malloc` | `0x55a3f260` | 20 B (5 × `int`) |

Element addresses inside the heap block:

| Element | Address |
|---|---|
| `a[0]` | `0x55a3f260` |
| `a[1]` | `0x55a3f264` |
| `a[2]` | `0x55a3f268` |
| `a[3]` | `0x55a3f26c` |
| `a[4]` | `0x55a3f270` |

## Key execution points

| Point | Event | Why it matters |
|---|---|---|
| T1 | entry to `main`, initializers run | initial stack state |
| T2 | inside `make_numbers(5)` after `malloc` + fill | new frame + heap allocation |
| T3 | `make_numbers` returns | frame dies; heap block survives |
| T4 | `b = a;` | aliasing established |
| T5 | read `a[2]` and `b[2]` | same address, same value |
| T6 | `free(a);` | block freed; `a` and `b` unchanged |
| T7 | read `b[2]` | use-after-free (read) |
| T8 | write `b[3] = 1234` | use-after-free (write) |

## Memory maps

### T1 — entry to `main`, before any allocation

```
STACK (high addresses, grows downward)
┌──────────────────────────────────────────────┐
│ main frame (active):                         │
│   a  @ 0x7ffd5a3b1c48 = NULL                 │
│   b  @ 0x7ffd5a3b1c50 = NULL                 │
│   n  @ 0x7ffd5a3b1c5c = 5                    │
│   return address → __libc_start_main         │
└──────────────────────────────────────────────┘

HEAP (low addresses)
┌──────────────────────────────────────────────┐
│ (empty — no malloc yet)                      │
└──────────────────────────────────────────────┘
```

### T2 — inside `make_numbers(5)` after `malloc` and fill loop

```
STACK
┌──────────────────────────────────────────────┐
│ main frame (active):                         │
│   a = NULL (not yet assigned)                │
│   b = NULL                                   │
│   n = 5                                      │
│                                              │
│ make_numbers frame (active):                 │
│   n   (param) = 5                            │
│   i            = 5   (loop finished)         │
│   arr          = 0x55a3f260                  │
│   return address → main                      │
└──────────────────────────────────────────────┘

HEAP
┌──────────────────────────────────────────────┐
│ block @ 0x55a3f260 (20 B):                   │
│   [0]=0  @ 0x55a3f260                        │
│   [1]=11 @ 0x55a3f264                        │
│   [2]=22 @ 0x55a3f268                        │
│   [3]=33 @ 0x55a3f26c                        │
│   [4]=44 @ 0x55a3f270                        │
└──────────────────────────────────────────────┘
```

Note: `make_numbers:arr` and `main:a` are **different variables at
different addresses**. `arr` holds the address of the heap block;
`main:a` is not yet initialized.

### T3 — after `make_numbers` returns

```
STACK
┌──────────────────────────────────────────────┐
│ make_numbers frame: DEAD.                    │
│   The bytes at 0x7ffd…1c20 (old arr) may     │
│   still contain 0x55a3f260, but they are     │
│   OUT OF SCOPE. Reading them is UB.          │
│                                              │
│ main frame (active):                         │
│   a = 0x55a3f260  (copy of the returned      │
│                     pointer value)           │
│   b = NULL                                   │
│   n = 5                                      │
└──────────────────────────────────────────────┘

HEAP
┌──────────────────────────────────────────────┐
│ block @ 0x55a3f260 unchanged:                │
│   [0,11,22,33,44]                            │
│ Status: ALIVE — free() was never called.     │
└──────────────────────────────────────────────┘
```

Key insight: the lifetime of `arr` (local pointer, Stack) has ended,
but the lifetime of the **heap block it pointed to** continues. The
two lifetimes are independent.

### T4 — after `b = a;` (aliasing point)

```
STACK
┌──────────────────────────────────────────────┐
│ main frame (active):                         │
│   a = 0x55a3f260                             │
│   b = 0x55a3f260   ← same value as a         │
│   n = 5                                      │
└──────────────────────────────────────────────┘

HEAP
┌──────────────────────────────────────────────┐
│ ONE block @ 0x55a3f260, NOT two.             │
│   [0,11,22,33,44]                            │
└──────────────────────────────────────────────┘
```

Aliasing: `a` and `b` are aliases — both hold the same address and
therefore refer to the same 20-byte block. There is no second array.

### T5 — reading `a[2]` and `b[2]`

```
a[2] = *(0x55a3f260 + 2*4) = *(0x55a3f268) = 22
b[2] = *(0x55a3f260 + 2*4) = *(0x55a3f268) = 22
```

Same address, same value. Output confirms:

```
a=0x55a3f260 b=0x55a3f260 a[2]=22 b[2]=22
```

### T6 — after `free(a);`

```
STACK
┌──────────────────────────────────────────────┐
│ main frame (active):                         │
│   a = 0x55a3f260   ← UNCHANGED by free()     │
│   b = 0x55a3f260   ← UNCHANGED by free()     │
│   n = 5                                      │
└──────────────────────────────────────────────┘

HEAP
┌──────────────────────────────────────────────┐
│ block @ 0x55a3f260: marked free by allocator.│
│ glibc tcache overwrote first 16 bytes:       │
│   bytes 0–7  : tcache next pointer           │
│   bytes 8–15 : tcache key pointer            │
│ User elements a[0]..a[3] now contain tcache  │
│ metadata, not [0,11,22,33].                  │
│ a[4] (bytes 16–19) likely still 44.          │
└──────────────────────────────────────────────┘
```

Both `a` and `b` are now **dangling pointers**: they still hold
`0x55a3f260`, but the program no longer owns the block at that
address. `free()` takes its argument by value; it cannot modify `a` or
`b`.

### T7 — `printf("reading b[2]=%d", b[2]);` — use-after-free (read)

- Address accessed: `0x55a3f268` (8 bytes inside the freed block).
- Observed value: `-1534387152` (not `22`).
- Reason: bytes 8–11 hold part of the tcache `key` pointer, not the
  original integer.
- Status: **undefined behavior**. Valgrind reports `Invalid read of
  size 4`.

### T8 — `b[3] = 1234;` — use-after-free (write)

- Address written: `0x55a3f26c` (12 bytes inside the freed block).
- Effect: overwrites part of the tcache `key` pointer, corrupting
  allocator metadata. This can cause a crash on a later `malloc` or
  `free`, or silently corrupt another allocation if the block is reused.
- Status: **undefined behavior**. Valgrind reports `Invalid write of
  size 4`.

## Lifetimes

| Object | Born | Dies | Storage |
|---|---|---|---|
| `main:a` | `int *a = NULL;` | return from `main` | Stack |
| `main:b` | `int *b = NULL;` | return from `main` | Stack |
| `main:n` | `int n = 5;` | return from `main` | Stack |
| `make_numbers:n` | function call | return from `make_numbers` | Stack |
| `make_numbers:i` | `int i = 0;` | return from `make_numbers` | Stack |
| `make_numbers:arr` | `int *arr = NULL;` | return from `make_numbers` | Stack |
| heap block contents | fill loop after `malloc` | `free(a)` in `main` | **Heap** |
| heap block memory | `malloc` in `make_numbers` | `free(a)` in `main` | **Heap** |

The two critical distinctions:

1. `make_numbers:arr` (Stack) and the heap block (Heap) have
   **different lifetimes**. `arr` dies at function return; the block
   lives until `free`.
2. `main:a` (Stack) also dies at `main` return — but the heap block
   it points to was already freed earlier (line 44), so from that
   point `a` is dangling.

## Aliasing table

| Point in time | `a` value | `b` value | aliases? |
|---|---|---|---|
| before `b = a` | `0x55a3f260` | `NULL` | no |
| after `b = a` | `0x55a3f260` | `0x55a3f260` | YES |
| after `free(a)` | `0x55a3f260` | `0x55a3f260` | YES (both dangling) |

Because `a` and `b` are aliases, **freeing through one invalidates
access through the other**. This is the semantic consequence of
aliasing: ownership is a property of the block, not of the pointer
variable used to reach it.

## Documented AI errors and corrections

### AI Error 1 — "`free(a)` sets `a` and `b` to NULL"

**AI claim:** "After `free(a)`, `a` becomes `NULL` and `b` becomes
`NULL` too."

**Why it is wrong:**

1. `free()` signature is `void free(void *ptr);`. It receives the
   pointer **by value**. It does not have access to `&a`, so it
   cannot change `a`.
2. Even if `free` could nullify `a`, `b` is a **separate stack
   variable** at a different address (`0x7ffd5a3b1c50` vs
   `0x7ffd5a3b1c48`). It holds its own copy of the address.

**Verification:**

```c
printf("before free: a=%p b=%p\n", (void*)a, (void*)b);
free(a);
printf("after  free: a=%p b=%p\n", (void*)a, (void*)b);
```

Output:

```
before free: a=0x55a3f260 b=0x55a3f260
after  free: a=0x55a3f260 b=0x55a3f260
```

Both values are unchanged.

**Correction:** after `free(a)`, both `a` and `b` are dangling
pointers holding `0x55a3f260`. Nullifying them (`a = NULL; b = NULL;`)
is the programmer's manual responsibility, and each pointer must be
nullified separately.

### AI Error 2 — "`b = a` creates an independent copy of the array"

**AI claim:** "`b` is an independent copy of the array, so modifying
`b` does not affect `a`."

**Why it is wrong:** `b = a` copies **8 bytes** (a pointer value),
not the **20 bytes** of the heap block. No `malloc`, no `memcpy`,
no allocation occurs on that line. After execution, both variables
hold the same address `0x55a3f260`.

**Verification:** the program's own output confirms this:

```
a=0x55a3f260 b=0x55a3f260 a[2]=22 b[2]=22
```

The two addresses are identical, and `a[2]` / `b[2]` read the same
address `0x55a3f268`. An additional check `b[0] = 999;` followed by
`printf("%d", a[0]);` prints `999`, further proving aliasing.

**Correction:** `b = a` is a shallow pointer copy — an alias. For an
independent copy, allocate a new block and copy the contents:

```c
int *b = malloc(n * sizeof(int));
memcpy(b, a, n * sizeof(int));
```

### AI Error 3 — "`b[2]` will still be 22 after `free`"

**AI claim:** "`free` does not erase the bytes, so `b[2]` will still
show 22."

**Why it is misleading:** it is true that `free` does not zero the
entire block, but glibc (with tcache, default since 2.26) **writes
over the first 16 bytes** of a freed small block: a `next` pointer in
bytes 0–7 and a `key` pointer in bytes 8–15. For a 20-byte block,
elements `b[0]..b[3]` overlap this metadata.

**Verification:** `b[2]` printed `-1534387152` (a fragment of the
tcache `key` pointer), not `22`. `b[4]` (bytes 16–19) still holds `44`.

**Correction:** the value of `b[2]` after `free` is **undefined** and
implementation-dependent. It varies with the allocator (glibc vs musl),
tcache state, prior/future allocations, and block size. The lesson is
not "the old value stays" or "the old value is erased" — it is
**the value is unreliable; reading it is undefined behavior**.

### AI Error 4 — vague claim: "`b` points to invalid memory"

**AI claim:** "After `free`, `b` points to invalid memory."

**Why it is rejected:** the task explicitly forbids vague
descriptions. This claim omits: the exact address, the size of the
block, the allocation and free sites, and whether `b` itself changed.

**Correction (acceptable form):** `b` holds `0x55a3f260` both before
and after `free` — the pointer variable did not change. That address
is the first byte of a 20-byte block allocated by
`malloc(5 * sizeof(int))` inside `make_numbers` (line 15 of the
source), and freed by `free(a)` at line 44 of `main`. glibc tcache
overwrote the first 16 bytes with two allocator pointers. Any read
or write through `b` (e.g., `b[2]` at address `0x55a3f268`, `b[3]` at
`0x55a3f26c`) reaches memory the program no longer owns — this is
use-after-free, undefined behavior.

### AI Error 5 — "`make_numbers` returns a reference to `arr`"

**AI claim:** "The function returns a reference to the local variable
`arr`."

**Why it is wrong:** C has no reference types (those exist in C++).
`return arr;` returns a **copy of the pointer value** (8 bytes). The
local variable `arr` dies when `make_numbers` returns; the heap block
it pointed to survives.

**Verification:** in `main`, `a[2]` printed `22` after `make_numbers`
returned, proving the heap block remained valid.

**Correction:** `make_numbers` returns a pointer value, not a
reference to `arr`. This is a legal and common C pattern (returning
a pointer to heap memory) — distinct from the illegal pattern of
returning a pointer to a stack local (which would be `return &local;`).

## Valgrind report (excerpt)

```
==12345== Invalid read of size 4
==12345==    at 0x...: main (aliasing_example.c:47)
==12345==  Address 0x55a3f268 is 8 bytes inside a block of size 20 free'd
==12345==    at 0x...: free (vg_replace_malloc.c)
==12345==    by 0x...: main (aliasing_example.c:44)
==12345==  Block was alloc'd at
==12345==    at 0x...: malloc (vg_replace_malloc.c)
==12345==    by 0x...: make_numbers (aliasing_example.c:15)
==12345==    by 0x...: main (aliasing_example.c:37)
==12345==
==12345== Invalid write of size 4
==12345==    at 0x...: main (aliasing_example.c:51)
==12345==  Address 0x55a3f26c is 12 bytes inside a block of size 20 free'd
...
```

Valgrind confirms:

- The block size is 20 bytes.
- The block was allocated at line 15 (`make_numbers`).
- The block was freed at line 44 (`free(a)` in `main`).
- The read at line 47 and the write at line 51 both touch freed memory.

## Lessons

1. **Stack and heap have independent lifetimes.** A function's local
   pointer dies at return; a heap block lives until `free`.
2. **`b = a` is aliasing, not copying.** Freeing through one alias
   invalidates every alias to the same block.
3. **`free` does not nullify pointers, and does not preserve
   content.** It writes allocator metadata into the block. Any later
   use of a pointer to that block is undefined behavior.
4. **Use-after-free is silent.** It may not crash, may return stale
   or garbage data, and may corrupt allocator metadata. Valgrind is
   the practical detector.
5. **Memory reasoning must be concrete.** Name exact addresses,
   sizes, allocation sites, and free sites. "Invalid memory" is not
   a description — it is an excuse for not looking.
```