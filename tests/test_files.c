#define AETHER_NO_ASSERT
#define AETHER_IMPLEMENTATION
#include "aether/aether.h"

#include <stdio.h>
#include <string.h>

/* See test_arenas.c for why we define our own ASSERT() via AETHER_NO_ASSERT.
 *
 * Temp files are created in the working directory (the build tree when run
 * under ctest) and removed at the end of each case. */

static int g_checks   = 0;
static int g_failures = 0;

static int section_checks_start    = 0;
static int section_failures_start  = 0;
static const char* current_section = NULL;

#define ASSERT(cond) do {                                                   \
    g_checks++;                                                             \
    if (!(cond)) {                                                          \
        g_failures++;                                                       \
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

static void test_write_read_roundtrip(void)
{
    SECTION("file_write + file_read: bytes out == bytes in");

    const char* path = "aether_test_roundtrip.tmp";
    str8 payload = STR("hello, file\nsecond line\0embedded nul survives");

    u64 written = file_write(path, payload.data, payload.size);
    ASSERT(written == payload.size);

    Arena* arena = arena_alloc(KB(4));
    bytes back = file_read(arena, path);
    ASSERT(back.size == payload.size);
    ASSERT(back.data && memcmp(back.data, payload.data, payload.size) == 0);
    arena_release(arena);

    remove(path);
}

static void test_write_truncates(void)
{
    SECTION("file_write: existing file is replaced, not appended");

    const char* path = "aether_test_truncate.tmp";
    str8 big   = STR("a much longer first payload");
    str8 small = STR("short");

    ASSERT(file_write(path, big.data, big.size) == big.size);
    ASSERT(file_write(path, small.data, small.size) == small.size);

    Arena* arena = arena_alloc(KB(4));
    bytes back = file_read(arena, path);
    ASSERT(back.size == small.size);
    ASSERT(back.data && memcmp(back.data, small.data, small.size) == 0);
    arena_release(arena);

    remove(path);
}

static void test_write_failure(void)
{
    SECTION("file_write: unwritable path reports 0 bytes");

    str8 payload = STR("data");
    u64 written = file_write("aether_no_such_dir/x.tmp", payload.data, payload.size);
    ASSERT(written == 0);
}

static void test_read_missing(void)
{
    SECTION("file_read: missing file yields empty bytes, arena untouched");

    Arena* arena = arena_alloc(KB(4));
    u64 mark = arena->pos;

    bytes b = file_read(arena, "aether_no_such_file.tmp");
    ASSERT(b.data == NULL);
    ASSERT(b.size == 0);
    ASSERT(arena->pos == mark);

    arena_release(arena);
}

static void test_map_roundtrip(void)
{
    SECTION("file_map / file_unmap: read-only view of file contents");

    const char* path = "aether_test_map.tmp";
    str8 payload = STR("mapped contents");
    ASSERT(file_write(path, payload.data, payload.size) == payload.size);

    view v = file_map(path);
    ASSERT(v.size == payload.size);
    ASSERT(v.data && memcmp(v.data, payload.data, payload.size) == 0);
    file_unmap(v);

    remove(path);
}

static void test_map_missing(void)
{
    SECTION("file_map: missing or empty file yields empty view");

    view missing = file_map("aether_no_such_file.tmp");
    ASSERT(missing.data == NULL);
    ASSERT(missing.size == 0);

    /* empty file: file_write of zero bytes creates it (and returns 0 --
     * indistinguishable from failure by design, see file_write contract) */
    const char* path = "aether_test_empty.tmp";
    file_write(path, NULL, 0);

    view empty = file_map(path);
    ASSERT(empty.data == NULL);
    ASSERT(empty.size == 0);

    remove(path);
}

/* True if the file at path holds exactly n bytes equal to want. A missing file
 * reads as empty, so callers check the stream opened before relying on n == 0. */
static b8 file_contents_eq(const char* path, const void* want, u64 n)
{
    Arena* arena = arena_alloc(KB(64));
    bytes back = file_read(arena, path);
    b8 eq = back.size == n && (n == 0 || (back.data && memcmp(back.data, want, n) == 0));
    arena_release(arena);
    return eq;
}

/* Closes a stream's OS handle behind its back so its next OS write fails, the
 * same as a device going away or a handle being revoked. The stream still holds
 * the stale handle, so clear fs->handle before calling file_stream_close on it. */
static void break_stream_handle(FileStream* fs)
{
    CloseHandle((HANDLE)fs->handle);
}

static void test_stream_open_truncates(void)
{
    SECTION("file_stream_open: an existing file is truncated, not appended to");

    const char* path = "aether_test_stream_truncate.tmp";
    ASSERT(file_write(path, "old contents", 12) == 12);

    u8 buf[16];
    FileStream fs = file_stream_open(path, buf, sizeof(buf));
    ASSERT(file_stream_valid(&fs));
    ASSERT(file_stream_write(&fs, "new", 3));
    ASSERT(file_stream_close(&fs));
    ASSERT(file_contents_eq(path, "new", 3));

    remove(path);
}

static void test_stream_open_failure(void)
{
    SECTION("file_stream_open: an unopenable path gives a failed stream that keeps no buffer, and every call on it fails");

    u8 buf[16];
    FileStream fs = file_stream_open("aether_no_such_dir/x.tmp", buf, sizeof(buf));
    ASSERT(!file_stream_valid(&fs));
    ASSERT(!file_stream_ok(&fs));             /* a stream that never opened reports failure */
    ASSERT(fs.buf == NULL && fs.cap == 0);    /* the caller's buffer isn't held by a failed stream */

    ASSERT(!file_stream_write(&fs, "data", 4));
    ASSERT(!file_stream_write(&fs, "data", 0));
    ASSERT(file_stream_write_fmt(&fs, 8, "%d", 1) == 0);
    ASSERT(!file_stream_flush(&fs));
    ASSERT(!file_stream_close(&fs));
    ASSERT(!file_stream_close(&fs));          /* same answer on a second close */
}

static void test_stream_open_null_path(void)
{
    SECTION("file_stream_open: a NULL path gives a failed stream");

    u8 buf[16];
    FileStream fs = file_stream_open(NULL, buf, sizeof(buf));
    ASSERT(!file_stream_valid(&fs));
    ASSERT(!file_stream_ok(&fs));
    ASSERT(!file_stream_write(&fs, "x", 1));
    ASSERT(!file_stream_close(&fs));
}

static void test_stream_write_roundtrip(void)
{
    SECTION("file_stream_write: buffered bytes are staged, then reach the file on close");

    const char* path = "aether_test_stream_roundtrip.tmp";
    u8 buf[64];
    FileStream fs = file_stream_open(path, buf, sizeof(buf));
    ASSERT(file_stream_valid(&fs));
    ASSERT(file_stream_ok(&fs));
    ASSERT(fs.buf == buf && fs.cap == sizeof(buf));

    ASSERT(file_stream_write(&fs, "hello", 5));
    ASSERT(fs.len == 5); /* staged in the buffer, not yet written */

    ASSERT(file_stream_close(&fs));
    ASSERT(file_contents_eq(path, "hello", 5));

    remove(path);
}

static void test_stream_auto_flush_on_full(void)
{
    SECTION("file_stream_write: a write that won't fit flushes the staged bytes first");

    const char* path = "aether_test_stream_autoflush.tmp";
    u8 buf[8]; /* smaller than the total payload, forces flushes mid-stream */
    FileStream fs = file_stream_open(path, buf, sizeof(buf));
    ASSERT(file_stream_valid(&fs));

    const char* words[]  = {"aaaa", "bbbb", "cccc", "dddd"};
    u64         staged[] = {4, 8, 4, 8}; /* the third write finds the buffer full and flushes it */
    for (int i = 0; i < 4; i++)
    {
        ASSERT(file_stream_write(&fs, words[i], 4));
        ASSERT(fs.len == staged[i]);
    }

    ASSERT(file_stream_close(&fs));
    ASSERT(file_contents_eq(path, "aaaabbbbccccdddd", 16));

    remove(path);
}

static void test_stream_write_large_goes_direct(void)
{
    SECTION("file_stream_write: a write of cap bytes or more skips the buffer, after flushing what's staged");

    const char* path = "aether_test_stream_large.tmp";
    u8 buf[8];
    FileStream fs = file_stream_open(path, buf, sizeof(buf));
    ASSERT(file_stream_valid(&fs));

    ASSERT(file_stream_write(&fs, "ab", 2));
    ASSERT(fs.len == 2);

    ASSERT(file_stream_write(&fs, "0123456789ABCDEFGHIJ", 20)); /* larger than cap */
    ASSERT(fs.len == 0); /* "ab" was flushed first, then the 20 bytes went straight to the file */

    ASSERT(file_stream_write(&fs, "1234567", 7));  /* cap - 1: staged */
    ASSERT(fs.len == 7);

    ASSERT(file_stream_write(&fs, "ABCDEFGH", 8)); /* exactly cap: goes straight to the file */
    ASSERT(fs.len == 0);

    ASSERT(file_stream_close(&fs));
    ASSERT(file_contents_eq(path, "ab0123456789ABCDEFGHIJ1234567ABCDEFGH", 37));

    remove(path);
}

static void test_stream_write_zero_len(void)
{
    SECTION("file_stream_write: a zero-length write succeeds and writes nothing, even with a NULL src");

    const char* path = "aether_test_stream_zero_len.tmp";
    u8 buf[16];
    FileStream fs = file_stream_open(path, buf, sizeof(buf));
    ASSERT(file_stream_valid(&fs));

    ASSERT(file_stream_write(&fs, "x", 0));
    ASSERT(file_stream_write(&fs, NULL, 0));
    ASSERT(fs.len == 0);
    ASSERT(file_stream_ok(&fs));

    ASSERT(file_stream_close(&fs));
    ASSERT(file_contents_eq(path, "", 0));

    remove(path);
}

static void test_stream_write_null_src(void)
{
    SECTION("file_stream_write: a NULL src with a nonzero length fails, and the stream stays failed");

    const char* path = "aether_test_stream_null_src.tmp";
    u8 buf[16];
    FileStream fs = file_stream_open(path, buf, sizeof(buf));
    ASSERT(file_stream_valid(&fs));

    ASSERT(file_stream_write(&fs, "ab", 2));
    ASSERT(!file_stream_write(&fs, NULL, 4));
    ASSERT(fs.len == 2);                      /* nothing was copied from NULL */
    ASSERT(!file_stream_ok(&fs));

    ASSERT(!file_stream_write(&fs, "cd", 2)); /* later writes are refused */
    ASSERT(file_stream_write_fmt(&fs, 8, "%d", 1) == 0);
    ASSERT(!file_stream_close(&fs));

    remove(path);
}

static void test_stream_mixed_writes_keep_order(void)
{
    SECTION("file_stream: staged, formatted, flushed, and oversized writes land in call order");

    const char* path = "aether_test_stream_mixed.tmp";
    u8 buf[8];
    FileStream fs = file_stream_open(path, buf, sizeof(buf));
    ASSERT(file_stream_valid(&fs));

    ASSERT(file_stream_write(&fs, "ab", 2));
    ASSERT(file_stream_write_fmt(&fs, 8, "%d", 123) == 3); /* needs 8 free: flushes "ab" first */
    ASSERT(fs.len == 3);
    ASSERT(file_stream_write(&fs, "0123456789", 10));      /* oversized: flushes "123", then goes direct */
    ASSERT(fs.len == 0);
    ASSERT(file_stream_write_fmt(&fs, 4, "%c", 'x') == 1);
    ASSERT(file_stream_flush(&fs));
    ASSERT(file_stream_write(&fs, "yz", 2));

    ASSERT(file_stream_close(&fs));
    ASSERT(file_contents_eq(path, "ab1230123456789xyz", 18));

    remove(path);
}

static void test_stream_direct_roundtrip(void)
{
    SECTION("file_stream direct mode: no buffer, every write goes straight to the file");

    const char* path = "aether_test_stream_direct.tmp";
    FileStream fs = file_stream_open(path, NULL, 0);
    ASSERT(file_stream_valid(&fs));
    ASSERT(file_stream_ok(&fs));
    ASSERT(fs.buf == NULL && fs.cap == 0);

    ASSERT(file_stream_write(&fs, "hi ", 3));
    ASSERT(fs.len == 0); /* nothing is ever staged */
    ASSERT(file_stream_write_fmt(&fs, 64, "n=%d", 7) == 3);
    ASSERT(fs.len == 0);
    ASSERT(file_stream_flush(&fs)); /* nothing to flush: succeeds */

    ASSERT(file_stream_close(&fs));
    ASSERT(file_contents_eq(path, "hi n=7", 6));

    remove(path);
}

static void test_stream_direct_zero_cap_buffer(void)
{
    SECTION("file_stream_open: a buffer with zero capacity counts as no buffer (direct mode)");

    /* A NULL buf with a nonzero cap is a caller error that asserts in debug
     * builds, so that combination is not exercised here. */
    const char* path = "aether_test_stream_zero_cap.tmp";
    u8 buf[8];
    FileStream fs = file_stream_open(path, buf, 0);
    ASSERT(file_stream_valid(&fs));
    ASSERT(fs.buf == NULL && fs.cap == 0);

    ASSERT(file_stream_write(&fs, "q", 1));
    ASSERT(fs.len == 0);

    ASSERT(file_stream_close(&fs));
    ASSERT(file_contents_eq(path, "q", 1));

    remove(path);
}

static void test_stream_fmt_roundtrip(void)
{
    SECTION("file_stream_write_fmt: returns the bytes written, and the text lands in order");

    const char* path = "aether_test_stream_fmt.tmp";
    u8 buf[64];
    FileStream fs = file_stream_open(path, buf, sizeof(buf));
    ASSERT(file_stream_valid(&fs));

    ASSERT(file_stream_write_fmt(&fs, 32, "%s=%d\n", "x", 1) == 4);
    ASSERT(file_stream_write_fmt(&fs, 32, "%s=%d\n", "y", 2) == 4);
    ASSERT(fs.len == 8);

    ASSERT(file_stream_close(&fs));
    ASSERT(file_contents_eq(path, "x=1\ny=2\n", 8));

    remove(path);
}

static void test_stream_fmt_truncation(void)
{
    SECTION("file_stream_write_fmt: output wider than the stream buffer truncates at the buffer, not past it");

    const char* path = "aether_test_stream_trunc.tmp";

    /* buffer and cap both 4: formatted text + NUL must fit in 4 bytes exactly,
       so "abcdef" truncates to 3 chars + NUL, same boundary str8_fmt uses */
    u8 buf[4];
    FileStream fs = file_stream_open(path, buf, sizeof(buf));
    ASSERT(file_stream_valid(&fs));

    ASSERT(file_stream_write_fmt(&fs, 4, "%s", "abcdef") == 3);
    ASSERT(file_stream_ok(&fs)); /* truncation is not a failure */

    ASSERT(file_stream_close(&fs));
    ASSERT(file_contents_eq(path, "abc", 3));

    remove(path);
}

static void test_stream_fmt_cap_is_a_ceiling_even_with_slack(void)
{
    SECTION("file_stream_write_fmt: `cap` bounds the record even when the buffer has far more room free");

    const char* path = "aether_test_stream_cap_ceiling.tmp";
    u8 buf[64]; /* much more room than cap below asks for */
    FileStream fs = file_stream_open(path, buf, sizeof(buf));
    ASSERT(file_stream_valid(&fs));

    /* cap=4 bounds this record to 3 chars + NUL, regardless of the 64 bytes
       actually free in the buffer -- a short cap must not grow opportunistically */
    ASSERT(file_stream_write_fmt(&fs, 4, "%s", "abcdef") == 3);

    ASSERT(file_stream_close(&fs));
    ASSERT(file_contents_eq(path, "abc", 3));

    remove(path);
}

static void test_stream_fmt_cap_clamped_to_buffer(void)
{
    SECTION("file_stream_write_fmt: a cap larger than the buffer is clamped to the buffer");

    const char* path = "aether_test_stream_cap_clamp.tmp";
    u8 buf[4];
    FileStream fs = file_stream_open(path, buf, sizeof(buf));
    ASSERT(file_stream_valid(&fs));

    ASSERT(file_stream_write_fmt(&fs, 100, "%s", "abcdef") == 3);
    ASSERT(file_stream_ok(&fs));

    ASSERT(file_stream_close(&fs));
    ASSERT(file_contents_eq(path, "abc", 3));

    remove(path);
}

static void test_stream_fmt_flushes_when_full(void)
{
    SECTION("file_stream_write_fmt: flushes first when cap bytes aren't free, even if the output itself would fit");

    const char* path = "aether_test_stream_fmt_flush.tmp";
    u8 buf[8];
    FileStream fs = file_stream_open(path, buf, sizeof(buf));
    ASSERT(file_stream_valid(&fs));

    ASSERT(file_stream_write(&fs, "abcdef", 6));          /* 2 bytes free */
    ASSERT(file_stream_write_fmt(&fs, 4, "%d", 7) == 1);  /* needs cap = 4 free: flushes "abcdef" first */
    ASSERT(fs.len == 1);

    ASSERT(file_stream_close(&fs));
    ASSERT(file_contents_eq(path, "abcdef7", 7));

    remove(path);
}

static void test_stream_fmt_direct_truncation(void)
{
    SECTION("file_stream_write_fmt direct mode: output is clamped to cap and to the stack scratch size");

    const char* path = "aether_test_stream_fmt_direct.tmp";
    FileStream fs = file_stream_open(path, NULL, 0);
    ASSERT(file_stream_valid(&fs));

    ASSERT(file_stream_write_fmt(&fs, 4, "%s", "abcdef") == 3); /* cap: 3 chars + NUL */

    char big[AETHER_FILE_STREAM_FMT_SCRATCH_SIZE * 2];
    memset(big, 'x', sizeof(big) - 1);
    big[sizeof(big) - 1] = '\0';
    ASSERT(file_stream_write_fmt(&fs, sizeof(big), "%s", big) == AETHER_FILE_STREAM_FMT_SCRATCH_SIZE - 1); /* scratch: the NUL takes one byte */
    ASSERT(file_stream_ok(&fs));

    ASSERT(file_stream_close(&fs));

    u8 want[3 + AETHER_FILE_STREAM_FMT_SCRATCH_SIZE - 1];
    memcpy(want, "abc", 3);
    memset(want + 3, 'x', sizeof(want) - 3);
    ASSERT(file_contents_eq(path, want, sizeof(want)));

    remove(path);
}

static void test_stream_fmt_zero_output(void)
{
    SECTION("file_stream_write_fmt: a zero cap or empty output returns 0 without failing, in both modes");

    const char* path = "aether_test_stream_fmt_zero.tmp";

    u8 buf[16];
    FileStream fs = file_stream_open(path, buf, sizeof(buf));
    ASSERT(file_stream_valid(&fs));
    ASSERT(file_stream_write_fmt(&fs, 0, "%s", "abc") == 0); /* no room allowed */
    ASSERT(file_stream_write_fmt(&fs, 8, "%s", "") == 0);    /* nothing to write */
    ASSERT(file_stream_ok(&fs));                              /* ok() tells these apart from a failure */
    ASSERT(fs.len == 0);
    ASSERT(file_stream_close(&fs));
    ASSERT(file_contents_eq(path, "", 0));

    FileStream fd = file_stream_open(path, NULL, 0);
    ASSERT(file_stream_valid(&fd));
    ASSERT(file_stream_write_fmt(&fd, 0, "%s", "abc") == 0);
    ASSERT(file_stream_write_fmt(&fd, 8, "%s", "") == 0);
    ASSERT(file_stream_ok(&fd));
    ASSERT(file_stream_close(&fd));
    ASSERT(file_contents_eq(path, "", 0));

    remove(path);
}

static void test_stream_fmt_null_fmt(void)
{
    SECTION("file_stream_write_fmt: a NULL format fails in both modes, before anything is flushed");

    const char* path = "aether_test_stream_fmt_null.tmp";

    u8 buf[16];
    FileStream fs = file_stream_open(path, buf, sizeof(buf));
    ASSERT(file_stream_valid(&fs));
    ASSERT(file_stream_write(&fs, "ab", 2));           /* staged */
    ASSERT(file_stream_write_fmt(&fs, 16, NULL) == 0); /* cap == buffer size: reserving would flush */
    ASSERT(fs.len == 2);                               /* rejected before reserving */
    ASSERT(!file_stream_ok(&fs));
    ASSERT(!file_stream_close(&fs));
    ASSERT(file_contents_eq(path, "", 0));             /* staged bytes are discarded on a failed stream */

    FileStream fd = file_stream_open(path, NULL, 0);
    ASSERT(file_stream_valid(&fd));
    ASSERT(file_stream_write_fmt(&fd, 8, NULL) == 0);
    ASSERT(!file_stream_ok(&fd));
    ASSERT(!file_stream_close(&fd));
    ASSERT(file_contents_eq(path, "", 0));

    remove(path);
}

static void test_stream_flush_empty_is_noop(void)
{
    SECTION("file_stream_flush: nothing buffered -> succeeds without touching the file");

    const char* path = "aether_test_stream_flush_empty.tmp";
    u8 buf[16];
    FileStream fs = file_stream_open(path, buf, sizeof(buf));
    ASSERT(file_stream_valid(&fs));

    ASSERT(file_stream_flush(&fs)); /* len == 0: no-op success */
    ASSERT(file_stream_close(&fs));
    ASSERT(file_contents_eq(path, "", 0)); /* file was created (by open) but nothing was ever written */

    remove(path);
}

static void test_stream_flush_writes_staged(void)
{
    SECTION("file_stream_flush: hands the staged bytes to the OS and empties the buffer");

    const char* path = "aether_test_stream_flush.tmp";
    u8 buf[16];
    FileStream fs = file_stream_open(path, buf, sizeof(buf));
    ASSERT(file_stream_valid(&fs));

    ASSERT(file_stream_write(&fs, "abc", 3));
    ASSERT(fs.len == 3);
    ASSERT(file_stream_flush(&fs));
    ASSERT(fs.len == 0);

    ASSERT(file_stream_write(&fs, "def", 3));
    ASSERT(file_stream_close(&fs));
    ASSERT(file_contents_eq(path, "abcdef", 6));

    remove(path);
}

static void test_stream_close_idempotent(void)
{
    SECTION("file_stream_close: flushes, releases everything, keeps the result, and is safe to call twice");

    const char* path = "aether_test_stream_close.tmp";
    u8 buf[16];
    FileStream fs = file_stream_open(path, buf, sizeof(buf));
    ASSERT(file_stream_valid(&fs));
    ASSERT(file_stream_write(&fs, "abc", 3));

    ASSERT(file_stream_close(&fs));
    ASSERT(fs.handle == NULL && fs.buf == NULL && fs.len == 0 && fs.cap == 0);
    ASSERT(!file_stream_valid(&fs));
    ASSERT(file_stream_ok(&fs));      /* a clean close still reports success afterward */
    ASSERT(file_stream_close(&fs));   /* second close: same answer, nothing left to release */

    ASSERT(file_contents_eq(path, "abc", 3));

    remove(path);
}

static void test_stream_write_after_close(void)
{
    SECTION("file_stream_write after close: fails, and ok()/close() report the dropped write");

    const char* path = "aether_test_stream_after_close.tmp";
    u8 buf[16];
    FileStream fs = file_stream_open(path, buf, sizeof(buf));
    ASSERT(file_stream_valid(&fs));
    ASSERT(file_stream_close(&fs));

    ASSERT(!file_stream_write(&fs, "x", 1));
    ASSERT(!file_stream_ok(&fs));
    ASSERT(file_stream_write_fmt(&fs, 8, "%d", 1) == 0);
    ASSERT(!file_stream_flush(&fs));
    ASSERT(!file_stream_close(&fs));

    ASSERT(file_contents_eq(path, "", 0));

    remove(path);
}

static void test_stream_zeroed_struct(void)
{
    SECTION("FileStream {0}: never opened, so every write fails and ok() reports it");

    FileStream fs = {0};
    ASSERT(!file_stream_valid(&fs));
    ASSERT(file_stream_ok(&fs));             /* nothing attempted yet */

    ASSERT(!file_stream_write(&fs, "x", 1));
    ASSERT(!file_stream_ok(&fs));            /* the dropped write is reported */
    ASSERT(file_stream_write_fmt(&fs, 8, "%d", 1) == 0);
    ASSERT(!file_stream_flush(&fs));
    ASSERT(!file_stream_close(&fs));
}

static void test_stream_null_fs(void)
{
    SECTION("FileStream calls with a NULL stream fail without crashing");

    ASSERT(!file_stream_ok(NULL));
    ASSERT(!file_stream_valid(NULL));
    ASSERT(!file_stream_write(NULL, "x", 1));
    ASSERT(file_stream_write_fmt(NULL, 8, "%d", 1) == 0);
    ASSERT(!file_stream_flush(NULL));
    ASSERT(!file_stream_close(NULL));
}

static void test_stream_ok_reports_write_failure(void)
{
    SECTION("file_stream_flush: a failed OS write sets a sticky error, keeps the unwritten bytes, and blocks later writes");

    const char* path = "aether_test_stream_ok.tmp";
    u8 buf[16];
    FileStream fs = file_stream_open(path, buf, sizeof(buf));
    ASSERT(file_stream_valid(&fs));
    ASSERT(file_stream_ok(&fs)); /* nothing attempted yet */

    ASSERT(file_stream_write(&fs, "hello", 5));
    break_stream_handle(&fs);

    ASSERT(!file_stream_flush(&fs)); /* the write itself failed */
    ASSERT(!file_stream_ok(&fs));    /* ...and ok() reflects that afterward, independent of flush's return */

    /* a failed flush keeps the unwritten bytes in the buffer */
    ASSERT(fs.len == 5);

    /* the error sticks: flush doesn't retry, and later writes are refused */
    ASSERT(!file_stream_flush(&fs));
    ASSERT(!file_stream_write(&fs, "more", 4));
    ASSERT(file_stream_write_fmt(&fs, 8, "%d", 1) == 0);
    ASSERT(fs.len == 5);

    fs.handle = NULL; /* already closed by break_stream_handle */
    ASSERT(!file_stream_close(&fs));

    remove(path);
}

static void test_stream_os_failure_paths(void)
{
    SECTION("file_stream: an OS write failure is reported from every path that reaches the OS");

    const char* path = "aether_test_stream_os_fail.tmp";
    u8 buf[8];

    /* buffered write that needs an auto-flush */
    FileStream a = file_stream_open(path, buf, sizeof(buf));
    ASSERT(file_stream_write(&a, "abcdef", 6));
    break_stream_handle(&a);
    ASSERT(!file_stream_write(&a, "ghij", 4));
    ASSERT(!file_stream_ok(&a));
    ASSERT(a.len == 6);

    /* oversized write whose flush of the staged bytes fails */
    FileStream b = file_stream_open(path, buf, sizeof(buf));
    ASSERT(file_stream_write(&b, "ab", 2));
    break_stream_handle(&b);
    ASSERT(!file_stream_write(&b, "0123456789", 10));
    ASSERT(!file_stream_ok(&b));
    ASSERT(b.len == 2);

    /* direct-mode write */
    FileStream c = file_stream_open(path, NULL, 0);
    break_stream_handle(&c);
    ASSERT(!file_stream_write(&c, "abc", 3));
    ASSERT(!file_stream_ok(&c));

    /* buffered write_fmt that needs an auto-flush */
    FileStream d = file_stream_open(path, buf, sizeof(buf));
    ASSERT(file_stream_write(&d, "abcdef", 6));
    break_stream_handle(&d);
    ASSERT(file_stream_write_fmt(&d, 4, "%d", 7) == 0);
    ASSERT(!file_stream_ok(&d));
    ASSERT(d.len == 6);

    /* direct-mode write_fmt */
    FileStream e = file_stream_open(path, NULL, 0);
    break_stream_handle(&e);
    ASSERT(file_stream_write_fmt(&e, 16, "%d", 42) == 0);
    ASSERT(!file_stream_ok(&e));

    remove(path);
}

typedef struct { const char* name; void (*fn)(void); } TestCase;
static TestCase g_cases[] = {
    {"write_read_roundtrip", test_write_read_roundtrip},
    {"write_truncates",      test_write_truncates},
    {"write_failure",        test_write_failure},
    {"read_missing",         test_read_missing},
    {"map_roundtrip",        test_map_roundtrip},
    {"map_missing",          test_map_missing},
    {"stream_open_truncates",            test_stream_open_truncates},
    {"stream_open_failure",              test_stream_open_failure},
    {"stream_open_null_path",            test_stream_open_null_path},
    {"stream_write_roundtrip",           test_stream_write_roundtrip},
    {"stream_auto_flush_on_full",        test_stream_auto_flush_on_full},
    {"stream_write_large_goes_direct",   test_stream_write_large_goes_direct},
    {"stream_write_zero_len",            test_stream_write_zero_len},
    {"stream_write_null_src",            test_stream_write_null_src},
    {"stream_mixed_writes_keep_order",   test_stream_mixed_writes_keep_order},
    {"stream_direct_roundtrip",          test_stream_direct_roundtrip},
    {"stream_direct_zero_cap_buffer",    test_stream_direct_zero_cap_buffer},
    {"stream_fmt_roundtrip",             test_stream_fmt_roundtrip},
    {"stream_fmt_truncation",            test_stream_fmt_truncation},
    {"stream_fmt_cap_is_ceiling",        test_stream_fmt_cap_is_a_ceiling_even_with_slack},
    {"stream_fmt_cap_clamped_to_buffer", test_stream_fmt_cap_clamped_to_buffer},
    {"stream_fmt_flushes_when_full",     test_stream_fmt_flushes_when_full},
    {"stream_fmt_direct_truncation",     test_stream_fmt_direct_truncation},
    {"stream_fmt_zero_output",           test_stream_fmt_zero_output},
    {"stream_fmt_null_fmt",              test_stream_fmt_null_fmt},
    {"stream_flush_empty_is_noop",       test_stream_flush_empty_is_noop},
    {"stream_flush_writes_staged",       test_stream_flush_writes_staged},
    {"stream_close_idempotent",          test_stream_close_idempotent},
    {"stream_write_after_close",         test_stream_write_after_close},
    {"stream_zeroed_struct",             test_stream_zeroed_struct},
    {"stream_null_fs",                   test_stream_null_fs},
    {"stream_ok_write_failure",          test_stream_ok_reports_write_failure},
    {"stream_os_failure_paths",          test_stream_os_failure_paths},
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
