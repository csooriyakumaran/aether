# Design: aether-gfx.h — Windows + OpenGL Platform Layer

Status: **All of R1–R7 implemented and verified in `examples/hello_cube.c`
— a real spinning, depth-tested, perspective-projected cube.** Scoped
narrowly on purpose, and still true: this is *not* the full eventual
graphics platform layer named back when the vec math work started. The
target file, `include/aether/aether-gfx.h`, still exists today only as an
empty placeholder — everything built so far lives in
`examples/hello_cube.c` instead, per decision 9 below. Promoting that
code into the real header is the natural next piece of work now that the
example's shape has actually settled.

Consumer driving the requirements: a hello-triangle example first (pure
platform/GL-pipeline sanity check — no transform math needed), immediately
followed by a spinning cube (the actual exercise: model/view/projection
matrices, composed and applied per-vertex via `mat4_mul_vec4`).

## Requirements

| # | requirement |
|---|-------------|
| R1 | Create a Win32 window; report resize and close requests to the caller |
| R2 | Create a modern (core-profile) OpenGL context on that window |
| R3 | Load the OpenGL functions beyond 1.1 actually needed to compile a shader, build a vertex buffer, and draw (not a general-purpose loader) |
| R4 | A per-frame loop with delta-time, built on `aether`'s existing `time_mark`/`time_elapsed_sec` — not a new timer |
| R5 | A minimal shader-compile-and-link helper: GLSL source in, program handle + pass/fail out |
| R6 | Windows-only, matching this project's current platform scope everywhere else |
| R7 | Minimal dependencies — no GLAD/GLEW/GLFW |

## Scope

Window + GL context creation, the small fixed set of GL function pointers
R3 needs, the per-frame loop, and the shader helper. That's the entire
scope — enough to compile and run hello-triangle, then the cube.

**Non-goals (this pass):**
- Any renderer abstraction (render passes, materials, draw-call batching,
  multiple shaders/pipelines) — far premature for one triangle and one
  cube.
- Input handling beyond "window wants to close" / "window was resized" —
  no keyboard/mouse/gamepad yet. A concrete shape for when this changes is
  sketched at the end of this doc ("Future direction: input events"),
  informed by a real, shipped precedent (`slate`'s `SlateEvent`) — not
  designed from scratch when the time comes, but still not implemented
  now.
- Multiple windows, fullscreen toggle, monitor/DPI handling.
- Cross-platform (Linux/macOS GL, Vulkan, or any abstraction over "which
  graphics API") — Windows + OpenGL only. This is also *why* windowing and
  rendering stay in one file rather than two (decision 2) — the usual
  reason to split them (swap the rendering backend, keep the windowing
  code) doesn't apply when there's no second backend planned.
- Asset loading (meshes, textures, OBJ/glTF parsers). The cube's 8
  vertices are hand-written inline.
- A general-purpose OpenGL function loader (the GLAD/GLEW shape) — R3 is
  deliberately a short, named list.
- The `iris`→`aether-networking.h` / `hermes`→`aether-serial.h` rename
  (decided separately: clean break, but deferred). `aether-gfx.h` doesn't
  wait on it — it's new code, built directly under the new `aether-*.h`
  naming convention from the start, not migrated into it later.

## Decisions and rationale

1. **File name: `aether-gfx.h`, under the new `aether-<domain>.h`
   convention** — not a mythology name, and not waiting for the deferred
   `iris`/`hermes` rename to land first. There's no existing mythology-named
   module to migrate away from here; this is new code, so it goes straight
   into the convention the project is moving toward. `aether-` is prefixed
   (not bare `gfx.h`) consistently with that convention's own rationale —
   avoids basename-only ambiguity (a compiler error, an editor tab) and,
   for the sibling that will eventually be named `aether-math.h`, avoids
   colliding in a reader's head with the C standard library's own
   `math.h`.

2. **Windowing and rendering live in one file, not two.** The usual reason
   to split them — swapping the rendering backend while keeping the
   windowing code — doesn't apply: this project has no second backend
   planned (Scope rules out Vulkan/D3D/cross-platform explicitly), and GL
   context creation needs the window's `HDC` directly, so the coupling is
   real, not incidental. The seam is also genuinely blurry in practice —
   is `WM_SIZE` windowing (it's a Win32 message) or rendering (it drives
   the viewport/projection)? A real module boundary should separate things
   someone plausibly wants independently; this one wouldn't. Matches how
   `iris`/`hermes` are each one file per *coherent domain*, not sub-split
   by concern within that domain.

3. **`aether-gfx.h` hard-`#include`s `aether.h`** and reuses
   `AETHER_COMPILER_*`/`AETHER_OS_*`/`AETHER_ARCH_*` directly, rather than
   re-deriving its own copy. This fixes, in the new file, a duplication
   `iris.h` currently has (a complete second `IRIS_COMPILER_*`/`IRIS_OS_*`
   block, independently re-deriving the same `_MSC_VER`/`__GNUC__`/
   `_WIN32` checks `aether.h` already does, with no `#include` of
   `aether.h` at all — just an assumption the consumer already included it
   first). Not retrofitted into `iris.h`/`hermes.h` themselves yet, since
   that's tied up with the deferred rename — but the new file doesn't
   repeat the mistake.

4. **Implementation-gating: the shared `AETHER_IMPLEMENTATION` macro
   governs `aether-gfx.h`'s implementation body too** (not a separate
   `AETHER_GFX_IMPLEMENTATION`). Chosen over keeping independent per-file
   macros, and over a hybrid that accepts either: nothing in this project
   has ever needed to compile `aether` core's implementation in one
   translation unit and a sibling's in a different one — the common case
   is one `impl.c` that defines `AETHER_IMPLEMENTATION` and includes
   everything. If a real need for independent per-module control ever
   shows up, upgrading to the hybrid is a small addition, not a rewrite.

5. **Linkage reuses `AETHER_API` directly** — no
   `AETHER_GFX_API`/`AETHER_GFX_STATIC`/`AETHER_GFX_BUILD_DLL`.
   `aether-gfx.h` can't be independently toggled static/DLL from `aether`
   core; it inherits whatever mode core is built in. Same reasoning as
   decision 4 — no demonstrated need for independent per-module linkage
   control, unlike `iris`/`hermes` today (`IRIS_STATIC` etc., fully
   independent of `AETHER_STATIC`), which this new file deliberately
   doesn't copy.

6. **GL version/profile target: `4.5 core`, DSA-style API surface**
   (`glCreateBuffers` instead of `glGenBuffers`+`glBindBuffer`, etc.) —
   trades some hardware/driver breadth (vs. the more conservative `3.3
   core`) for less boilerplate in the helper code that wraps it.

7. **Hand-rolled GL function loader, not GLAD/GLEW.** Mirrors `iris`'s own
   precedent exactly — `WS2API`, a private table of
   `GetProcAddress`-resolved WinSock function pointers, cached once at
   `net_init`, specifically to avoid a hard link dependency. The GL
   equivalent resolves the same way via `wglGetProcAddress`, for the short,
   named list R3 specifies — not a general-purpose loader that resolves
   everything the driver happens to expose.

8. **The WGL context-creation bootstrap is inherently two-step — not a
   choice, a shape to know about before implementing R2.** A *modern*
   (core-profile) context requires `wglCreateContextAttribsARB`, itself a
   WGL extension function — and extension functions can only be resolved
   via `wglGetProcAddress` once *some* GL context is already current. So
   step one is an almost-immediately-discarded legacy context (just to
   make `wglGetProcAddress` work at all); step two destroys it and creates
   the real one. Noted here so it doesn't look like a design mistake when
   it shows up in the implementation.

9. **R1 (windowing) is implemented already, but it lives in
   `examples/hello_cube.c`, not `aether-gfx.h` — deliberately.** Per the
   project's own promotion precedent (`iris`/`hermes` lived in an app
   before becoming modules), this starts inside the example and gets
   pruned into the real header once the shape settles, not written
   directly into `aether-gfx.h` from day one. Within that implementation,
   one real correctness trap was caught and avoided: the original usage
   sketch had `gfx_window_open` return a `GfxWindow` *by value*. If the
   window procedure stored a pointer to that function's local copy in
   `GWLP_USERDATA`, it would dangle the moment the function returns and
   the value gets copied into the caller's own variable — a classic Win32
   pitfall. The fix: `gfx_window_open(GfxWindow* out, ...)` (an
   out-parameter, matching this project's own `out_*` convention
   elsewhere) combined with `CreateWindowExA`'s `lpCreateParams`, captured
   in `WM_NCCREATE` — which Windows dispatches synchronously, *before*
   `CreateWindowExA` returns — so every message, with no gap, has a valid
   pointer into the caller's stable storage.

10. **`GfxWindow`'s platform state is inline, opaque, fixed-size storage —
    not three typed Win32 fields (`HWND`/`HDC`/`HGLRC` directly in the
    struct, the original shape above), and not a `void*` into a
    separately-`Arena`-allocated struct either.** The driving requirement:
    `gfx_window_open` should be agnostic to *how* its caller manages
    storage. A consumer who only ever wants one window should be able to
    put a `GfxWindow` on the stack, in a `static`, or anywhere else with no
    allocator in sight; a consumer spawning/destroying windows in any order
    wants to pull whole `GfxWindow`s out of a `Pool` (see
    `docs/pool-design.md`) instead. Giving `gfx_window_open` an `Arena*`
    parameter (an earlier sketch of this struct, since reverted) bakes in
    one specific strategy and rules out the others — so the fix is for
    `gfx_window_open` to not allocate anything itself at all: it only ever
    initializes memory the caller already owns, wherever that memory came
    from. That requires `GfxWindow` to be a complete, fixed-size value type
    with no internal pointer to separately-allocated state, which means the
    three Win32 handles can't stay as typed fields (that would leak
    `HWND`/`HDC`/`HGLRC` into the public header, the exact problem decision
    3 already avoids) — they live instead in an opaque `u64` array sized
    generously up front, matching the inline-storage precedent
    `threads-design.md` already chose for `Mutex`/`Semaphore` (`u64
    storage[N]`, real layout private, cast back only inside the
    implementation). The accepted cost is the same one already written
    down there: `sizeof(GfxWindow)` is bounded by that array's size today;
    if a POSIX backend ever needs more than it holds, growing the constant
    is a source-level change in this header-only library, paid when the
    port actually happens, not now.

## Public API (current — windowing + GL context; loader/shader not yet written)

```c
typedef struct GfxWindow
{
    u64 platform_storage[4];  /* opaque; real layout is GfxWindowPlatform, private to the implementation section */
    u32 width, height;
    b8  should_close;
} GfxWindow;

b8   gfx_window_open(GfxWindow* out, str8 title, u32 width, u32 height);
b8   gfx_gl_context_create(GfxWindow* win);   /* R2: the two-step WGL bootstrap, decision 8 */
b8   gfx_gl_load(GfxGL* gl);                  /* R3: the named 25-function list below */
b8   gfx_shader_compile(GfxGL* gl, const char* vs_src, const char* fs_src, GLuint* out_program); /* R5 */
void gfx_window_pump(GfxWindow* win);
void gfx_window_swap(GfxWindow* win);
b8   gfx_window_should_close(const GfxWindow* win);
void gfx_window_close(GfxWindow* win);        /* now also tears down hglrc/hdc */
```

Inside the implementation section only — never in the public declaration:

```c
typedef struct GfxWindowPlatform { HWND hwnd; HDC hdc; HGLRC hglrc; } GfxWindowPlatform;
AETHER_STATIC_ASSERT(sizeof(GfxWindowPlatform) <= sizeof(((GfxWindow*)0)->platform_storage),
                     "GfxWindowPlatform exceeds GfxWindow storage");
#define GFX_WINDOW_PLATFORM(win) ((GfxWindowPlatform*)(win)->platform_storage)
```

Three storage strategies this makes possible with no change to `gfx_window_open` itself:

```c
GfxWindow win;                                              /* single permanent window, no allocator */
gfx_window_open(&win, STR("aether cube"), 1280, 720);

GfxWindow* win = malloc(sizeof(GfxWindow));                 /* consumer's own choice; aether never sees malloc */
gfx_window_open(win, STR("aether cube"), 1280, 720);

Pool win_pool = pool_alloc(arena, sizeof(GfxWindow), _Alignof(GfxWindow));  /* arbitrary spawn/destroy order */
GfxWindow* win = (GfxWindow*)pool_take(&win_pool);
gfx_window_open(win, STR("aether cube"), 1280, 720);
/* ... gfx_window_close(win); pool_give(&win_pool, win); */
```

`GfxGL` is a separate struct (not a `GfxWindow` member) holding the 25 resolved function pointers: 13 for shader/program lifecycle (`CreateShader`...`UseProgram`), 10 for DSA-style buffer/VAO setup (`CreateBuffers`...`DeleteVertexArrays`), 2 for uniform upload (`GetUniformLocation`, `UniformMatrix4fv`). `gfx_gl_load` fails loudly (returns `false`) if *any* of the 25 fails to resolve, rather than leaving some members `NULL` to crash on first use later — same robustness `iris`'s `net_init` already applies to its own `WS2API` table.
Currently `static` functions directly in `examples/hello_cube.c` (not yet
`AETHER_API`/`AETHER_INLINE` — that naming/linkage question gets resolved
when this is actually promoted into `aether-gfx.h`), and still using the
original transparent `HWND`/`HDC`/`HGLRC`-fields struct and a raw
`const char* title` — decision 10's opaque-storage/`str8`-title shape above
is the target for that promotion, not yet reflected in the example. Uses
the ANSI (`A`-suffixed) Win32 functions throughout (`CreateWindowExA`, not
`CreateWindowExW`) for simplicity — window titles here are plain ASCII;
revisit if a real need for wide/Unicode titles ever shows up.

## Usage sketch (illustrative, GL pieces not yet real)

```c
GfxWindow win;
if (!gfx_window_open(&win, STR("aether cube"), 1280, 720)) { /* handle failure */ }

GLuint prog = gfx_shader_compile(vs_src, fs_src);  /* R5, not yet written */

u64 t_prev = time_mark();
while (!gfx_window_should_close(&win))
{
    gfx_window_pump(&win);   /* R1 -- implemented */

    u64 t_now = time_mark();
    f32 dt = (f32)time_elapsed_sec(t_prev, t_now);   /* R4 */
    t_prev = t_now;

    mat4 model = mat4_rotate(/* axis, angle accumulated by dt */);  /* not yet implemented, see vec-math-design.md */
    mat4 mvp   = mat4_mul(proj, mat4_mul(view, model));

    glUseProgram(prog);
    glUniformMatrix4fv(mvp_loc, 1, GL_FALSE, mvp.e);
    glDrawArrays(GL_TRIANGLES, 0, 36);

    /* gfx_window_swap(&win); -- R2, not yet written */
}
gfx_window_close(&win);
```

## Pitfalls to preserve when implementing the rest

- **Don't store a pointer to a by-value-returned local in `GWLP_USERDATA`**
  — decision 9's trap. If this ever needs a second window (it doesn't,
  per Scope), the same `lpCreateParams`/`WM_NCCREATE` pattern still
  applies per-window; don't reach for a global instead.
- **`WM_CLOSE` records the request; it doesn't call `DestroyWindow`
  directly.** Let the caller tear down once, outside the message
  callback — GL resources aren't safe to drop out from under a render
  loop mid-frame.
- **`RegisterClassA` tolerates `ERROR_CLASS_ALREADY_EXISTS`** rather than
  failing — matters if `gfx_window_open` is ever called more than once in
  a process (not expected given the single-window scope, but cheap to
  handle correctly regardless).

## Validation plan

No `ctest` case yet — this is example code, not library code with its own
test suite. Verified by hand, not just read-and-assumed-correct:

- **R1 (window):** built and ran `examples/hello_cube.c`'s window-only
  step, confirmed it stayed alive via `tasklist` (didn't crash on
  startup), then torn down cleanly via `taskkill`.
- **R2 (GL context):** built and ran the context-creation step, redirecting
  `stdout` to a file (`fflush` added right after the `glGetString` calls —
  redirected-to-file `stdout` is fully buffered, and a forcefully killed
  process never gets to flush on exit otherwise). Captured real output
  on this machine's hardware: `GL_VERSION: 4.5.0 - Build 32.0.101.7088`,
  `GL_RENDERER: Intel(R) Iris(R) Xe Graphics`, `GL_VENDOR: Intel` —
  objective proof the two-step WGL bootstrap (decision 8) actually
  produced a real `4.5 core` context, not just "the process didn't
  crash."
- **R3 (GL function loader):** all 25 functions resolved (`gfx_gl_load`
  would otherwise have printed a failure and returned `false`). Beyond
  that, a resolved-non-`NULL` pointer alone doesn't prove the signature or
  calling convention is actually right — so the example also calls a
  cross-section of them (`CreateShader`/`CreateProgram`/`CreateBuffers`/
  `CreateVertexArrays`, then the matching `Delete*`) and prints the
  resulting object IDs: `shader=1 program=2 buffer=1 vao=1`. A wrong ABI
  here would far more likely crash or corrupt the stack than return clean
  small-integer IDs, so this is real evidence the hand-written
  `PFNGL*PROC` typedefs match the driver's actual expectations, not just
  that `wglGetProcAddress` returned something.

- **R5 (shader helper):** verified both paths, not just the happy one. A
  deliberately broken fragment shader (`FragColor = this is not valid
  glsl;`) correctly failed — `gfx_shader_compile` returned `false`, and
  printed the actual driver compiler error via `GetShaderInfoLog`
  (`'this' : reserved word`). The happy path is proven more thoroughly by
  the real triangle below (compiles, links, *and* actually draws) than a
  standalone placeholder shader would, so there's no separate "it
  compiled" case.
- **Real triangle (positions + per-vertex color, DSA-style VAO, draw
  call):** a one-time `glReadPixels` at the window center — timed
  *before* `SwapBuffers`, not after (first attempt got this backwards:
  `glReadPixels` defaults to `GL_BACK`, and after the swap the "back"
  buffer is whatever was previously the front, i.e. unrendered content
  from context creation, not the frame just drawn — read `r=0 g=0 b=0`
  until that ordering was fixed) — came back `r=128 g=63 b=64`. Checked
  against a hand-computed barycentric interpolation of the three vertex
  colors at NDC `(0,0)` (weights `0.5/0.25/0.25` on red/green/blue →
  expected `(128, 64, 64)` at 8-bit): matches within one unit of rounding.
  That's not just "a non-background color appeared" — it's confirmation
  the triangle is rendering in the right place with the right
  interpolated color.

- **The spinning cube** (24 vertices/4 per face so each face is one flat
  color, index buffer, `mat4_rotate`/`mat4_perspective`/`mat4_look_at`
  composed via `mat4_mul` each frame, uniform upload, depth testing):
  verified three ways before trusting it. `glGetError()` after the draw
  call came back `0x0000`. The center pixel came back `r=255 g=0 b=0` —
  exactly pure red, not a blend or garbage value, matching the front
  face's color exactly (every face is 4 duplicated vertices of one
  color, so there's no interpolation across a face to blur the check —
  "is this pixel exactly one of the 6 face colors, or the clear color"
  stays a precise, checkable property even though hand-predicting *which*
  face lands at screen center, the way the triangle's barycentric check
  did, isn't practical for a rotating 3D scene). The corner pixel came
  back `r=25 g=51 b=102`, matching the clear color, confirming the cube
  doesn't fill the screen. Reproduced identically across two separate
  runs. This also exercised `mat4_mul`'s fixed composition order and
  `mat4_rotate`'s fixed third column for the first time under a real,
  running consumer — see `docs/vec-math-design.md`'s "`mat4` bugs found
  during implementation."

Worth deciding later whether `aether-gfx.h`, once promoted to a real
header, gets its own `tests/test_gfx.c` the way every other module has.

## Follow-ups

- R2 (GL context creation) is done — verified via `GL_VERSION`/
  `GL_RENDERER`/`GL_VENDOR` output, see Validation plan.
- R3 (GL function loader) is done — 25 functions resolved and
  smoke-tested, see Validation plan.
- R5 (shader helper) is done — the compile-failure path verified
  directly, the compile-success path verified via the real triangle
  below, see Validation plan.
- A real triangle (position + per-vertex color, DSA VAO, draw call,
  pixel-readback-verified) is done — R1/R2/R3/R5 all working together.
  This is "hello triangle" from the original plan.
- The spinning cube is done — `mat4_rotate`/`mat4_perspective`/
  `mat4_look_at` all implemented and verified (two real bugs caught along
  the way, see `docs/vec-math-design.md`), composed via `mat4_mul` each
  frame, driving a real rotating, depth-tested, perspective-projected
  cube. This is the original plan's end goal for this example.
- Promotion of `examples/hello_cube.c`'s window code into the real
  `aether-gfx.h` — not yet; still example-only, per decision 9. With the
  cube now working end to end, this is the natural next piece of work.
  Promotion should adopt decision 10's opaque-storage/`str8`-title shape
  rather than carrying over the example's current transparent struct and
  `const char* title` as-is.
- `Pool` (`docs/pool-design.md`) is referenced by decision 10 as the
  storage strategy for spawning/destroying windows in arbitrary order, but
  is itself still planning-only, not implemented. Not a blocker for
  promoting single-window code (that path needs no allocator at all per
  decision 10), only for multi-window support specifically.
- Input events (keyboard/mouse) — shape sketched in "Future direction:
  input events" at the end of this doc, informed by `slate`'s shipped
  `SlateEvent`/`slate_poll_event`. Not implemented; still a non-goal.
- The deferred `iris`→`aether-networking.h`/`hermes`→`aether-serial.h`
  rename doesn't block any of the above, but once it happens the three
  sibling headers will look consistent for the first time.

---

## Future direction: input events (not yet implemented)

Not designed from scratch when keyboard/mouse input eventually enters
scope — there's a real, shipped precedent in this project's own lineage
worth following, and a real anti-pattern in the same lineage worth naming
so it doesn't get repeated. Both came from reading two prior projects:
`slate` (a TUI library, already depending on `aether`, already shipped as
`v0.0.1`) and `void` (the pre-`aether` graphics sandbox whose `base.h`
splitting off *became* `aether` in the first place).

**The precedent to follow — `slate`'s `SlateEvent`/`slate_poll_event`:**
```c
SLATE_API b8 slate_poll_event(Slate* s, SlateEvent* out);
```
`SlateEvent` is a flat, tagged struct — a `type` discriminant
(`Key`/`Mouse`/`None`) plus every field for every event kind sitting
directly in the struct (`key`, `ch`, `row`, `col`, `wheel`, `buttons`,
`mod`), not a C `union` keyed by type. Larger per-event footprint, zero
indirection, nothing to cast — the same plain-data preference already all
through `aether`. The caller drains it in a loop
(`while (slate_poll_event(&s, &ev)) { ... }`) — non-blocking, `b8` return,
out-parameter, exactly this project's existing convention already.
Internally there's no event *queue* data structure at all: each call peeks
the OS's own input buffer directly and translates one native record into
one `SlateEvent`; the small bit of session state needed for edge-detection
(which mouse buttons were down *last* call, to compute press/release
transitions) lives explicitly on `Slate*` — the caller-owned context,
never a global.

**One detail that already validates a decision made earlier in this
doc, rather than contradicting it:** `slate` does *not* fold resize into
`SlateEvent` — it's `slate_poll_resize`, a separate, differently-shaped
concern. That's the same split `aether-gfx` already has
(`should_close`/`width`/`height` as direct `GfxWindow` fields, not a
hypothetical unified event stream) — real confirmation, not just a guess,
that this separation holds up under a second, independent design.

**The anti-pattern to name, from `void`'s `main_win32.c`:** it handles
`WM_SIZE`/`WM_SIZING`/`WM_PAINT` by calling its render function and
`SwapBuffers` *directly inside the window procedure*, and reaches for
window/app context through `static App* g_app; static PlatformWin32*
g_plat;` — file-scope globals — rather than threading it through
explicitly. That's a real, lived-in example of exactly the hidden-global-
state shape this project's own conventions have been deliberately built
to avoid (the `GfxWindow*` out-parameter, `WM_NCCREATE`'s
`lpCreateParams` instead of a global, `AETHER_NO_SIMD` as an explicit
flag instead of implicit state) — worth keeping in mind precisely because
it's where this lineage already went wrong once.

One thing `void`'s same code *does* validate (even via an anti-pattern):
rendering really does get called straight from inside Win32 message
handling in real practice, not kept politely separate — reinforcing
decision 2 (windowing and rendering in one file) rather than undermining
it.

**The mechanical shape this points to, when the time comes:**
```c
typedef struct GfxEvent
{
    GfxEventType type;     /* None/Key/Mouse */
    /* ... flat fields per slate's shape, not a nested union ... */
} GfxEvent;

b8 gfx_window_poll_event(GfxWindow* win, GfxEvent* out);
```
Mechanically: `gfx_wndproc_` would *enqueue* a translated `GfxEvent` for
`WM_KEYDOWN`/`WM_MOUSEMOVE`/etc. instead of handling them inline, and
`gfx_window_poll_event` drains that queue for the caller. The queue
itself should be a small, fixed-capacity FIFO living on `GfxWindow` —
*not* `aether`'s `RingBuffer`. `RingBuffer` is built for cross-thread
single-producer/single-consumer safety (atomics, acquire/release
ordering); `gfx_wndproc_` and the caller's poll loop run on the *same*
thread (`DispatchMessage` calls the window procedure synchronously from
whichever thread is pumping messages), so there's no cross-thread
handoff here to pay that machinery for. A plain array with a head/tail
index is the right-sized tool, matching the same "don't reach for
machinery the problem doesn't need" judgment already applied to `v128_`'s
scalar fallback and `AETHER_IMPLEMENTATION`'s shared-macro choice.

Not implemented now — input handling remains an explicit non-goal (Scope)
until a real consumer needs it, same as everything else deferred in this
project. Written down here so the shape is settled *before* it's needed,
not invented under pressure once the cube wants mouse-look.

