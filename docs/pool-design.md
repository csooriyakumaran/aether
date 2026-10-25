# Design: `Pool` — Fixed-Size Slot Allocator

Status: **Not implemented. Planning only** (drafted 2026-10-23, revised
2026-10-24 after identifying a correctness hazard in the original
arena-sharing approach — see Decision 2). No code written against this
doc yet.

## Motivation

Surfaced while designing `aether-gfx.h`'s `GfxWindow`'s platform storage
(see `docs/aether-gfx-design.md` decision 10): once multi-window support
is real, each window's platform-specific state needs to be allocated and
freed in **arbitrary order** — close window 2 of 4 while 1/3/4 stay open.
`Arena` can't do this cleanly: it only reclaims LIFO (`arena_pop`/
`arena_pop_to`) or all-at-once (`arena_release`/`arena_clear`), so freeing
a slot that isn't the most recent allocation strands it until the whole
arena goes away.

The underlying shape — "many same-size objects, created and destroyed in
arbitrary order, no fragmentation possible because every slot is the same
size" — is general, not gfx-specific. It belongs in `aether.h` core as its
own primitive, the same way `Arena` and `RingBuffer` already do, so any
future consumer (gfx windows, a thread-pool's task slots, an entity
system) can reuse it instead of reinventing a free list.

## Scope

**In scope:** O(1) allocate ("take") and O(1) free ("give") of fixed-size,
fixed-alignment slots, backed by memory the `Pool` owns outright,
single-threaded.

**Non-goals:**
- Variable-size allocations (that's what `Arena` or a real allocator is
  for — `Pool` is strictly one fixed `slot_size` per instance).
- Thread-safety / concurrent take-give from multiple threads (`RingBuffer`
  is the concurrency-safe primitive in this library; `Pool` follows
  `Arena`'s single-threaded-only precedent instead).
- Defragmentation / compaction — meaningless here since every slot is the
  same size; there's nothing to compact.
- Sharing its backing memory with anything outside the pool — a `Pool`
  never borrows a caller-managed `Arena` (or any other allocator) that
  something else might independently push to or pop. See Decision 2 for
  why this is unsafe, not just unnecessary.
- Diagnostics (live-slot counts, leak detection) — see Open Questions.

## Requirements

| # | requirement |
|---|-------------|
| R1 | `pool_take`/`pool_give` are O(1), independent of call order |
| R2 | No fragmentation: homogeneous slot size per `Pool` instance |
| R3 | `Pool` owns its backing memory outright — nothing outside the pool can push to or pop the memory backing it, since that would silently invalidate live slots (Decision 2) |
| R4 | Single-threaded only, matching `Arena`'s existing threading model |
| R5 | Backing storage reserves at least a caller-specified minimum capacity (in slots) up front, possibly rounded up for allocation granularity (Decision 3) |

## Public API (draft)

```c
typedef struct Pool
{
    Arena* arena;      /* owned by the pool, created internally -- see Open Questions for Arena-backed vs. direct-OS-backed */
    void*  free_head;  /* intrusive: first sizeof(void*) bytes of each free slot IS the link */
    u64    slot_size;  /* padded up to a multiple of slot_align -- see Decision 4 */
    u64    slot_align; /* MAX(caller's requested alignment, alignof(void*)) -- see Decision 4 */
    u64    capacity;   /* actual reserved slot count; >= the minimum requested, rounded up for allocation granularity */
} Pool;

AETHER_API Pool  pool_alloc(u64 slot_size, u64 slot_align, u64 min_capacity);
AETHER_API void  pool_release(Pool* p);           /* tears down the pool's own backing memory */
AETHER_API void* pool_take(Pool* p);              /* pop free_head, or carve a fresh slot from the pool's own reserved capacity */
AETHER_API void  pool_give(Pool* p, void* slot);  /* push slot back onto free_head */
```

## Decisions and rationale

1. **Naming: `take`/`give` for the per-slot operations, not `push`/`pop`.**
   Mirroring `Arena`'s `push`/`pop` verbs would be actively misleading: in
   a free-list, "push a slot onto the list" *is* the free operation and
   "pop one off" *is* the allocate operation — the opposite of what
   `arena_push`/`arena_pop` mean (push = allocate, pop = deallocate). Two
   primitives in the same header using the same verb pair for opposite
   meanings is a real foot-gun. `take`/`give` is unambiguous, unused
   vocabulary elsewhere in the header. Note this is a different question
   from the *whole-pool* teardown function, `pool_release` (Decision 2) —
   using "release" there is exactly consistent with `arena_release`'s
   existing meaning ("destroy the whole thing"), just applied to `Pool`
   instead of `Arena`. The earlier draft of this doc rejected "release" as
   a name for giving back *one slot* specifically to avoid colliding with
   that meaning; now that `Pool` has a real whole-pool teardown function,
   `pool_release` is the right name for it, not a collision.

2. **`Pool` owns its backing memory outright — it does not borrow a
   caller-managed `Arena`.** Originally drafted the other way
   (`pool_alloc(Arena* arena, ...)`, reusing whatever arena the caller
   already had lying around), but that shape is unsafe the moment the same
   arena is used for anything else. Concretely: if unrelated code pushes
   to the shared arena after the pool has taken a slot, and later
   something pops the arena back to reclaim *that* unrelated allocation,
   the pop also silently invalidates any pool slot sitting after the pop
   target — the arena has no concept of "the pool still holds a live
   reference past this point." It doesn't fail at the point of the pop
   either: the dangling slot's memory just becomes fair game for the next
   unrelated `arena_push`, so two unrelated pieces of code end up silently
   aliasing the same bytes, discovered later (if at all) as corruption far
   from the actual cause.

   The general principle: a `Pool`'s entire purpose is handing out slots
   with *unbounded, arbitrary-order* lifetimes — the opposite of what an
   arena pop can safely coexist with ("everything after this mark is
   dead, no one holds a reference past here"). Those two guarantees cannot
   both hold if they share one bump region. The fix is to rule the hazard
   out structurally rather than by caller discipline: `Pool` creates its
   own private backing memory in `pool_alloc` and tears it down in
   `pool_release`, so nothing outside the pool ever gets a reference
   capable of popping it.

3. **`capacity`: a minimum-guaranteed slot count, not necessarily the
   exact count reserved.** `pool_alloc(slot_size, slot_align,
   min_capacity)` reserves *at least* `min_capacity` slots' worth of
   backing memory up front. This follows directly from Decision 2: once
   `Pool` can no longer grow by cheaply bumping one slot at a time from
   someone else's long-lived arena, it has to reserve its own address
   range, so doing that once, sized generously, is the natural shape —
   mirroring `Arena`'s own reserve-once/commit-as-needed model rather than
   inventing a new growth story. The actual reservation may exceed
   `min_capacity * slot_size`, rounded up to whatever granularity the
   backing mechanism wants (a page, Windows' 64 KiB allocation
   granularity, or an internal `Arena`'s own commit granularity — see Open
   Questions). `capacity` on `Pool` records the real, rounded-up slot
   count actually available, not an echo of what was requested.

4. **Where `slot_align` actually matters — two separate reasons, easy to
   conflate with `capacity`'s rounding but solving a different problem.**

   (a) The free-list link itself is a `void*` written into a free slot's
   first bytes (the intrusive-list mechanism `take`/`give` are built on).
   That store/load needs `alignof(void*)` regardless of what the caller
   asked for — so `pool_alloc` silently raises
   `slot_align = MAX(requested_align, alignof(void*))` before doing
   anything else with it, so this can never be violated even for a caller
   who only cares about byte-aligned data.

   (b) The caller's own data needs *its* natural alignment once a slot is
   taken and actually used for something — this is the half the caller's
   requested `slot_align` argument is actually for.

   Given a base address that *is* aligned to `slot_align`, every
   subsequent slot (`base + i * slot_size`, for every `i`) stays aligned
   too, automatically — adding a multiple of an aligned stride to an
   aligned base preserves alignment — *as long as `slot_size` itself is a
   multiple of `slot_align`*. So `pool_alloc` pads `slot_size` up to the
   next multiple of the (already-bumped) `slot_align` internally. This is
   a **different rounding from `capacity`'s**: padding `slot_size` keeps
   every sequential slot aligned with zero per-slot fixup math; rounding
   `capacity` is about the total backing block's size. Two independent
   roundings in this design, worth keeping straight rather than
   conflating when implementing.

5. **File placement: right after `Arena`/`ArenaTemp`, before
   `RingBuffer`.** `Pool` is conceptually "`Arena`'s sibling for same-size
   slots reclaimed out of order" — reads better adjacent to `Arena` than
   filed elsewhere, regardless of which way Open Questions' backing-
   mechanism question is eventually decided.

## Open questions (unresolved — decide before/during implementation)

- **Backing mechanism: an internally-created `Arena`, or a direct OS
  reservation (`VirtualAlloc2`/`mmap`), called straight from `Pool`
  itself?** Both satisfy Decision 2 (exclusive ownership); this is about
  how that ownership is implemented. Reusing `Arena` internally
  (`pool_alloc` calls `arena_alloc`) keeps the two-phase reserve/commit
  growth model `Arena` already implements, and avoids duplicating
  OS-reservation logic — the same lesson `aether-gfx-design.md` decision 3
  already drew from `iris.h`'s mistake of re-deriving context-detection
  macros `aether.h` already has. A direct OS reservation gives `Pool`
  full control over commit granularity without going through `Arena`'s
  bump-pointer abstraction at all, at the cost of duplicating logic
  `Arena` already has. Mild lean toward reusing `Arena` for that reason,
  but genuinely open.
- **Fixed capacity (hard ceiling) or growable beyond the initial
  reservation?** Decision 3 settles that `pool_alloc` reserves at least
  `min_capacity` slots up front, but doesn't settle what happens once
  every slot is taken and none have been given back. Option A: `pool_take`
  fails (returns `NULL`, or asserts) once exhausted — caller must size
  `min_capacity` generously or handle failure. Option B: reserve an
  additional backing block the first time exhaustion happens, chaining
  regions together — more flexible, more bookkeeping (free-list entries
  from different regions need to behave identically, which the intrusive
  link already handles, but the "carve a fresh slot" path now needs to
  know which region it's bumping from). Not decided.
- **Diagnostics:** track a live-slot count or total-slots-carved for
  debugging/leak detection? Likely gated behind `AETHER_ENABLE_ASSERTS` if
  it happens at all — adds bookkeeping to every `take`/`give`, so default
  position is to leave it out of v1 unless a real debugging need shows up.

## Validation plan (sketch — no tests written yet)

- Take until the initial `capacity` reservation is exhausted — exercises
  whichever answer Open Questions' fixed-vs-growable question lands on.
- Give in non-LIFO order (take A, B, C; give B; take again — confirm the
  returned slot is B's former address, not a fresh one).
- Alignment check on every returned pointer against `slot_align`, across
  a run of sequential (never-recycled) slots — confirms the `slot_size`
  padding from Decision 4 actually keeps every slot aligned, not just the
  first one.
- The `slot_size < sizeof(void*)` assert path.
- `pool_release` actually releases the pool's backing memory (and, ideally
  under a debug build, that a `pool_take`/`pool_give` call after release
  is caught rather than silently operating on freed memory).
- The arena-sharing hazard from the original draft (Decision 2) is no
  longer something to test *for* — the API no longer accepts an external
  `Arena*`, so nothing outside the pool can pop out from under it by
  construction. Worth a comment in the test file noting *why* there's no
  test for it, so a future reader doesn't wonder if it was overlooked.

## Follow-ups

- Not implemented. First real consumer is expected to be `aether-gfx.h`'s
  multi-window support, whenever that non-goal becomes a goal — but `Pool`
  should land in `aether.h` core independent of that, since it's useful on
  its own merits (see Motivation).
- `aether-gfx-design.md`'s decision 10 shows a Pool-backed usage sketch
  with the old `pool_alloc(arena, sizeof(GfxWindow), _Alignof(GfxWindow))`
  signature — needs updating to `pool_alloc(sizeof(GfxWindow),
  _Alignof(GfxWindow), min_capacity)` once this ownership change is final.
