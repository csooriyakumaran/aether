/* Step 2: window + a modern core-profile GL context. Step 1 (window only)
   proved the platform plumbing; this proves the two-step WGL bootstrap
   (throwaway legacy context -> resolve wglCreateContextAttribsARB -> real
   4.5 core context) actually works, before any shader/VBO code (R3/R5)
   needs to exist. Verified by printing GL_VERSION/GL_RENDERER/GL_VENDOR
   and clearing the window to a solid color each frame.
   See docs/aether-gfx-design.md decision 8. */
#define AETHER_IMPLEMENTATION
#include "aether/aether.h"

#include <windows.h>
#include <GL/gl.h>
#include <stdio.h>

/* ---- WGL extension constants (WGL_ARB_create_context) -- hand-defined,
   not pulled from Khronos's wglext.h, matching this project's "no new
   dependencies" stance (same reasoning as the hand-rolled GL function
   loader, docs/aether-gfx-design.md decision 7). These are registered
   extension constants; stable, never going to change. */
#define WGL_CONTEXT_MAJOR_VERSION_ARB 0x2091
#define WGL_CONTEXT_MINOR_VERSION_ARB 0x2092
#define WGL_CONTEXT_PROFILE_MASK_ARB  0x9126
#define WGL_CONTEXT_CORE_PROFILE_BIT_ARB 0x00000001

/* WGL_ARB_pixel_format -- needed only for MSAA; this is exactly the
   "hidden window" cost named as deferred in docs/aether-gfx-design.md
   decision 8, now actually being paid. */
#define WGL_DRAW_TO_WINDOW_ARB 0x2001
#define WGL_SUPPORT_OPENGL_ARB 0x2010
#define WGL_DOUBLE_BUFFER_ARB  0x2011
#define WGL_PIXEL_TYPE_ARB     0x2013
#define WGL_COLOR_BITS_ARB     0x2014
#define WGL_DEPTH_BITS_ARB     0x2022
#define WGL_STENCIL_BITS_ARB   0x2023
#define WGL_SAMPLE_BUFFERS_ARB 0x2041
#define WGL_SAMPLES_ARB        0x2042
#define WGL_TYPE_RGBA_ARB      0x202B

#define GFX_MSAA_SAMPLES 4 /* one hardcoded default -- no second caller yet to justify a parameter */

typedef HGLRC (WINAPI *PFN_wglCreateContextAttribsARB)(HDC hdc, HGLRC share, const int* attribs);
typedef BOOL  (WINAPI *PFN_wglSwapIntervalEXT)(int interval);
typedef BOOL  (WINAPI *PFN_wglChoosePixelFormatARB)(HDC hdc, const int* attrib_ilist, const FLOAT* attrib_flist,
                                                     UINT max_formats, int* out_formats, UINT* out_num_formats);

/* ---- GL types/constants beyond what this toolchain's GL/gl.h has (frozen
   at GL 1.1) -- hand-defined for the same reason as the WGL constants
   above: no Khronos glext.h dependency. */
typedef char      GLchar;
typedef ptrdiff_t GLsizeiptr;
typedef ptrdiff_t GLintptr;

#define GL_VERTEX_SHADER   0x8B31
#define GL_FRAGMENT_SHADER 0x8B30
#define GL_COMPILE_STATUS  0x8B81
#define GL_LINK_STATUS     0x8B82
#define GL_STATIC_DRAW     0x88E4
#define GL_MULTISAMPLE     0x809D /* GL 1.3; default-enabled on a multisample framebuffer in core profile, set explicitly anyway */
#define GL_SAMPLES         0x80A9 /* GL 1.3/3.0; queried via glGetIntegerv -- GL 1.1, no loader entry needed */

/* ---- R3: the short, named list of GL functions beyond 1.1 that shader
   compilation, DSA-style buffer/VAO setup, and uniform upload actually
   need -- not a general-purpose loader (docs/aether-gfx-design.md
   decision 7). Each is resolved via wglGetProcAddress, which only works
   once a context is current (R2 must run first). */
typedef GLuint (APIENTRY *PFNGLCREATESHADERPROC)(GLenum type);
typedef void   (APIENTRY *PFNGLSHADERSOURCEPROC)(GLuint shader, GLsizei count, const GLchar* const* string, const GLint* length);
typedef void   (APIENTRY *PFNGLCOMPILESHADERPROC)(GLuint shader);
typedef void   (APIENTRY *PFNGLGETSHADERIVPROC)(GLuint shader, GLenum pname, GLint* params);
typedef void   (APIENTRY *PFNGLGETSHADERINFOLOGPROC)(GLuint shader, GLsizei bufSize, GLsizei* length, GLchar* infoLog);
typedef GLuint (APIENTRY *PFNGLCREATEPROGRAMPROC)(void);
typedef void   (APIENTRY *PFNGLATTACHSHADERPROC)(GLuint program, GLuint shader);
typedef void   (APIENTRY *PFNGLLINKPROGRAMPROC)(GLuint program);
typedef void   (APIENTRY *PFNGLGETPROGRAMIVPROC)(GLuint program, GLenum pname, GLint* params);
typedef void   (APIENTRY *PFNGLGETPROGRAMINFOLOGPROC)(GLuint program, GLsizei bufSize, GLsizei* length, GLchar* infoLog);
typedef void   (APIENTRY *PFNGLDELETESHADERPROC)(GLuint shader);
typedef void   (APIENTRY *PFNGLDELETEPROGRAMPROC)(GLuint program);
typedef void   (APIENTRY *PFNGLUSEPROGRAMPROC)(GLuint program);

typedef void   (APIENTRY *PFNGLCREATEBUFFERSPROC)(GLsizei n, GLuint* buffers);
typedef void   (APIENTRY *PFNGLNAMEDBUFFERDATAPROC)(GLuint buffer, GLsizeiptr size, const void* data, GLenum usage);
typedef void   (APIENTRY *PFNGLDELETEBUFFERSPROC)(GLsizei n, const GLuint* buffers);
typedef void   (APIENTRY *PFNGLCREATEVERTEXARRAYSPROC)(GLsizei n, GLuint* arrays);
typedef void   (APIENTRY *PFNGLVERTEXARRAYATTRIBFORMATPROC)(GLuint vaobj, GLuint attribindex, GLint size, GLenum type, GLboolean normalized, GLuint relativeoffset);
typedef void   (APIENTRY *PFNGLVERTEXARRAYVERTEXBUFFERPROC)(GLuint vaobj, GLuint bindingindex, GLuint buffer, GLintptr offset, GLsizei stride);
typedef void   (APIENTRY *PFNGLVERTEXARRAYATTRIBBINDINGPROC)(GLuint vaobj, GLuint attribindex, GLuint bindingindex);
typedef void   (APIENTRY *PFNGLENABLEVERTEXARRAYATTRIBPROC)(GLuint vaobj, GLuint index);
typedef void   (APIENTRY *PFNGLBINDVERTEXARRAYPROC)(GLuint array);
typedef void   (APIENTRY *PFNGLDELETEVERTEXARRAYSPROC)(GLsizei n, const GLuint* arrays);
typedef void   (APIENTRY *PFNGLVERTEXARRAYELEMENTBUFFERPROC)(GLuint vaobj, GLuint buffer);

typedef GLint  (APIENTRY *PFNGLGETUNIFORMLOCATIONPROC)(GLuint program, const GLchar* name);
typedef void   (APIENTRY *PFNGLUNIFORMMATRIX4FVPROC)(GLint location, GLsizei count, GLboolean transpose, const GLfloat* value);

typedef struct GfxGL
{
    PFNGLCREATESHADERPROC      CreateShader;
    PFNGLSHADERSOURCEPROC      ShaderSource;
    PFNGLCOMPILESHADERPROC     CompileShader;
    PFNGLGETSHADERIVPROC       GetShaderiv;
    PFNGLGETSHADERINFOLOGPROC  GetShaderInfoLog;
    PFNGLCREATEPROGRAMPROC     CreateProgram;
    PFNGLATTACHSHADERPROC      AttachShader;
    PFNGLLINKPROGRAMPROC       LinkProgram;
    PFNGLGETPROGRAMIVPROC      GetProgramiv;
    PFNGLGETPROGRAMINFOLOGPROC GetProgramInfoLog;
    PFNGLDELETESHADERPROC      DeleteShader;
    PFNGLDELETEPROGRAMPROC     DeleteProgram;
    PFNGLUSEPROGRAMPROC        UseProgram;

    PFNGLCREATEBUFFERSPROC            CreateBuffers;
    PFNGLNAMEDBUFFERDATAPROC          NamedBufferData;
    PFNGLDELETEBUFFERSPROC            DeleteBuffers;
    PFNGLCREATEVERTEXARRAYSPROC       CreateVertexArrays;
    PFNGLVERTEXARRAYATTRIBFORMATPROC  VertexArrayAttribFormat;
    PFNGLVERTEXARRAYVERTEXBUFFERPROC  VertexArrayVertexBuffer;
    PFNGLVERTEXARRAYATTRIBBINDINGPROC VertexArrayAttribBinding;
    PFNGLENABLEVERTEXARRAYATTRIBPROC  EnableVertexArrayAttrib;
    PFNGLBINDVERTEXARRAYPROC          BindVertexArray;
    PFNGLDELETEVERTEXARRAYSPROC       DeleteVertexArrays;
    PFNGLVERTEXARRAYELEMENTBUFFERPROC VertexArrayElementBuffer;

    PFNGLGETUNIFORMLOCATIONPROC GetUniformLocation;
    PFNGLUNIFORMMATRIX4FVPROC   UniformMatrix4fv;
} GfxGL;

/* Fails loudly (false) if *any* function fails to resolve, rather than
   leaving some members NULL and crashing later on first use -- same
   robustness iris's net_init already applies to its own WS2API table. */
static b8 gfx_gl_load(GfxGL* gl)
{
    *gl = (GfxGL){0};

#define GFX_GL_LOAD_(field, type, name) do {           \
        gl->field = (type)wglGetProcAddress(name);     \
        if (!gl->field) return false;                  \
    } while (0)

    GFX_GL_LOAD_(CreateShader,      PFNGLCREATESHADERPROC,      "glCreateShader");
    GFX_GL_LOAD_(ShaderSource,      PFNGLSHADERSOURCEPROC,      "glShaderSource");
    GFX_GL_LOAD_(CompileShader,     PFNGLCOMPILESHADERPROC,     "glCompileShader");
    GFX_GL_LOAD_(GetShaderiv,       PFNGLGETSHADERIVPROC,       "glGetShaderiv");
    GFX_GL_LOAD_(GetShaderInfoLog,  PFNGLGETSHADERINFOLOGPROC,  "glGetShaderInfoLog");
    GFX_GL_LOAD_(CreateProgram,     PFNGLCREATEPROGRAMPROC,     "glCreateProgram");
    GFX_GL_LOAD_(AttachShader,      PFNGLATTACHSHADERPROC,      "glAttachShader");
    GFX_GL_LOAD_(LinkProgram,       PFNGLLINKPROGRAMPROC,       "glLinkProgram");
    GFX_GL_LOAD_(GetProgramiv,      PFNGLGETPROGRAMIVPROC,      "glGetProgramiv");
    GFX_GL_LOAD_(GetProgramInfoLog, PFNGLGETPROGRAMINFOLOGPROC, "glGetProgramInfoLog");
    GFX_GL_LOAD_(DeleteShader,      PFNGLDELETESHADERPROC,      "glDeleteShader");
    GFX_GL_LOAD_(DeleteProgram,     PFNGLDELETEPROGRAMPROC,     "glDeleteProgram");
    GFX_GL_LOAD_(UseProgram,        PFNGLUSEPROGRAMPROC,        "glUseProgram");

    GFX_GL_LOAD_(CreateBuffers,            PFNGLCREATEBUFFERSPROC,            "glCreateBuffers");
    GFX_GL_LOAD_(NamedBufferData,          PFNGLNAMEDBUFFERDATAPROC,          "glNamedBufferData");
    GFX_GL_LOAD_(DeleteBuffers,            PFNGLDELETEBUFFERSPROC,            "glDeleteBuffers");
    GFX_GL_LOAD_(CreateVertexArrays,       PFNGLCREATEVERTEXARRAYSPROC,       "glCreateVertexArrays");
    GFX_GL_LOAD_(VertexArrayAttribFormat,  PFNGLVERTEXARRAYATTRIBFORMATPROC,  "glVertexArrayAttribFormat");
    GFX_GL_LOAD_(VertexArrayVertexBuffer,  PFNGLVERTEXARRAYVERTEXBUFFERPROC,  "glVertexArrayVertexBuffer");
    GFX_GL_LOAD_(VertexArrayAttribBinding, PFNGLVERTEXARRAYATTRIBBINDINGPROC, "glVertexArrayAttribBinding");
    GFX_GL_LOAD_(EnableVertexArrayAttrib,  PFNGLENABLEVERTEXARRAYATTRIBPROC,  "glEnableVertexArrayAttrib");
    GFX_GL_LOAD_(BindVertexArray,          PFNGLBINDVERTEXARRAYPROC,          "glBindVertexArray");
    GFX_GL_LOAD_(DeleteVertexArrays,       PFNGLDELETEVERTEXARRAYSPROC,       "glDeleteVertexArrays");
    GFX_GL_LOAD_(VertexArrayElementBuffer, PFNGLVERTEXARRAYELEMENTBUFFERPROC, "glVertexArrayElementBuffer");

    GFX_GL_LOAD_(GetUniformLocation, PFNGLGETUNIFORMLOCATIONPROC, "glGetUniformLocation");
    GFX_GL_LOAD_(UniformMatrix4fv,   PFNGLUNIFORMMATRIX4FVPROC,   "glUniformMatrix4fv");

#undef GFX_GL_LOAD_
    return true;
}

/* R5: GLSL source in, program handle + pass/fail out. Compile/link
   failures print the driver's actual error text (GetShaderInfoLog/
   GetProgramInfoLog) to stderr rather than just reporting false with no
   detail -- a fixed 1024-byte buffer is plenty for a shader error message
   and keeps this from needing an Arena for a one-off diagnostic string. */
static b8 gfx_shader_compile(GfxGL* gl, const char* vs_src, const char* fs_src, GLuint* out_program)
{
    GLint status;
    char  log[1024];

    GLuint vs = gl->CreateShader(GL_VERTEX_SHADER);
    gl->ShaderSource(vs, 1, &vs_src, NULL);
    gl->CompileShader(vs);
    gl->GetShaderiv(vs, GL_COMPILE_STATUS, &status);
    if (!status)
    {
        gl->GetShaderInfoLog(vs, sizeof(log), NULL, log);
        fprintf(stderr, "vertex shader compile failed:\n%s\n", log);
        gl->DeleteShader(vs);
        return false;
    }

    GLuint fs = gl->CreateShader(GL_FRAGMENT_SHADER);
    gl->ShaderSource(fs, 1, &fs_src, NULL);
    gl->CompileShader(fs);
    gl->GetShaderiv(fs, GL_COMPILE_STATUS, &status);
    if (!status)
    {
        gl->GetShaderInfoLog(fs, sizeof(log), NULL, log);
        fprintf(stderr, "fragment shader compile failed:\n%s\n", log);
        gl->DeleteShader(vs);
        gl->DeleteShader(fs);
        return false;
    }

    GLuint prog = gl->CreateProgram();
    gl->AttachShader(prog, vs);
    gl->AttachShader(prog, fs);
    gl->LinkProgram(prog);
    gl->GetProgramiv(prog, GL_LINK_STATUS, &status);

    /* shader objects aren't needed standalone once linked into the program;
       deleting without detaching is fine -- GL defers actual deletion
       until the program itself is deleted */
    gl->DeleteShader(vs);
    gl->DeleteShader(fs);

    if (!status)
    {
        gl->GetProgramInfoLog(prog, sizeof(log), NULL, log);
        fprintf(stderr, "program link failed:\n%s\n", log);
        gl->DeleteProgram(prog);
        return false;
    }

    *out_program = prog;
    return true;
}

typedef struct GfxWindow
{
    HWND  hwnd;
    HDC   hdc;
    HGLRC hglrc;
    u32   width, height;
    b8    should_close;
} GfxWindow;

static LRESULT CALLBACK gfx_wndproc_(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    GfxWindow* win;

    /* WM_NCCREATE arrives synchronously inside CreateWindowExA, before it
       returns -- capturing lpCreateParams here (not after creation) means
       every later message, with no gap, has a valid pointer to use. */
    if (msg == WM_NCCREATE)
    {
        CREATESTRUCTA* cs = (CREATESTRUCTA*)lp;
        SetWindowLongPtrA(hwnd, GWLP_USERDATA, (LONG_PTR)cs->lpCreateParams);
        return DefWindowProcA(hwnd, msg, wp, lp);
    }

    win = (GfxWindow*)GetWindowLongPtrA(hwnd, GWLP_USERDATA);

    switch (msg)
    {
        case WM_CLOSE:
            /* record the request; don't DestroyWindow here -- let the
               caller tear down in its own time (GL resources etc. aren't
               safe to drop out from under a render loop mid-frame) */
            if (win) win->should_close = true;
            return 0;
        case WM_SIZE:
            if (win) { win->width = LOWORD(lp); win->height = HIWORD(lp); }
            return 0;
    }
    return DefWindowProcA(hwnd, msg, wp, lp);
}

static b8 gfx_window_open(GfxWindow* out, const char* title, u32 width, u32 height)
{
    *out = (GfxWindow){0};
    out->width  = width;
    out->height = height;

    WNDCLASSA wc = {0};
    wc.lpfnWndProc   = gfx_wndproc_;
    wc.hInstance     = GetModuleHandleA(NULL);
    wc.lpszClassName = "aether_gfx_window";
    wc.hCursor       = LoadCursorA(NULL, IDC_ARROW);
    if (!RegisterClassA(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) return false;

    RECT r = {0, 0, (LONG)width, (LONG)height};
    AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE);

    out->hwnd = CreateWindowExA(0, wc.lpszClassName, title, WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT, r.right - r.left, r.bottom - r.top,
        NULL, NULL, wc.hInstance, out);
    if (!out->hwnd) return false;

    ShowWindow(out->hwnd, SW_SHOW);
    return true;
}

static void gfx_window_pump(GfxWindow* win)
{
    MSG msg;
    while (PeekMessageA(&msg, win->hwnd, 0, 0, PM_REMOVE))
    {
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }
}

static b8 gfx_window_should_close(const GfxWindow* win) { return win->should_close; }

/* R2 + MSAA: the WGL bootstrap is now two *stages*, not one.
   Stage 1 is a hidden, throwaway window + legacy context, solely to
   resolve two WGL extension functions -- wglCreateContextAttribsARB
   (needed for a core-profile context) and wglChoosePixelFormatARB
   (needed to pick a multisample-capable pixel format). Both are
   extensions, only resolvable once *some* context is current, so a
   throwaway context is unavoidable either way (R2's original reasoning).
   The hidden *window* specifically is new, and exists only because
   wglChoosePixelFormatARB needs to run: SetPixelFormat may be called
   at most once per window, ever, and stage 2 below needs that one call
   on the *real* window to use the ARB-chosen (multisample) format --
   so the format can't be chosen using the real window's own context,
   that would burn its one SetPixelFormat call on the wrong format.
   This is exactly the "hidden window dance" decision 8 named as the
   cost of MSAA and deferred until there was a reason to pay it.
   Stage 2 uses what stage 1 resolved: pick the real pixel format via
   wglChoosePixelFormatARB, set it on the real window (first and only
   time), then create the real core-profile context exactly as before. */
static b8 gfx_gl_context_create(GfxWindow* win)
{
    HWND tmp_hwnd = CreateWindowExA(0, "aether_gfx_window", "", 0, 0, 0, 1, 1,
        NULL, NULL, GetModuleHandleA(NULL), NULL);
    if (!tmp_hwnd) return false;
    HDC tmp_hdc = GetDC(tmp_hwnd);

    PIXELFORMATDESCRIPTOR pfd = {0};
    pfd.nSize        = sizeof(pfd);
    pfd.nVersion     = 1;
    pfd.dwFlags      = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
    pfd.iPixelType   = PFD_TYPE_RGBA;
    pfd.cColorBits   = 32;
    pfd.cDepthBits   = 24;
    pfd.cStencilBits = 8;
    pfd.iLayerType   = PFD_MAIN_PLANE;

    int tmp_pf = ChoosePixelFormat(tmp_hdc, &pfd);
    if (!tmp_pf || !SetPixelFormat(tmp_hdc, tmp_pf, &pfd))
    {
        ReleaseDC(tmp_hwnd, tmp_hdc); DestroyWindow(tmp_hwnd); return false;
    }

    HGLRC tmp_ctx = wglCreateContext(tmp_hdc);
    if (!tmp_ctx) { ReleaseDC(tmp_hwnd, tmp_hdc); DestroyWindow(tmp_hwnd); return false; }
    wglMakeCurrent(tmp_hdc, tmp_ctx);

    PFN_wglCreateContextAttribsARB wglCreateContextAttribsARB =
        (PFN_wglCreateContextAttribsARB)wglGetProcAddress("wglCreateContextAttribsARB");
    PFN_wglChoosePixelFormatARB wglChoosePixelFormatARB =
        (PFN_wglChoosePixelFormatARB)wglGetProcAddress("wglChoosePixelFormatARB");

    wglMakeCurrent(NULL, NULL);
    wglDeleteContext(tmp_ctx);
    ReleaseDC(tmp_hwnd, tmp_hdc);
    DestroyWindow(tmp_hwnd);

    if (!wglCreateContextAttribsARB || !wglChoosePixelFormatARB) return false;

    win->hdc = GetDC(win->hwnd);
    if (!win->hdc) return false;

    int pf_attribs[] = {
        WGL_DRAW_TO_WINDOW_ARB, TRUE,
        WGL_SUPPORT_OPENGL_ARB, TRUE,
        WGL_DOUBLE_BUFFER_ARB,  TRUE,
        WGL_PIXEL_TYPE_ARB,     WGL_TYPE_RGBA_ARB,
        WGL_COLOR_BITS_ARB,     32,
        WGL_DEPTH_BITS_ARB,     24,
        WGL_STENCIL_BITS_ARB,   8,
        WGL_SAMPLE_BUFFERS_ARB, 1,
        WGL_SAMPLES_ARB,        GFX_MSAA_SAMPLES,
        0
    };
    int  pixel_format = 0;
    UINT num_formats   = 0;
    if (!wglChoosePixelFormatARB(win->hdc, pf_attribs, NULL, 1, &pixel_format, &num_formats) || num_formats == 0)
        return false;

    PIXELFORMATDESCRIPTOR real_pfd = {0};
    real_pfd.nSize = sizeof(real_pfd);
    DescribePixelFormat(win->hdc, pixel_format, sizeof(real_pfd), &real_pfd);
    if (!SetPixelFormat(win->hdc, pixel_format, &real_pfd)) return false;

    int ctx_attribs[] = {
        WGL_CONTEXT_MAJOR_VERSION_ARB, 4,
        WGL_CONTEXT_MINOR_VERSION_ARB, 5,
        WGL_CONTEXT_PROFILE_MASK_ARB, WGL_CONTEXT_CORE_PROFILE_BIT_ARB,
        0
    };
    win->hglrc = wglCreateContextAttribsARB(win->hdc, NULL, ctx_attribs);
    if (!win->hglrc) return false;
    if (!wglMakeCurrent(win->hdc, win->hglrc)) return false;

    /* vsync is a nice-to-have, not load-bearing -- some drivers won't expose it */
    PFN_wglSwapIntervalEXT wglSwapIntervalEXT =
        (PFN_wglSwapIntervalEXT)wglGetProcAddress("wglSwapIntervalEXT");
    if (wglSwapIntervalEXT) wglSwapIntervalEXT(1);

    return true;
}

static void gfx_window_swap(GfxWindow* win) { SwapBuffers(win->hdc); }

static void gfx_window_close(GfxWindow* win)
{
    if (win->hglrc) { wglMakeCurrent(NULL, NULL); wglDeleteContext(win->hglrc); win->hglrc = NULL; }
    if (win->hdc)   { ReleaseDC(win->hwnd, win->hdc); win->hdc = NULL; }
    if (win->hwnd)  { DestroyWindow(win->hwnd); win->hwnd = NULL; }
}

int main(void)
{
    GfxWindow win;
    if (!gfx_window_open(&win, "aether hello window", 1280, 720))
    {
        fprintf(stderr, "failed to open window\n");
        return 1;
    }

    if (!gfx_gl_context_create(&win))
    {
        fprintf(stderr, "failed to create GL context\n");
        gfx_window_close(&win);
        return 1;
    }

    printf("GL_VERSION:  %s\n", (const char*)glGetString(GL_VERSION));
    printf("GL_RENDERER: %s\n", (const char*)glGetString(GL_RENDERER));
    printf("GL_VENDOR:   %s\n", (const char*)glGetString(GL_VENDOR));

    /* Direct proof MSAA is actually active -- querying the hardware's real
       sample count is more precise than inferring it from pixel colors,
       which would need a pixel known to straddle a cube edge exactly. */
    GLint samples = 0;
    glGetIntegerv(GL_SAMPLES, &samples);
    printf("GL_SAMPLES:  %d (expect %d)\n", samples, GFX_MSAA_SAMPLES);

    GfxGL gl;
    if (!gfx_gl_load(&gl))
    {
        fprintf(stderr, "failed to load required GL functions\n");
        fflush(stderr);
        gfx_window_close(&win);
        return 1;
    }

    /* Smoke test: a resolved-non-NULL pointer isn't proof the signature or
       calling convention is right -- actually calling a cross-section of
       them, through the loaded table, is. Create-then-delete one of each
       object kind and print the IDs; a wrong ABI here would crash or
       corrupt the stack, not just return a bad value. */
    GLuint shader  = gl.CreateShader(GL_VERTEX_SHADER);
    GLuint program = gl.CreateProgram();
    GLuint buffer  = 0;  gl.CreateBuffers(1, &buffer);
    GLuint vao     = 0;  gl.CreateVertexArrays(1, &vao);
    printf("GL loader smoke test: shader=%u program=%u buffer=%u vao=%u\n",
        shader, program, buffer, vao);
    gl.DeleteShader(shader);
    gl.DeleteProgram(program);
    gl.DeleteBuffers(1, &buffer);
    gl.DeleteVertexArrays(1, &vao);

    /* R5 smoke test, failure path: a deliberately broken fragment shader
       should fail cleanly (false) and print the driver's real compiler
       error -- proves GetShaderiv/GetShaderInfoLog's failure path works,
       not just the happy path. The real triangle shader below is the
       happy-path proof now -- it compiles, links, AND actually draws,
       which is strictly more evidence than the earlier placeholder test
       this replaced. */
    const char* tri_vs =
        "#version 450 core\n"
        "layout(location = 0) in vec2 pos;\n"
        "layout(location = 1) in vec3 color;\n"
        "out vec3 v_color;\n"
        "void main() { gl_Position = vec4(pos, 0.0, 1.0); v_color = color; }\n";
    const char* bad_fs =
        "#version 450 core\n"
        "out vec4 FragColor;\n"
        "void main() { FragColor = this is not valid glsl; }\n";
    GLuint bad_prog = 0;
    b8 bad_result = gfx_shader_compile(&gl, tri_vs, bad_fs, &bad_prog);
    printf("shader compile smoke test (deliberately broken): compiled=%s (expected false)\n",
        bad_result ? "true" : "false");

    /* The cube: position (vec3) + per-face color (vec3), interleaved in
       one VBO, plus an index buffer (R2/R3/R5 all feeding into this).
       24 vertices (4 per face, duplicated rather than shared across
       faces) so each face is one flat, uncontaminated color -- a shared-
       vertex cube would blend colors across face seams, which would make
       the pixel-readback verification below much harder to reason about
       by hand for no real benefit at this scale. */
    typedef struct Vertex { vec3 pos; vec3 color; } Vertex;
    f32 hs = 0.5f; /* half-size */
    Vertex cube_verts[] = {
        /* front  +z red     */ {{-hs,-hs, hs},{1,0,0}}, {{ hs,-hs, hs},{1,0,0}}, {{ hs, hs, hs},{1,0,0}}, {{-hs, hs, hs},{1,0,0}},
        /* back   -z green   */ {{ hs,-hs,-hs},{0,1,0}}, {{-hs,-hs,-hs},{0,1,0}}, {{-hs, hs,-hs},{0,1,0}}, {{ hs, hs,-hs},{0,1,0}},
        /* right  +x blue    */ {{ hs,-hs, hs},{0,0,1}}, {{ hs,-hs,-hs},{0,0,1}}, {{ hs, hs,-hs},{0,0,1}}, {{ hs, hs, hs},{0,0,1}},
        /* left   -x yellow  */ {{-hs,-hs,-hs},{1,1,0}}, {{-hs,-hs, hs},{1,1,0}}, {{-hs, hs, hs},{1,1,0}}, {{-hs, hs,-hs},{1,1,0}},
        /* top    +y cyan    */ {{-hs, hs, hs},{0,1,1}}, {{ hs, hs, hs},{0,1,1}}, {{ hs, hs,-hs},{0,1,1}}, {{-hs, hs,-hs},{0,1,1}},
        /* bottom -y magenta */ {{-hs,-hs,-hs},{1,0,1}}, {{ hs,-hs,-hs},{1,0,1}}, {{ hs,-hs, hs},{1,0,1}}, {{-hs,-hs, hs},{1,0,1}},
    };
    u32 cube_indices[] = {
         0, 1, 2,  0, 2, 3,  /* front  */
         4, 5, 6,  4, 6, 7,  /* back   */
         8, 9,10,  8,10,11,  /* right  */
        12,13,14, 12,14,15,  /* left   */
        16,17,18, 16,18,19,  /* top    */
        20,21,22, 20,22,23,  /* bottom */
    };

    GLuint vbo = 0; gl.CreateBuffers(1, &vbo);
    gl.NamedBufferData(vbo, sizeof(cube_verts), cube_verts, GL_STATIC_DRAW);
    GLuint ebo = 0; gl.CreateBuffers(1, &ebo);
    gl.NamedBufferData(ebo, sizeof(cube_indices), cube_indices, GL_STATIC_DRAW);

    GLuint cube_vao = 0; gl.CreateVertexArrays(1, &cube_vao);
    gl.VertexArrayVertexBuffer(cube_vao, 0, vbo, 0, sizeof(Vertex));
    gl.VertexArrayElementBuffer(cube_vao, ebo);
    gl.VertexArrayAttribFormat(cube_vao, 0, 3, GL_FLOAT, GL_FALSE, offsetof(Vertex, pos));
    gl.VertexArrayAttribBinding(cube_vao, 0, 0);
    gl.EnableVertexArrayAttrib(cube_vao, 0);
    gl.VertexArrayAttribFormat(cube_vao, 1, 3, GL_FLOAT, GL_FALSE, offsetof(Vertex, color));
    gl.VertexArrayAttribBinding(cube_vao, 1, 0);
    gl.EnableVertexArrayAttrib(cube_vao, 1);

    const char* cube_vs =
        "#version 450 core\n"
        "layout(location = 0) in vec3 pos;\n"
        "layout(location = 1) in vec3 color;\n"
        "out vec3 v_color;\n"
        "uniform mat4 mvp;\n"
        "void main() { gl_Position = mvp * vec4(pos, 1.0); v_color = color; }\n";
    /* Alpha hardcoded in the shader source rather than a uniform -- no
       second caller needs it tunable yet, and it keeps the GL function
       loader untouched (no new glUniform1f entry needed). */
    const char* cube_fs =
        "#version 450 core\n"
        "in vec3 v_color;\n"
        "out vec4 FragColor;\n"
        "void main() { FragColor = vec4(v_color, 0.6); }\n";
    GLuint cube_prog = 0;
    if (!gfx_shader_compile(&gl, cube_vs, cube_fs, &cube_prog))
    {
        fprintf(stderr, "failed to compile cube shader\n");
        fflush(stderr);
        gfx_window_close(&win);
        return 1;
    }
    GLint mvp_loc = gl.GetUniformLocation(cube_prog, "mvp");

    /* Wireframe: a genuinely separate 8-corner/12-edge line buffer, not
       glPolygonMode(GL_LINE) on the existing triangles -- that would also
       draw the diagonal each face's quad-to-2-triangles split introduces,
       giving a triangulated look instead of a clean box wireframe. Color
       is hardcoded black in the shader for the same reason alpha is above
       -- no new uniform-setting function needed in the loader. */
    typedef struct WireVertex { vec3 pos; } WireVertex;
    WireVertex wire_verts[] = {
        {{-hs,-hs, hs}}, {{ hs,-hs, hs}}, {{ hs, hs, hs}}, {{-hs, hs, hs}}, /* front corners 0-3 */
        {{-hs,-hs,-hs}}, {{ hs,-hs,-hs}}, {{ hs, hs,-hs}}, {{-hs, hs,-hs}}, /* back  corners 4-7 */
    };
    u32 wire_indices[] = {
        0,1, 1,2, 2,3, 3,0,  /* front face loop    */
        4,5, 5,6, 6,7, 7,4,  /* back face loop     */
        0,4, 1,5, 2,6, 3,7,  /* front-to-back rails */
    };

    GLuint wire_vbo = 0; gl.CreateBuffers(1, &wire_vbo);
    gl.NamedBufferData(wire_vbo, sizeof(wire_verts), wire_verts, GL_STATIC_DRAW);
    GLuint wire_ebo = 0; gl.CreateBuffers(1, &wire_ebo);
    gl.NamedBufferData(wire_ebo, sizeof(wire_indices), wire_indices, GL_STATIC_DRAW);

    GLuint wire_vao = 0; gl.CreateVertexArrays(1, &wire_vao);
    gl.VertexArrayVertexBuffer(wire_vao, 0, wire_vbo, 0, sizeof(WireVertex));
    gl.VertexArrayElementBuffer(wire_vao, wire_ebo);
    gl.VertexArrayAttribFormat(wire_vao, 0, 3, GL_FLOAT, GL_FALSE, offsetof(WireVertex, pos));
    gl.VertexArrayAttribBinding(wire_vao, 0, 0);
    gl.EnableVertexArrayAttrib(wire_vao, 0);

    const char* wire_vs =
        "#version 450 core\n"
        "layout(location = 0) in vec3 pos;\n"
        "uniform mat4 mvp;\n"
        "void main() { gl_Position = mvp * vec4(pos, 1.0); }\n";
    const char* wire_fs =
        "#version 450 core\n"
        "out vec4 FragColor;\n"
        "void main() { FragColor = vec4(0.0, 0.0, 0.0, 1.0); }\n";
    GLuint wire_prog = 0;
    if (!gfx_shader_compile(&gl, wire_vs, wire_fs, &wire_prog))
    {
        fprintf(stderr, "failed to compile wireframe shader\n");
        fflush(stderr);
        gfx_window_close(&win);
        return 1;
    }
    GLint wire_mvp_loc = gl.GetUniformLocation(wire_prog, "mvp");

    glEnable(GL_DEPTH_TEST); /* needed for correctness here, not just polish --
                                 without it, whichever face is drawn last would
                                 paint over a nearer face regardless of distance */
    glDepthFunc(GL_LEQUAL); /* the wireframe pass draws at the same depth as the
                                fill pass from different vertex data -- GL_LESS
                                (the default) could flicker on ties from tiny
                                floating-point differences between the two */
    glEnable(GL_MULTISAMPLE); /* default-on in core profile given a multisample
                                  framebuffer, but set explicitly rather than
                                  relying on that default */
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); /* for the fill pass's alpha;
                                                           the wireframe's alpha=1
                                                           renders the same either way */

    /* Camera: fixed eye/target/up (R2's mat4_look_at), fixed projection (R2's
       mat4_perspective) -- only the model matrix (R2's mat4_rotate) changes
       per frame. Rotation axis tilted rather than a pure Y-spin so all three
       visible faces visibly move, not just the side ones. */
    vec3 eye_pos  = { 2.5f, 2.0f, 3.0f };
    vec3 target   = { 0.0f, 0.0f, 0.0f };
    vec3 up_dir   = { 0.0f, 1.0f, 0.0f };
    vec3 axis_raw = { 0.3f, 1.0f, 0.2f };
    vec3 axis     = vec3_normalize(axis_raw);

    mat4 view = mat4_look_at(eye_pos, target, up_dir);
    mat4 proj = mat4_perspective(45.0f * (3.14159265f / 180.0f), (f32)win.width / (f32)win.height, 0.1f, 100.0f);

    fflush(stdout); /* redirected-to-file stdout is fully buffered; flush so a
                        killed (not cleanly exited) process still leaves evidence */
    fflush(stderr); /* catches gfx_shader_compile's error-log output above */

    u64 t_start = time_mark();
    b8  checked_pixel = false;
    while (!gfx_window_should_close(&win))
    {
        gfx_window_pump(&win);

        f32  angle = (f32)time_elapsed_sec(t_start, time_mark()) * 1.0f; /* 1 rad/sec */
        mat4 model = mat4_rotate(axis, angle);
        mat4 mvp   = mat4_mul(proj, mat4_mul(view, model)); /* model first, then view, then proj -- mat4_mul(a,b) means standard a*b now */

        glClearColor(0.1f, 0.2f, 0.4f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        gl.BindVertexArray(cube_vao);
        gl.UseProgram(cube_prog);
        gl.UniformMatrix4fv(mvp_loc, 1, GL_FALSE, mvp.e); /* GL_FALSE: GLSL mat4 is column-major too, matching our storage exactly -- no transpose needed */
        glDrawElements(GL_TRIANGLES, 36, GL_UNSIGNED_INT, NULL);

        gl.BindVertexArray(wire_vao);
        gl.UseProgram(wire_prog);
        gl.UniformMatrix4fv(wire_mvp_loc, 1, GL_FALSE, mvp.e); /* same mvp, different program's own uniform location */
        glDrawElements(GL_LINES, 24, GL_UNSIGNED_INT, NULL);

        /* One-time verification: glGetError() for API-level correctness,
           then a handful of pixel reads, after both passes so the readback
           reflects the composited frame. Must happen before SwapBuffers --
           same GL_BACK-vs-front reasoning as the triangle step. The center
           pixel is no longer a pure face color now that the fill pass
           blends with alpha=0.6 against the clear color already in the
           buffer: expected = 0.6*red + 0.4*clear = 0.6*(255,0,0) +
           0.4*(26,51,102) =~ (163,20,41). The corner pixel is untouched by
           either pass, so it still should be exactly the clear color. */
        if (!checked_pixel)
        {
            GLenum err = glGetError();
            printf("glGetError after draw: 0x%04x (expect 0)\n", (unsigned)err);

            unsigned char center[3], corner[3];
            glReadPixels((GLint)(win.width/2), (GLint)(win.height/2), 1, 1, GL_RGB, GL_UNSIGNED_BYTE, center);
            glReadPixels(2, 2, 1, 1, GL_RGB, GL_UNSIGNED_BYTE, corner); /* near a screen corner -- cube shouldn't reach this far */
            printf("center pixel (expect ~163,20,41 -- 0.6 red blended onto the clear color): r=%u g=%u b=%u\n",
                center[0], center[1], center[2]);
            printf("corner pixel (expect clear color ~26,51,102): r=%u g=%u b=%u\n",
                corner[0], corner[1], corner[2]);
            fflush(stdout);
            checked_pixel = true;
        }

        gfx_window_swap(&win);
    }

    gl.DeleteProgram(wire_prog);
    gl.DeleteVertexArrays(1, &wire_vao);
    gl.DeleteBuffers(1, &wire_ebo);
    gl.DeleteBuffers(1, &wire_vbo);
    gl.DeleteProgram(cube_prog);
    gl.DeleteVertexArrays(1, &cube_vao);
    gl.DeleteBuffers(1, &ebo);
    gl.DeleteBuffers(1, &vbo);
    gfx_window_close(&win);
    return 0;
}
