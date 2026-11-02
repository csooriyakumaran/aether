# AETHER

***the underlying medium from which all else emerges ..***

AETHER is a small single-header core library for personal c/c++ projects.

It provides a minimal set of common primitives:

- fixed-width type aliases
- assertions and utility macros
- bit flags
- string views and operations (slice, trim, find, split/join, replace,
  case conversion, numeric parsing, arena-backed copy/format)
- memory arenas (linear allocator with scratch / temporary support)
- file I/O (read a file into an arena, write a byte span to a path)
- memory-mapped files
- atomics (64-bit acquire-load / release-store / compare-and-swap)
- threads (create/join, priority control, yield, high-resolution sleep)
- ring / circular buffers (virtually-mirrored — reads and writes that wrap the end stay a single contiguous copy; safe across one producer and one consumer thread)
- timing helpers
- fixed-size vector math (`vec2`/`vec3`/`vec4`, swizzled position/color/texcoord views over the same storage)

The intent is not to be a framework, but rather a lightweight foundation that can be included in other libraries or applications. The motivation is to share primitives between different aerodynamic solver codes.

Two companion single-header modules build directly on top of aether, in the same repository: [IRIS](#iris), lightweight blocking IPv4 sockets, and [HERMES](#hermes), low-level RS232/RS485 serial I/O. Both follow aether's own conventions — the same `AETHER_IMPLEMENTATION`/`<LIB>_IMPLEMENTATION` single-header pattern, the same linkage defines (`_STATIC`/`_BUILD_DLL`/`_DLL`), and no dependencies beyond system DLLs already linked into every process.

## Table of Contents

- [AETHER](#aether)
  - [AETHER Requirements](#aether-requirements)
  - [AETHER Integration](#aether-integration)
  - [Memory Arenas](#memory-arenas)
  - [Use Case: Temporary File Processing](#use-case-temporary-file-processing)
  - [File Streams](#file-streams)
  - [Use Case: Nested Scratch Arenas in a Numerical Kernel](#use-case-nested-scratch-arenas-in-a-numerical-kernel)
  - [Use Case: String allocations](#use-case-string-allocations)
  - [Memory Pool](#memory-pool)
  - [CLI Arguments](#cli-arguments)
  - [Atomics](#atomics)
  - [Timers](#timers)
  - [Threads](#threads)
  - [Console Signal](#console-signal)
  - [Ring Buffers](#ring-buffers)
  - [Vector Math](#vector-math)
- [IRIS](#iris)
  - [IRIS Requirements](#iris-requirements)
  - [IRIS Integration](#iris-integration)
  - [Networking](#networking)
- [HERMES](#hermes)
  - [HERMES Requirements](#hermes-requirements)
  - [HERMES Integration](#hermes-integration)
  - [Serial Communication](#serial-communication)

## AETHER Requirements

Single-header with no link-time dependencies. Requires **C11** or **C++11** (newer standards work too; on MSVC in C mode, pass `/std:c11` or later — the default MSVC C mode predates `_Static_assert`). Currently **Windows-only** and **64-bit only** (x64 or ARM64) — both enforced at compile time with clear `#error` messages.

## AETHER Integration

aether is a single-header library in the stb style. Include it wherever it is needed; in **exactly one** C or C++ file, define `AETHER_IMPLEMENTATION` first to compile the function bodies:

```c
#define AETHER_IMPLEMENTATION
#include "aether/aether.h"
```

Linkage is controlled by defines set before the include (consistently in every TU):

| DEFINE               | EFFECT                                                                                              |
| -------------------- | ---------------------------------------------------------------------------------------------------- |
| *(none)*             | API functions are `extern`; exactly one TU defines `AETHER_IMPLEMENTATION`.                          |
| `AETHER_STATIC`      | API becomes `static` (private to the TU). Requires `AETHER_IMPLEMENTATION` in the **same** file.     |
| `AETHER_BUILD_DLL`   | Building aether as a shared library — define together with `AETHER_IMPLEMENTATION`; exports the API. |
| `AETHER_DLL`         | Consuming aether as a shared library; imports the API. Do not define `AETHER_IMPLEMENTATION`.        |

Conflicting combinations fail at compile time. See the header preamble for the config defines (`AETHER_BUILD_DEBUG`, `AETHER_ENABLE_ASSERTS`) and the `AETHER_NO_*` opt-outs.

## Memory Arenas

AETHER provides a simple linear arena allocator.

An arena reserves a block of virtual address space and commits memory as needed. Allocations are performed by bumping a position pointer forward. Individual allocations are not freed; instead, memory is reclaimed in bulk by popping, clearing, or releasing the arena.

> [!NOTE]
> Reservation and commit failures (e.g. out of memory) are treated as fatal and abort the program immediately — there is no recoverable error path. Arena-allocating string functions treat arena exhaustion the same way; `arena_push` itself returns `NULL` on overflow for callers that can recover.

```c
/* reserve 64 MB of virtual address space.
   The simple arena_alloc() API chooses sensible defaults based on build configuration:
   - release: initial commit = one page (the header must be backed), no zeroing, no decommit
   - debug:   same initial commit, with ArenaFlags_AlwaysZero, ArenaFlags_DebugFillOnClear,
              and ArenaFlags_Decommit enabled */
Arena* arena = arena_alloc(MB(64));

/* push an array of 128 u32 values.
   By default pushes follow the arena's zeroing policy:
   - in debug builds (with ArenaFlags_AlwaysZero set) this will be zeroed
   - in release builds the memory is not zeroed unless you opt in via flags or _zero helpers */
u32* values = arena_push_array(arena, u32, 128);

/* push a single type or struct */
f64* x      = arena_push_t(arena, f64);

/* Clear the arena, resetting the position to the header floor
   Memory is still reserved
   Memory is still committed unless ArenaFlags_Decommit is set*/
arena_clear(arena);

/* release the memory back to the OS.
   arena now dangles -- the header lived inside the freed reservation */
arena_release(arena);

```

### Arena Layout

The arena is **self-hosted**: `arena_alloc` reserves the region, stores the `Arena` header in the first `AETHER_ARENA_HEADER_SIZE` (128) bytes of its own reservation, and returns a pointer to it. There is exactly one control block per arena, living inside the memory it manages — an arena cannot be accidentally copied into two diverging views, and `arena_release` returns the header to the OS together with everything else. After `arena_release` the pointer is dangling and must not be touched (same convention as `free`; assign `NULL` yourself if you keep the handle around).

An arena tracks:

| FIELD         | DESCRIPTION                                                         |
| -----         | ------------------------------------------------------------------- |
| reserved_size | Total virtual memory reserved for the arena                         |
| commit_size   | Amount of memory currently commited and accessible                  |
| pos           | Current allocation position in bytes from the arena base            |
| granularity   | Commit page granularity (number of pages per check when configured) |
| flags         | 8-bit flag for controlling arena behaviour                          |

Allocations are handed out at `(u8*)arena + pos`. `pos` starts at the 128-byte header floor (so the first allocation is cache-line aligned) and never drops below it — `arena_clear`, `arena_pop`, and `arena_pop_to` all clamp there, so user allocations can never overwrite the header.

### Arena Flags

`ArenaFlags` is currently stored as a `u8`. This allows up to 8 independent flags. The type can be widened later if needed.

| FLAG                          | BIT SET  | DESCRIPTION                                                                 |
| --------------------------    | -------- | --------------------------------------------------------------------------- |
| `ArenaFlags_None`             | `0`      | No special behaviour                                                        |
| `ArenaFlags_Decommit`         | `BIT(0)` | Decommit unused tail memory pages when popping or clearning                 |
| `ArenaFlags_CommitChunked`    | `BIT(1)` | Commit memory in larger chunks (defined by `granularity`)                   |
| `ArenaFlags_AlwaysZero`       | `BIT(2)` | Zero memory for every allocation that follows the arena policy. Default push macros obey this flag; explicit `_zero` helpers force zeroing regardless of policy   |
| `ArenaFlags_DebugFillOnClear` | `BIT(3)` | fill invalidated memory with `0xDD` when popping/clearing                   |


***Example: arena_alloc***

```c
/* reserve 64 MB */
Arena* arena = arena_alloc(MB(64));

arena->flags =
    ArenaFlags_Decommit |         /* when popping/clearing, decommit unused pages */
    ArenaFlags_DebugFillOnClear;  /* when popping/clearing, fill any remaining committed memory with 0xDD */
```

***Example: arena_alloc_ex***

For finer control:

```c
u64 initial_commit_size = KB(4);  /* initially commit 4 KB of memory (values below one page round up to a page) */
u32 commit_page_granularity = 64; /* every time we need to commit more memory, commit in chunks of 64 pages */
ArenaFlags flags =
    ArenaFlags_Decommit |         /* when popping/clearing, decommit unused pages */
    ArenaFlags_CommitChunked |    /* when allocating requires more memory, commit the number of pages defined above */
    ArenaFlags_DebugFillOnClear;  /* when popping/clearing, fill any remaining committed memory with 0xDD */

/* reserve 64 MB,  */
Arena* arena = arena_alloc_ex(MB(64), initial_commit_size, commit_page_granularity, flags);
```

### Allocation

Use `arena_push` for explicit control:

```c
/* declared in aether/aether.h */
void* arena_push(Arena* arena, u64 size, u64 align, ArenaZero zero);

/* push to arena `size` bytes, padded to `alignment`, and explicitly zero the memory */
void* memory = arena_push(arena, size, alignment, ArenaZero_Force);
```

 Convenience macros are provided for common typed and array allocations. The macros align each allocation to the type's natural alignment (`alignof(T)`). The `zero` argument is an `ArenaZero`, not a plain bool:
 - `ArenaZero_FollowPolicy` (the default macros) — zeroed only if `ArenaFlags_AlwaysZero` is set on the arena (the default in debug builds).
 - `ArenaZero_Force` (the `_zero` variants) — always zeroed, regardless of policy.
 - `ArenaZero_Never` (the `_nozero` variants) — never zeroed, even if `ArenaFlags_AlwaysZero` is set.

```c
/* push one u32 onto the arena */
u32* one   = arena_push_t(arena, u32);
/* push and array of f64 onto the arena, with space for 1024 elements */
f64* array = arena_push_array(arena, f64, 1024);
```

```c
/* explicitly request zeroing for this allocation, regardless of arena flags */
u32* one_zeroed   = arena_push_t_zero(arena, u32);
f64* array_zeroed = arena_push_array_zero(arena, f64, 1024);
```

```c
/* explicitly skip zeroing for this allocation, even if ArenaFlags_AlwaysZero is set */
u8* bytes = arena_push_array_nozero(arena, u8, 256);
```

> [!NOTE]
>  Note that newly committed pages may still be zeroed by the operating system

### Lifetime Model

AETHER arenas are designed for bulk lifetime management:

```c
/* save the position for later */
u64 mark = arena->pos;

TemporaryThing *tmp = arena_push_t(arena, TemporaryThing);

/*--------------------------------------------------------*/
/* use temporary allocations */
/*--------------------------------------------------------*/

arena_pop_to(arena, mark);
```

`arena_pop(arena, amt)` is the amount-based sibling of `arena_pop_to` — pop back `amt` bytes from the current position instead of to an absolute saved mark, for the common "undo my last N bytes" case where saving a mark first would be overkill.

***Common Patterns***

| PATTERN         | DESCRIPTION                                                           |
| --------------- | --------------------------------------------------------------------- |
| Permament Arena | holds memory for lifetime of program, e.g. for application state/data |
| Frame Arena     | Clear once per frame or iteration, should not decommit                |
| Scratch Arena   | Save `pos`, allocate temparary data, then pop back                    |

## Use Case: Temporary File Processing

A common pattern is to use a scratch arena for temporary data that only needs to live for the duration of a task. `file_read` reads an entire file into the arena in one call and returns a `bytes` span (`{ u8* data; u64 size; }`).

> `arena_alloc(MB(64))` reserves 64 MB of virtual address space. Initial commit, zeroing, and decommit behavior follow the build-configuration defaults described above.

```c
Arena* scratch = arena_alloc(MB(64));

/*--------------------------------------------------------*/
/* Other allocations/deallocations on scratch             */
/*--------------------------------------------------------*/

ArenaTemp tmp = arena_begin_temp(scratch);

/* Read the whole file into the arena. On a missing or
   unreadable file the result is {0} and the arena is left
   untouched, so the caller can recover. */
bytes file = file_read(scratch, "input.dat");

/*--------------------------------------------------------*/
/* Process file contents                                  */
/*--------------------------------------------------------*/

if (file.data)
{
    process_file(file.data, file.size);
}
else
{
    /* nothing was pushed onto the arena, so there is nothing
       to unwind here — report and carry on */
    fprintf(stderr, "could not read input.dat\n");
}

/*--------------------------------------------------------*/
/* Discard all temporary allocations at once              */
/*--------------------------------------------------------*/

arena_end_temp(tmp);   /* file bytes reclaimed with everything else */

/*--------------------------------------------------------*/
/* continue to re-use scratch arena for other temp work   */
/*--------------------------------------------------------*/

arena_release(scratch);
```

No individual deallocation is required. The file bytes live in the arena, so once processing is complete the entire working set is discarded together by ending the `ArenaTemp` (or with `arena_pop_to` / `arena_clear`).

### Writing files: `file_write`

`file_write` writes a byte span to a path with create-or-truncate semantics — the file ends up containing exactly the span, whether or not it existed before. It returns the number of bytes written, or `0` on failure.

```c
str8 report = str8_push_fmt(arena, "residual = %e\n", residual);

/* file_write takes a raw (const void* src, u64 len) pair, so any
   buffer -- an str8, a bytes span, a plain array -- hands off directly */
if (file_write("report.txt", report.data, report.size) != report.size)
{
    fprintf(stderr, "could not write report.txt\n");
}
```

The write is all-or-nothing from the caller's perspective: anything less than the full span is reported as failure (`0`), since a partially written file is not recoverable through this API. One consequence of returning a byte count: a successful write of an *empty* span also returns `0`, so zero-byte writes cannot be distinguished from failure.

### Read-only files: `file_map`

When a file is large and read-only, `file_map` maps it directly into the address space instead of copying it into an arena. It returns a `view` (`{ const u8* data; u64 size; }`) whose pages are backed by the OS and faulted in on demand.

```c
view file = file_map("big.dat");   /* OS-backed pages, not arena memory */
if (file.data)
{
    process_file_ro(file.data, file.size);
    file_unmap(file);                    /* independent of any arena lifetime */
}
```

A mapped view is **not** owned by any arena: `arena_pop_to` / `arena_clear` do not release it, and it must be returned explicitly with `file_unmap`. Use `file_read` when you need mutable bytes or want the data to share the arena's lifetime; use `file_map` for large read-only inputs you want to page in lazily.

## File Streams

`FileStream` keeps one file open for a series of writes. It has two modes, chosen by whether you give it a buffer:

- **Buffered:** writes are staged in a caller-owned buffer and reach the file when the buffer fills, on `flush`, or on `close`. Use this for many small writes -- log lines, telemetry rows, incremental report output -- where one `file_write` per line would cost one OS write per line.
- **Direct:** no buffer; every write goes straight to the OS before the call returns. Use this for a few large writes, or when each write should reach the OS immediately.

Either way, the API is the same: `write` for raw bytes, `write_fmt` for formatted text.

```c
typedef struct FileStream
{
    void* handle;
    u8*   buf;    /* caller-owned, or NULL in direct mode */
    u64   len;    /* bytes staged in buf, not yet written */
    u64   cap;    /* buffer capacity; 0 in direct mode */
    b8    err;    /* sticky: set by the first failed or dropped write; see file_stream_ok */
} FileStream;
```

### Choosing a mode

| MODE | OPEN WITH | BEHAVIOR |
| --- | --- | --- |
| Buffered | `file_stream_open(path, buf, sizeof(buf))` | Writes are copied into `buf`. A write that doesn't fit flushes what's staged first. A single write of `cap` bytes or more flushes what's staged, then goes straight to the file, skipping the copy. |
| Direct | `file_stream_open(path, NULL, 0)` | Every write is one OS write. `flush` has nothing to do. |

- The buffer is owned by the caller and must outlive the stream. A stack array is fine when the stream lives inside one function; take it from an arena when the stream outlives that function.
- A buffer with `cap == 0` counts as no buffer (direct mode). A `NULL` buffer with a nonzero `cap` is a caller error: it asserts in debug builds and falls back to direct mode.
- "Reaches the OS" means handed to the OS file cache: it survives your process crashing, not a power loss.
- Pass a stream by pointer. A copy shares the handle and buffer with the original.

### API

| FUNCTION | DESCRIPTION |
| --- | --- |
| `file_stream_open(path, buf, buf_cap)` | Create or truncate `path`. Pass a buffer for buffered mode, or `NULL, 0` for direct mode. If the file can't be opened (or `path` is `NULL`), returns a failed stream: `valid` and `ok` are both `false`, and it holds no reference to `buf`. |
| `file_stream_write(fs, src, len)` | Write `len` bytes, in call order relative to every other write. Returns `false` on failure. A zero-length write succeeds, even with a `NULL` `src`; a `NULL` `src` with a nonzero `len` fails. |
| `file_stream_write_fmt(fs, cap, fmt, ...)` | `printf`-style write; gcc and clang check the arguments against `fmt` at compile time (see [format checking](#format-checking)). `cap` bounds one record including the NUL, so at most `cap - 1` bytes are written. `cap` is also clamped to the buffer size (buffered) or to `AETHER_FILE_STREAM_FMT_SCRATCH_SIZE` (direct, default 1024, overridable with `#define`; this stack buffer is only used in direct mode). Longer output is truncated, which is not a failure. A `NULL` `fmt` fails, like a `NULL` `src`. Returns the number of bytes written, or `0` on failure; empty output also returns `0`, so use `ok` to tell them apart. |
| `file_stream_flush(fs)` | Hand every staged byte to the OS now. Succeeds immediately with nothing staged, which is always the case in direct mode. On failure the bytes stay in the buffer and the stream is marked failed. |
| `file_stream_close(fs)` | Flush, release the OS handle, and clear the stream. Returns `false` if *any* write in the stream's life failed, not just the final flush. Safe to call twice; the second call returns the same result. |
| `file_stream_ok(fs)` | `false` once any write has failed or been dropped. Lets you check once after a batch instead of checking every call. |
| `file_stream_valid(fs)` | `true` while the stream holds an open file: `false` after a failed open and after `close`. |

### Errors

Errors are sticky. The first failed or dropped write marks the stream failed, and from then on:

- every `write` returns `false` and every `write_fmt` returns `0`, without touching the file;
- `flush` returns `false` and doesn't retry;
- `ok` and `close` report `false`.

After a failed OS write there's no way to know how much of it reached the file, so writing more could produce a file that looks complete but isn't. Bytes still in the buffer when the stream fails are discarded at `close`.

A *dropped* write is one the stream can't accept: a write on a stream that never opened, one that's already closed, or a zero-initialized `FileStream`. It counts as a failure, so it shows up in `ok` instead of disappearing silently. A `NULL` `fs` makes every call return `false` (or `0`) instead of crashing.

### Examples

Buffered log, checked once at the end:

```c
u8 buf[4096];
FileStream log = file_stream_open("run.log", buf, sizeof(buf));
if (!file_stream_valid(&log)) { /* path not writable */ }

for (int step = 0; step < n_steps; step++)
{
    file_stream_write_fmt(&log, 64, "step %d: residual = %e\n", step, residual[step]);
    if (!file_stream_ok(&log)) break;   /* optional: stop early instead of formatting into a failed stream */
}

if (!file_stream_close(&log))
{
    fprintf(stderr, "run.log: a write failed, the file is incomplete\n");
}
```

Direct mode for a few large binary writes, with no buffer to set up:

```c
FileStream out = file_stream_open("field.bin", NULL, 0);
file_stream_write(&out, &header, sizeof(header));
file_stream_write(&out, rho, n * sizeof(f64));
file_stream_write(&out, u,   n * sizeof(f64));
if (!file_stream_close(&out)) { /* the file is incomplete */ }
```

## Use Case: Nested Scratch Arenas in a Numerical Kernel

`ArenaTemp` (`arena_begin_temp` / `arena_end_temp`) names the mark/pop_to pattern above, and nests cleanly: an outer computation can hold its own scratch buffers while calling inner steps that need their own short-lived ones — e.g. an RK4 time step, where the four stage-derivative buffers must outlive each individual flux evaluation.

```c
static void eval_rhs(const f64* state, f64* out_rhs, u64 n, f64 dx, Arena* scratch)
{
    ArenaTemp temp = arena_begin_temp(scratch);   /* inner: this call only */

    f64* flux = arena_push_array(scratch, f64, n + 1);
    compute_flux(state, flux, n);

    for (u64 i = 0; i < n; ++i)
        out_rhs[i] = -(flux[i + 1] - flux[i]) / dx;

    arena_end_temp(temp);                         /* flux buffer reclaimed */
}

void rk4_step(f64* y, u64 n, f64 dt, f64 dx, Arena* scratch)
{
    ArenaTemp step = arena_begin_temp(scratch);   /* outer: whole step */

    f64* k1  = arena_push_array(scratch, f64, n);
    f64* k2  = arena_push_array(scratch, f64, n);
    f64* k3  = arena_push_array(scratch, f64, n);
    f64* k4  = arena_push_array(scratch, f64, n);
    f64* tmp = arena_push_array(scratch, f64, n);

    eval_rhs(y, k1, n, dx, scratch);
    for (u64 i = 0; i < n; ++i) tmp[i] = y[i] + 0.5*dt*k1[i];
    eval_rhs(tmp, k2, n, dx, scratch);
    for (u64 i = 0; i < n; ++i) tmp[i] = y[i] + 0.5*dt*k2[i];
    eval_rhs(tmp, k3, n, dx, scratch);
    for (u64 i = 0; i < n; ++i) tmp[i] = y[i] + dt*k3[i];
    eval_rhs(tmp, k4, n, dx, scratch);

    for (u64 i = 0; i < n; ++i)
        y[i] += (dt/6.0) * (k1[i] + 2*k2[i] + 2*k3[i] + k4[i]);

    arena_end_temp(step);                         /* k1..k4, tmp all reclaimed together */
}
```

Each call to `eval_rhs` reuses the same bytes for `flux`, four times per step, without ever disturbing `k1`..`k4` — the outer `ArenaTemp` only unwinds once, after the full step. Allocate `scratch` once outside the time-stepping loop; no allocator calls happen inside it.

## Use Case: String allocations

Arena-backed `str8` results (`str8_push_copy`, `str8_push_fmt`, `str8_concat`,
`str8_join`, ...) are NUL-terminated by convention: `size` excludes the
terminator, but the byte past the end is always `'\0'`, so `(const char*)s.data`
can be handed to C APIs directly when the contents contain no embedded NULs.
A `str8` obtained by slicing (`str8_slice`, `str8_skip`, `str8_trim`, ...)
borrows into existing memory and carries no such guarantee — use
`c_str(arena, s)` to make a terminated copy.

```c
#include "aether/aether.h"

void string_example(void)
{
    /* Reserve 64 MB; debug vs release behavior follows arena_alloc defaults. */
    Arena* arena = arena_alloc(MB(64));

    /*----------------------------------------------*/
    /* Basic arena-backed strings                   */
    /*----------------------------------------------*/

    /* Literal to str8, then copy into the arena */
    str8 src = STR("hello, world");
    str8 s   = str8_push_copy(arena, src);

    /* Print using STR8_FMT / STR8_ARG */
    printf("s = " STR8_FMT "\n", STR8_ARG(s));

    /*----------------------------------------------*/
    /* Formatted strings (str8 and C strings)       */
    /*----------------------------------------------*/

    /* Create a formatted str8 backed by the arena */
    str8 message = str8_push_fmt(
        arena,
        "name= " STR8_FMT ", value=%d",
        STR8_ARG(s),
        42
    );

    printf("message = " STR8_FMT "\n", STR8_ARG(message));

    /* Create a formatted null-terminated C string on the arena */
    char* line = c_str_push_fmt(arena, "count = %d", 123);
    printf("line = %s\n", line);

    /*----------------------------------------------*/
    /* Lifetime management                           */
    /*----------------------------------------------*/

    /* When done with these strings, clear or pop the arena */
    arena_clear(arena);   /* or arena_pop_to(arena, mark) if you saved a mark */
    arena_release(arena); /* release the reserved region back to the OS */
}
```

### Format checking

`str8_fmt`, `str8_push_fmt`, `c_str_push_fmt`, `str8_list_push_fmt` and
`file_stream_write_fmt` are declared printf-like, so gcc and clang check each
call's arguments against a literal format string (`-Wformat`, part of `-Wall`);
MSVC checks them under `/analyze`. Two mistakes it catches that are otherwise
undefined behavior at run time:

- a `str8` passed to `%s`: a `str8` is a struct, not a `char*`. Print it with
  `STR8_FMT` / `STR8_ARG`, which also casts the length to the `int` that `%.*s`
  expects.
- a `u64` passed to `%d`: `u64` is `unsigned long long` on every platform, so
  `%llu` is always the right specifier.

A format that isn't a string literal can't be checked. clang warns when one is
passed with no arguments, even without warning flags; write `"%s", msg` instead.

## Memory Pool

For objects created and destroyed in arbitrary order — not the LIFO-only pattern `arena_pop`/`arena_pop_to` require — AETHER provides `Pool`: a fixed-size slot allocator with O(1) allocate (`pool_take`) and free (`pool_give`), backed by a free list threaded through the freed slots' own memory rather than a separate tracking structure.

> [!NOTE]
> A `Pool` owns its own backing `Arena` outright, created internally by `pool_alloc` — it never borrows a caller-managed arena, since anything else popping that arena could silently invalidate an outstanding pool slot with no diagnostic. Capacity is fixed at creation: `pool_take` returns `NULL` once every slot is taken and none have been given back, rather than growing further. A double-`give` (`give`ing the same slot twice) is caught by an assert in debug builds, but is not a safe no-op in release — see `docs/pool-design.md` for why that's a deliberate, not-yet-revisited tradeoff.

```c
typedef struct Pool
{
    Arena* arena;
    void*  free_head;
    u64    slot_size;
    u64    slot_align;
    u64    capacity;   /* total slots the reservation can hold */
    u64    taken;      /* currently outstanding (taken but not yet given) slots */
} Pool;
```

### API

| FUNCTION | DESCRIPTION |
| --- | --- |
| `pool_alloc(slot_size, slot_align, reserve_count)` | Reserve a backing arena sized for at least `reserve_count` slots (rounded up to page granularity) and return the `Pool` by value. `slot_size` is floored to `sizeof(void*)` and padded to a multiple of `slot_align`; `slot_align` is floored to `alignof(void*)` — both regardless of what was requested, since the free list needs the room and the alignment either way. |
| `pool_take(p)` | O(1): returns a recycled slot if the free list has one, otherwise carves a fresh slot from the reservation. `NULL` once exhausted and nothing has been given back. |
| `pool_give(p, slot)` | O(1): returns `slot` to the free list for reuse. `slot` must have come from `pool_take` on this same pool. |
| `pool_slots_free(p)` | `capacity - taken` — how many more slots `pool_take` can hand out before the reservation is exhausted. |
| `pool_clear(p)` | Resets the pool to empty — same reservation, every slot (taken or free) forgotten at once. The caller must not still be using any previously-taken slot afterward, same contract `arena_clear` already has. |
| `pool_release(p)` | Releases the pool's backing memory back to the OS. `p` itself is left zeroed (every field reads as empty), not just dangling. |

A connection pool that opens and closes connections in whatever order clients happen to disconnect — exactly the pattern `Arena` can't reclaim cleanly, since the connection that closes first isn't necessarily the one that was opened first:

```c
typedef struct Connection
{
    u64 socket_handle;
    u64 last_active_ms;
} Connection;

Pool connections = pool_alloc(sizeof(Connection), _Alignof(Connection), 64);

Connection* a = (Connection*)pool_take(&connections);
Connection* b = (Connection*)pool_take(&connections);
Connection* c = (Connection*)pool_take(&connections);
(void)a; (void)c;

/* b disconnects first, even though it wasn't opened last -- arena_pop
   couldn't reclaim this cleanly since a and c are still live */
pool_give(&connections, b);

/* the next take() reuses b's slot rather than growing the pool */
Connection* d = (Connection*)pool_take(&connections);
ASSERT(d == b);

printf("%llu of %llu slots free\n", pool_slots_free(&connections), connections.capacity);

pool_release(&connections);   /* connections.arena == NULL afterward */
```

## CLI Arguments

A flat `ArgSpec[]` table drives parsing of both positional and `--name`/`-alias` keyword arguments -- `--name=value` and `--name value` are both accepted. One entry per argument, each pointing at caller-owned storage:

```c
typedef struct ArgSpec
{
    str8    name;       /* "--keyword" or "DISPLAY NAME" (positional) */
    str8    alias;      /* optional short form, e.g. "-h"; {0} for none */
    ArgKind kind;       /* Flag / Str / U8..U64 / I8..I64 / F64 */
    void*   out;        /* caller-owned storage; type must match kind */
    str8    metavar;    /* placeholder shown in help, e.g. "path"; {0} derives one from kind */
    str8    help;       /* one-line description for help text */
    b8      positional;
    b8      required;   /* missing required positional/option fails args_parse; unused for Flag */
    b8      was_set;    /* written by args_parse: true if the user actually passed this */
} ArgSpec;
```

### API

| FUNCTION | DESCRIPTION |
| --- | --- |
| `args_has_flag(argc, argv, name, alias)` | Raw `argv` presence check, no `ArgSpec` table needed. For a `--help`/`--version` escape hatch that has to win regardless of what else is wrong on the command line -- check this *before* calling `args_parse`, not instead of it. |
| `args_has_option(argc, argv, name, alias, out_val)` | Same no-`ArgSpec` scope as `args_has_flag`, but for a value-taking option: hands back the raw `str8` value (`--name=value` or `--name value`, either syntax) instead of just a `b8`. No conversion or validation -- run your own `str8_to_*` on the result; that's the full `args_parse` tier's job. An empty or whitespace-only value is treated as not found at all. |
| `args_parse(argc, argv, specs, count, arena, out_err)` | Parses `argv` into every `ArgSpec.out`. Returns `false` on the first unrecognized option/positional, missing value, bad value for the `ArgKind`, or missing `required` entry. `arena`/`out_err` are both optional (`NULL` skips them) -- parsing succeeds or fails independently of whether the caller wants a diagnostic string back. |
| `args_validate(specs, count, arena, out_err)` | A *separate*, opt-in check against the `ArgSpec[]` table itself, not the parsed input -- duplicate `name`/`alias` across entries, a `NULL` `out` pointer, an out-of-range `kind`, or a required positional following an optional one (ordinal positional matching can't tell those apart at parse time). Meant to catch authoring mistakes once, e.g. from a test, not to run on every real invocation. |
| `args_help_text(arena, prog_name, specs, count)` | Renders a full help string: a `<REQUIRED>` / `[<optional>]` / `[--flag]` / `[--name=<VALUE>]` usage synopsis, then `ARGUMENTS`/`FLAGS`/`OPTIONS` sections with `(required)` called out explicitly. |

```c
typedef struct Args { b8 help; str8 input; f64 mach; } Args;

Args args = {0};
ArgSpec opts[] = {
    { STR("INPUT"),  {0},       ArgKind_Str,  &args.input, {0}, STR("input file"),        true, true },
    { STR("--help"), STR("-h"), ArgKind_Flag, &args.help,  {0}, STR("show this help")},
    { STR("--Mach"), STR("-M"), ArgKind_F64,  &args.mach,  {0}, STR("freestream Mach number (default: 0.1)")},
};

/* --help has to win even if a required argument is missing, or argv has an
   unrelated typo on it -- check for it before the real parse */
if (args_has_flag(argc, argv, STR("--help"), STR("-h")))
{
    str8 help = args_help_text(arena, STR("myprog"), opts, ARRAY_COUNT(opts));
    fwrite(help.data, 1, help.size, stdout);
    return 0;
}

str8 err = {0};
if (!args_parse(argc, argv, opts, ARRAY_COUNT(opts), arena, &err))
{
    fprintf(stderr, STR8_FMT "\n", STR8_ARG(err));
    return 1;
}
```

`args_validate` is meant for a test, not the call site above -- run it once against your own `opts` table to catch a duplicate alias or a `NULL` `out` pointer before it ever reaches a real user:

```c
ASSERT(args_validate(opts, ARRAY_COUNT(opts), arena, &err));
```

For a quick tool that doesn't want an `ArgSpec[]` table at all, `args_has_flag`/`args_has_option` work directly on raw `argv`, no table or arena involved:

```c
if (args_has_flag(argc, argv, STR("--verbose"), STR("-v"))) enable_logging();

str8 port_str = {0};
u16  port     = 8080; /* default */
if (args_has_option(argc, argv, STR("--port"), STR("-p"), &port_str))
{
    if (!str8_to_u16(port_str, &port)) { fprintf(stderr, "bad --port value\n"); return 1; }
}
```

## Atomics

AETHER provides a minimal set of 64-bit atomic operations with explicit memory ordering, `static inline` in the header:

```c
u64  atomic_load_acq_u64 (const u64* p);                       /* load with acquire ordering  */
void atomic_store_rel_u64(u64* p, u64 v);                      /* store with release ordering */
b8   atomic_cas_u64(u64* p, u64 expected, u64 desired);        /* compare-and-swap             */
```

A release store makes every memory operation before it visible before the store itself; an acquire load that observes the stored value is guaranteed to also observe everything the storing thread did first. This pairing is the building block for publish/consume patterns between two threads — it is what `RingBuffer` uses internally for its single-producer/single-consumer guarantee, and it is the right tool for simple cross-thread signals (a stop flag, a mode word) where a lock would be overkill.

`atomic_cas_u64` reads `*p`, and if it still equals `expected`, atomically replaces it with `desired` and returns `true`; otherwise `*p` is left untouched and it returns `false`. It's the tool for "claim this value once, whoever gets there first wins" — iris's `socket_close` and hermes's `serial_close` both use the same pattern to make handle teardown race-safe if two threads ever call close on the same shared handle:

```c
u64 h = atomic_load_acq_u64(&p->handle);
if (!h) return;                                  /* already closed */
if (!atomic_cas_u64(&p->handle, h, 0)) return;    /* lost the race -- someone else is closing it */
os_close_the_handle(h);                           /* only the winner reaches this line */
```

The implementation sits on compiler intrinsics (`__iso_volatile` loads/stores plus a per-arch barrier on MSVC x64/ARM64; `__atomic` builtins on GCC/Clang), so there is no `<stdatomic.h>` / `<atomic>` dependency and the same functions compile as both C and C++. A 64-bit target is required and enforced with a compile-time assert.

## Timers

AETHER provides `time_mark`/`time_elapsed_sec` for one-off measurements, and `HighResTimer` for fixed-rate loop pacing (a physics step, a network tick, a render loop).

```c
u64 time_mark(void);
f64 time_elapsed_sec(u64 start, u64 end);

typedef struct HighResTimer
{
    u64   period_ticks;
    u64   next_deadline;
    u64   overrun;
    u64   spin_margin;
    u64   wake_time;   /* timestamp wait() actually returned at, comparable to time_mark() */
    u64   lateness;    /* wake_time - target deadline; 0 on a perfectly on-time wake        */
    void* os_timer;
    b32   armed;
} HighResTimer;
```

### API

| FUNCTION                          | DESCRIPTION                                                                                   |
| ---------------------------------- | ----------------------------------------------------------------------------------------------- |
| `high_res_timer_alloc(hz)`        | Allocate the OS timer resource and set the tick rate. The clock is **inert** — `wait` is a safe no-op until `arm` is called. |
| `high_res_timer_set_rate(&t, hz)` | Change the tick rate. Only updates the period; does not resync phase, so an in-flight loop isn't disturbed by a rate change. |
| `high_res_timer_arm(&t)`          | Start (or restart) the pacing clock: syncs the deadline to now and clears `overrun`. Returns the start-of-clock timestamp (comparable to `time_mark()`), so callers don't need to reach into `HighResTimer.next_deadline`. |
| `high_res_timer_create(hz)`       | `alloc` + `arm` in one call, for the common case where the clock should start ticking immediately. |
| `high_res_timer_wait(&t)`         | Block until the next deadline. Returns the number of periods missed (`0` if on time, or if called on a timer that hasn't been armed). |
| `high_res_timer_release(&t)`      | Release the OS timer and zero the struct.                                                     |

> [!NOTE]
> `wait` blocks in two stages: an OS sleep for the coarse remainder of the interval, then a short spin (`spin_margin`, ~1ms of ticks) for the final approach — sleeping the whole interval would overshoot by however coarse the scheduler quantum is (~15.6 ms on Windows).

Allocate the resource at startup, but defer starting the clock until the caller actually enters a timed loop:

```c
HighResTimer t = high_res_timer_alloc(60.0);   /* resource ready, not yet ticking */

/* ... arbitrary startup work, no clock running ... */

high_res_timer_arm(&t);                        /* clock starts now */
while (running)
{
    /* ... one frame of work ... */
    u64 missed = high_res_timer_wait(&t);
    if (missed) { /* fell behind; missed full periods */ }
}
high_res_timer_release(&t);
```

For the common case where the loop starts immediately, `high_res_timer_create(hz)` collapses `alloc` + `arm` into one call.

## Threads

AETHER provides a minimal OS-thread API — create, join, priority, yield, sleep — enough to put a producer and a consumer on their own threads without pulling in `<threads.h>` / `<thread>` or pthreads.

```c
typedef int (*thread_fn)(void* user);
typedef struct Thread { void* handle; } Thread;
```

### API

| FUNCTION                    | DESCRIPTION                                                                                   |
| --------------------------- | ---------------------------------------------------------------------------------------------- |
| `thread_create(fn, user)`   | Start a thread running `fn(user)`. Returns a `Thread` by value; `handle == NULL` on failure (or if `fn` is `NULL`). |
| `thread_join(&t, &code)`    | Wait for the thread to finish, optionally receive its return value, then close and `NULL` the handle. Returns `b8` — `false` for a `NULL`/already-joined thread, so joining twice is safe, not UB. |
| `thread_set_priority(&t, p)` | Map `ThreadPriority_Normal` / `_High` / `_TimeCritical` onto the OS scheduler priority. Returns `b8` success. |
| `thread_set_affinity(&t, core_index)` | Pin the thread to one logical processor (`0`..`63`). Returns `b8` success; rejects `core_index >= 64`. |
| `thread_yield()`            | Offer the rest of the timeslice to another ready thread (used in spin-wait loops).             |
| `thread_sleep_ms(ms)`       | Sleep for `ms` milliseconds; `thread_sleep_ms(0)` yields instead.                              |
| `process_set_priority_class(c)` | Map `ProcessPriorityClass_Normal` / `_High` / `_Realtime` onto the whole process's OS scheduler priority class. Returns `b8` success. `_Realtime` can starve the whole system if a thread in it spins — use deliberately. |

The start arguments are handed off with an acquire/release handshake: `thread_create` does not return until the new thread has copied `fn` and `user` out of the caller's frame, so they may safely live on the caller's stack — no heap allocation is needed (or performed) to launch a thread.

> [!NOTE]
> `thread_sleep_ms` uses a high-resolution waitable timer (Windows 10 1803+), giving ~millisecond accuracy without touching the global timer resolution (`timeBeginPeriod`). On older systems it degrades to plain `Sleep`, whose granularity is the scheduler tick (~15.6 ms).

A typical worker with a stop flag ties the atomics and thread APIs together:

```c
typedef struct Worker { u64 stop; } Worker;

static int worker_main(void* user)
{
    Worker* w = (Worker*)user;
    while (!atomic_load_acq_u64(&w->stop))
    {
        /* ... do work ... */
        thread_yield();
    }
    return 0;
}

Worker w = {0};
Thread t = thread_create(worker_main, &w);   /* &w on the stack is fine */
if (!t.handle) { /* creation failed */ }

/* ... main thread does its own work ... */

atomic_store_rel_u64(&w.stop, 1);   /* signal: everything written before
                                       the store is visible to the worker */
int code = 0;
thread_join(&t, &code);             /* wait, reap exit code, close handle */
```

## Console Signal

AETHER wraps `SetConsoleCtrlHandler` so Win32 never has to leak into application code for the one thing most programs need it for: a clean way to catch Ctrl+C and shut down gracefully.

```c
typedef void (*console_signal_fn)(void* user);

b8   console_signal_install(console_signal_fn fn, void* user);
void console_signal_uninstall(void);
```

Ctrl+C, Ctrl+Break, console-close, logoff, and shutdown all invoke the same `fn(user)` — AETHER does not distinguish between them, since every known use treats all five identically ("something external wants this process to stop"). Only one handler may be installed at a time; a second `console_signal_install` while one is active returns `false`.

> [!NOTE]
> `fn` runs on an OS-created thread that is neither the calling thread nor any AETHER `Thread`, and it can fire concurrently with anything else in the process. Keep it to the bare minimum — a flag set via `atomic_store_rel_u64`, nothing that allocates or blocks — the same discipline as a POSIX signal handler, even though Win32 doesn't mechanically enforce it. `CTRL_CLOSE_EVENT`/`CTRL_LOGOFF_EVENT`/`CTRL_SHUTDOWN_EVENT` carry a real termination grace period (historically a few seconds) regardless of what `fn` does — whatever shutdown sequence it triggers needs to finish quickly.

Pairs naturally with the atomics/threads example above — the handler sets the same kind of stop flag a worker thread already polls:

```c
static void on_signal(void* user)
{
    atomic_store_rel_u64(&((Worker*)user)->stop, 1);   /* tiny: flag-set only */
}

Worker w = {0};
Thread t = thread_create(worker_main, &w);
console_signal_install(on_signal, &w);

/* ... */

int code = 0;
thread_join(&t, &code);
console_signal_uninstall();
```

## Ring Buffers

AETHER provides a fixed-capacity **ring (circular) buffer** for byte streams — a single-producer / single-consumer FIFO that is safe across two threads without locks, useful for pipes, logging, and telemetry.

It uses the *virtually-mirrored* (a.k.a. "magic") layout: the buffer reserves twice its capacity of address space and maps the **same physical pages** into both halves. A read or write that crosses the end of the buffer therefore wraps automatically, so any span up to the full capacity is always a **single `memcpy`** and `ring_buffer_peek` can hand back **one contiguous view even when the data straddles the seam** — no split-at-the-boundary bookkeeping.

> [!NOTE]
> Ring buffers require Windows 10 version 1803 or newer (`VirtualAlloc2` / `MapViewOfFile3`). These are resolved at runtime, so there is **no extra link dependency** — but on an older OS the entry points are unavailable and `ring_buffer_alloc` **panics** (`FATAL`) like any other allocation failure. Gate the call yourself if you need to degrade gracefully on those platforms.

The requested capacity is rounded up to a power of two that is at least the OS allocation granularity (64 KiB on Windows). This keeps index wrapping a cheap mask and satisfies the placeholder-mapping alignment rules.

### Layout

| FIELD    | DESCRIPTION                                                      |
| -------- | ---------------------------------------------------------------- |
| read     | Monotonically increasing read cursor (masked by `size` on access) |
| write    | Monotonically increasing write cursor (masked by `size` on access) |
| reserved | Length of the outstanding `reserve()`, or `0` if none            |
| base     | Base of the lower mapped view (the mirror lives at `base + size`) |
| size     | Capacity in bytes (power of two ≥ allocation granularity)        |

`read` and `write` are ever-increasing counters; bytes available to read is simply `write - read`, and free space is `size - (write - read)`. They are masked to an index only at the moment of access, which keeps "full" and "empty" unambiguous and stays correct across 64-bit overflow.

`read` is mutated only by the consumer thread; `write`/`reserved`/`base`/`size` only by the producer thread (or not at all, after `alloc`). The struct is laid out and cache-line aligned (`AETHER_ALIGN`, `AETHER_CACHE_LINE_SIZE`) so `read` lands on its own 64-byte line, separate from the producer-owned fields — this avoids false sharing between the two threads on every push/pop.

### API

| FUNCTION                     | DESCRIPTION                                                                                  |
| ----------------------------- | --------------------------------------------------------------------------------------------- |
| `ring_buffer_alloc`           | Reserve + map the mirrored region and return the `RingBuffer` by value. **Panics** (`FATAL`) on any failure (incl. pre-1803 Windows). |
| `ring_buffer_available`       | Bytes currently ready to read (`write - read`).                                              |
| `ring_buffer_write`           | Copy `len` bytes in. Rejects (returns `false`) if `len` exceeds free space or total capacity. |
| `ring_buffer_reserve`         | Return a writable `bytes` span of `len` bytes without publishing it. `{0}` if `len` exceeds free space/capacity, or a reservation is already outstanding. |
| `ring_buffer_commit`          | Publish `len <= reserved` bytes from the outstanding reservation, advancing the write cursor. `false` if nothing is reserved or `len` exceeds it. |
| `ring_buffer_cancel_reservation` | Drop the outstanding reservation without publishing anything.                             |
| `ring_buffer_peek`            | Return a contiguous `view` of `len` bytes **without** consuming. `{0}` if `len` unavailable. |
| `ring_buffer_read`            | Copy `len` bytes out and advance the read cursor. Returns `false` if `len` unavailable; `len == 0` succeeds as a no-op. |
| `ring_buffer_advance_read`    | Advance the read cursor by `len` **without** copying (zero-copy consume). `false` if `len` exceeds available. |
| `ring_buffer_release`         | Unmap both views, free the reservation, and zero the struct.                                 |

```c
/* rounded up to a power of two >= 64 KiB; panics on failure */
RingBuffer rb = ring_buffer_alloc(KB(64));

/* producer: write the whole span or nothing.
   returns false if there isn't room — apply backpressure or drop */
u8 frame[1024];
if (!ring_buffer_write(&rb, frame, sizeof(frame)))
{
    /* buffer full */
}

/* consumer: inspect before committing to a read */
view head = ring_buffer_peek(&rb, sizeof(frame));
if (head.size)
{
    /* head.data is ONE contiguous span even when the logical data wraps
       the end of the buffer — the mirror makes the seam invisible */
    parse(head.data, head.size);

    u8 sink[1024];
    ring_buffer_read(&rb, sink, head.size);   /* now advance the read cursor */
}

ring_buffer_release(&rb);                      /* unmap + zero the struct */
```

### Zero-copy consume: `peek` → `advance_read`

For a sink that can read straight from the buffer — e.g. a socket `send()` — skip the copy entirely: `peek` a contiguous span, hand its pointer to the consumer, then advance the read cursor by however much was actually consumed.

```c
/* point the socket straight at the buffer; no intermediate copy */
view v = ring_buffer_peek(&rb, ring_buffer_available(&rb));
if (v.size)
{
    i64 n = send(sock, (const char*)v.data, (int)v.size, 0);  /* may accept < v.size */
    if (n > 0)
        ring_buffer_advance_read(&rb, (u64)n);                /* advance by what was sent */
}
```

Two things make this safe and convenient:

- **One `send()` covers wrapped data.** `peek` returns a *single contiguous* span even when the logical bytes straddle the seam (the mirror), so there is never any need for scatter/gather (`iovec`) to handle the wrap.
- **The span stays valid for the whole call.** The producer can never write past the read cursor, and you do not advance `read` until *after* `send()` returns — so the producer cannot overwrite the in-flight bytes. Advancing by the returned count (not by what you peeked) also handles partial sends correctly. The general rule: a peeked view is valid only until the matching `advance_read` — after that the producer may overwrite those bytes, so never touch a view past that point.

> [!NOTE]
> The buffer is thread-safe for **exactly one producer thread and one consumer thread** — the `read`/`write` cursors are published with acquire/release atomics, so this pairing needs no external locking. More than one producer or more than one consumer requires external synchronization. `reserve`/`commit`/`cancel_reservation` additionally support only **one outstanding reservation at a time** on the producer side — call `commit` (or `cancel_reservation`) before the next `reserve`.

### Reserve/commit: fill in place, then publish

When a message is built up from several pieces — a header written after the payload's length is known, say — `reserve` avoids staging into a temporary buffer first: get a pointer to the next `len` bytes, fill it in any order, then `commit` to publish. Nothing is visible to the consumer (`ring_buffer_available` doesn't move) until `commit` runs.

```c
bytes msg = ring_buffer_reserve(&rb, sizeof(Header) + payload_len);
if (!msg.data)
{
    /* not enough room; try later or apply backpressure */
}
else
{
    memcpy(msg.data + sizeof(Header), payload, payload_len);   /* payload first: */
    Header* h = (Header*)msg.data;                              /* length is known now */
    h->payload_len = payload_len;

    ring_buffer_commit(&rb, sizeof(Header) + payload_len);      /* publish both at once */
}
```

`commit` may publish fewer bytes than were reserved — reserve a worst-case size and commit only what was actually used:

```c
bytes scratch = ring_buffer_reserve(&rb, MAX_MSG_SIZE);
u64 used = encode(scratch.data, MAX_MSG_SIZE, ...);
ring_buffer_commit(&rb, used);                 /* unused tail of the reservation is discarded */
```

If the message can't be completed after all (an encode error, say), `ring_buffer_cancel_reservation(&rb)` drops it without touching `write` — the freed span is available to the next `reserve`.

`ring_buffer_write` is implemented on top of this same `reserve` + `commit` pair, so both paths share one definition of "is there room" — there is no separate check to fall out of sync.

## Vector Math

AETHER provides fixed-size `f32` vector types for graphics-style math — positions, directions, normals, colors, texture coordinates — passed by value and inlined (`AETHER_INLINE` in the header) into the hot per-vertex/per-frame code that calls them:

```c
vec2 /* { x,y } or { u,v } */
vec3 /* { x,y,z } or { r,g,b }, plus vec2 sub-views .xy/.yz */
vec4 /* { x,y,z,w } or { r,g,b,a }, plus .xy/.yz/.xyz/.rgb sub-views */

vec3_add / vec3_sub / vec3_mul / vec3_div (componentwise) / vec3_scale / vec3_negate
vec3_dot / vec3_cross (vec3 only)
vec3_mag_sq / vec3_magnitude / vec3_normalize
vec3_lerp
vec3_eq (exact) / vec3_eq_approx (Euclidean tolerance)
```
`vec2_*`/`vec4_*` mirror the same shape (no `cross` outside `vec3`).

Each type is a bare `union`, not a struct wrapping one — `x`, `r`, and `e[0]` are three names for the same four bytes, so writing through one and reading through another is always up to date, no copy involved:

```c
vec3 v = {0};
v.x = 1.0f; v.y = 2.0f; v.z = 3.0f;

v.r == 1.0f;        /* true -- same storage as .x */
v.e[0] == 1.0f;     /* true -- same storage as .x */
v.xy.x == 1.0f;     /* true -- the leading two components as a vec2 view */
```

> [!NOTE]
> The anonymous-struct members that make this possible are standard C11 but not standard C++ (a universally-supported GNU/MS extension in practice, but not ISO C++). `tests/verify_cxx11.cpp` accepts this as a deliberate, documented exception — it builds under `-pedantic` (warn) rather than `-pedantic-errors` (fail) on GCC/Clang, and MSVC's `/permissive-` never gated this extension in the first place. See `docs/vec-math-design.md` decision 3 for the full rationale.

`normalize` on a zero-length vector is a decided case, not an accident: it `AETHER_ASSERT_`s in a debug build, and falls through to `{NaN, NaN, NaN}` in release (`1.0f/0.0f` → `+inf`, `0.0f*inf` → `NaN`) rather than leaving the result to whatever the division happens to produce.

```c
vec3 a = {1, 0, 0}, b = {0, 1, 0};
vec3 up = vec3_normalize(vec3_cross(a, b));   /* {0, 0, 1} */

vec3 start = {0,0,0}, end = {10,0,0};
vec3 mid   = vec3_lerp(start, end, 0.5f);     /* {5,0,0}, exact at t=0 and t=1 */
```

`vec4` additionally carries an SSE2/NEON SIMD backing — a `.simd` union member that every `vec4_add`/`sub`/`mul`/`div`/`scale`/`negate`/`dot`/`lerp` call routes through automatically, selected by architecture at compile time (`vec2`/`vec3` stay scalar; `vec3` doesn't fit a 128-bit lane without either breaking its own layout guarantee or risking an out-of-bounds load). Define `AETHER_NO_SIMD` before including the header to force the plain scalar fallback instead — for stepping through non-vectorized code in a debugger, or comparing scalar and SIMD results against each other, matching the existing `AETHER_NO_ASSERT`-style opt-out convention. Benchmarked before trusting it: no measurable win for a single `vec4` computed serially (SIMD's advantage needs independent, batchable work to show up at all), but a consistent ~2.4–2.7x speedup processing an array of independent `vec4`s — see `docs/vec-math-design.md` decisions 14–15 for the methodology and the numbers.

See `docs/vec-math-design.md` for the full rationale (naming, the union-vs-struct-wrapper choice, why `uv` means texture coordinates here and not velocity, the `f32_sqrt`/`f64_sqrt`/trig compiler-builtin wrappers that keep `magnitude` from needing a `libm` link on Linux) — `mat4`/`quat` types exist with `identity`/`mul`/`mul_vec4` implemented; the rest of that draft surface (`transpose`/`inverse`/`translate`/`scale`/`rotate`/`perspective`/`look_at`, `mat3`, most of `quat`) is declared but not yet implemented, pending the next design pass.

# IRIS

***lightweight sockets on top of aether***

IRIS is a small single-header networking library. It provides blocking IPv4 socket primitives — TCP listen/accept/connect/send/recv and UDP send/recv — built around one pattern: a dedicated network thread that a coordinator cancels by closing its socket, rather than a non-blocking/poll loop.

## IRIS Requirements

Single-header, **no link-time dependencies** — `ws2_32.dll` is resolved and loaded at runtime (`LoadLibraryExW` + `GetProcAddress`, pinned by `net_init`), mirroring aether's own `VirtualAlloc2` pattern; nothing in the build links `ws2_32` directly. Requires aether. Currently **Windows-only** — non-Windows branches are labeled `#error` stubs pending the POSIX port.

## IRIS Integration

```c
#define AETHER_IMPLEMENTATION
#define IRIS_IMPLEMENTATION
#include "iris/iris.h"
```

`IRIS_STATIC` / `IRIS_BUILD_DLL` / `IRIS_DLL` mirror aether's linkage defines exactly.

## Networking

Call `net_init()` once from `main`, before any other iris call and before any thread that touches sockets starts; mirror it with `net_shutdown()` at exit. Not reference-counted, not thread-safe — this is iris's one process-wide side effect.

```c
typedef struct NetAddr { u8 ip[4]; u16 port; } NetAddr;  /* ip wire-order, port host-order */
typedef struct Socket  { u64 handle; } Socket;            /* {0} = invalid */

typedef u8 NetResult;
enum NetResult_ { NetResult_OK = 0, NetResult_Closed, NetResult_Error };
```

### API

| FUNCTION | DESCRIPTION |
| --- | --- |
| `net_addr(a,b,c,d,port)` / `net_addr_any(port)` / `net_addr_loopback(port)` | Build a `NetAddr` from literal octets, `0.0.0.0`, or `127.0.0.1`. |
| `net_addr_parse(dotted_quad, port, &out)` | Numeric-only parse (no DNS); rejects garbage/out-of-range octets. |
| `net_addr_parse_hostport(s, default_port, &out)` | Parse `"host[:port]"` — `host` is a dotted quad or `"localhost"`; an omitted `:port` falls back to `default_port`. Still numeric-only, no DNS beyond the `localhost` special case. |
| `net_addr_to_cstr(addr, buf, buf_size)` / `net_addr_to_str8(arena, addr)` | Format a `NetAddr` as `"a.b.c.d:port"` — into a caller-owned buffer (`snprintf`-style `u32` length return, safely truncates) or an arena-backed `str8`. |
| `socket_valid(s)` / `socket_close(&s)` | Check / release a socket. `socket_close` is safe to call from another thread while `s` is blocked inside `tcp_accept`/`tcp_recv`/`tcp_send` — this is how a coordinator cancels a network thread. |
| `socket_local_addr(s, &out)` | `getsockname` — resolves which local address/port the OS actually bound, needed to discover an ephemeral port after `udp_open`/`tcp_listen` with port `0`. |
| `tcp_listen(addr, backlog)` | Bind + listen. `{0}` on failure. |
| `tcp_accept(listener, &out_peer)` | Blocks until a connection arrives. `{0}` only on cancellation or a hard failure — never "nobody pending yet". |
| `tcp_connect(addr)` | Blocking handshake. `{0}` on failure. |
| `tcp_send(s, src, len, &out_sent)` / `tcp_recv(s, buf, cap, &out_recv)` | Blocking; `src` is a raw `const void*` (no wrapper struct, no cast needed for e.g. a `const char*`). Partial sends report `out_sent < len` rather than retrying internally — callers doing zero-copy sends drive their own retry. |
| `udp_open(bind_addr)` | Bind a UDP socket. `{0}` on failure. |
| `udp_send_to(s, to, src, len)` / `udp_recv_from(s, buf, cap, &out_recv, &out_from)` | Blocking; datagrams send whole or not at all — an oversized datagram is `NetResult_Error`, never a partial count. `udp_recv_from` fills the sender's address. |

> [!NOTE]
> There is no non-blocking mode and no readiness-polling API. Each socket is owned by exactly one thread doing blocking I/O on it; a coordinator cancels it by calling `socket_close` from the outside. See `docs/iris-networking-design.md` for the reasoning.

```c
int network_thread_fn(void* user)
{
    Socket* listener = (Socket*)user;
    NetAddr peer;
    Socket client = tcp_accept(*listener, &peer);   /* blocks */
    if (!socket_valid(client)) return 0;              /* cancelled or hard failure */

    u8 buf[512]; u64 got = 0;
    if (tcp_recv(client, buf, sizeof(buf), &got) == NetResult_OK) { /* ... */ }

    socket_close(&client);
    return 0;
}

net_init();
Socket listener = tcp_listen(net_addr_any(23), 1);
Thread t = thread_create(network_thread_fn, &listener);

/* ... shutdown ... */
socket_close(&listener);   /* unblocks tcp_accept from another thread */
thread_join(&t, NULL);
net_shutdown();
```

A UDP round trip is the same shape, without the listen/accept step:

```c
NetAddr addr_a = net_addr_loopback(9000);
NetAddr addr_b = net_addr_loopback(9001);

Socket sock_a = udp_open(addr_a);
Socket sock_b = udp_open(addr_b);

const char* msg = "hello";
udp_send_to(sock_a, addr_b, msg, strlen(msg));

u8 buf[64]; u64 got = 0; NetAddr from = {0};
udp_recv_from(sock_b, buf, sizeof(buf), &got, &from);   /* from == addr_a */
```

# HERMES

***low-level RS232/RS485 serial I/O on top of aether***

HERMES is a small single-header serial port library. It provides blocking open/close/read/write over a real serial link — baud/parity/stop-bit configuration and RS485 TX/RX turnaround are hermes's job; message framing and encoding are left entirely to caller code.

## HERMES Requirements

Single-header, **no link-time dependencies** — Requires aether. Currently **Windows-only**.

## HERMES Integration

```c
#define AETHER_IMPLEMENTATION
#define HERMES_IMPLEMENTATION
#include "hermes/hermes.h"
```

`HERMES_STATIC` / `HERMES_BUILD_DLL` / `HERMES_DLL` mirror aether's linkage defines exactly.

## Serial Communication

```c
typedef struct SerialPort { u64 handle; } SerialPort; /* {0} = invalid */

typedef struct SerialConfig
{
    u32               baud;
    SerialParity      parity;       /* None (default) / Even / Odd     */
    SerialStopBits    stop_bits;    /* One (default) / OneFive / Two   */
    SerialMode        serial_mode;  /* RS232 (default) / RS485         */
    SerialTimeoutMode timeout_mode; /* Block (default) / Timeout / Poll */
    u32               timeout_ms;   /* only meaningful when timeout_mode == Timeout */
} SerialConfig;

typedef u8 SerialResult;
enum SerialResult_ { SerialResult_OK = 0, SerialResult_Timeout, SerialResult_Error };
```

### API

| FUNCTION | DESCRIPTION |
| --- | --- |
| `serial_open(device, cfg)` | Open + configure a port, e.g. `SerialConfig cfg = {0}; cfg.baud = 9600; serial_open(STR("COM10"), cfg);`. `{0}` on failure. |
| `serial_valid(p)` / `serial_close(&p)` | Check / release a port. |
| `serial_read(p, buf, cap, &out_recv)` | Blocking behavior follows the port's configured `SerialTimeoutMode`, set once at `open`: `Block` waits for `cap` bytes indefinitely, `Timeout` waits up to `timeout_ms`, `Poll` returns immediately with whatever's already buffered. Partial reads are normal, always check `out_recv`. `SerialResult_Timeout` (not an error) if nothing arrived — including a `Poll` call that found nothing waiting. |
| `serial_write(p, src, len, &out_sent)` | Blocking send. RS485 TX/RX turnaround is handled by the driver (`RTS_CONTROL_TOGGLE`, set once at `open`) — `serial_write` itself is identical for RS232 and RS485. |

> [!NOTE]
> Every `SerialConfig` field defaults to its most common setting at `0` — `None`/`One`/`RS232`/`Block` — so a zero-filled config beyond `baud` is already valid: `SerialConfig cfg = {0}; cfg.baud = 9600;` is a complete, correct 8N1 RS232 configuration that blocks indefinitely on read until `cap` bytes arrive.

A round trip with an instrument on the other end of the link:

```c
SerialConfig cfg = {0};
cfg.baud         = 9600;
cfg.timeout_mode = SerialTimeoutMode_Timeout;
cfg.timeout_ms   = 1000;
SerialPort   dev = serial_open(STR("COM10"), cfg);
if (!serial_valid(dev)) { /* port missing or busy */ }

const char* cmd = "READ?\r\n";
u64 sent = 0;
serial_write(dev, cmd, strlen(cmd), &sent);

char         buf[64] = {0};
u64          got     = 0;
SerialResult r       = serial_read(dev, buf, sizeof(buf), &got);
if (r == SerialResult_OK && got > 0)
{
    /* buf[0..got) holds whatever the instrument sent back --
       parsing/framing is entirely up to caller code */
}

serial_close(&dev);
```
