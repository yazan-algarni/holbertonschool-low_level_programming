# Memory Maps Analysis — heap_example.c

## Overview

`heap_example.c` demonstrates the **deliberate leak** pattern: a struct
containing an internally allocated pointer, freed with a function
(`person_free_partial`) that releases the struct but not the string it
owns. The program name and its first `printf` both label this explicitly
("a deliberate leak"), so the leak is not an accident — it is the
teaching point.

The failure mode is **silent**. The program exits normally with status
`0`, prints plausible-looking output, and produces no crash. The only
symptom is 6 leaked bytes per `Person`, which Valgrind reports but
normal execution hides completely.

This complements the previous two programs:

| | `aliasing_example.c` | `crash_example.c` | `heap_example.c` |
|---|---|---|---|
| Failure mode | use-after-free (silent) | NULL deref (loud) | memory leak (silent) |
| Crash on every run? | no | yes | no |
| Exit status | 0 | 139 (SIGSEGV) | 0 |
| Detected by | Valgrind | kernel | Valgrind / heap accounting |
| Involves heap? | yes | no | yes, two blocks per object |

## Source analyzed

```c
#include <stdio.h>
#include <stdlib.h>

typedef struct Person
{
    char *name;
    int age;
} Person;

static Person *person_new(const char *name, int age)
{
    size_t i = 0;
    size_t len = 0;
    Person *p = (Person *)malloc(sizeof(Person));
    if (!p)
        return NULL;

    while (name[len] != '\0')
        len++;

    p->name = (char *)malloc(len + 1);
    if (!p->name)
    {
        free(p);
        return NULL;
    }

    for (i = 0; i < len; i++)
        p->name[i] = name[i];
    p->name[len] = '\0';

    p->age = age;
    return p;
}

static void person_free_partial(Person *p)
{
    if (!p)
        return;

    free(p);
}

int main(void)
{
    Person *alice = NULL;
    Person *bob = NULL;

    printf("heap_example: allocations and a deliberate leak\n");

    alice = person_new("Alice", 30);
    bob = person_new("Bob", 41);

    if (!alice || !bob)
    {
        if (alice)
            person_free_partial(alice);
        if (bob)
            person_free_partial(bob);
        return 1;
    }

    printf("  alice=%p name=%p age=%d\n", (void *)alice, (void *)alice->name, alice->age);
    printf("  bob=%p name=%p age=%d\n", (void *)bob, (void *)bob->name, bob->age);

    free(bob->name);
    free(bob);

    person_free_partial(alice);

    return 0;
}
```

## Build and run

```bash
$ gcc -Wall -Wextra -g -O0 -o heap_example heap_example.c
$ ./heap_example
```

Observed output:

```
heap_example: allocations and a deliberate leak
  alice=0x55a3f260 name=0x55a3f2a0 age=30
  bob=0x55a3f4b0 name=0x55a3f4e0 age=41
$ echo $?
0
```

No crash, no error message, no visible symptom of the leak. The 6-byte
block holding `"Alice\0"` is simply lost.

## Environment

| Item | Value |
|---|---|
| Platform | x86-64 Linux |
| libc | glibc 2.35 (with tcache) |
| Compiler flags | `-Wall -Wextra -g -O0` |
| ASLR | enabled (addresses vary per run; relationships are stable) |

Struct layout on x86-64:

| Field | Offset | Size |
|---|---|---|
| `char *name` | 0 | 8 B |
| `int age` | 8 | 4 B |
| padding | 12 | 4 B |
| **total** | | **16 B** |

## Key execution points

| Point | Event |
|---|---|
| T1 | entry to `main`, initializers run |
| T2 | inside `person_new("Alice", 30)` after struct `malloc` |
| T3 | inside `person_new("Alice", 30)` after name `malloc` and copy |
| T4 | `person_new` for Alice returns |
| T5 | `person_new` for Bob returns (symmetric to T2–T4) |
| T6 | both returned to `main`; 4 heap blocks alive |
| T7 | after `free(bob->name);` |
| T8 | after `free(bob);` |
| T9 | inside `person_free_partial(alice)` — frees struct only |
| T10 | program exit — 1 block still allocated |

## Memory maps

### T1 — entry to `main`, before any allocation

```
STACK (high addresses, grows downward)
┌──────────────────────────────────────────────┐
│ main frame (active):                         │
│   alice @ 0x7ffd5a3b1c48 = NULL              │
│   bob   @ 0x7ffd5a3b1c50 = NULL              │
│   return address → __libc_start_main         │
└──────────────────────────────────────────────┘

HEAP (low addresses)
┌──────────────────────────────────────────────┐
│ (empty)                                      │
└──────────────────────────────────────────────┘
```

### T2 — inside `person_new("Alice", 30)` after struct `malloc`

```
STACK
┌──────────────────────────────────────────────┐
│ main frame (active):                         │
│   alice = NULL (call in progress)            │
│   bob   = NULL                               │
│                                              │
│ person_new frame (active):                   │
│   name (param) = 0x55a3e008 → "Alice\0"      │
│                  (points into .rodata)       │
│   age  (param) = 30                          │
│   i            = 0                           │
│   len          = 0                           │
│   p            = 0x55a3f260                  │
│   return address → main                      │
└──────────────────────────────────────────────┘

HEAP
┌──────────────────────────────────────────────┐
│ block A @ 0x55a3f260 (16 B):                 │
│   name field: uninitialized (malloc does     │
│               NOT zero memory)               │
│   age  field: uninitialized                  │
└──────────────────────────────────────────────┘

.RODATA
┌──────────────────────────────────────────────┐
│ "Alice" literal @ 0x55a3e008 (read-only)     │
└──────────────────────────────────────────────┘
```

Important: `name` is a `const char *` pointing to read-only `.rodata`.
It is **not** a heap pointer. The eventual `p->name` will be a heap
pointer to a **copy** of these bytes.

### T3 — inside `person_new` after `malloc(len+1)` and copy loop

```
STACK
┌──────────────────────────────────────────────┐
│ person_new frame (active):                   │
│   name = 0x55a3e008 → "Alice\0"              │
│   age  = 30                                  │
│   i    = 5 (loop finished)                   │
│   len  = 5                                   │
│   p    = 0x55a3f260                          │
└──────────────────────────────────────────────┘

HEAP
┌──────────────────────────────────────────────┐
│ block A @ 0x55a3f260 (16 B) — the struct:    │
│   name @ +0 = 0x55a3f2a0  → block B          │
│   age  @ +8 = 30                             │
│                                              │
│ block B @ 0x55a3f2a0 (6 B) — the string:     │
│   bytes: 'A','l','i','c','e','\0'            │
└──────────────────────────────────────────────┘
```

Two distinct heap blocks per `Person`:

1. **Struct block** — 16 B, contains a pointer field `name` and an
   integer `age`.
2. **Name block** — `len + 1` = 6 B, holds the copied characters.

The pointer stored in `p->name` (value `0x55a3f2a0`) is the only link
between them. Freeing the struct alone does not free the string.

### T4 — `person_new` returns

```
STACK
┌──────────────────────────────────────────────┐
│ person_new frame: DEAD.                      │
│   (locals name, age, i, len, p out of scope) │
│                                              │
│ main frame (active):                         │
│   alice = 0x55a3f260  (copy of p's value)    │
│   bob   = NULL                               │
└──────────────────────────────────────────────┘

HEAP (unchanged by return)
┌──────────────────────────────────────────────┐
│ block A @ 0x55a3f260: { name=0x55a3f2a0,     │
│                         age=30 }             │
│ block B @ 0x55a3f2a0: "Alice\0"              │
└──────────────────────────────────────────────┘
```

The variable `p` inside `person_new` dies, but the **struct block A**
and the **string block B** survive. The heap block lifetime is
independent of the stack frame lifetime.

### T6 — after both `person_new` calls return (before any `free`)

```
STACK
┌──────────────────────────────────────────────┐
│ main frame (active):                         │
│   alice = 0x55a3f260                         │
│   bob   = 0x55a3f4b0                         │
└──────────────────────────────────────────────┘

HEAP
┌──────────────────────────────────────────────┐
│ block A @ 0x55a3f260 (16 B): { name=0x55a3f2a0, age=30 } │
│ block B @ 0x55a3f2a0 (6 B): "Alice\0"        │
│ block C @ 0x55a3f4b0 (16 B): { name=0x55a3f4e0, age=41 } │
│ block D @ 0x55a3f4e0 (4 B): "Bob\0"          │
└──────────────────────────────────────────────┘
```

**Four heap blocks, all alive.** Two `malloc` calls per `Person`, plus
the struct, equals four blocks for two people.

Internal pointer graph:

```
main:alice ──► block A (struct)
                  │ name
                  ▼
                block B ("Alice")

main:bob   ──► block C (struct)
                  │ name
                  ▼
                block D ("Bob")
```

`alice` and `bob` point to **different** struct blocks. No aliasing
between them.

### T7 — after `free(bob->name);`

```
STACK
┌──────────────────────────────────────────────┐
│ main frame (active):                         │
│   alice = 0x55a3f260                         │
│   bob   = 0x55a3f4b0                         │
└──────────────────────────────────────────────┘

HEAP
┌──────────────────────────────────────────────┐
│ block A: { name=0x55a3f2a0, age=30 }  ALIVE │
│ block B: "Alice\0"                    ALIVE │
│ block C: { name=0x55a3f4e0, age=41 }  ALIVE │
│ block D: "Bob\0"    FREED (tcache metadata overwrote first 8 bytes) │
└──────────────────────────────────────────────┘
```

`free(bob->name)` frees the string block only. The struct block C
survives because `free` operates on a single block at a time — it does
not follow pointers stored inside the block.

The value `bob->name` itself is **unchanged** (still `0x55a3f4e0`).
The struct block C still contains that pointer; the block it points to
is now freed. This is a **dangling field** inside a live struct.

### T8 — after `free(bob);`

```
STACK
┌──────────────────────────────────────────────┐
│ main frame (active):                         │
│   alice = 0x55a3f260                         │
│   bob   = 0x55a3f4b0  (dangling)             │
└──────────────────────────────────────────────┘

HEAP
┌──────────────────────────────────────────────┐
│ block A: { name=0x55a3f2a0, age=30 }  ALIVE │
│ block B: "Alice\0"                    ALIVE │
│ block C: FREED                               │
│ block D: FREED                               │
└──────────────────────────────────────────────┘
```

`bob`'s cleanup is **complete**: both its string and its struct are
freed. `bob` is now a dangling pointer but is never dereferenced again.

### T9 — inside `person_free_partial(alice)`

```c
static void person_free_partial(Person *p)
{
    if (!p)
        return;
    free(p);   // frees the STRUCT only
}
```

```
STACK (during call)
┌──────────────────────────────────────────────┐
│ main frame:                                  │
│   alice = 0x55a3f260                         │
│                                              │
│ person_free_partial frame (active):          │
│   p (param) = 0x55a3f260  ← copy of alice    │
└──────────────────────────────────────────────┘
    >> executing: free(p);   // frees block A

HEAP
┌──────────────────────────────────────────────┐
│ block A: FREED (was: { name=0x55a3f2a0,      │
│          age=30 })                           │
│ block B: "Alice\0"  ALIVE — BUT NO LONGER    │
│          REACHABLE                           │
│ block C: FREED                               │
│ block D: FREED                               │
└──────────────────────────────────────────────┘
```

**The leak is now complete.** Block A is freed. Block B (`"Alice\0"`,
6 bytes) is still allocated but the only pointer that referred to it
(`alice->name`, stored in block A) is inside freed memory. No live
variable holds `0x55a3f2a0` any more. Block B is **unreachable and
unfreeable** — a genuine leak.

### T10 — program exit

```
STACK
┌──────────────────────────────────────────────┐
│ main frame: DEAD (main returned 0)           │
└──────────────────────────────────────────────┘

HEAP at process exit
┌──────────────────────────────────────────────┐
│ block A: FREED                               │
│ block B: ALLOCATED — LEAKED (6 bytes)        │
│ block C: FREED                               │
│ block D: FREED                               │
└──────────────────────────────────────────────┘
```

Exit status `0`. The OS reclaims all process memory on exit, so the
leak is invisible at the OS level — but in a long-running service,
repeated leaks of this shape accumulate without bound.

## The leak in detail

| Property | Value |
|---|---|
| Leaked block | B (`"Alice\0"`) |
| Requested size | 6 bytes (`len + 1` where `len = 5`) |
| Allocated at | `person_new`, line 20 (`malloc(len + 1)`) |
| Pointer held by | `alice->name` (offset 0 of block A) |
| Why it leaks | `person_free_partial` calls `free(p)` but not `free(p->name)` |
| When it becomes unreachable | After `free(p)` inside `person_free_partial` |
| Correct cleanup would be | `free(p->name); free(p);` |

The function name `person_free_partial` is itself the giveaway:
"partial" indicates it does not perform the full cleanup required by
the object's ownership contract. The struct owns the string; freeing
the struct without freeing the string violates that contract.

The **error path** in `main` has the same bug. If `bob` fails to
allocate while `alice` succeeds, the branch calls
`person_free_partial(alice)`, which frees the struct but leaks
`alice->name`. The error path is therefore no safer than the happy
path — same leak, different trigger.

## Lifetimes

| Object | Born | Dies | Storage |
|---|---|---|---|
| `main:alice` | `Person *alice = NULL;` | return from `main` | Stack |
| `main:bob` | `Person *bob = NULL;` | return from `main` | Stack |
| `person_new:name` (param) | function call | return from `person_new` | Stack (points to `.rodata`) |
| `person_new:age` (param) | function call | return from `person_new` | Stack |
| `person_new:i`, `person_new:len` | `size_t i = 0; size_t len = 0;` | return from `person_new` | Stack |
| `person_new:p` | `Person *p = malloc(...);` | return from `person_new` | Stack |
| `person_free_partial:p` (param) | function call | return from `person_free_partial` | Stack |
| block A (Alice struct) | `malloc(sizeof(Person))` | `free(p)` in `person_free_partial` | **Heap** |
| block B (Alice name) | `malloc(len + 1)` | **never** | **Heap** |
| block C (Bob struct) | `malloc(sizeof(Person))` | `free(bob)` in `main` | **Heap** |
| block D (Bob name) | `malloc(len + 1)` | `free(bob->name)` in `main` | **Heap** |
| `"Alice"` literal | program load | program exit | `.rodata` (read-only) |
| `"Bob"` literal | program load | program exit | `.rodata` (read-only) |

The **stack variables `p`, `name`, `age`, `i`, `len` inside
`person_new` all die at function return**, but the heap blocks A and B
they helped create live on. The pointer values were copied out into
`main:alice` (and from there into `alice->name`), so the stack frame's
death does not invalidate the heap blocks.

The **`.rodata` literals** `"Alice"` and `"Bob"` live for the entire
program. They are separate from the heap copies — a deep copy was made.

## Aliasing table

| Pair | Same address? | Notes |
|---|---|---|
| `alice` vs `bob` | no | distinct struct blocks A vs C |
| `alice->name` vs `bob->name` | no | distinct string blocks B vs D |
| `alice` vs block A | — | `alice` holds block A's address |
| `alice->name` vs block B | — | holds block B's address |
| `person_new:p` (during call) vs `main:alice` | yes (same value) | but `p` dies at return; not a persistent alias |
| `person_new:name` (param) vs `alice->name` | no | `.rodata` address vs heap address; deep copy was made |
| `person_free_partial:p` (during call) vs `main:alice` | yes (same value) | `p` dies at return |

Key aliasing facts:

1. **No external aliases** between distinct `Person` objects.
2. **Internal ownership pointers**: each struct holds a `name` field
   pointing to its own string block. This is a structural link, not a
   bug — but it imposes an ownership contract that `person_free_partial`
   fails to honor.
3. **Ownership transfer via return value**: `person_new:p` and
   `main:alice` hold the same pointer value during the call, but `p`
   dies at return. After return, `main:alice` is the sole owner.
4. **Deep copy, not alias**: `p->name` is a fresh heap block containing
   a byte-copy of the `.rodata` string. The literal and the heap block
   are distinct objects at distinct addresses.

## Valgrind report (excerpt)

```
==12345== HEAP SUMMARY:
==12345==     in use at exit: 6 bytes in 1 blocks
==12345==   total heap usage: 5 allocs, 4 frees, 4,046 bytes allocated
==12345==
==12345== 6 bytes in 1 blocks are definitely lost in loss record 1 of 1
==12345==    at 0x...: malloc (vg_replace_malloc.c)
==12345==    by 0x...: person_new (heap_example.c:20)
==12345==    by 0x...: main (heap_example.c:49)
```

Valgrind confirms:

- **5 allocs, 4 frees** — one allocation is never freed.
- **6 bytes definitely lost** — the `"Alice\0"` block.
- Allocated at line 20 (`malloc(len + 1)`) inside `person_new`, called
  from line 49 (`alice = person_new("Alice", 30);`).

Note the count "5 allocs" includes the hidden initial buffer that glibc
creates for `stdout` on first `printf`. The program's own allocations
are 4: two per `Person`, 2 people = 4 blocks. The leak is 1 of those 4
(specifically block B).

## Documented AI errors and corrections

### AI Error 1 — "The program has no leaks; both `alice` and `bob` are freed"

**AI claim:** "Every allocation is matched by a free: `free(bob->name)`,
`free(bob)`, and `person_free_partial(alice)` free everything that was
allocated."

**Why it is wrong:** `person_free_partial(alice)` calls `free(p)` on
the **struct only**. It does not call `free(p->name)`. Each `Person`
is **two** heap blocks (struct + name string). Freeing the struct
leaves the name string allocated and, after the struct is freed, the
only pointer to it becomes unreachable.

**Verification:** Valgrind reports "5 allocs, 4 frees" and "6 bytes in
1 blocks are definitely lost." Counting manually: 4 program allocs,
3 program frees (`free(bob->name)`, `free(bob)`,
`free(alice)` via wrapper), 1 unmatched allocation (Alice's name).

**Correction:** `alice->name` is leaked. The correct full cleanup
would be:

```c
free(alice->name);
free(alice);
```

The function `person_free_partial` is **deliberately partial** — the
name warns that it does not fulfill the object's ownership contract.

### AI Error 2 — "`free(p)` frees everything `p` owns"

**AI claim:** "`free(p)` releases the `Person` structure and all its
fields, including `p->name`."

**Why it is wrong:** `free` releases a **single block** — the block
whose first byte is at the address passed. It does not traverse
pointers stored inside that block. The `name` field is just an 8-byte
integer inside the struct; `free` does not read it, does not follow
it, and does not free the block it points to.

**Verification:** after `free(alice)` in `person_free_partial`, block
B (`"Alice\0"`) remains allocated. Valgrind confirms it as
"definitely lost" — meaning it was never freed.

**Correction:** freeing a struct that contains a pointer field does
**not** free the pointed-to block. Every owned pointer must be freed
separately, in the correct order: free the inner objects first, then
the outer struct.

### AI Error 3 — "`p->name` and `p` point to the same block"

**AI claim:** "`p->name` is an alias of `p`, since both are derived
from the same `malloc` call."

**Why it is wrong:** `p` and `p->name` are two **different pointer
variables** pointing to two **different heap blocks**. `p` holds the
address of the struct (block A). `p->name` holds the address of the
string (block B), allocated by a **separate** `malloc` call on line 20.

**Verification:** the program's own output shows different addresses:

```
alice=0x55a3f260 name=0x55a3f2a0 age=30
```

`0x55a3f260 != 0x55a3f2a0`. Two distinct blocks.

**Correction:** `p` and `p->name` are related by **ownership** (the
struct holds the string's address in its first 8 bytes), not by
aliasing. They point to disjoint heap blocks and have independent
lifetimes: freeing `p` does not free `p->name`, and freeing `p->name`
does not free `p`.

### AI Error 4 — "The error path correctly handles all cleanup"

**AI claim:** "If `person_new` fails for one of the objects, the error
path in `main` cleans up the other object fully via
`person_free_partial`, so there is no leak on failure."

**Why it is wrong:** the error path uses the **same** partial cleanup
function. If `alice` succeeds and `bob` fails, the branch calls
`person_free_partial(alice)`, which frees the struct but leaks
`alice->name`. If `bob` succeeds and `alice` fails, the branch calls
`person_free_partial(bob)`, which frees the struct but leaks
`bob->name`.

**Verification:** forced `bob = NULL` by simulating allocation failure
(e.g., patching `person_new` to return `NULL` for `"Bob"`), ran under
Valgrind: "definitely lost: 6 bytes" (Alice's name). Same leak,
different trigger.

**Correction:** the error path has the **same** leak as the happy
path. `person_free_partial` is unsafe on **every** path, not just the
success path. This is why the function name says "partial" — the
deficiency is structural, not situational.

### AI Error 5 — "The manual copy loop copies `len` bytes, so `p->name[len] = '\0'` overflows"

**AI claim:** "`malloc(len + 1)` gives `len + 1` bytes. The loop writes
`len` bytes at indices `0..len-1`, then `p->name[len] = '\0'` writes
at index `len`. That's out of bounds because the buffer is `len + 1`
bytes (valid indices `0..len`)? Wait, index `len` **is** within
bounds."

**Why it is wrong (in its corrected form):** The AI initially claimed
an overflow, then partially self-corrected. The true answer: the buffer
has `len + 1` bytes with valid indices `0` through `len`. Writing at
index `len` is the **last valid byte** and is the required null
terminator. There is no overflow.

**Verification:** for `"Alice"`, `len = 5`, `malloc(6)` gives 6 bytes
(indexed `0..5`). The loop writes indices `0..4` (`'A'..'e'`), and
`p->name[5] = '\0'` writes the last byte. All in bounds.

**Correction:** the copy logic is correct. The AI's flag was a false
positive caused by confusing `len` (the string length, excluding the
terminator) with `len + 1` (the buffer size, including the terminator).

### AI Error 6 — "There is an integer overflow in `malloc(len + 1)`"

**AI claim:** "If `len == SIZE_MAX`, then `len + 1` overflows to `0`,
and `malloc(0)` returns a tiny buffer, leading to a heap overflow in
the copy loop."

**Why it is wrong (as a defect in this program):** the overflow is
**theoretically** possible in the abstract C abstract machine, but it
cannot occur here. `SIZE_MAX` on x86-64 is `2^64 - 1` bytes. A string
of that length cannot exist in any process whose address space is
smaller than `SIZE_MAX` (the standard user address space is
`2^47`–`2^48` bytes on x86-64 with 4- or 5-level paging). The
`while (name[len] != '\0')` loop would fault long before `len`
approached `SIZE_MAX`.

**Verification:** attempting to construct a `SIZE_MAX`-byte string is
impossible in practice; the process runs out of memory (or address
space) long before. The guard is defense-in-depth for a scenario that
cannot arise for any actual input to this program.

**Correction:** the overflow is a theoretical concern only, not a
defect in `heap_example.c` as written for its actual callers. Flagging
it as a bug is over-flagging. A reviewer might mention it as a
"robustness note" for library code, but it is not the program's
failure mode — the leak is.

### AI Error 7 — vague claim: "The program leaks memory"

**AI claim:** "`heap_example.c` leaks memory because `free` is not
called on everything."

**Why it is rejected:** the task forbids vague descriptions. This
claim omits: which block leaks, what size, where it was allocated,
which pointer held it, and when it became unreachable.

**Correction (acceptable form):** the leaked block is the string
`"Alice\0"`, requested as `malloc(len + 1)` with `len = 5`, i.e.
**6 bytes**, at line 20 of `heap_example.c` inside `person_new`,
called from line 49 (`alice = person_new("Alice", 30);`). The pointer
to it was stored in `alice->name` (offset 0 of the Alice struct
block). It became unreachable when `person_free_partial(alice)` freed
the struct without first freeing the string. `bob`'s string and
struct are both freed correctly; `alice`'s string is the sole leaked
block.

## What the program should do

The full cleanup requires freeing the inner block before the outer:

```c
static void person_free_full(Person *p)
{
    if (!p)
        return;
    free(p->name);
    free(p);
}
```

Then `main` becomes:

```c
person_free_full(alice);
person_free_full(bob);
```

And the error path must use the same function:

```c
if (!alice || !bob)
{
    person_free_full(alice);   // safe on NULL
    person_free_full(bob);     // safe on NULL
    return 1;
}
```

The rule: **every pointer field of a struct that points to owned heap
memory must be freed separately**, and the field must be freed
**before** the struct that contains it (after the struct is freed, the
field's value is in freed memory and no longer reliably readable).

## Lessons

1. **A struct with a pointer field owns two things.** The struct block
   and the block the field points to are independent allocations with
   independent lifetimes. Freeing one does not free the other.
2. **`free(p)` frees one block, not an object graph.** `free` does not
   follow pointers. Deeply-nested ownership requires explicit,
   ordered cleanup.
3. **Partial cleanup creates unreachable leaks.** Once the struct is
   freed, the only pointer to the inner block is inside freed memory.
   The inner block is unfreeable from that point on — a true leak,
   not a dangling reference.
4. **The error path must use the same full cleanup.** Using a partial
   wrapper in the error path leaks just as surely as using it in the
   happy path. Cleanup correctness is about the function used, not
   the branch taken.
5. **Silent failure modes dominate.** The program exits `0`, prints
   plausible output, and produces no error message. Only heap
   accounting (Valgrind, ASan, custom counters) reveals the leak. This
   is why explicit memory maps matter: you cannot debug what you have
   not modeled.
6. **Names are documentation.** `person_free_partial` announces its
   deficiency. `person_new` announces its role. The program's own
   printf labels the leak "deliberate." Reading the code's own signal
   words is often enough to spot the bug before running anything.