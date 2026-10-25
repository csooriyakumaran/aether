#define AETHER_NO_ASSERT
#define AETHER_IMPLEMENTATION
#include "aether/aether.h"

#include <stdio.h>
#include <string.h>

/* AETHER_NO_ASSERT tells aether.h not to claim the ASSERT name, so we define
   our own here: it records a failure and keeps going instead of trapping on
   the first one (the library's own ASSERT is a debugger trap in debug builds
   and a no-op in release, either of which would break a test run). This also
   doubles as a compile-time check that the AETHER_NO_ASSERT opt-out works. */

static int g_checks   = 0;
static int g_failures = 0;

static int section_checks_start    = 0;
static int section_failures_start  = 0;
static const char* current_section = NULL;

#define ASSERT(cond) do {                                                   \
    g_checks++;                                                             \
    if (!(cond)) {                                                          \
        g_failures++;                                                      \
        fprintf(stderr, "  FAIL: %s [%s:%d]\n", #cond, __FILE__, __LINE__); \
    } \
} while (0)

static void section_summary_flush(void)
{
    if (!current_section) return;
    int total  = g_checks - section_checks_start;
    int failed = g_failures - section_failures_start;
    printf("   [%d/%d passed]\n", total - failed, total);
}

#define SECTION(name) do {               \
    section_summary_flush();             \
    current_section        = name;       \
    section_checks_start   = g_checks;   \
    section_failures_start = g_failures; \
    printf("-- %s\n", name);             \
} while (0)

static void test_alloc_basic(void)
{
    SECTION("alloc: slot_align floors at alignof(void*), slot_size pads up to a multiple of it");

    /* caller asks for 1-byte alignment -- pool must still floor at alignof(void*) == 8 on every supported target */
    Pool p = pool_alloc(20, 1, 8);

    ASSERT(p.arena != NULL);
    ASSERT(p.free_head == NULL);
    ASSERT(p.slot_align == sizeof(void*));
    ASSERT(p.slot_size == 24); /* 20 rounded up to the next multiple of 8 */
    ASSERT(p.taken == 0);
    ASSERT(p.capacity > 0);

    pool_release(&p);
}

static void test_take_single_slot_usable(void)
{
    SECTION("take: a fresh slot is non-NULL, correctly aligned, and writable");

    Pool p = pool_alloc(sizeof(u64), sizeof(u64), 4);
    void* slot = pool_take(&p);

    ASSERT(slot != NULL);
    ASSERT(((uintptr_t)slot % p.slot_align) == 0);

    *(u64*)slot = 0x1122334455667788ull;
    ASSERT(*(u64*)slot == 0x1122334455667788ull);

    pool_release(&p);
}

static void test_give_take_reuses_same_address(void)
{
    SECTION("give/take: a given slot is the next one take() returns");

    Pool p = pool_alloc(sizeof(u64), sizeof(u64), 8);

    void* a = pool_take(&p);
    void* b = pool_take(&p);
    void* c = pool_take(&p);
    (void)a; (void)c;

    pool_give(&p, b);
    void* reused = pool_take(&p);

    ASSERT(reused == b); /* recycled, not freshly carved */

    pool_release(&p);
}

static void test_give_multiple_lifo_order(void)
{
    SECTION("give: multiple freed slots come back most-recently-given-first");

    Pool p = pool_alloc(sizeof(u64), sizeof(u64), 8);

    void* a = pool_take(&p);
    void* b = pool_take(&p);
    void* c = pool_take(&p);
    (void)c;

    pool_give(&p, a);
    pool_give(&p, b); /* b given last -> free_head is a stack, so b comes back first */

    void* first  = pool_take(&p);
    void* second = pool_take(&p);

    ASSERT(first  == b);
    ASSERT(second == a);

    pool_release(&p);
}

static void test_take_beyond_recycled_grows_fresh(void)
{
    SECTION("take: once the free list is empty, growth carves a brand-new slot, not an alias");

    Pool p = pool_alloc(sizeof(u64), sizeof(u64), 8);

    void* a = pool_take(&p);
    void* b = pool_take(&p);

    pool_give(&p, a);
    void* reused = pool_take(&p);
    ASSERT(reused == a); /* free list had exactly one entry -- recycled */

    void* fresh = pool_take(&p); /* free list is empty again -- must grow */
    ASSERT(fresh != a);
    ASSERT(fresh != b);

    pool_release(&p);
}

static void test_alignment_of_sequential_fresh_slots(void)
{
    SECTION("alloc: slot_size padding keeps every sequentially-carved slot aligned, not just the first");

    /* 20 is not a multiple of 16: exercises the padding path directly, the
       same bug class that misaligns every other slot if slot_size isn't
       padded up to a multiple of slot_align before carving. */
    Pool p = pool_alloc(20, 16, 16);
    ASSERT((p.slot_size % p.slot_align) == 0);

    for (u32 i = 0; i < 10; ++i)
    {
        void* slot = pool_take(&p); /* free list stays empty the whole loop: pure growth, no recycling */
        ASSERT(((uintptr_t)slot % p.slot_align) == 0);
    }

    pool_release(&p);
}

static void test_clear_resets_arena_and_free_list(void)
{
    SECTION("clear: resets the backing arena's position and forgets the free list");

    Pool p = pool_alloc(sizeof(u64), sizeof(u64), 8);

    void* a = pool_take(&p);
    void* b = pool_take(&p);
    pool_give(&p, a);
    (void)b;

    u64 reserved_before   = p.arena->reserved_size;
    u64 pos_before_clear  = p.arena->pos;

    pool_clear(&p);

    ASSERT(p.free_head == NULL);
    ASSERT(p.arena->pos == AETHER_ARENA_HEADER_SIZE);
    ASSERT(p.arena->reserved_size == reserved_before);
    ASSERT(p.arena->pos != pos_before_clear); /* actually reset, not a no-op */

    void* fresh = pool_take(&p); /* allocator still functions after clear */
    ASSERT(fresh != NULL);

    pool_release(&p);
}

static void test_capacity_reflects_real_reservation_and_exhausts_cleanly(void)
{
    SECTION("capacity: matches the real rounded-up reservation; take() fails cleanly once exhausted");

    Pool p = pool_alloc(sizeof(u64), sizeof(u64), 4);
    ASSERT(p.capacity >= 4); /* arena_alloc rounds the reservation up to page granularity */
    ASSERT((p.arena->reserved_size - AETHER_ARENA_HEADER_SIZE) / p.slot_size == p.capacity);

    u64 taken_ok = 0;
    for (u64 i = 0; i < p.capacity; ++i)
        if (pool_take(&p) != NULL) taken_ok++;

    ASSERT(taken_ok == p.capacity); /* every promised slot was actually usable */

#if AETHER_ENABLE_ASSERTS
    printf("   skipped: ASSERT() traps on arena_push's own overflow guard in this build (AETHER_ENABLE_ASSERTS=1);\n"
           "            rebuild with NDEBUG defined to exercise the one-past-capacity release path below.\n");
#else
    ASSERT(pool_take(&p) == NULL);  /* one past capacity, nothing given back -- fails cleanly, doesn't corrupt */
#endif

    pool_release(&p);
}

static void test_slots_free_tracks_taken(void)
{
    SECTION("slots_free: capacity minus outstanding takes, in both directions");

    Pool p = pool_alloc(sizeof(u64), sizeof(u64), 8);
    ASSERT(pool_slots_free(&p) == p.capacity);

    void* a = pool_take(&p);
    void* b = pool_take(&p);
    ASSERT(pool_slots_free(&p) == p.capacity - 2);

    pool_give(&p, a);
    ASSERT(pool_slots_free(&p) == p.capacity - 1);

    pool_give(&p, b);
    ASSERT(pool_slots_free(&p) == p.capacity);

    ASSERT(pool_slots_free(NULL) == 0);

    pool_release(&p);
}

static void test_give_poisons_remainder_in_debug(void)
{
    SECTION("give: AETHER_ENABLE_ASSERTS builds poison everything past the free-list link, not the link itself");

#if AETHER_ENABLE_ASSERTS
    Pool p = pool_alloc(sizeof(u64) * 2, sizeof(u64), 4); /* 16-byte slots: 8 for the link, 8 of real "data" to poison */

    void* a = pool_take(&p);
    void* b = pool_take(&p);
    *(u64*)((u8*)a + sizeof(void*)) = 0x1122334455667788ull; /* the part that should get poisoned on give */

    pool_give(&p, a);

    u8* tail = (u8*)a + sizeof(void*);
    b8 poisoned = true;
    for (u64 i = 0; i < p.slot_size - sizeof(void*); ++i)
        if (tail[i] != AETHER_DEBUG_FILL) { poisoned = false; break; }
    ASSERT(poisoned);

    /* the link itself (first sizeof(void*) bytes) must NOT be poisoned -- it's live free-list state */
    void* next;
    memcpy(&next, a, sizeof(void*));
    ASSERT(next == NULL); /* a was given first, so its link is the free list's prior head (NULL) */

    (void)b;
    pool_release(&p);
#else
    printf("   skipped: poisoning only happens when AETHER_ENABLE_ASSERTS is compiled in.\n");
#endif
}

static void test_double_give_release_mode_tradeoff(void)
{
    SECTION("give: double-give is debug-ASSERT-only, not a safe no-op -- documenting the accepted release-mode cost");

#if AETHER_ENABLE_ASSERTS
    printf("   skipped: ASSERT() traps on the double-give check in this build (AETHER_ENABLE_ASSERTS=1);\n"
           "            rebuild with NDEBUG defined to exercise the release-mode consequence below.\n");
#else
    Pool p = pool_alloc(sizeof(u64), sizeof(u64), 4);

    void* a = pool_take(&p);
    pool_give(&p, a);
    pool_give(&p, a); /* double-give: no ASSERT in this build to catch it */

    /* known, accepted consequence (not a regression to fix): taken underflows,
       so slots_free wraps to a huge, meaningless value instead of failing loudly.
       This test exists to document that this is the deliberately chosen tradeoff
       from the give/take design discussion, not an oversight. */
    ASSERT(pool_slots_free(&p) > p.capacity);

    pool_release(&p);
#endif
}

static void test_release_null_is_safe(void)
{
    SECTION("release: NULL is a safe no-op; a released pool is dead and its fields read as empty");

    pool_release(NULL); /* must not crash */

    Pool p = pool_alloc(sizeof(u64), sizeof(u64), 8);
    pool_take(&p);

    pool_release(&p);
    ASSERT(p.arena      == NULL);
    ASSERT(p.free_head  == NULL);
    ASSERT(p.slot_size  == 0);
    ASSERT(p.slot_align == 0);
}

typedef struct { const char* name; void (*fn)(void); } TestCase;
static TestCase g_cases[] = {
    {"alloc_basic",                       test_alloc_basic},
    {"take_single_slot_usable",           test_take_single_slot_usable},
    {"give_take_reuses_same_address",     test_give_take_reuses_same_address},
    {"give_multiple_lifo_order",          test_give_multiple_lifo_order},
    {"take_beyond_recycled_grows_fresh",  test_take_beyond_recycled_grows_fresh},
    {"alignment_of_sequential_fresh_slots", test_alignment_of_sequential_fresh_slots},
    {"clear_resets_arena_and_free_list",  test_clear_resets_arena_and_free_list},
    {"capacity_reflects_real_reservation_and_exhausts_cleanly", test_capacity_reflects_real_reservation_and_exhausts_cleanly},
    {"slots_free_tracks_taken",           test_slots_free_tracks_taken},
    {"give_poisons_remainder_in_debug",   test_give_poisons_remainder_in_debug},
    {"double_give_release_mode_tradeoff", test_double_give_release_mode_tradeoff},
    {"release_null_is_safe",              test_release_null_is_safe},
};

int main(int argc, char** argv)
{
    if (argc > 1) {
        for (size_t i = 0; i < ARRAY_COUNT(g_cases)+1; ++i)
        {
            if (i == ARRAY_COUNT(g_cases))
            {
                fprintf(stderr, "unknown test case: %s\n", argv[1]);
                return 1; /* signal a fail if no test case found */
            }
            if (strcmp(argv[1], g_cases[i].name) == 0)
            {
                g_cases[i].fn();
                break;
            }
        }
    } else {
        for (size_t i = 0; i < ARRAY_COUNT(g_cases); ++i) g_cases[i].fn();
        section_summary_flush();
    }

      printf("\n%d checks, %d failed\n", g_checks, g_failures);
      return g_failures != 0;
}
