/*---------------------------------------------------------------------------*\
  AETHER

  Minimal Core Library for C/C++

  Author      : C. Sooriyakumaran
  Created     : 2026-06-18
  License     : MIT

  https://github.com/csooriyakumaran/aether

  DESCRIPTIONS
  ------------

  Core types, memory arenas, spans, assertions, and utility primitives.

  Do this:
      #define AETHER_IMPLEMENTATION
  before you include this file in *one* C or C++ file to create the
  implementation.

  // i.e.
  #include ...
  #include ...
  #include ...

  #define AETHER_IMPLEMENTATION
  #include "aether/aether.h"

  LINKAGE DEFINES
  --------------

  - AETHER_STATIC             API functions become static (private to the TU)
                              Requires AETHER_IMPLEMENTATION in the *same* file
                              no other TU can use the library.

  - AETHER_BUILD_DLL          building aether as a shared library. Define
                              together with AETHER_IMPLEMENTATION in the DLL's
                              TU; marks the API dllexport
                              (visibility("default")) on POSIX

  - AETHER_DLL                consuming aether as a shared library; marks the
                              API dllimport. Do not define AETHER_IMPLEMENTATION

  CONFIG DEFINES
  --------------

  - AETHER_BUILD_DEBUG=0|1    force debug/release behaviour
                              (default: 1 unless NDEBUG is defined)

  - AETHER_ENABLE_ASSERTS=0|1 force asserts on/off
                              (default: AETHER_BUILD_DEBUG)

  OPTIONAL OPT-OUT DEFINES
  ------------------------

  - AETHER_NO_MINMAX:          skips defining MIN/MAX if not already defined
  - AETHER_NO_ASSERT:          skips defining ASSERT if not already defined
  - AETHER_NO_ARRAY_COUNT:     skips defining ARRAY_COUNT if not already defined
  - AETHER_NO_NUMERIC_LIMITS:  skips defining *_MIN / *_MAX-style limits
                               e.g., for I8/I16/I32/I64/U8/U16/U32/U64
  - AETHER_NO_SIMD:            opts out of simd operations (e.g., for vec4)

\*---------------------------------------------------------------------------*/
#ifndef AETHER_H_
#define AETHER_H_

/*-------- C O N T E X T ----------------------------------------------------*/

// COMPILER
#if defined(__clang__)
    #define AETHER_COMPILER_CLANG 1
#elif defined(_MSC_VER)
    #define AETHER_COMPILER_MSVC 1
#elif defined(__GNUC__)
    #define AETHER_COMPILER_GCC 1
#endif 

#if !defined(AETHER_COMPILER_MSVC)
    #define AETHER_COMPILER_MSVC 0
#endif
#if !defined(AETHER_COMPILER_GCC)
    #define AETHER_COMPILER_GCC 0
#endif
#if !defined(AETHER_COMPILER_CLANG)
    #define AETHER_COMPILER_CLANG 0
#endif

#if !(AETHER_COMPILER_MSVC || AETHER_COMPILER_CLANG || AETHER_COMPILER_GCC)
    #error "AETHER: unsupported compiler"
#endif

// TOOL-CHAIN / ENVIRONMENT
#if defined(__MINGW32__)
    #define AETHER_ENV_MINGW 1
#else
    #define AETHER_ENV_MINGW 0
#endif

// OS
#if defined(_WIN32)
    #define AETHER_OS_WINDOWS 1
#elif defined(__APPLE__) && defined(__MACH__)
    #include <TargetConditionals.h>
    #if TARGET_OS_MAC
        #define AETHER_OS_MAC 1
    #endif
#elif defined(__linux__)
    #define AETHER_OS_LINUX 1
    #if defined(__ANDROID__)
        #define AETHER_OS_ANDROID 1
    #endif
#elif defined(__FreeBSD__) || defined(__OpenBSD__) || defined(__NetBSD__)
    #define AETHER_OS_BSD 1
#endif

#if !defined(AETHER_OS_WINDOWS)
    #define AETHER_OS_WINDOWS 0
#endif
#if !defined(AETHER_OS_MAC)
    #define AETHER_OS_MAC 0
#endif
#if !defined(AETHER_OS_LINUX)
    #define AETHER_OS_LINUX 0
#endif
#if !defined(AETHER_OS_ANDROID)
    #define AETHER_OS_ANDROID 0
#endif
#if !defined(AETHER_OS_BSD)
    #define AETHER_OS_BSD 0
#endif

#define AETHER_OS_POSIX (AETHER_OS_MAC || AETHER_OS_LINUX || AETHER_OS_BSD)

#if !(AETHER_OS_WINDOWS || AETHER_OS_LINUX || AETHER_OS_MAC || AETHER_OS_BSD)
    #error "AETHER: unsupported os"
#endif

// ARCH
#if AETHER_COMPILER_MSVC
    #if defined(_M_X64)
        #define AETHER_ARCH_X64 1
    #elif defined (_M_ARM64)
        #define AETHER_ARCH_ARM64 1
    #elif defined (_M_IX86)
        #define AETHER_ARCH_X86 1
    #endif
#elif AETHER_COMPILER_CLANG || AETHER_COMPILER_GCC
    #if defined(__x86_64__)
        #define AETHER_ARCH_X64 1
    #elif defined(__aarch64__)
        #define AETHER_ARCH_ARM64 1
    #elif defined(__i386__)
        #define AETHER_ARCH_X86 1
    #endif
#endif

#if !defined(AETHER_ARCH_X64)
    #define AETHER_ARCH_X64 0
#endif
#if !defined(AETHER_ARCH_ARM64)
    #define AETHER_ARCH_ARM64 0
#endif
#if !defined(AETHER_ARCH_X86)
    #define AETHER_ARCH_X86 0
#endif 

#if !(AETHER_ARCH_X64 || AETHER_ARCH_ARM64 || AETHER_ARCH_X86)
    #error "AETHER: unsupported architecture"
#endif

// LANG
#if defined(__cplusplus)
    #define AETHER_LANG_CPP 1
    #define AETHER_LANG_C 0
#else
    #define AETHER_LANG_C 1
    #define AETHER_LANG_CPP 0
#endif

#if AETHER_LANG_C && defined(__STDC_VERSION__) && __STDC_VERSION__ >= 202311L
    #define AETHER_LANG_C23 1
#else
    #define AETHER_LANG_C23 0
#endif

// BUILD
#ifndef AETHER_BUILD_DEBUG
    #if !defined(NDEBUG)
        #define AETHER_BUILD_DEBUG 1
    #else
        #define AETHER_BUILD_DEBUG 0
    #endif
#endif // AETHER_BUILD_DEBUG

#if defined(AETHER_STATIC) && defined(AETHER_DLL)
#error "AETHER_STATIC and AETHER_DLL are mutually exclusive"
#endif

#if defined(AETHER_STATIC) && defined(AETHER_BUILD_DLL)
    #error "AETHER_STATIC and AETHER_BUILD_DLL are mutually exclusive"
#endif

#if defined(AETHER_IMPLEMENTATION) && defined(AETHER_DLL) && !defined(AETHER_BUILD_DLL)
    #error "Cannot compile the implementation in DLL-import mode; define AETHER_BUILD_DLL"
#endif

#if AETHER_OS_WINDOWS
    #define AETHER_DLL_EXPORT __declspec(dllexport)
    #define AETHER_DLL_IMPORT __declspec(dllimport)
#else
    #define AETHER_DLL_EXPORT __attribute__((visibility("default")))
    #define AETHER_DLL_IMPORT extern
#endif

#if defined(AETHER_BUILD_DLL)
    #define AETHER_API AETHER_DLL_EXPORT
#elif defined(AETHER_DLL)
    #define AETHER_API AETHER_DLL_IMPORT
#elif defined(AETHER_STATIC)
    #define AETHER_API static
#else
    #define AETHER_API extern
#endif

#if AETHER_COMPILER_MSVC
    #define AETHER_INLINE static __forceinline
    #define AETHER_NOINLINE __declspec(noinline)
#else
    #define AETHER_INLINE static inline __attribute__((always_inline))
    #define AETHER_NOINLINE __attribute__((noinline))
#endif

/* printf-style format checking on aether's _fmt functions.
 *  AETHER_PRINTF(fmt_idx, first_arg): 1-based parameter indices; first_arg 
 *    is 0 for functions that take a va_list. Suffix on declarations, prefix
 *    on definitions that have no separate declaration (e.g., internal)
 *  AETHER_FMT_STR: on the format paramter in both declaration and
 *    definition (MSVC SAL, checked under /analyze).
 *  __MINGW_PRINTF_FORMAT comes from <stdio.h>, included below; macro bodies
 *    expand at their first use, which comes after that include */
#if AETHER_COMPILER_MSVC
    #include <sal.h>
    #define AETHER_PRINTF(fmt_idx, first_arg)
    #define AETHER_FMT_STR _Printf_format_string_
#elif AETHER_ENV_MINGW
    #define AETHER_PRINTF(fmt_idx, first_arg) __attribute__((format(__MINGW_PRINTF_FORMAT, fmt_idx, first_arg)))
    #define AETHER_FMT_STR
#else
    #define AETHER_PRINTF(fmt_idx, first_arg) __attribute__((format(printf, fmt_idx, first_arg)))
    #define AETHER_FMT_STR
#endif

#if defined(AETHER_NO_SIMD)
    #define AETHER_SIMD_SSE  0
    #define AETHER_SIMD_NEON 0
#elif AETHER_ARCH_X64
    #define AETHER_SIMD_SSE  1
    #define AETHER_SIMD_NEON 0
#elif AETHER_ARCH_ARM64
    #define AETHER_SIMD_SSE  0
    #define AETHER_SIMD_NEON 1
#else
    #define AETHER_SIMD_SSE  0
    #define AETHER_SIMD_NEON 0
#endif

#if AETHER_SIMD_SSE
    #include <xmmintrin.h> /* __m128 + SSE1 ops -- add/sub/mul/div/shuffle/set1, all baseline x86-64 */
#elif AETHER_SIMD_NEON
    #include <arm_neon.h> /* float32x4_t + NEON ops, baseline AArch64 */
#endif

/*---------------------------------------------------------------------------*/

#if !AETHER_OS_WINDOWS
    #error "AETHER: Currently only supports Windows"
#endif 

#if !(AETHER_ARCH_X64 || AETHER_ARCH_ARM64)
    #error "AETHER: unsupported architecture (64-bit x64/arm64 required)"
#endif

/*---------------------------------------------------------------------------*/

#ifndef internal
    #define internal static
#endif // internal

#ifndef global
    #define global   static
#endif // global

#ifndef persist
    #define persist  static
#endif // persist

#include <stdio.h>
#include <stddef.h>

#if AETHER_COMPILER_MSVC
    #include <intrin.h> /* for atomics */
#endif // AETHER_COMPILER_MSVC

#if AETHER_LANG_CPP
extern "C"
{
#endif // AETHER_LANG_CPP

/*-------- C O N F I G ------------------------------------------------------*/

#if AETHER_COMPILER_MSVC
    #define AETHER_DEBUG_BREAK() __debugbreak()
#else
    #define AETHER_DEBUG_BREAK() __builtin_trap()
#endif // AETHER_COMPILER_MSVC

#if AETHER_COMPILER_MSVC
    #define AETHER_ALIGN(n) __declspec(align(n))
#else
    #define AETHER_ALIGN(n) __attribute__((aligned(n)))
#endif // AETHER_COMPILER_MSVC

#define AETHER_CACHE_LINE_SIZE 64

#if AETHER_LANG_CPP
    #define AETHER_ALIGNOF_(T) alignof(T)
#else
    #define AETHER_ALIGNOF_(T) _Alignof(T)
#endif // AETHER_LANG_CPP

#if AETHER_LANG_CPP
    #define AETHER_LITERAL_(T) T
#else
    #define AETHER_LITERAL_(T) (T)
#endif // AETHER_LANG_CPP

#if AETHER_LANG_CPP
    #define AETHER_STATIC_ASSERT(cond, msg) static_assert(cond, msg)
#else
    #define AETHER_STATIC_ASSERT(cond, msg) _Static_assert(cond, msg) /* C11 */
#endif // AETHER_LANG_CPP

/*---------------------------------------------------------------------------*/

#ifndef AETHER_ENABLE_ASSERTS
    #if AETHER_BUILD_DEBUG
        #define AETHER_ENABLE_ASSERTS 1
    #else
        #define AETHER_ENABLE_ASSERTS 0
    #endif
#endif // AETHER_ENABLE_ASSERTS

#if AETHER_ENABLE_ASSERTS
    #define AETHER_ASSERT_(x) do {                                                  \
        if (!(x)) {                                                                 \
            fprintf(stderr, "ASSERT FAILED: %s [%s:%d]\n", #x, __FILE__, __LINE__); \
            AETHER_DEBUG_BREAK();                                                   \
        }                                                                           \
    } while (0)
#else
    #define AETHER_ASSERT_(x) ((void)0)
#endif // AETHER_ENABLE_ASSERTS

#ifndef AETHER_NO_ASSERT
    #ifndef ASSERT
    #define ASSERT(x) AETHER_ASSERT_(x)
    #endif // ASSERT
#endif // AETHER_NO_ASSERT

#define FATAL(msg) do {  \
    fprintf(stderr, "FATAL ERROR: %s [%s:%d]\n", msg, __FILE__, __LINE__); \
    AETHER_DEBUG_BREAK(); \
} while (0)

#define AETHER_I8_MIN_   (-0x7F - 1)
#define AETHER_I8_MAX_     0x7F
#define AETHER_U8_MAX_     0xFFu

#define AETHER_I16_MIN_  (-0x7FFF - 1)
#define AETHER_I16_MAX_    0x7FFF
#define AETHER_U16_MAX_    0xFFFFu

#define AETHER_I32_MIN_  (-0x7FFFFFFF - 1)
#define AETHER_I32_MAX_    0x7FFFFFFF
#define AETHER_U32_MAX_    0xFFFFFFFFu

#define AETHER_I64_MIN_  (-0x7FFFFFFFFFFFFFFFll - 1)
#define AETHER_I64_MAX_    0x7FFFFFFFFFFFFFFFll
#define AETHER_U64_MAX_    0xFFFFFFFFFFFFFFFFull

#ifndef AETHER_NO_NUMERIC_LIMITS
    #define I8_MIN AETHER_I8_MIN_
    #define I8_MAX AETHER_I8_MAX_
    #define U8_MAX AETHER_U8_MAX_

    #define I16_MIN AETHER_I16_MIN_
    #define I16_MAX AETHER_I16_MAX_
    #define U16_MAX AETHER_U16_MAX_

    #define I32_MIN AETHER_I32_MIN_
    #define I32_MAX AETHER_I32_MAX_
    #define U32_MAX AETHER_U32_MAX_

    #define I64_MIN AETHER_I64_MIN_
    #define I64_MAX AETHER_I64_MAX_
    #define U64_MAX AETHER_U64_MAX_
#endif // AETHER_NO_NUMERIC_LIMITS

#if AETHER_LANG_C && !AETHER_LANG_C23
    #ifndef true
    #define true 1
    #endif // true

    #ifndef false
    #define false 0
    #endif // false
#endif

/* ARRAYS ONLY: decays silently on pointers */
#define AETHER_ARRAY_COUNT_(a) (sizeof(a) / sizeof((a)[0]))

#ifndef AETHER_NO_ARRAY_COUNT
    #ifndef ARRAY_COUNT
    #define ARRAY_COUNT(a) AETHER_ARRAY_COUNT_(a)
    #endif // ARRAY_COUNT
#endif // AETHER_NO_ARRAY_COUNT

#define AETHER_MIN_(a, b) ((a) < (b) ? (a) : (b))
#define AETHER_MAX_(a, b) ((a) > (b) ? (a) : (b))

#ifndef AETHER_NO_MINMAX
    #ifndef MIN
    #define MIN(a, b) AETHER_MIN_(a, b)
    #endif // MIN
    #ifndef MAX
    #define MAX(a, b) AETHER_MAX_(a, b)
    #endif // MAX
#endif // AETHER_NO_MINMAX

#define AETHER_DEBUG_FILL 0xDD /* sentinal byte for released but valid memory */

/*-------- T Y P E S --------------------------------------------------------*/

typedef signed char         i8; AETHER_STATIC_ASSERT(sizeof(i8)  == 1, "i8  != 1 byte");
typedef signed short       i16; AETHER_STATIC_ASSERT(sizeof(i16) == 2, "i16 != 2 bytes");
typedef signed int         i32; AETHER_STATIC_ASSERT(sizeof(i32) == 4, "i32 != 4 bytes");
typedef signed long long   i64; AETHER_STATIC_ASSERT(sizeof(i64) == 8, "i64 != 8 bytes");

typedef unsigned char       u8; AETHER_STATIC_ASSERT(sizeof(u8)  == 1, "u8  != 1 byte");
typedef unsigned short     u16; AETHER_STATIC_ASSERT(sizeof(u16) == 2, "u16 != 2 bytes");
typedef unsigned int       u32; AETHER_STATIC_ASSERT(sizeof(u32) == 4, "u32 != 4 bytes");
typedef unsigned long long u64; AETHER_STATIC_ASSERT(sizeof(u64) == 8, "u64 != 8 bytes");

typedef float              f32; AETHER_STATIC_ASSERT(sizeof(f32) == 4, "f32 != 4 bytes");
typedef double             f64; AETHER_STATIC_ASSERT(sizeof(f64) == 8, "f64 != 8 bytes");

typedef u8                  b8; AETHER_STATIC_ASSERT(sizeof(b8)  == 1, "b8  != 1 byte");
typedef u32                b32; AETHER_STATIC_ASSERT(sizeof(b32) == 4, "b32 != 4 bytes");

typedef struct bytes {       u8* data; u64 size; } bytes;
typedef struct view  { const u8* data; u64 size; } view;

typedef union vec2 vec2;
typedef union vec3 vec3;
typedef union vec4 vec4;
typedef union mat4 mat4;
typedef union quat quat;

/*-------- B I T - M A S K S ------------------------------------------------*/

#define BIT8(x)  ((u8)  (1u   << (x)))
#define BIT16(x) ((u16) (1u   << (x)))
#define BIT32(x) ((u32) (1u   << (x)))
#define BIT64(x) ((u64) (1ull << (x)))

#define BIT(x) BIT64(x)

#define KB(n) (((u64)(n)) << 10)
#define MB(n) (((u64)(n)) << 20)
#define GB(n) (((u64)(n)) << 30)
#define TB(n) (((u64)(n)) << 40)


/*-------- A T O M I C S ----------------------------------------------------*/

AETHER_STATIC_ASSERT(sizeof(void*) == 8, "aether atomics require a 64-bit target");

#if AETHER_COMPILER_GCC || AETHER_COMPILER_CLANG
    #define AETHER_ATOMICS_GNU  1
    #define AETHER_ATOMICS_MSVC 0
#elif AETHER_COMPILER_MSVC && (AETHER_ARCH_X64 || AETHER_ARCH_ARM64)
    #define AETHER_ATOMICS_GNU  0
    #define AETHER_ATOMICS_MSVC 1
#else
    #error "AETHER atomics: unsupported compiler/architecture pair (GCC/Clang on any arch, or MSVC on x64/arm64)"
#endif

#if AETHER_ATOMICS_MSVC
    #if AETHER_ARCH_X64
        #define AETHER_MSVC_BARRIER_() _ReadWriteBarrier()
    #else
        /* DMB ISH: full two-way barrier, stronger than acquire/release alone need -- deliberate, not an oversight */
        #define AETHER_MSVC_BARRIER_() __dmb(0x0B)
    #endif
#endif

AETHER_INLINE u64 atomic_load_acq_u64(const u64* p)
{
#if AETHER_ATOMICS_GNU
    return __atomic_load_n(p, __ATOMIC_ACQUIRE);
#else
    u64 v = (u64)__iso_volatile_load64((const volatile __int64*)p);
    AETHER_MSVC_BARRIER_();
    return v;
#endif 
}

AETHER_INLINE void atomic_store_rel_u64(u64* p, u64 v)
{
#if AETHER_ATOMICS_GNU
    __atomic_store_n(p, v, __ATOMIC_RELEASE);
#else
    AETHER_MSVC_BARRIER_();
    __iso_volatile_store64((volatile __int64*)p, (__int64)v);
#endif 
}

/*
 * CAS: Compare and Swap
 *  read current value, and if it still equals the expected value
 *  then replace it with something new. 
 *  returns true if swap occurred, false if *p no longer matches 
 *  expected (in which case *p is untouched).
 */
AETHER_INLINE b8 atomic_cas_u64(u64* p, u64 expected, u64 desired)
{
#if AETHER_ATOMICS_GNU
    return __atomic_compare_exchange_n(p, &expected, desired, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE);
#else
    __int64 prev = _InterlockedCompareExchange64((volatile __int64*)p, (__int64)desired, (__int64)expected);
    return prev == (__int64)expected;
#endif 
}

/*-------- C O M P I L E R - B U I L T - I N --------------------------------*/

#if AETHER_COMPILER_MSVC
    #include <math.h> /* sqrtf is compiler-recognized under /Oi; CRT math is always linked on Windows */
    AETHER_INLINE f32 f32_sqrt(f32 x) { return sqrtf(x); }
    AETHER_INLINE f32 f32_sin(f32 x)  { return sinf(x); }
    AETHER_INLINE f32 f32_cos(f32 x)  { return cosf(x); }
    AETHER_INLINE f32 f32_tan(f32 x)  { return tanf(x); }

    AETHER_INLINE f64 f64_sqrt(f64 x) { return sqrt(x); }
    AETHER_INLINE f64 f64_sin(f64 x)  { return sin(x); }
    AETHER_INLINE f64 f64_cos(f64 x)  { return cos(x); }
    AETHER_INLINE f64 f64_tan(f64 x)  { return tan(x); }
#else
    AETHER_INLINE f32 f32_sqrt(f32 x) { return __builtin_sqrtf(x); }
    AETHER_INLINE f32 f32_sin(f32 x)  { return __builtin_sinf(x); }
    AETHER_INLINE f32 f32_cos(f32 x)  { return __builtin_cosf(x); }
    AETHER_INLINE f32 f32_tan(f32 x)  { return __builtin_tanf(x); }

    AETHER_INLINE f64 f64_sqrt(f64 x) { return __builtin_sqrt(x); }
    AETHER_INLINE f64 f64_sin(f64 x)  { return __builtin_sin(x); }
    AETHER_INLINE f64 f64_cos(f64 x)  { return __builtin_cos(x); }
    AETHER_INLINE f64 f64_tan(f64 x)  { return __builtin_tan(x); }
#endif


/*-------- V E C T O R - M A T H --------------------------------------------*/

/* vec4 SIMD */
#if AETHER_SIMD_SSE
    typedef __m128 v128_;
    AETHER_INLINE v128_ v128_add_(v128_ a, v128_ b) { return _mm_add_ps(a, b); }
    AETHER_INLINE v128_ v128_sub_(v128_ a, v128_ b) { return _mm_sub_ps(a, b); }
    AETHER_INLINE v128_ v128_mul_(v128_ a, v128_ b) { return _mm_mul_ps(a, b); }
    AETHER_INLINE v128_ v128_div_(v128_ a, v128_ b) { return _mm_div_ps(a, b); }
    AETHER_INLINE v128_ v128_splat_(f32 s)          { return _mm_set1_ps(s); }
    AETHER_INLINE v128_ v128_negate_(v128_ a)       { return _mm_sub_ps(_mm_setzero_ps(), a); }
    AETHER_INLINE f32   v128_hsum_(v128_ a) /* SSE2-only horizontal sum -- no __mm_dp_ps, that's SSE4.1 */
    {
        __m128 shuf = _mm_shuffle_ps(a, a, _MM_SHUFFLE(2, 3, 0, 1));
        __m128 sums = _mm_add_ps(a, shuf);
        shuf        = _mm_movehl_ps(shuf, sums);
        sums        = _mm_add_ps(sums, shuf);
        return _mm_cvtss_f32(sums);
    }
#elif AETHER_SIMD_NEON
    typedef float32x4_t v128_;
    AETHER_INLINE v128_ v128_add_(v128_ a, v128_ b) { return vaddq_f32(a, b); }
    AETHER_INLINE v128_ v128_sub_(v128_ a, v128_ b) { return vsubq_f32(a, b); }
    AETHER_INLINE v128_ v128_mul_(v128_ a, v128_ b) { return vmulq_f32(a, b); }
    AETHER_INLINE v128_ v128_div_(v128_ a, v128_ b) { return vdivq_f32(a, b); }
    AETHER_INLINE v128_ v128_splat_(f32 s)          { return vdupq_n_f32(s); }
    AETHER_INLINE v128_ v128_negate_(v128_ a)       { return vnegq_f32(a); }
    AETHER_INLINE f32   v128_hsum_(v128_ a)         { return vaddvq_f32(a); } /* AArch64-only, fine -- 64-bit-only gate already */
#else /* scalar fallback: AETHER_NO_SIMD, or neither backend selected */
    typedef struct { f32 e[4]; } v128_;
    AETHER_INLINE v128_ v128_add_(v128_ a, v128_ b) { v128_ r; for (u64 i=0; i<4; ++i) r.e[i] = a.e[i] + b.e[i]; return r;}
    AETHER_INLINE v128_ v128_sub_(v128_ a, v128_ b) { v128_ r; for (u64 i=0; i<4; ++i) r.e[i] = a.e[i] - b.e[i]; return r;}
    AETHER_INLINE v128_ v128_mul_(v128_ a, v128_ b) { v128_ r; for (u64 i=0; i<4; ++i) r.e[i] = a.e[i] * b.e[i]; return r;}
    AETHER_INLINE v128_ v128_div_(v128_ a, v128_ b) { v128_ r; for (u64 i=0; i<4; ++i) r.e[i] = a.e[i] / b.e[i]; return r;}
    AETHER_INLINE v128_ v128_splat_(f32 s)          { v128_ r; for (u64 i=0; i<4; ++i) r.e[i] = s; return r;}
    AETHER_INLINE v128_ v128_negate_(v128_ a)       { v128_ r; for (u64 i=0; i<4; ++i) r.e[i] = -a.e[i]; return r;}
    AETHER_INLINE f32   v128_hsum_(v128_ a)         { return a.e[0] + a.e[1] + a.e[2] + a.e[3]; }
#endif

union vec2
{
    f32 e[2];
    struct { f32 x, y; };
    struct { f32 u, v; };
};

union vec3
{
    f32 e[3];
    struct { f32  x, y, z; };
    struct { f32  r, g, b; };
    struct { vec2 xy; f32 _z0; };
    struct { f32 _x0; vec2 yz; };
};

union vec4
{
    f32 e[4];
    struct { f32 x, y, z, w; };
    struct { f32 r, g, b, a; };
    struct { vec2 xy; f32 _z0, _w0; }; 
    struct { f32 _x1; vec2 yz; f32 _w1; }; 
    struct { vec3 xyz; f32 _w2; }; 
    struct { vec3 rgb; f32 _a0; };
    v128_  simd;
};

union mat4 { f32 e[16]; vec4 col[4]; f32 m[4][4]; };
union quat { f32 e[4]; struct { f32 x, y, z, w; }; struct { vec3 xyz; f32 _w0p; }; v128_ simd; };

AETHER_STATIC_ASSERT(sizeof(vec2) ==  2 * sizeof(f32), "layout: vec2 !=  8 bytes");
AETHER_STATIC_ASSERT(sizeof(vec3) ==  3 * sizeof(f32), "layout: vec3 != 12 bytes");
AETHER_STATIC_ASSERT(sizeof(vec4) ==  4 * sizeof(f32), "layout: vec4 != 16 bytes");
AETHER_STATIC_ASSERT(sizeof(quat) ==  4 * sizeof(f32), "layout: quat != 16 bytes");
AETHER_STATIC_ASSERT(sizeof(mat4) == 16 * sizeof(f32), "layout: quat != 64 bytes");

AETHER_INLINE f32  f32_lerp(f32 a, f32 b, f32 t) { return (1.0f - t) * a + t * b; }

/* ---- V E C T O R - O P E R A T I O N S -----------------------------------*/

/* element-wise operations */
AETHER_INLINE vec2 vec2_add(vec2 a, vec2 b) { vec2 v; for (u64 i = 0; i < 2; ++i) v.e[i] = a.e[i] + b.e[i]; return v; }
AETHER_INLINE vec2 vec2_sub(vec2 a, vec2 b) { vec2 v; for (u64 i = 0; i < 2; ++i) v.e[i] = a.e[i] - b.e[i]; return v; }
AETHER_INLINE vec2 vec2_mul(vec2 a, vec2 b) { vec2 v; for (u64 i = 0; i < 2; ++i) v.e[i] = a.e[i] * b.e[i]; return v; }
AETHER_INLINE vec2 vec2_div(vec2 a, vec2 b) { vec2 v; for (u64 i = 0; i < 2; ++i) v.e[i] = a.e[i] / b.e[i]; return v; }

AETHER_INLINE vec3 vec3_add(vec3 a, vec3 b) { vec3 v; for (u64 i = 0; i < 3; ++i) v.e[i] = a.e[i] + b.e[i]; return v; }
AETHER_INLINE vec3 vec3_sub(vec3 a, vec3 b) { vec3 v; for (u64 i = 0; i < 3; ++i) v.e[i] = a.e[i] - b.e[i]; return v; }
AETHER_INLINE vec3 vec3_mul(vec3 a, vec3 b) { vec3 v; for (u64 i = 0; i < 3; ++i) v.e[i] = a.e[i] * b.e[i]; return v; }
AETHER_INLINE vec3 vec3_div(vec3 a, vec3 b) { vec3 v; for (u64 i = 0; i < 3; ++i) v.e[i] = a.e[i] / b.e[i]; return v; }

AETHER_INLINE vec4 vec4_add(vec4 a, vec4 b) { vec4 v; v.simd = v128_add_(a.simd, b.simd); return v; }
AETHER_INLINE vec4 vec4_sub(vec4 a, vec4 b) { vec4 v; v.simd = v128_sub_(a.simd, b.simd); return v; }
AETHER_INLINE vec4 vec4_mul(vec4 a, vec4 b) { vec4 v; v.simd = v128_mul_(a.simd, b.simd); return v; }
AETHER_INLINE vec4 vec4_div(vec4 a, vec4 b) { vec4 v; v.simd = v128_div_(a.simd, b.simd); return v; }

/* scalar ops */
AETHER_INLINE vec2 vec2_scale(vec2 a, f32 s) { vec2 v; for (u64 i = 0; i < 2; ++i) v.e[i] = s * a.e[i]; return v; }
AETHER_INLINE vec3 vec3_scale(vec3 a, f32 s) { vec3 v; for (u64 i = 0; i < 3; ++i) v.e[i] = s * a.e[i]; return v; }
AETHER_INLINE vec4 vec4_scale(vec4 a, f32 s) { vec4 v; v.simd = v128_mul_(a.simd, v128_splat_(s)); return v; }

AETHER_INLINE vec2 vec2_negate(vec2 a) { return vec2_scale(a, -1.0f); }
AETHER_INLINE vec3 vec3_negate(vec3 a) { return vec3_scale(a, -1.0f); }
AETHER_INLINE vec4 vec4_negate(vec4 a) { vec4 v; v.simd = v128_negate_(a.simd); return v; }

/* dot product */
AETHER_INLINE f32  vec2_dot(vec2 a, vec2 b) { return a.x*b.x + a.y*b.y; }
AETHER_INLINE f32  vec3_dot(vec3 a, vec3 b) { return a.x*b.x + a.y*b.y + a.z*b.z; }
AETHER_INLINE f32  vec4_dot(vec4 a, vec4 b) { return v128_hsum_(v128_mul_(a.simd, b.simd)); }

/* magnitide */
AETHER_INLINE f32  vec2_mag_sq(vec2 a) { return vec2_dot(a, a); }
AETHER_INLINE f32  vec3_mag_sq(vec3 a) { return vec3_dot(a, a); }
AETHER_INLINE f32  vec4_mag_sq(vec4 a) { return vec4_dot(a, a); }

AETHER_INLINE f32  vec2_magnitude(vec2 a) { return f32_sqrt(vec2_mag_sq(a)); }
AETHER_INLINE f32  vec3_magnitude(vec3 a) { return f32_sqrt(vec3_mag_sq(a)); }
AETHER_INLINE f32  vec4_magnitude(vec4 a) { return f32_sqrt(vec4_mag_sq(a)); }

/* normalize */
AETHER_INLINE vec2 vec2_normalize(vec2 a) { AETHER_ASSERT_(vec2_mag_sq(a) > 0.0f); return vec2_scale(a, 1.0f / vec2_magnitude(a)); }
AETHER_INLINE vec3 vec3_normalize(vec3 a) { AETHER_ASSERT_(vec3_mag_sq(a) > 0.0f); return vec3_scale(a, 1.0f / vec3_magnitude(a)); }
AETHER_INLINE vec4 vec4_normalize(vec4 a) { AETHER_ASSERT_(vec4_mag_sq(a) > 0.0f); return vec4_scale(a, 1.0f / vec4_magnitude(a)); }

/* linear interpolation */
AETHER_INLINE vec2 vec2_lerp(vec2 a, vec2 b, f32 t) { vec2 v; for (u64 i = 0; i < 2; ++i) v.e[i] = f32_lerp(a.e[i], b.e[i], t); return v; }
AETHER_INLINE vec3 vec3_lerp(vec3 a, vec3 b, f32 t) { vec3 v; for (u64 i = 0; i < 3; ++i) v.e[i] = f32_lerp(a.e[i], b.e[i], t); return v; }
AETHER_INLINE vec4 vec4_lerp(vec4 a, vec4 b, f32 t) { vec4 v; v.simd = v128_add_(v128_mul_(a.simd, v128_splat_(1.0f - t)), v128_mul_(b.simd, v128_splat_(t))); return v; }

/* equality */
AETHER_INLINE b8   vec2_eq(vec2 a, vec2 b) { for (u64 i = 0; i < 2; ++i) if (a.e[i] != b.e[i]) return false; return true; }
AETHER_INLINE b8   vec3_eq(vec3 a, vec3 b) { for (u64 i = 0; i < 3; ++i) if (a.e[i] != b.e[i]) return false; return true; }
AETHER_INLINE b8   vec4_eq(vec4 a, vec4 b) { for (u64 i = 0; i < 4; ++i) if (a.e[i] != b.e[i]) return false; return true; }

AETHER_INLINE b8   vec2_eq_approx(vec2 a, vec2 b, f32 epsilon) { return vec2_mag_sq(vec2_sub(b, a)) < epsilon*epsilon; }
AETHER_INLINE b8   vec3_eq_approx(vec3 a, vec3 b, f32 epsilon) { return vec3_mag_sq(vec3_sub(b, a)) < epsilon*epsilon; }
AETHER_INLINE b8   vec4_eq_approx(vec4 a, vec4 b, f32 epsilon) { return vec4_mag_sq(vec4_sub(b, a)) < epsilon*epsilon; }

/* cross product */
AETHER_INLINE vec3 vec3_cross(vec3 a, vec3 b) { vec3 v = { a.y*b.z - a.z*b.y, a.z*b.x - a.x*b.z, a.x*b.y - a.y*b.x }; return v; }

/* ---- M A T R I X - O P E R A T I O N S -----------------------------------*/

AETHER_INLINE mat4 mat4_identity(void) { mat4 m = {0}; for (u64 i = 0; i < 4; ++i) m.m[i][i] = 1.0f; return m; }
AETHER_INLINE mat4 mat4_mul(mat4 a, mat4 b) { mat4 m = {0}; for (u64 i = 0; i < 4; ++i) for (u64 j = 0; j < 4; ++j) for (u64 k = 0; k < 4; ++k) m.m[i][j] += b.m[i][k] * a.m[k][j]; return m; }
AETHER_INLINE vec4 mat4_mul_vec4(mat4 m, vec4 v)
{
    vec4 r = vec4_scale(m.col[0], v.x);
    r = vec4_add(r, vec4_scale(m.col[1], v.y));
    r = vec4_add(r, vec4_scale(m.col[2], v.z));
    r = vec4_add(r, vec4_scale(m.col[3], v.w));
    return r;
}
/* Scaffold only -- declared to lock the draft API surface from
   docs/vec-math-design.md's mat4/quat section, not yet implemented. */
AETHER_INLINE mat4 mat4_transpose(mat4 m) { mat4 r; for (u64 i = 0; i < 4; ++i) for (u64 j = 0; j < 4; ++j) r.m[i][j] = m.m[j][i]; return r; }
AETHER_INLINE mat4 mat4_affine_inverse(mat4 m); /* fast path: assumes bottom row [0, 0, 0, 1] */
AETHER_INLINE mat4 mat4_inverse(mat4 m); /* general, slower */

/* translate/scale/rotate are general affine-transform construction, same
   tier as the rest of this file's math -- these likely stay in aether.h
   permanently. perspective/look_at are genuinely camera/rendering-pipeline
   concepts, better candidates for an eventual gfx module -- but no such
   module exists yet (docs/aether-gfx-design.md keeps this inside
   the example until a second consumer or a settled shape justifies
   promotion, same precedent as iris/hermes before they became modules).
   Staying here for now either way. */
AETHER_INLINE mat4 mat4_translate(vec3 t);
AETHER_INLINE mat4 mat4_scale(vec3 s);

AETHER_INLINE mat4 mat4_rotate(vec3 axis, f32 angle_rad)
{
    vec3 n = vec3_normalize(axis);
    f32  s = f32_sin(angle_rad);
    f32  c = f32_cos(angle_rad);
    f32  t = 1.0f - c;

    vec4 c0 = { t*n.x*n.x + c,     t*n.x*n.y + s*n.z, t*n.x*n.z - s*n.y, 0.0f };
    vec4 c1 = { t*n.x*n.y - s*n.z, t*n.y*n.y + c,     t*n.y*n.z + s*n.x, 0.0f };
    vec4 c2 = { t*n.x*n.z + s*n.y, t*n.y*n.z - s*n.x, t*n.z*n.z + c, 0.0f };
    vec4 c3 = { 0.0f, 0.0f, 0.0f, 1.0f };

    mat4 m;
    m.col[0] = c0;  m.col[1] = c1; m.col[2] = c2; m.col[3] = c3;
    return m;
}

AETHER_INLINE mat4 mat4_perspective(f32 fov_y_rad, f32 aspect, f32 z_near, f32 z_far)
{
    f32 f    = 1.0f / f32_tan(fov_y_rad * 0.5f);
    f32 rinv = 1.0f / (z_near - z_far);

    vec4 c0 = { f / aspect, 0.0f, 0.0f, 0.0f };
    vec4 c1 = { 0.0f, f, 0.0f, 0.0f };
    vec4 c2 = { 0.0f, 0.0f, (z_far + z_near)*rinv, -1.0f };
    vec4 c3 = { 0.0f, 0.0f, 2.0f * z_far * z_near * rinv, 0.0f };

    mat4 m;
    m.col[0] = c0;  m.col[1] = c1; m.col[2] = c2; m.col[3] = c3;
    return m;
}

AETHER_INLINE mat4 mat4_look_at(vec3 eye, vec3 target, vec3 up)
{
    vec3 z_axis = vec3_normalize(vec3_sub(eye, target));  /* points away from target -- camera looks down -z_axis */
    vec3 x_axis = vec3_normalize(vec3_cross(up, z_axis));
    vec3 y_axis = vec3_cross(z_axis, x_axis);             /* already unit length; z, x are unit + orthogonal */

    vec4 c0 = { x_axis.x, y_axis.x, z_axis.x, 0.0f };
    vec4 c1 = { x_axis.y, y_axis.y, z_axis.y, 0.0f };
    vec4 c2 = { x_axis.z, y_axis.z, z_axis.z, 0.0f };
    vec4 c3 = { -vec3_dot(x_axis, eye), -vec3_dot(y_axis, eye), -vec3_dot(z_axis, eye), 1.0f };

    mat4 m;
    m.col[0] = c0;  m.col[1] = c1; m.col[2] = c2; m.col[3] = c3;
    return m;
}

/* ---- Q U A T E R N I O N S -----------------------------------------------*/

/* Same question as mat4's construction helpers above, same answer: no gfx
   module exists yet to move these to. rotate_vec3/slerp/to_mat4 are general
   enough (animation, robotics orientation) to likely stay permanently
   regardless. */
AETHER_INLINE quat quat_identity(void) { quat q = {0.0f, 0.0f, 0.0f, 1.0f}; return q; }
AETHER_INLINE quat quat_from_axis_angle(vec3 axis, f32 angle_rad);
AETHER_INLINE quat quat_mul(quat a, quat b); /* Hamilton product, not compontent-wise */
AETHER_INLINE quat quat_conjugate(quat a);
AETHER_INLINE quat quat_normalize(quat q); /* same shape as vec4 normalize */
AETHER_INLINE vec3 quat_rotate_vec3(quat q, vec3 v);
AETHER_INLINE quat quat_slerp(quat a, quat b, f32 t);
AETHER_INLINE mat4 quat_to_mat4(quat q);

/*-------- A R E N A S ------------------------------------------------------*/

#define AETHER_ARENA_HEADER_SIZE 128

// todo(chris): ArenaFlags may need to grow to u16 or u32 if other options are added
typedef u8 ArenaFlags;
enum ArenaFlags_ {
    ArenaFlags_None             = 0u,
    ArenaFlags_Decommit         = BIT8(0), /* Decommit memory when popping/clearing arena    */
    ArenaFlags_CommitChunked    = BIT8(1), /* Only commit a page count set by granularity field */
    ArenaFlags_AlwaysZero       = BIT8(2), /* Always zero memory                             */
    ArenaFlags_DebugFillOnClear = BIT8(3)  /* On clear, set bytes to 0xDD for debugging      */
};

typedef u8 ArenaZero;
enum ArenaZero_ {
    ArenaZero_FollowPolicy = 0,
    ArenaZero_Force        = 1,
    ArenaZero_Never        = 2
};

typedef struct Arena {
    u64 reserved_size;
    u64 commit_size;
    u64 pos;

    u32 granularity;
    ArenaFlags flags;
} Arena;

AETHER_STATIC_ASSERT(sizeof(Arena) <= AETHER_ARENA_HEADER_SIZE, "Arena header exceeds reserved header size");

AETHER_API Arena* arena_alloc_ex(u64 reserve_size, u64 initial_commit_size, u32 commit_page_granularity, ArenaFlags flags);
AETHER_API Arena* arena_alloc(u64 reserve_size);
AETHER_API void   arena_release(Arena* arena);
AETHER_API void*  arena_push(Arena* arena, u64 size, u64 align, ArenaZero zero);
AETHER_API void   arena_pop_to(Arena* arena, u64 pos);
AETHER_API void   arena_pop(Arena* arena, u64 amt);
AETHER_API void   arena_clear(Arena* arena);

AETHER_INLINE void* arena_push_array_(Arena* arena, u64 elem_size, u64 align, u64 count, ArenaZero zero)
{
    if (elem_size != 0 && count > AETHER_U64_MAX_ / elem_size) { AETHER_ASSERT_(!"arena_push array overflow"); return NULL; }
    return arena_push(arena, elem_size * count, align, zero);
}

// default arena_push will respect zeroing policy controlled by ArenaFlags
#define arena_push_t(arena, T) (T*)arena_push((arena), sizeof(T), AETHER_ALIGNOF_(T), ArenaZero_FollowPolicy)
#define arena_push_array(arena, T, n) (T*)arena_push_array_((arena), sizeof(T), AETHER_ALIGNOF_(T), (n), ArenaZero_FollowPolicy)

// explicitly force zeroing after push regardless of ArenaFlags
#define arena_push_t_zero(arena, T) (T*)arena_push((arena), sizeof(T), AETHER_ALIGNOF_(T), ArenaZero_Force)
#define arena_push_array_zero(arena, T, n) (T*)arena_push_array_((arena), sizeof(T), AETHER_ALIGNOF_(T), (n), ArenaZero_Force)

// explicitly force no-zeroing after push regardless of ArenaFlags
#define arena_push_t_nozero(arena, T) (T*)arena_push((arena), sizeof(T), AETHER_ALIGNOF_(T), ArenaZero_Never)
#define arena_push_array_nozero(arena, T, n) (T*)arena_push_array_((arena), sizeof(T), AETHER_ALIGNOF_(T), (n), ArenaZero_Never)

// temporary arenas

typedef struct ArenaTemp {
    Arena* arena;
    u64 pos;
} ArenaTemp;

AETHER_API ArenaTemp arena_begin_temp(Arena* arena);
AETHER_API void      arena_end_temp(ArenaTemp temp);

/*-------- P O O L - A L L O C A T O R --------------------------------------*/

typedef struct Pool
{
    Arena* arena;
    void* free_head;
    u64   slot_size;
    u64   slot_align;
    u64   capacity;
    u64   taken;
} Pool;

AETHER_API Pool  pool_alloc(u64 slot_size, u64 slot_align, u64 reserve_count);
AETHER_API u64   pool_slots_free(Pool* p);
AETHER_API void* pool_take(Pool* p);            /* pop free_head, or bump a new slot from arena */
AETHER_API void  pool_give(Pool* p, void* slot); /* push slot back onto free_head */
AETHER_API void  pool_clear(Pool* p);
AETHER_API void  pool_release(Pool* p);

/*-------- R I N G / C I R C U L A R - B U F F E R S ------------------------*/

/* - Ring buffers are safe for exactly one producer thread and one consumer thread
 *   more of either requires external synchronization
 * - peeked `views` become invalid after the matching advance_read
 * - only one reserve() may be oustanding at a time; commit() or
 *   cancel_reservation() before next reserve() */

typedef struct AETHER_ALIGN(AETHER_CACHE_LINE_SIZE) RingBuffer
{
    u64 read;
    AETHER_ALIGN(AETHER_CACHE_LINE_SIZE)
    u64 write;
    u64 reserved;
    u8* base;
    u64 size;
} RingBuffer;

AETHER_API RingBuffer ring_buffer_alloc(u64 size);
AETHER_API void       ring_buffer_release(RingBuffer* rb);
AETHER_API u64        ring_buffer_available(RingBuffer* rb);
AETHER_API view       ring_buffer_peek(RingBuffer* rb, u64 len);
AETHER_API b8         ring_buffer_advance_read(RingBuffer* rb, u64 len);
AETHER_API b8         ring_buffer_read(RingBuffer* rb, void* dst, u64 len);
AETHER_API bytes      ring_buffer_reserve(RingBuffer* rb, u64 len);
AETHER_API void       ring_buffer_cancel_reservation(RingBuffer* rb);
AETHER_API b8         ring_buffer_commit(RingBuffer* rb, u64 len);
AETHER_API b8         ring_buffer_write(RingBuffer* rb, const void* src, u64 len);

/*-------- S T R I N G S ----------------------------------------------------*/

/* note(chris):
 *    - str8's pushed onto an arena will be nul-terminated by convention
 *    - nul-termination is not included in size
 *    - non-owning str8 views (e.g, from a slice op) have no guarantee
 *    of nul-termination
 */
typedef struct str8 { const u8* data; u64 size; } str8;
AETHER_INLINE str8 str8_from_view(view v){ str8 s = {v.data, v.size}; return s; }

/*STRING LITERALS ONLY: decays silently on pointers */
#define STR(s) (AETHER_LITERAL_(str8){ (const u8*)(s), sizeof(s) - 1 })

#define STR8_ARG(s) ((int)((s).size)), ((const char*)((s).data))
#define STR8_FMT "%.*s"

#define Str8ListForEach(list, node) \
    for (Str8Node *node = (list).first; node != 0; node = node->next)

typedef struct Str8Node Str8Node;
struct Str8Node
{
    Str8Node* next;
    str8  v;
};

typedef struct Str8List
{
    Str8Node* first;
    Str8Node* last;
    u64       count;
    u64       total_len;
} Str8List;

typedef struct Str8Array
{
    str8* items;
    u64        count;
} Str8Array;

typedef u8 Str8SplitFlags;
enum Str8SplitFlags_
{
    Str8SplitFlags_None      = 0u,
    Str8SplitFlags_SkipEmpty = BIT8(0),
    Str8SplitFlags_Trim      = BIT8(1),
};

typedef u8 Str8CutFlags;
enum Str8CutFlags_
{
    Str8CutFlags_None = 0u,
    Str8CutFlags_Trim = BIT8(0),
    Str8CutFlags_Last = BIT8(1),
};

// --- construction --- 
AETHER_API str8      str8_push_copy(Arena* arena, str8 src);
AETHER_API str8      str8_push_c_str(Arena* arena, const char* src);
AETHER_API str8      str8_concat(Arena* arena, str8 a, str8 b);

AETHER_API char*     c_str(Arena* arena, str8 s);
AETHER_API char*     c_str_push_copy(Arena* arena, const char* src);

// --- formatting ---
AETHER_API str8      str8_fmt(bytes dst, AETHER_FMT_STR const char* fmt, ...) AETHER_PRINTF(2, 3); /* dst.size is the buffer capacity, not valid-data length */
AETHER_API str8      str8_push_fmt(Arena* arena, AETHER_FMT_STR const char* fmt, ...) AETHER_PRINTF(2, 3);
AETHER_API char*     c_str_push_fmt(Arena* arena, AETHER_FMT_STR const char* fmt, ...) AETHER_PRINTF(2, 3);

// --- view / slices --- (no allocation)
AETHER_API str8      str8_from_c_str(const char* s);
AETHER_API str8      str8_slice(str8 s, u64 start, u64 end);  /* return substr from [start, end) */
AETHER_API str8      str8_skip(str8 s, u64 n);                /* skip first n characters */
AETHER_API str8      str8_drop(str8 s, u64 n);                /* drop last n characters */
AETHER_API str8      str8_trim(str8 s);                       /* trim whitespace from both ends */
AETHER_API str8      str8_trim_left(str8 s);                  /* trim whitespace from left */
AETHER_API str8      str8_trim_right(str8 s);                 /* trim whitespace from right */

// --- queries ---       (no allocation)
AETHER_API b8        str8_eq(str8 a, str8 b);
AETHER_API b8        str8_eq_nocase(str8 a, str8 b);
AETHER_API b8        str8_has_prefix(str8 s, str8 prefix);
AETHER_API b8        str8_has_suffix(str8 s, str8 suffix);
AETHER_API b8        str8_find(str8 s, str8 needle, u64* out_pos);
AETHER_API b8        str8_find_last(str8 s, str8 needle, u64* out_pos);
AETHER_API b8        str8_find_char(str8 s, u8 c, u64* out_pos);
AETHER_API i32       str8_cmp(str8 a, str8 b); /* memcmp-style ordering */

// --- cut / split / list / join --- 
AETHER_API b8        str8_cut_ex(str8 s, str8 sep, str8* before, str8* after, Str8CutFlags flags);
AETHER_API b8        str8_cut(str8 s, str8 sep, str8* before, str8* after);
AETHER_API Str8List  str8_split(Arena* arena, str8 s, str8 sep, Str8SplitFlags flags);
AETHER_API void      str8_list_push(Arena* arena, Str8List* list, str8 v);
AETHER_API void      str8_list_push_fmt(Arena* arena, Str8List* list, AETHER_FMT_STR const char* fmt, ...) AETHER_PRINTF(3, 4);
AETHER_API str8      str8_join(Arena* arena, Str8List* list, str8 sep);
AETHER_API Str8Array str8_list_to_array(Arena* arena, Str8List* list);

// --- transforms ---     (allocation)
AETHER_API str8      str8_to_upper(Arena* arena, str8 s);
AETHER_API str8      str8_to_lower(Arena* arena, str8 s);
AETHER_API str8      str8_replace(Arena* arena, str8 s, str8 old, str8 target); /* split + join*/

// --- parsing --- 
AETHER_API b8        str8_to_int(str8 s, i64 min, i64 max, i64* out);

AETHER_API b8        str8_to_u8(str8 s,  u8*  out);
AETHER_API b8        str8_to_u16(str8 s, u16* out);
AETHER_API b8        str8_to_u32(str8 s, u32* out);
AETHER_API b8        str8_to_u64(str8 s, u64* out);

AETHER_API b8        str8_to_i8(str8 s,  i8*  out);
AETHER_API b8        str8_to_i16(str8 s, i16* out);
AETHER_API b8        str8_to_i32(str8 s, i32* out);
AETHER_API b8        str8_to_i64(str8 s, i64* out);

AETHER_API b8        str8_to_f64(str8 s, f64* out); /* limits to 64 character */

// --- utf8 --- (str8 stay plain bytes; these are opt-in decode
// helpers for callers -- e.g. a terminal layer -- that need to walk
// codepoint/column boundaries)

typedef struct Utf8Decode
{
    u32 codepoint;
    u8  len; /* bytes consumed from s.data[0]; 0 = invalid or empty input */
} Utf8Decode;

/* decode codepoint at s.data[0] */
AETHER_API Utf8Decode utf8_decode(str8 s);

/* terminal column width: 0, 1, or 2 */
AETHER_API u8         utf8_codepoint_width(u32 codepoint);

/* total terminal column width of s
 *  - codepoints joined by a U+200D (zero-width-joiner, ZWJ) collapse onto the preceding glyph
 *  - emoji skin-tone modifiers (U+1F3FB - U+1F3FF) do the same
 *  - does not split on new-lines */
AETHER_API u32        utf8_width(str8 s);

/*-------- C L I - A R G U M E N T S ----------------------------------------*/

typedef u8 ArgKind;
enum ArgKind_
{
    ArgKind_Flag = 0,
    ArgKind_Str,
    ArgKind_U8,
    ArgKind_U16,
    ArgKind_U32,
    ArgKind_U64,
    ArgKind_I8,
    ArgKind_I16,
    ArgKind_I32,
    ArgKind_I64,
    ArgKind_F64,
};

typedef struct ArgSpec
{
    str8    name;       /* "--keyword" or "DISPLAY NAME" (positional) */
    str8    alias;      /* optional short form, e.g., "-h"; {0} for none */
    ArgKind kind; 
    void*   out;        /* caller-owned storage; type must match kind */
    str8    metavar;    /* "<VALUE>" placeholder shown in help; unused for flags/positional */
    str8    help;       /* one-line description for help text */
    b8      positional;
    b8      required;   /* missing required positional/option fails args_parse; unused for Flag */
    b8      was_set;    /* written by args_parse; true if user actually passed this, vs. 'out' still holding whatever default the caller pre-filled */
} ArgSpec;

AETHER_API b8   args_has_flag(int argc, char** argv, str8 name, str8 alias); /* raw argv presence check, no ArgSpec table needed -- for a --help/--version escape hatch checked before the real parse */
AETHER_API b8   args_has_option(int argc, char** argv, str8 name, str8 alias, str8* out_val); /* raw argv presence + value check, no ArgSpec table needed */
AETHER_API b8   args_parse(int argc, char** argv, ArgSpec* specs, u64 count, Arena* arena, str8* out_err);
AETHER_API b8   args_validate(ArgSpec* specs, u64 count, Arena* arena, str8* out_err);
AETHER_API str8 args_help_text(Arena* arena, str8 prog_name, ArgSpec* specs, u64 count);

/*-------- F I L E - I / O --------------------------------------------------*/

AETHER_API bytes file_read(Arena* arena, const char* path);
AETHER_API u64   file_write(const char* path, const void* src, u64 len);

// Read-only view into a memory mapped file
AETHER_API view  file_map(const char* path);
AETHER_API void  file_unmap(view map);

/* FileStream: incremental writes to a file opened for writing (created or truncated).
 *   - Buffered (buf != NULL, cap > 0): writes are staged in the caller-owned buffer
 *     and reach the file when it fills, on flush, or on close. Bytes in the
 *     buffer that haven't landed in the file get lost if a failure occurs before
 *     a flush can happen.
 *   - Direct (buf == NULL or cap == 0): every write goes straight to the OS.
 *     Asserts buf != NULL || cap == 0 in debug builds since a non-zero cap and
 *     null buffer is likely a caller error or bug.
 *   - Errors are sticky: once a write fails or is dropped, every later write is a
 *     no-op and ok()/close() report false. Check ok() once after a batch.
 */
typedef struct FileStream
{
    void* handle;
    u8*   buf;    /* caller-owned or NULL */
    u64   len;
    u64   cap;
    b8    err;
} FileStream;

/* if no caller-owned buffer is provided, write_fmt falls back to a stack-
 * allocated buffer of u8[AETHER_FILE_STREAM_FMT_SCRATCH_SIZE] for building
 * the formatted string */
#ifndef AETHER_FILE_STREAM_FMT_SCRATCH_SIZE
    #define AETHER_FILE_STREAM_FMT_SCRATCH_SIZE 1024
#endif

AETHER_API FileStream file_stream_open(const char* path, u8* buf, u64 buf_cap);
AETHER_API b8         file_stream_close(FileStream* fs);
AETHER_API b8         file_stream_ok(FileStream* fs);
AETHER_API b8         file_stream_valid(FileStream* fs);
AETHER_API b8         file_stream_flush(FileStream* fs);
AETHER_API b8         file_stream_write(FileStream* fs, const void* src, u64 len);
AETHER_API u64        file_stream_write_fmt(FileStream* fs, u64 cap, AETHER_FMT_STR const char* fmt, ...) AETHER_PRINTF(3, 4);


/*-------- T I M E R S ------------------------------------------------------*/
AETHER_API u64 time_mark(void);
AETHER_API f64 time_elapsed_sec(u64 start, u64 end);

typedef struct HighResTimer
{
    u64   period_ticks;
    u64   next_deadline;
    u64   overrun;
    u64   spin_margin;
    u64   wake_time;
    u64   lateness;
    void* os_timer;
    b32   armed;
} HighResTimer;

AETHER_API HighResTimer high_res_timer_alloc(f64 hz);
AETHER_API void         high_res_timer_set_rate(HighResTimer* t, f64 hz);
AETHER_API u64          high_res_timer_arm(HighResTimer* t);
AETHER_API HighResTimer high_res_timer_create(f64 hz);
AETHER_API u64          high_res_timer_wait(HighResTimer* t);
AETHER_API void         high_res_timer_release(HighResTimer* t);

typedef struct datetime
{
    u16 year;
    u8  month, day, hour, minute, second;
    u64 ns;
} datetime;

AETHER_API u64      wall_clock_ns(void);
AETHER_API datetime datetime_now(void);
AETHER_API datetime datetime_from_ns_since_epoch(u64 ns);
AETHER_API b8       datetime_to_ns_since_epoch(datetime dt, u64* out);

/*-------- T H R E A D S ----------------------------------------------------*/

typedef int (*thread_fn)(void* user);
typedef struct Thread { void* handle; } Thread;

typedef u8 ThreadPriority;
enum ThreadPriority_
{
    ThreadPriority_Normal = 0,
    ThreadPriority_High,
    ThreadPriority_TimeCritical,
};

AETHER_API Thread thread_create(thread_fn fn, void* user);
AETHER_API b8     thread_join(Thread* t, int* out_code);
AETHER_API b8     thread_set_priority(Thread* t, ThreadPriority p);
AETHER_API b8     thread_set_affinity(Thread* t, u32 core_index);
AETHER_API void   thread_yield(void);
AETHER_API void   thread_sleep_ms(u32 ms);

typedef u8 ProcessPriorityClass;
enum ProcessPriorityClass_
{
    ProcessPriorityClass_Normal = 0,
    ProcessPriorityClass_High,
    ProcessPriorityClass_Realtime, /* can starve the whole system if a thread in it spins -- use deliberately */
};

AETHER_API b8     process_set_priority_class(ProcessPriorityClass c);

/*-------- C O N S O L E - S I G N A L - H A N D L I N G --------------------*/

typedef void (*console_signal_fn)(void* user);

/* Installs a process-wide console control handler covering Ctrl+C, Ctrl+Break
 * console-close, logoff, and shutdown -- aether does not distinguish between
 * them (see design doc, decision 1). fn runs on an OS-created thread that is 
 * neither the calling thread nor any aether Thread; keep it tiny (flag-set
 * only) -- see design doc, Pitfalls. Only one handler may be installed at a 
 * time. Returns false if one already is, or if the OS call fails */
AETHER_API b8   console_signal_install(console_signal_fn fn, void* user);

/* Removes the installed handler. Safe to call when none is installed */
AETHER_API void console_signal_uninstall(void);

/*---------------------------------------------------------------------------*/

#if AETHER_LANG_CPP
}
#endif // AETHER_LANG_CPP

#endif // AETHER_H_


/*---------------------------------------------------------------------------*/
#if defined(AETHER_IMPLEMENTATION) && !defined(AETHER_IMPLEMENTATION_DONE)
#define AETHER_IMPLEMENTATION_DONE

#include <string.h>
#include <stdarg.h>
#include <stdlib.h> /* for str8_to_f64 */
#include <errno.h>  /* for str8_to_f64 */

/*---------------------------------------------------------------------------*/
/* --- P L A T F O R M ----------------------------------------------------- */
/*---------------------------------------------------------------------------*/
#if AETHER_OS_WINDOWS
    #ifndef WIN32_LEAN_AND_MEAN
    #define WIN32_LEAN_AND_MEAN
    #endif // WIN32_LEAN_AND_MEAN

    #ifndef NOMINMAX
    #define NOMINMAX
    #endif // NOMINMAX

    #include <windows.h>
    #include <process.h> /* required for _beginthreadex */

    /* required for ring buffers to avoid compile-time link requirement */
    typedef PVOID (WINAPI *VirtualAlloc2_fn)(HANDLE, PVOID, SIZE_T, ULONG, ULONG, void*, ULONG);
    typedef PVOID (WINAPI *MapViewOfFile3_fn)(HANDLE, HANDLE, PVOID, ULONG64, SIZE_T, ULONG, ULONG, void*, ULONG);
    typedef BOOL  (WINAPI *UnmapViewOfFile2_fn)(HANDLE, PVOID, ULONG);

    #ifndef MEM_RESERVE_PLACEHOLDER
    #define MEM_RESERVE_PLACEHOLDER 0x00040000
    #endif // MEM_RESERVE_PLACEHOLDER

    #ifndef MEM_REPLACE_PLACEHOLDER
    #define MEM_REPLACE_PLACEHOLDER 0x00004000
    #endif // MEM_REPLACE_PLACEHOLDER

    #ifndef MEM_PRESERVE_PLACEHOLDER
    #define MEM_PRESERVE_PLACEHOLDER 0x00000002
    #endif // MEM_PRESERVE_PLACEHOLDER

    #ifndef CREATE_WAITABLE_TIMER_HIGH_RESOLUTION
    #define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 0x00000002
    #endif // CREATE_WAITABLE_TIMER_HIGH_RESOLUTION

#endif // AETHER_OS_WINDOWS

#if AETHER_LANG_CPP
extern "C"
{
#endif // AETHER_LANG_CPP

internal u64 os_mem_pagesize(void)
{
#if AETHER_OS_WINDOWS
    SYSTEM_INFO sysinfo = {0};
    GetSystemInfo(&sysinfo);
    u64 pagesize = (u64)sysinfo.dwPageSize;
    return pagesize;
#else
    #error "AETHER: OS memory page size not implemented for this platform"
#endif
}

internal u64 os_mem_pagegranularity(void)
{
#if AETHER_OS_WINDOWS
    SYSTEM_INFO sysinfo = {0};
    GetSystemInfo(&sysinfo);
    u64 page_granularity = (u64)sysinfo.dwAllocationGranularity;
    return page_granularity;
#else
    #error "AETHER: OS memory page granularity not implemented for this platform"
#endif
}

internal void* os_mem_reserve(u64 size)
{
#if AETHER_OS_WINDOWS
    return VirtualAlloc(NULL, size, MEM_RESERVE, PAGE_READWRITE);
#else
    #error "AETHER: OS memory allocation not implemented for this platform"
#endif
}

internal b8 os_mem_commit(void* ptr, u64 size)
{
#if AETHER_OS_WINDOWS
    void* ret = VirtualAlloc(ptr, size, MEM_COMMIT, PAGE_READWRITE);
    return ret != NULL;
#else
    #error "AETHER: OS memory commit not implemented for this platform"
#endif
}

internal b8 os_mem_decommit(void* ptr, u64 size)
{
#if AETHER_OS_WINDOWS
    return (VirtualFree(ptr, size, MEM_DECOMMIT) != 0);
#else
    #error "AETHER: OS memory decommit not implemented for this platform"
#endif
}

internal b8 os_mem_release(void* ptr, u64 size)
{
#if AETHER_OS_WINDOWS
    (void)size;
    return (VirtualFree(ptr, 0, MEM_RELEASE) != 0);
#else
    #error "AETHER: OS memory release not implemented for this platform"
#endif
}

/* todo(chris): maybe we need an os_file_open_ex,
 *              or os_file_open that allows user
 *              defined read/write mode */

internal void* os_file_open_for_read(const char* path)
{
#if AETHER_OS_WINDOWS
    HANDLE h = CreateFileA(
        path,
        GENERIC_READ,
        FILE_SHARE_READ,
        NULL,
        OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN,
        NULL
    );

    if (h == INVALID_HANDLE_VALUE)
        return NULL;

    return h;
#else
    #error "AETHER: OS file open for read not implemented for this platform"
#endif
}

internal void* os_file_open_for_write(const char* path)
{
#if AETHER_OS_WINDOWS
    HANDLE h = CreateFileA(
        path,
        GENERIC_WRITE,
        0,             /* no sharing while we write */
        NULL,
        CREATE_ALWAYS, /* create, or truncate existing */
        FILE_ATTRIBUTE_NORMAL,
        NULL
    );
    if (h == INVALID_HANDLE_VALUE) return NULL;
    return h;
#else
    #error "AETHER: OS file open for write not implemented for this platform"
#endif
}

internal void os_file_close(void* handle)
{
#if AETHER_OS_WINDOWS
    CloseHandle(handle);
#else
    #error "AETHER: OS file close not implemented for this platform"
#endif
}

internal b8  os_file_size(void* handle, u64* out_size)
{
#if AETHER_OS_WINDOWS
    LARGE_INTEGER filesize;
    if (!GetFileSizeEx(handle, &filesize))
        return false;

    *out_size = (u64)filesize.QuadPart;
    return true;
#else
    #error "AETHER: OS file size not implemented for this platform"
#endif
}

internal b8  os_file_read(void* handle, void* dst, u64 size)
{
#if AETHER_OS_WINDOWS
    u8* cursor = (u8*)dst;
    u64 remaining = size;

    while (remaining > 0)
    {
        /* Note(Chris):
         * - capping at MAXDWORD (~4 GB) may be excessive
         * - could reduce in future to 1 GB */
        DWORD chunk = (remaining > MAXDWORD) ? MAXDWORD : (DWORD)remaining;
        DWORD bytes_read = 0;

        if (!ReadFile(handle, cursor, chunk, &bytes_read, NULL))
            return false;

        if (bytes_read == 0) /* EOF before reaching requested size */
            return false;

        cursor    += bytes_read;
        remaining -= bytes_read;
    }

    return true;
#else
    #error "AETHER: OS file read not implemented for this platform"
#endif
}

internal b8 os_file_write(void* handle, const void* src, u64 size)
{
#if AETHER_OS_WINDOWS
    const u8* cursor    = (const u8*)src;
    u64       remaining = size;

    while (remaining > 0)
    {
        DWORD chunk = (remaining > MAXDWORD) ? MAXDWORD : (DWORD)remaining;
        DWORD written = 0;

        if (!WriteFile(handle, cursor, chunk, &written, NULL))
        {
            return false;
        }

        if (written == 0) /* no forward progress */
            return false;

        cursor    += written;
        remaining -= written;

    }
    return true;
    
#else
    #error "AETHER: OS file write not implemented on this platform"
#endif
}

internal void* os_file_map(void* handle, u64 size)
{
#if AETHER_OS_WINDOWS
    (void)size;
    HANDLE hmap = CreateFileMapping(handle, NULL, PAGE_READONLY, 0, 0, NULL);
    if (!hmap) {return NULL; }
    void* data = MapViewOfFile(hmap, FILE_MAP_READ, 0, 0, 0);
    CloseHandle(hmap);
    return data;
#else
    #error "AETHER: OS file map not implemented for this platform"
#endif
}

internal void* os_mem_reserve_ring(u64 size)
{
#if AETHER_OS_WINDOWS
    VirtualAlloc2_fn va2 = (VirtualAlloc2_fn)GetProcAddress(GetModuleHandleW(L"kernelbase.dll"), "VirtualAlloc2");
    if (!va2) return NULL;
    return va2(NULL, NULL, 2*size, MEM_RESERVE | MEM_RESERVE_PLACEHOLDER, PAGE_NOACCESS, NULL, 0);
#else
    #error "AETHER: OS memory ring allocation not implemented for this platform"
#endif
}

internal b8 os_mem_split_ring(void* ptr, u64 size)
{
#if AETHER_OS_WINDOWS
    return VirtualFree(ptr, size, MEM_RELEASE | MEM_PRESERVE_PLACEHOLDER) != 0;
#else
    #error "AETHER: OS memory ring splitting not implemented for this platform"
#endif
}

internal void* os_mem_map_ring(void* ptr, u64 size)
{
#if AETHER_OS_WINDOWS
    MapViewOfFile3_fn mvf3 = (MapViewOfFile3_fn)GetProcAddress(GetModuleHandleW(L"kernelbase.dll"), "MapViewOfFile3");
    if (!mvf3) return NULL;

    DWORD  hi   = (DWORD)(size >> 32);
    DWORD  lo   = (DWORD)(size & 0xFFFFFFFF);
    HANDLE hmap = CreateFileMapping(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, hi, lo, NULL);
    if (!hmap) return NULL;

    PVOID base   = mvf3(hmap, NULL, (u8*)ptr,        0, size, MEM_REPLACE_PLACEHOLDER, PAGE_READWRITE, NULL, 0);
    PVOID mirror = mvf3(hmap, NULL, (u8*)ptr + size, 0, size, MEM_REPLACE_PLACEHOLDER, PAGE_READWRITE, NULL, 0);
    CloseHandle(hmap);

    if (!base || !mirror) return NULL;
    return (void*)base;
#else
    #error "AETHER: OS mem map ring not implemented for this platform"
#endif
}

internal b8 os_mem_release_ring(void* ptr, u64 size)
{
#if AETHER_OS_WINDOWS
    UnmapViewOfFile2_fn umvf2 = (UnmapViewOfFile2_fn)GetProcAddress(GetModuleHandleW(L"kernelbase.dll"), "UnmapViewOfFile2");
    if (!umvf2) return false;

    umvf2(GetCurrentProcess(), ptr,           MEM_PRESERVE_PLACEHOLDER);
    umvf2(GetCurrentProcess(), (u8*)ptr+size, MEM_PRESERVE_PLACEHOLDER);

    BOOL base_freed   = VirtualFree(     ptr,        0, MEM_RELEASE);
    BOOL mirror_freed = VirtualFree((u8*)ptr + size, 0, MEM_RELEASE);
    return base_freed && mirror_freed;
#else
    #error "AETHER: OS memory release not implemented for this platform"
#endif
}

internal void os_file_unmap(const void* ptr, u64 size)
{
#if AETHER_OS_WINDOWS
    (void)size;
    UnmapViewOfFile(ptr);
#else
    #error "AETHER: OS file unmap not implemented for this platform"
#endif
}

internal u64 os_time_now(void)
{
#if AETHER_OS_WINDOWS
    LARGE_INTEGER counter;
    QueryPerformanceCounter(&counter);
    return (u64)counter.QuadPart;
#else
    #error "AETHER: OS time now not implemented for this platform"
#endif
}

internal u64 os_time_frequency(void)
{
#if AETHER_OS_WINDOWS
    LARGE_INTEGER freq;
    QueryPerformanceFrequency(&freq);
    return (u64)freq.QuadPart;
#else
    #error "AETHER: OS time frequency not implemented for this platform"
#endif
}

internal void* os_timer_create(void)
{
#if AETHER_OS_WINDOWS
    HANDLE h = CreateWaitableTimerExW(
        NULL,
        NULL,
        CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,
        TIMER_ALL_ACCESS
    );
    if (!h) return NULL;
    return (void*)h;
#else
    #error "AETHER: OS timer not implemented for this platform"
#endif
}

internal void os_timer_sleep(void* h, u64 sleep_ticks)
{
#if AETHER_OS_WINDOWS

    LARGE_INTEGER due;
    due.QuadPart = -(LONGLONG)(sleep_ticks * 10000000ull / os_time_frequency());
    if (!SetWaitableTimer((HANDLE)h, &due, 0, NULL, NULL, FALSE)) return;
    WaitForSingleObject(h, INFINITE);
    return;
#else
    #error "AETHER: OS set timer not implemented for this platform"
#endif
}

internal void os_timer_release(void* h)
{
#if AETHER_OS_WINDOWS
    CloseHandle(h);
#else
    #error "AETHER: OS release timer not implemented for this platform"
#endif
}

internal u64 os_wall_clock_ns(void )
{
#if AETHER_OS_WINDOWS
    FILETIME ft;
    GetSystemTimePreciseAsFileTime(&ft);
    u64 ticks = ((u64)ft.dwHighDateTime << 32) | ft.dwLowDateTime; /* 100 ns ticks since 1601-01-01 */
    return (ticks - 116444736000000000ull) * 100ull; /* -> ns since 1970-01-01 (well-known FILETIME/Unix epock offset) */
#else
    #error "AETHER: OS wall clock not implemented for this platform"
#endif
}

internal void os_cpu_relax(void)
{
#if AETHER_OS_WINDOWS
    YieldProcessor();
#else
    #error "AETHER: OS cpu relax not implemented for this platform"
#endif
}

internal void os_thread_yield(void)
{
#if AETHER_OS_WINDOWS
    SwitchToThread();
#else
    #error "AETHER: OS thread yield not implemented for this platform"
#endif
}

internal void os_thread_sleep_ms(u32 ms)
{
#if AETHER_OS_WINDOWS
    if (ms == 0) { os_thread_yield(); return; }
    HANDLE h = CreateWaitableTimerExW(NULL, NULL, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
    if (!h) { Sleep(ms); return; } /* pre-1803: flag is rejected */
    LARGE_INTEGER due;
    due.QuadPart = -(LONGLONG)ms * 10000; /* relative, 100 ns units */
    if (SetWaitableTimer(h, &due, 0, NULL, NULL, FALSE))
        WaitForSingleObject(h, INFINITE);
    else
        Sleep(ms);
    CloseHandle(h);
#else
    #error "AETHER: OS thread sleep ms not implemented on this platform"
#endif
}
typedef struct ThreadStart_ { thread_fn fn; void* user; u64 taken; } ThreadStart_;

#if AETHER_OS_WINDOWS
internal unsigned __stdcall os_thread_thunk_(void* arg)
{
    ThreadStart_* start = (ThreadStart_*)arg;
    thread_fn fn = start->fn;
    void* user   = start->user;
    atomic_store_rel_u64(&start->taken, 1);
    return (unsigned)fn(user);
}
#endif // AETHER_OS_WINDOWS

#define AETHER_THREAD_CREATE_SPIN_LIMIT_ 1000

internal void* os_thread_create(thread_fn fn, void* user)
{
    ThreadStart_ start = {0};
    start.fn   = fn;
    start.user = user;
    void* h = NULL;
#if AETHER_OS_WINDOWS
    h = (void*)_beginthreadex(NULL, 0, os_thread_thunk_, &start, 0, NULL);
#else
    #error "AETHER: OS thread create not implemented on this platform"
#endif
    if (!h) return NULL;
    u64 spins = 0;
    while (!atomic_load_acq_u64(&start.taken))
    {
        if (spins < AETHER_THREAD_CREATE_SPIN_LIMIT_) { os_thread_yield();     spins += 1; }
        else                                          { os_thread_sleep_ms(1); spins  = 0; } 
    }
    return h;
}

internal int os_thread_join(void* h)
{
#if AETHER_OS_WINDOWS
    WaitForSingleObject((HANDLE)h, INFINITE);
    DWORD code = 0;
    GetExitCodeThread((HANDLE)h, &code);
    CloseHandle((HANDLE)h);
    return (int)code;
#else
    #error "AETHER: OS thread join not implemented on this platform"
#endif
}

internal b8 os_thread_set_priority(void* h, ThreadPriority p)
{
#if AETHER_OS_WINDOWS
    int win = THREAD_PRIORITY_NORMAL;
    if (p == ThreadPriority_High)         win = THREAD_PRIORITY_HIGHEST;
    if (p == ThreadPriority_TimeCritical) win = THREAD_PRIORITY_TIME_CRITICAL;
    return SetThreadPriority((HANDLE)h, win) != 0;
#else
    #error "AETHER: OS set thread priority not implemented on this platform"
#endif
}

internal b8 os_thread_set_affinity(void* h, u32 core_index)
{
#if AETHER_OS_WINDOWS
    /* a DWORD_PTR mask only has room for 64 logical processors (one processor
       group); core_index >= 64 would otherwise shift by >= the type's width,
       UB in C and a silent wrap-to-core-0 on real x86/x64 hardware */
    if (core_index >= 64) return false;

    DWORD_PTR mask = (DWORD_PTR)1 << core_index;
    return SetThreadAffinityMask((HANDLE)h, mask) != 0;

#else
    #error "AETHER: OS set thread affinity not implemented on this platform"
#endif
}


internal b8 os_process_set_priority_class(ProcessPriorityClass c)
{
#if AETHER_OS_WINDOWS
    DWORD win = NORMAL_PRIORITY_CLASS;
    if (c == ProcessPriorityClass_High)     win = HIGH_PRIORITY_CLASS;
    if (c == ProcessPriorityClass_Realtime) win = REALTIME_PRIORITY_CLASS;
    return SetPriorityClass(GetCurrentProcess(), win) != 0;
#else
    #error "AETHER: OS set process priority class not implemented on this platform"
#endif
}

global console_signal_fn console_signal_fn_        = NULL;
global void*             console_signal_user_      = NULL;
global u64               console_signal_ready_     = 0; /* atomic gate */
global b8                console_signal_installed_ = false;

#if AETHER_OS_WINDOWS
internal BOOL WINAPI os_console_ctrl_thunk_(DWORD ctrl_type)
{
    (void)ctrl_type; /* intentionally unused */
    if (atomic_load_acq_u64(&console_signal_ready_) && console_signal_fn_)
        console_signal_fn_(console_signal_user_);
    return TRUE;
}
#endif // AETHER_OS_WINDOWS

internal b8 os_console_signal_install(void)
{
#if AETHER_OS_WINDOWS
    return SetConsoleCtrlHandler(os_console_ctrl_thunk_, TRUE) != 0;
#else
    #error "AETHER: OS console signal install not implemented for this platform"
#endif
}

internal void os_console_signal_uninstall(void)
{
#if AETHER_OS_WINDOWS
    SetConsoleCtrlHandler(os_console_ctrl_thunk_, FALSE);
#else
    #error "AETHER: OS console signal uninstall not implemented for this platform"
#endif
}

/* ------------------------------------------------------------------------- */
/* --- A R E N A S --------------------------------------------------------- */
/* ------------------------------------------------------------------------- */

internal u64 round_up_power_2_(u64 n)
{
    if (n == 0) return 1;
    n--;
    n |= n >> 1;
    n |= n >> 2;
    n |= n >> 4;
    n |= n >> 8;
    n |= n >> 16;
    n |= n >> 32;
    return n + 1;
}

internal u64 align_forward_u64_(u64 value, u64 align)
{
    AETHER_ASSERT_(align != 0);
    AETHER_ASSERT_((align & (align - 1)) == 0);

    u64 mask = align - 1;
    if (value > AETHER_U64_MAX_ - mask) { AETHER_ASSERT_(!"align_forward_u64_ overflow"); return AETHER_U64_MAX_; }

    return (value + mask) & ~mask;
}

internal void arena_commit_page_or_chunk_(Arena* arena, u64 new_pos)
{
    if (new_pos <= arena->commit_size)
        return;

    u64 new_commit_size;
    u64 pagesize = os_mem_pagesize();

    if ((arena->flags & ArenaFlags_CommitChunked) != 0)
    {
        u32 page_granularity = arena->granularity > 0 ? arena->granularity : 1;
        new_commit_size = align_forward_u64_(new_pos, pagesize * page_granularity);
    } else {
        new_commit_size = align_forward_u64_(new_pos, pagesize);
    }

    new_commit_size = AETHER_MIN_(new_commit_size, arena->reserved_size);

    b8 committed = os_mem_commit((u8*)arena + arena->commit_size, new_commit_size - arena->commit_size);
    if (!committed) FATAL("Memory commit failed");

    arena->commit_size = new_commit_size;

}

internal void arena_decommit_tail_(Arena* arena, u64 new_pos)
{
    if ((arena->flags & ArenaFlags_Decommit) == 0)
        return;

    u64 pagesize = os_mem_pagesize();
    u64 new_commit_size = align_forward_u64_(new_pos, pagesize);

    // We don't have a tail
    if (new_commit_size > arena->commit_size)
        return;

    u64 decommit_size = arena->commit_size - new_commit_size;

    if (decommit_size > 0)
    {
        os_mem_decommit((u8*)arena + new_commit_size, decommit_size);
        arena->commit_size = new_commit_size;
    }

    return;
}

AETHER_API Arena* arena_alloc_ex(u64 reserve_size, u64 initial_commit_size, u32 commit_page_granularity, ArenaFlags flags)
{
    AETHER_ASSERT_(reserve_size > 0);

    u64 pagesize = os_mem_pagesize();

    reserve_size         = align_forward_u64_(reserve_size, pagesize);
    initial_commit_size  = align_forward_u64_(initial_commit_size, pagesize);

    if (initial_commit_size > reserve_size)
        initial_commit_size = reserve_size;

    if (initial_commit_size < pagesize)
        initial_commit_size = pagesize;

    u8* base = (u8*)os_mem_reserve(reserve_size);
    if (!base) FATAL("Failed to reserve memory");
    if (!os_mem_commit(base, initial_commit_size)) FATAL("Failed to commit memory");

    Arena* arena         = (Arena*)base;
    arena->reserved_size = reserve_size;
    arena->commit_size   = initial_commit_size;
    arena->pos           = AETHER_ARENA_HEADER_SIZE;
    arena->flags         = flags;
    arena->granularity   = commit_page_granularity;

    return arena;
}

AETHER_API Arena* arena_alloc(u64 reserve_size)
{
#if AETHER_ENABLE_ASSERTS
    // Debug defaults
    u64        initial_commit = AETHER_ARENA_HEADER_SIZE;
    ArenaFlags flags          = ArenaFlags_AlwaysZero |
                                ArenaFlags_DebugFillOnClear |
                                ArenaFlags_Decommit;
    u32 granularity           = 1; /* commit and decommit single-page units */
#else
    // Performance defaults
    u64        initial_commit = AETHER_ARENA_HEADER_SIZE;
    ArenaFlags flags          = ArenaFlags_None;
    u32        granularity    = 1;
#endif
    return arena_alloc_ex(reserve_size, initial_commit, granularity, flags);
}

AETHER_API void arena_release(Arena* arena)
{
    if (!arena) return;
    os_mem_release(arena, arena->reserved_size);
}

AETHER_API void* arena_push(Arena* arena, u64 size, u64 align, ArenaZero zero)
{
    if (!arena) return NULL;
    AETHER_ASSERT_(arena->pos <= arena->reserved_size);

    u64 aligned_pos = align_forward_u64_(arena->pos, align);

    /* computed up front, guarded on its own, so `size > remaining` below is
       safe from unsigned underflow no matter how these checks get reordered */
    u64 remaining = (aligned_pos <= arena->reserved_size) ? (arena->reserved_size - aligned_pos) : 0;

    if (aligned_pos < arena->pos || aligned_pos > arena->reserved_size || size > remaining)
    {
        AETHER_ASSERT_(!"arena_push overflow"); return NULL;
    }

    u64 new_pos = aligned_pos + size;
    AETHER_ASSERT_(new_pos <= arena->reserved_size);

    if (new_pos > arena->commit_size)
        arena_commit_page_or_chunk_(arena, new_pos);

    arena->pos = new_pos;
    void* result = (u8*)arena + aligned_pos;

    // ways to get zeroed mem: 1. forced, 2. policy and not never
    if ( (zero == ArenaZero_Force) || ( (zero == ArenaZero_FollowPolicy) && (arena->flags & ArenaFlags_AlwaysZero) != 0 ))
        memset(result, 0, (size_t)size);

    return result;
}

AETHER_API void arena_pop_to(Arena* arena, u64 pos)
{
    if (!arena) return;
    if (pos < AETHER_ARENA_HEADER_SIZE) pos = AETHER_ARENA_HEADER_SIZE;
    if (pos > arena->pos)               pos = arena->pos;

    if ((arena->flags & ArenaFlags_DebugFillOnClear) != 0)
        memset((u8*)arena + pos, AETHER_DEBUG_FILL, arena->pos - pos);

    if ((arena->flags & ArenaFlags_Decommit) != 0)
        arena_decommit_tail_(arena, pos);

    arena->pos = pos;
}

AETHER_API void arena_pop(Arena* arena, u64 amt)
{
    if (!arena) return;
    if (amt > arena->pos)
        amt = arena->pos;

    arena_pop_to(arena, arena->pos - amt);
}

AETHER_API void arena_clear(Arena* arena)
{
    if (!arena) return;
    arena_pop_to(arena, AETHER_ARENA_HEADER_SIZE);
}

AETHER_API ArenaTemp arena_begin_temp(Arena* arena)
{
    ArenaTemp tmp = {0};
    if (!arena) return tmp;
    tmp.arena = arena;
    tmp.pos   = arena->pos;
    return tmp;
}

AETHER_API void arena_end_temp(ArenaTemp temp)
{
    if (!temp.arena) return;
    AETHER_ASSERT_(temp.pos <= temp.arena->pos);
    arena_pop_to(temp.arena, temp.pos);
}

/* ------------------------------------------------------------------------- */
/* --- P O O L - A L L O C A T O R ----------------------------------------- */
/* ------------------------------------------------------------------------- */

AETHER_API Pool pool_alloc(u64 slot_size, u64 slot_align, u64 reserve_count)
{

    AETHER_ASSERT_(slot_size >= sizeof(void*));

    u64 align = AETHER_MAX_(slot_align, AETHER_ALIGNOF_(void*));
    u64 size  = align_forward_u64_(AETHER_MAX_(slot_size, sizeof(void*)), align);

    Pool p = {0};
    p.arena      = arena_alloc(reserve_count * size);
    p.slot_size  = size;
    p.slot_align = align;
    p.capacity   = (p.arena->reserved_size - AETHER_ARENA_HEADER_SIZE) / size;

    return p;
}

AETHER_API u64 pool_slots_free(Pool* p)
{
    if (!p) return 0;
    return p->capacity - p->taken;
}

AETHER_API void* pool_take(Pool* p)
{

    if (!p) return NULL;

    void* slot;
    if (p->free_head)
    {
        slot = p->free_head;
        void* next;
        memcpy(&next, slot, sizeof(void*));
        p->free_head = next;
    } else {
        slot = arena_push(p->arena, p->slot_size, p->slot_align, ArenaZero_Force);
    }

    if (slot) p->taken++;
    return slot;

}

AETHER_API void pool_give(Pool* p, void* slot)
{
    if (!p) return;

    AETHER_ASSERT_(slot != NULL);
    AETHER_ASSERT_(p->taken > 0); /* a give() with nothing outstanding is almost certainly a double-give */

    memcpy(slot, &p->free_head, sizeof(void*));
    p->free_head = slot;
#if AETHER_ENABLE_ASSERTS
    memset((u8*)slot + sizeof(void*), AETHER_DEBUG_FILL, p->slot_size - sizeof(void*));
#endif

    p->taken--;
}

AETHER_API void pool_clear(Pool* p)
{
    if (!p) return;

    arena_clear(p->arena);
    p->free_head = NULL;
    p->taken     = 0;


}

AETHER_API void pool_release(Pool* p)
{
    if (!p) return;
    arena_release(p->arena);
    p->arena      = NULL;
    p->free_head  = NULL;
    p->slot_size  = 0;
    p->slot_align = 0;
    p->capacity   = 0;
    p->taken      = 0;
}

/* ------------------------------------------------------------------------- */
/* --- R I N G / C I R C U L A R - B U F F E R S --------------------------- */
/* ------------------------------------------------------------------------- */

AETHER_API RingBuffer ring_buffer_alloc(u64 size)
{
    AETHER_ASSERT_(size > 0);

    RingBuffer rb = {0};

    u64 size_pow2        = round_up_power_2_(size);
    u64 page_granularity = os_mem_pagegranularity(); /* should already be power of 2 */
    u64 ring_size        = AETHER_MAX_(size_pow2, page_granularity);

    rb.base = (u8*)os_mem_reserve_ring(ring_size);
    if (!rb.base) FATAL("Failed to allocate RingBuffer\n");

    if (!os_mem_split_ring(rb.base, ring_size))
    {
        os_mem_release(rb.base, ring_size);
        FATAL("Failed to split RingBuffer\n");
    }

    u8* base = (u8*)os_mem_map_ring(rb.base, ring_size);
    if (!base || rb.base != base)
    {
        os_mem_release_ring(rb.base, ring_size);
        FATAL("Failed to double-map RingBuffer\n");
    }

    rb.size  = ring_size;
    rb.read  = 0;
    rb.write = 0;

    return rb;
}

AETHER_API void ring_buffer_release(RingBuffer* rb)
{
    if (!rb || !rb->base) return;
    os_mem_release_ring(rb->base, rb->size);
    rb->base     = NULL;
    rb->size     = 0;
    rb->read     = 0;
    rb->write    = 0;
    rb->reserved = 0;
}

AETHER_API u64 ring_buffer_available(RingBuffer* rb)
{
    if (!rb || !rb->base) return 0;
    u64 read  = atomic_load_acq_u64(&rb->read);
    u64 write = atomic_load_acq_u64(&rb->write);
    return write - read;
}

AETHER_API view ring_buffer_peek(RingBuffer* rb, u64 len)
{
    view v = {0};
    if (!rb || !rb->base) return v;

    u64 write = atomic_load_acq_u64(&rb->write);
    u64 read  = rb->read;

    if (len <= write - read)
    {
        v.data = rb->base + (read & (rb->size - 1));
        v.size = len;
    }
    return v;
}

AETHER_API b8 ring_buffer_advance_read(RingBuffer* rb, u64 len)
{
    if (!rb || !rb->base) return false;

    u64 write = atomic_load_acq_u64(&rb->write);
    u64 read  = rb->read;

    if (len > write - read) return false;

    atomic_store_rel_u64(&rb->read, read + len);

    return true;
}

AETHER_API b8 ring_buffer_read(RingBuffer* rb, void* dst, u64 len)
{
    if (!rb || !rb->base) return false;
    if (len == 0) return true;

    view v = ring_buffer_peek(rb, len);
    if (!v.size) return false;

    memcpy(dst, v.data, v.size);
    ring_buffer_advance_read(rb, v.size);

    return true;
}

AETHER_API bytes ring_buffer_reserve(RingBuffer* rb, u64 len)
{
    bytes out = {0};
    if (!rb || !rb->base)  return out;
    if (len > rb->size )   return out;
    if (rb->reserved != 0) return out;

    u64 read  = atomic_load_acq_u64(&rb->read);
    u64 write = rb->write;

    /* reject if it will overwrite unread data */
    if (len > rb->size - (write - read)) return out;

    out.data = rb->base + (write & (rb->size - 1));
    out.size = len;
    rb->reserved = len;
    return out;
}

AETHER_API void ring_buffer_cancel_reservation(RingBuffer* rb)
{
    if (!rb || !rb->base) return;
    rb->reserved = 0;
}

AETHER_API b8 ring_buffer_commit(RingBuffer* rb, u64 len)
{
    if (!rb || !rb->base)   return false;
    if (len > rb->reserved) return false; /* can't commit more than was validated */

    u64 write = rb->write;
    atomic_store_rel_u64(&rb->write, write + len);
    rb->reserved = 0;
    return true;
}

AETHER_API b8 ring_buffer_write(RingBuffer* rb, const void* src, u64 len)
{
    if (!rb || !rb->base) return false;
    if (len == 0) return true;

    bytes dst = ring_buffer_reserve(rb, len);
    if (!dst.data) return false;

    memcpy(dst.data, src, len);
    return ring_buffer_commit(rb, len);
}


/* ------------------------------------------------------------------------- */
/* --- S T R I N G S ------------------------------------------------------- */
/* ------------------------------------------------------------------------- */
internal void* arena_push_or_fatal_(Arena* arena, u64 size, u64 align)
{
    void* p = arena_push(arena, size, align, ArenaZero_Never);
    if (!p) FATAL("arena exhausted");
    return p;
}

internal AETHER_PRINTF(3, 0) u64 fmt_raw_(void* dst, u64 cap, AETHER_FMT_STR const char* fmt, va_list args)
{
    if (!fmt) return 0;
    int n = vsnprintf((char*)dst, (size_t)cap, fmt, args);
    return ( n < 0 ) ? 0 : (u64)n;
}

internal AETHER_PRINTF(2, 0) str8 str8_fmtv_(bytes dst, AETHER_FMT_STR const char* fmt, va_list args)
{
    AETHER_ASSERT_( dst.data != NULL || dst.size == 0);
    u64 n = fmt_raw_(dst.data, dst.size, fmt, args);
    str8 result;
    result.data = dst.data;
    result.size = (n < dst.size) ? n : (dst.size ? dst.size - 1 : 0 ); /* Note(Chris): Silently truncates! */
    return result;
}

internal AETHER_PRINTF(2, 0) str8 str8_push_fmtv_(Arena* arena, AETHER_FMT_STR const char* fmt, va_list args)
{
    va_list args_copy;
    va_copy(args_copy, args);

    u64 len = fmt_raw_(NULL, 0, fmt, args_copy);
    va_end(args_copy);

    char* dst = (char*)arena_push_or_fatal_(arena, (u64)len + 1, 1);

    u64 written = fmt_raw_(dst, len + 1, fmt, args);
    AETHER_ASSERT_(written == len);
    (void)written;

    str8 result;
    result.data = (u8*)dst;
    result.size = (u64)len; /* excludes null terminator */
    return result;
}

internal AETHER_PRINTF(2, 0) char* c_str_push_fmtv_(Arena* arena, AETHER_FMT_STR const char* fmt, va_list args)
{
    va_list args_copy;
    va_copy(args_copy, args);

    u64 len = fmt_raw_(NULL, 0, fmt, args_copy);
    va_end(args_copy);

    /* use 1-byte alignment to maximum packing */
    char* dst = (char*)arena_push_or_fatal_(arena, (u64)len + 1, 1);
    u64 written = fmt_raw_(dst, len + 1, fmt, args);
    AETHER_ASSERT_(written == len);
    (void)written;

    return dst;
}

/* ------------------------------------------------------------------------- */

AETHER_API str8 str8_push_copy(Arena* arena, str8 src)
{
    AETHER_ASSERT_(arena != NULL);
    AETHER_ASSERT_(src.data != NULL || src.size == 0); /* NULL data with size > 0 is a caller bug */

    str8 result = {0};
    u64 size = src.size;
    u8* data = (u8*)arena_push_or_fatal_(arena, src.size + 1, 1);
    if (src.size) memcpy(data, src.data, src.size);
    data[size] = '\0';
    result.size = size;
    result.data = data;
    return result;
}

AETHER_API str8 str8_push_c_str(Arena* arena, const char* src)
{
    size_t len = strlen(src);
    char*  dst = (char*)arena_push_or_fatal_(arena, (u64)len + 1, 1);
    memcpy(dst, src, len + 1);

    str8 result;
    result.data = (u8*)dst;
    result.size = (u64)len; /* excludes the null terminator */
    return result;
}

AETHER_API str8 str8_concat(Arena* arena, str8 a, str8 b)
{
    AETHER_ASSERT_(arena != NULL);
    AETHER_ASSERT_(a.data != NULL || a.size == 0); /* NULL data with size > 0 is a caller bug */
    AETHER_ASSERT_(b.data != NULL || b.size == 0); /* NULL data with size > 0 is a caller bug */

    str8 result = {0};

    u64 size = a.size + b.size;
    u8* data = (u8*)arena_push_or_fatal_(arena, size + 1, 1);
    if (a.size) memcpy(data,          a.data, a.size);
    if (b.size) memcpy(data + a.size, b.data, b.size);

    data[size] = '\0';

    result.size = size;
    result.data = data;
    return result;
}

AETHER_API char* c_str(Arena* arena, str8 s)
{
    AETHER_ASSERT_(arena != NULL);
    AETHER_ASSERT_(s.data != NULL || s.size == 0); /* NULL data with size > 0 is a caller bug */

    char* dst = (char*)arena_push_or_fatal_(arena, s.size + 1, 1);
    if (s.size) memcpy(dst, s.data, s.size);
    dst[s.size] = '\0';
    return dst;
}

AETHER_API char* c_str_push_copy(Arena* arena, const char* src)
{
    size_t len = strlen(src);
    char *dst = (char*)arena_push_or_fatal_(arena, (u64)len + 1, 1);
    memcpy(dst, src, len + 1);
    return dst;
}

AETHER_API str8 str8_fmt(bytes dst, AETHER_FMT_STR const char* fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    str8 result = str8_fmtv_(dst, fmt, args);
    va_end(args);
    return result;
}

AETHER_API str8 str8_push_fmt(Arena* arena, AETHER_FMT_STR const char* fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    str8 result = str8_push_fmtv_(arena, fmt, args);
    va_end(args);
    return result;
}

AETHER_API char* c_str_push_fmt(Arena* arena, AETHER_FMT_STR const char* fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    char* dst = c_str_push_fmtv_(arena, fmt, args);
    va_end(args);
    return dst;
}

AETHER_API str8 str8_from_c_str(const char* s)
{
    str8 v = {0};

    if (!s) return v;

    u64 len = (u64)strlen(s);
    if (!len) return v;

    v.data = (const u8*)s;
    v.size = len;

    return v;
}

AETHER_API str8 str8_slice(str8 s, u64 start, u64 end)
{
    AETHER_ASSERT_(start <= end && end <= s.size);
    str8 v;
    v.data = s.data + start;
    v.size = end - start;
    return v;
}

AETHER_API str8 str8_skip(str8 s, u64 n)
{
    AETHER_ASSERT_(n <= s.size);
    return str8_slice(s, n, s.size);
}

AETHER_API str8 str8_drop(str8 s, u64 n)
{
    AETHER_ASSERT_(n <= s.size);
    return str8_slice(s, 0, s.size - n);
}

internal b8 char_is_ws_(u8 c)    { return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\v' || c == '\f'; }
internal b8 char_is_upper_(u8 c) { return ('A' <= c && c <= 'Z'); }
internal b8 char_is_lower_(u8 c) { return ('a' <= c && c <= 'z'); }

AETHER_API str8 str8_trim(str8 s)
{
    AETHER_ASSERT_(s.data != NULL || s.size == 0); /* NULL data with size > 0 is a caller bug */

    u64 start = 0;
    while (start < s.size && char_is_ws_(s.data[start])) start++;

    u64 end   = s.size;
    while (end > start && char_is_ws_(s.data[end-1])) end--;

    return str8_slice(s, start, end);
}

AETHER_API str8 str8_trim_left(str8 s)
{
    AETHER_ASSERT_(s.data != NULL || s.size == 0); /* NULL data with size > 0 is a caller bug */

    u64 start = 0;
    while (start < s.size && char_is_ws_(s.data[start])) start++;

    return str8_slice(s, start, s.size);
}

AETHER_API str8 str8_trim_right(str8 s)
{
    AETHER_ASSERT_(s.data != NULL || s.size == 0); /* NULL data with size > 0 is a caller bug */

    u64 end = s.size;
    while ( end > 0 && char_is_ws_(s.data[end-1])) end--;

    return str8_slice(s, 0, end);
}


AETHER_API b8 str8_eq(str8 a, str8 b)
{
    AETHER_ASSERT_(a.data != NULL || a.size == 0); /* NULL data with size > 0 is a caller bug */
    AETHER_ASSERT_(b.data != NULL || b.size == 0); /* NULL data with size > 0 is a caller bug */

    if (a.size != b.size) return false;
    if (a.size == 0)      return true;
    if (a.data == b.data) return true;
    return memcmp(a.data, b.data, a.size) == 0;
}

AETHER_API b8 str8_eq_nocase(str8 a, str8 b)
{
    AETHER_ASSERT_(a.data != NULL || a.size == 0); /* NULL data with size > 0 is a caller bug */
    AETHER_ASSERT_(b.data != NULL || b.size == 0); /* NULL data with size > 0 is a caller bug */

    if (a.size != b.size) return false;

    u8 c1, c2;
    for (u64 i = 0; i < a.size; ++i)
    {
        c1 = char_is_upper_(a.data[i]) ? a.data[i] + 32 : a.data[i];
        c2 = char_is_upper_(b.data[i]) ? b.data[i] + 32 : b.data[i];
        if (c1 != c2) return false;
    }
    return true;

}

AETHER_API b8 str8_has_prefix(str8 s, str8 prefix)
{
    AETHER_ASSERT_(s.data      != NULL || s.size      == 0);
    AETHER_ASSERT_(prefix.data != NULL || prefix.size == 0);

    if (prefix.size > s.size) return false;

    for (u64 i = 0; i < prefix.size; ++i)
        if (s.data[i] != prefix.data[i]) return false;

    return true;
}

AETHER_API b8 str8_has_suffix(str8 s, str8 suffix)
{
    AETHER_ASSERT_(s.data      != NULL || s.size      == 0);
    AETHER_ASSERT_(suffix.data != NULL || suffix.size == 0);

    if (suffix.size > s.size) return false;

    u64 j = 0;
    for (u64 i = s.size - suffix.size; i < s.size; ++i)
    {
        if (j >= suffix.size) return false;
        if (s.data[i] != suffix.data[j++]) return false;
    }

    return true;
}

// todo(chris): update brute-force method to use Boyer-Moore-Horspool
AETHER_API b8 str8_find(str8 s, str8 needle, u64* out_pos)
{
    AETHER_ASSERT_(s.data      != NULL || s.size      == 0);
    AETHER_ASSERT_(needle.data != NULL || needle.size == 0);

    if (needle.size == 0) { if (out_pos) *out_pos = 0; return true; }
    if (needle.size > s.size) return false;

    u64 last = s.size - needle.size;
    for (u64 i = 0; i <= last; i += 1)
    {
        u64 j = 0;
        while (j < needle.size && s.data[i+j] == needle.data[j]) { j += 1; }
        if (j == needle.size) { if (out_pos) *out_pos = (u64)i; return true; }
    }
    return false;
}

AETHER_API b8 str8_find_last(str8 s, str8 needle, u64* out_pos)
{
    AETHER_ASSERT_(s.data != NULL || s.size == 0);
    AETHER_ASSERT_(needle.data != NULL || needle.size == 0);

    if (needle.size == 0) {if (out_pos) *out_pos = s.size; return true;}

    b8 found = false;
    u64 base = 0;
    str8 rest = s;
    u64 p;
    while (rest.size > 0 && str8_find(rest, needle, &p))
    {
        found = true;
        if (out_pos) *out_pos  = base + p;

        base += p + needle.size;
        rest = str8_skip(s, base);
    }
    return found;
}

AETHER_API b8 str8_find_char(str8 s, u8 c, u64* out_pos)
{
    AETHER_ASSERT_(s.data != NULL || s.size == 0);

    for (u64 i = 0; i < s.size; ++i)
    {
        if (c == s.data[i]) { if (out_pos) *out_pos = i; return true; }
    }
    return false;
}

AETHER_API i32 str8_cmp(str8 a, str8 b)
{
    AETHER_ASSERT_(a.data != NULL || a.size == 0); /* NULL data with size > 0 is a caller bug */
    AETHER_ASSERT_(b.data != NULL || b.size == 0); /* NULL data with size > 0 is a caller bug */

    u64 n = AETHER_MIN_(a.size, b.size);
    i32 r = n ? memcmp(a.data, b.data, (size_t)n) : 0;
    if (r != 0) return r;
    if (a.size != b.size) return (a.size < b.size) ? -1 : 1;
    return 0;
}

AETHER_API b8 str8_cut_ex(str8 s, str8 sep, str8* before, str8* after, Str8CutFlags flags)
{
    AETHER_ASSERT_(s.data   != NULL || s.size   == 0);
    AETHER_ASSERT_(sep.data != NULL || sep.size == 0);

    str8 b     = s;
    str8 a     = {0};
    b8        found = false;

    if (sep.size != 0)
    {
        u64 pos;
        found = (flags & Str8CutFlags_Last) ? str8_find_last(s, sep, &pos)
                                            : str8_find(s, sep, &pos);

        if (found)
        {
            b = str8_slice(s, 0, pos);
            a = str8_slice(s, pos + sep.size, s.size);
        }

    }

    if (flags & Str8CutFlags_Trim) { b = str8_trim(b); a = str8_trim(a); }

    if (before) *before = b;
    if (after)  *after  = a;
    return found;
}

AETHER_API b8 str8_cut(str8 s, str8 sep, str8* before, str8* after)
{
    return str8_cut_ex(s, sep, before, after, Str8CutFlags_None);
}

AETHER_API Str8List str8_split(Arena* arena, str8 s, str8 sep, Str8SplitFlags flags)
{
    Str8List list = {0};

    str8 before;
    str8 rest = s;
    b8 more;
    do {
        more = str8_cut(rest, sep, &before, &rest);
        if (flags & Str8SplitFlags_Trim)
            before = str8_trim(before);
        if (before.size > 0 || !(flags & Str8SplitFlags_SkipEmpty))
            str8_list_push(arena, &list, before);
    } while (more);
    return list;
}

AETHER_API void str8_list_push(Arena* arena, Str8List* list, str8 v)
{
    Str8Node* node = arena_push_t_nozero(arena, Str8Node);
    if (!node) FATAL("arena exhausted");
    node->v = v;
    node->next = 0;

    if (list->last) list->last->next = node;
    else            list->first      = node;

    list->last       = node;
    list->count     += 1;
    list->total_len += v.size;
}

internal AETHER_PRINTF(3, 0) void str8_list_push_fmtv_(Arena* arena, Str8List* list, AETHER_FMT_STR const char* fmt, va_list args)
{
    str8 v = str8_push_fmtv_(arena, fmt, args);
    str8_list_push(arena, list, v);
}

AETHER_API void str8_list_push_fmt(Arena* arena, Str8List* list, AETHER_FMT_STR const char* fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    str8_list_push_fmtv_(arena, list, fmt, args);
    va_end(args);
}

AETHER_API str8 str8_join(Arena* arena, Str8List* list, str8 sep)
{
    str8 dst = {0};

    Str8Node* node = list->first;
    if (!node) return dst;

    u64 len = list->total_len + (list->count - 1) * sep.size;
    u8* buf = (u8*)arena_push_or_fatal_(arena, len + 1, 1);

    u64 offset = 0;
    while (node)
    {
        if (node != list->first)
        {
            memcpy(buf + offset, sep.data, sep.size);
            offset += sep.size;
        }
        memcpy(buf + offset, node->v.data, node->v.size);
        offset += node->v.size;
        node = node->next;

    }
    buf[len] = '\0';

    dst.data = buf;
    dst.size = len;
    return dst;
}

AETHER_API Str8Array str8_list_to_array(Arena* arena, Str8List* list)
{
    Str8Array result = {0};
    if (!list) return result;

    result.items = (str8*)arena_push_array_nozero(arena, str8, list->count);
    if (!result.items) FATAL("arena exhausted");
    result.count = list->count;

    Str8Node* node = list->first;
    for (u64 i = 0; i < result.count; ++i)
    {
        AETHER_ASSERT_(node); /* catches a genuinely-too-short list */
        result.items[i] = node->v;
        node = node->next;
    }
    return result;
}

AETHER_API str8 str8_to_upper(Arena* arena, str8 s)
{
    str8 result = {0};
    u64 size = s.size;
    u8* data = (u8*)arena_push_or_fatal_(arena, s.size + 1, 1);

    for (u64 i = 0; i < s.size; ++i)
        data[i] = char_is_lower_(s.data[i]) ? s.data[i] - 32 : s.data[i];

    data[size] = '\0';

    result.size = size;
    result.data = data;
    return result;
}

AETHER_API str8 str8_to_lower(Arena* arena, str8 s)
{
    str8 result = {0};
    u64 size = s.size;
    u8* data = (u8*)arena_push_or_fatal_(arena, s.size + 1, 1);

    for (u64 i = 0; i < s.size; ++i)
        data[i] = char_is_upper_(s.data[i]) ? s.data[i] + 32: s.data[i];

    data[size] = '\0';

    result.size = size;
    result.data = data;
    return result;
}

AETHER_API str8 str8_replace(Arena* arena, str8 s, str8 old, str8 target)
{

    u64 count = 0;
    u64 pos   = 0;

    str8 rest = s;
    while (old.size > 0 && old.size<= rest.size && str8_find(rest, old, &pos))
    {
        count += 1;
        rest = str8_skip(rest, pos + old.size);
    }

    u64 new_len = s.size + count * ((i64)target.size - (i64)old.size);
    u8* buf     = (u8*)arena_push_or_fatal_(arena, new_len + 1, 1);

    u64 w = 0;
    rest = s;
    while (old.size > 0 && old.size <= rest.size && str8_find(rest, old, &pos))
    {
        memcpy(buf + w, rest.data, pos); w += pos;
        memcpy(buf + w, target.data, target.size); w += target.size;
        rest = str8_skip(rest, pos + old.size);
    }

    memcpy(buf + w, rest.data, rest.size); w += rest.size;
    buf[w] = '\0';

    str8 result = {buf, w};
    return result;
}


AETHER_API b8 str8_to_int(str8 s, i64 min, i64 max, i64* out)
{
    i64 v;
    if (!str8_to_i64(s, &v)) return false;
    if (v < min || v > max) return false;

    *out = v;
    return true;
}


AETHER_API b8 str8_to_u8(str8 s,  u8* out)
{
    i64 v;
    if (!str8_to_int(s, 0, AETHER_U8_MAX_, &v)) return false;

    *out = (u8)v;
    return true;
}

AETHER_API b8 str8_to_u16(str8 s, u16* out)
{
    i64 v;
    if (!str8_to_int(s, 0, AETHER_U16_MAX_, &v)) return false;

    *out = (u16)v;
    return true;
}

AETHER_API b8 str8_to_u32(str8 s, u32* out)
{
    i64 v;
    if (!str8_to_int(s, 0, AETHER_U32_MAX_, &v)) return false;

    *out = (u32)v;
    return true;
}

AETHER_API b8 str8_to_u64(str8 s, u64* out)
{
    if (s.size == 0) return false;

    u64 i = 0;
    if (s.data[0] == '+') i = 1;

    int base = 10;
    if (s.size >= i + 2 && s.data[i] == '0')
    {
        if      (s.data[i+1] == 'x' || s.data[i+1] == 'X') { base = 16; i += 2; }
        else if (s.data[i+1] == 'o' || s.data[i+1] == 'O') { base = 8;  i += 2; }
        else if (s.data[i+1] == 'b' || s.data[i+1] == 'B') { base = 2;  i += 2; }
    }

    u64 v = 0;
    b8 has_digit = false;
    for (; i < s.size; ++i)
    {
        u8 c = s.data[i];
        u8 d;

        if      (c >= '0' && c <= '9') d = c - '0';
        else if (c >= 'a' && c <= 'z') d = 10 + (c - 'a');
        else if (c >= 'A' && c <= 'Z') d = 10 + (c - 'A');
        else return false;

        if (d >= (u8)base) return false; /* rejects e.g. '2' in a 0b literal, 'g' in hex, etx. */

        if ( v > (U64_MAX - d) / (u64)base ) return false; /* would overflow */
        v = v * (u64)base + d;
        has_digit = true;
    }

    if (!has_digit) return false;

    *out = v;
    return true;
}

AETHER_API b8 str8_to_i8(str8 s,  i8* out)
{
    i64 v;
    if (!str8_to_int(s, AETHER_I8_MIN_, AETHER_I8_MAX_, &v)) return false;

    *out = (i8)v;
    return true;
}

AETHER_API b8 str8_to_i16(str8 s, i16* out)
{
    i64 v;
    if (!str8_to_int(s, AETHER_I16_MIN_, AETHER_I16_MAX_, &v)) return false;

    *out = (i16)v;
    return true;
}

AETHER_API b8 str8_to_i32(str8 s, i32* out)
{
    i64 v;
    if (!str8_to_int(s, AETHER_I32_MIN_, AETHER_I32_MAX_, &v)) return false;

    *out = (i32)v;
    return true;
}

AETHER_API b8 str8_to_i64(str8 s, i64* out)
{
    if (s.size == 0) return false;

    u64 i = 0;
    i64 sign = 1;

    if      (s.data[0] == '-') { sign = -1; i = 1 ;}
    else if (s.data[0] == '+') { i = 1; }

    int base = 10;
    if (s.size >= i + 2 && s.data[i] == '0')
    {
        if      (s.data[i+1] == 'x' || s.data[i+1] == 'X') { base = 16; i += 2; }
        else if (s.data[i+1] == 'o' || s.data[i+1] == 'O') { base = 8;  i += 2; }
        else if (s.data[i+1] == 'b' || s.data[i+1] == 'B') { base = 2;  i += 2; }
    }

    u64 v = 0;
    b8 has_digit = false;
    for (; i < s.size; ++i)
    {
        u8 c = s.data[i];
        u8 d;

        if      (c >= '0' && c <= '9') d = c - '0';
        else if (c >= 'a' && c <= 'z') d = 10 + (c - 'a');
        else if (c >= 'A' && c <= 'Z') d = 10 + (c - 'A');
        else return false;

        if (d >= (u8)base) return false; /* rejects e.g. '2' in a 0b literal, 'g' in hex, etx. */

        if ( v > (U64_MAX - d) / (u64)base ) return false;
        v = v * (u64)base + d;
        has_digit = true;
    }

    if ( !has_digit ) return false;
    if ( sign ==  1 && v > (u64)I64_MAX)     return false;
    if ( sign == -1 && v > (u64)I64_MAX + 1) return false;

    *out = (i64)(sign == -1 ? (u64)0 - v : v);
    return true;
}

AETHER_API b8 str8_to_f64(str8 s, f64* out)
{
    // todo(chris): handroll this for the excercise
    char buf[64];
    if (s.size == 0 || s.size >= sizeof(buf)) return false;

    memcpy(buf, s.data, s.size);
    buf[s.size] = '\0';

    char* end = NULL;
    errno = 0;
    f64 v = strtod(buf, &end);

    if (end != buf + s.size) return false; /* didn't consume the whole string */
    if (errno == ERANGE)     return false; /* overflow to +/- HUGE_VAL, or subnormal underflow */

    *out = v;
    return true;
}

AETHER_API Utf8Decode utf8_decode(str8 s)
{
    Utf8Decode d = {0};
    if (s.size == 0) return d;

    u8 b0 = s.data[0];
    if (b0 < 0x80) { d.codepoint = b0; d.len = 1; return d; }

    u8  len;
    u32 cp;
    if      ((b0 & 0xE0) == 0xC0) { len = 2; cp = b0 & 0x1F; }
    else if ((b0 & 0xF0) == 0xE0) { len = 3; cp = b0 & 0x0F; }
    else if ((b0 & 0xF8) == 0xF0) { len = 4; cp = b0 & 0x07; }
    else return d; /* stray continuation byte or 0xF8-0xFF: invalid lead byte */

    if (s.size < len) return d; /* truncated sequence */

    for (u8 i = 1; i < len; ++i)
    {
        u8 b = s.data[i];
        if ((b & 0xC0) != 0x80) return d; /* expected a continuation byte */
        cp = (cp << 6) | (b & 0x3F);
    }

    persist const u32 min_cp_for_len_[5] = { 0, 0, 0x80, 0x800, 0x10000 };
    if (cp < min_cp_for_len_[len]) return d;                        /* overlong encoding */
    if (cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) return d;   /* out of range / surrogate half */

    d.codepoint = cp;
    d.len       = len;
    return d;
}

typedef struct Utf8WidthRange_ { u32 lo, hi; } Utf8WidthRange_;

/* not full UAX #11 -- covers combining marks / zero-width joiners and the
 * common CJK/Hangul/Kana/fullwidth/emoji blocks, which is what a terminal
 * layer actually needs to get column math right for real-world text */
internal const Utf8WidthRange_ utf8_zero_width_ranges_[] = {
    { 0x0300,  0x036F  }, /* combining diacritical marks */
    { 0x200B,  0x200F  }, /* zero-width space/joiners, LTR/RTL marks */
    { 0x2028,  0x202E  }, /* line/paragraph separators, bidi controls */
    { 0xFE00,  0xFE0F  }, /* variation selectors */
    { 0xFEFF,  0xFEFF  }, /* BOM / zero-width no-break space */
};

internal const Utf8WidthRange_ utf8_wide_ranges_[] = {
    { 0x1100,  0x115F  }, /* Hangul Jamo */
    { 0x2E80,  0x303E  }, /* CJK radicals, symbols & punctuation */
    { 0x3041,  0x33FF  }, /* Hiragana .. CJK compat */
    { 0x3400,  0x4DBF  }, /* CJK unified ideographs ext A */
    { 0x4E00,  0x9FFF  }, /* CJK unified ideographs */
    { 0xA000,  0xA4CF  }, /* Yi */
    { 0xAC00,  0xD7A3  }, /* Hangul syllables */
    { 0xF900,  0xFAFF  }, /* CJK compatibility ideographs */
    { 0xFF00,  0xFF60  }, /* fullwidth forms */
    { 0xFFE0,  0xFFE6  }, /* fullwidth signs */
    { 0x1F300, 0x1FAFF }, /* misc symbols, pictographs, emoji */
    { 0x20000, 0x3FFFD }, /* CJK ext B+ / compatibility supplement */
};

internal b8 utf8_codepoint_in_ranges_(u32 cp, const Utf8WidthRange_* ranges, u64 count)
{
    for (u64 i = 0; i < count; ++i)
        if (cp >= ranges[i].lo && cp <= ranges[i].hi) return true;
    return false;
}

AETHER_API u8 utf8_codepoint_width(u32 codepoint)
{
    if (codepoint == 0) return 0;
    if (codepoint < 0x20 || (codepoint >= 0x7F && codepoint < 0xA0)) return 0; /* C0/C1 controls */
    if (utf8_codepoint_in_ranges_(codepoint, utf8_zero_width_ranges_, ARRAY_COUNT(utf8_zero_width_ranges_))) return 0;
    if (utf8_codepoint_in_ranges_(codepoint, utf8_wide_ranges_, ARRAY_COUNT(utf8_wide_ranges_))) return 2;
    return 1;
}

AETHER_API u32 utf8_width(str8 s)
{
    u32 width  = 0;
    u64 offset = 0;

    /* detected zero-width-joiner after previous codepoint */
    b8  after_zwj = false;

    while (offset < s.size)
    {
        str8  rest = str8_skip(s, offset);
        Utf8Decode d    = utf8_decode(rest);

        u32 cp  = d.codepoint;
        u8  len = d.len ? d.len : 1;

        b8 is_modifier = d.len && cp >= 0x1F3FB && cp <= 0x1F3FF; /* skin-tone modifier */
        if      (!d.len)                   { width += 1; }        /* invalid byte: count as 1 col */
        else if (after_zwj || is_modifier) { }                    /* joined onto previous glyph */
        else                               { width += utf8_codepoint_width(cp); }

        after_zwj = d.len && cp == 0x200D;
        offset   += len;
    }
    return width;
}

/* ------------------------------------------------------------------------- */
/* --- C L I - A R G U M E N T S ------------------------------------------- */
/* ------------------------------------------------------------------------- */

/* split "--name=value" on the first "=" into out_key/out_inline_val, returning
   whether there's an actual inline value present. A truly empty "--name="
   (nothing at all after the "=") returns false, same as no "=" at all --
   callers that also want to treat a whitespace-only value as empty (e.g.
   "--name= ") trim it themselves afterward, same as before this was shared.
   Shared by args_has_option and args_parse's keyword branch, which otherwise
   duplicated this exact split-and-fallthrough step */
internal b8 args_split_inline_value_(str8 arg, str8* out_key, str8* out_inline_val)
{
    return str8_cut(arg, STR("="), out_key, out_inline_val) && out_inline_val->size > 0;
}

internal ArgSpec* args_find_option_(ArgSpec* spec, u64 count, str8 key)
{
    if (!spec) return NULL;

    for (u64 i = 0; i < count; ++i)
    {
        if (str8_eq(spec[i].name, key)) return &spec[i];
        if (str8_eq(spec[i].alias, key) && spec[i].alias.size) return &spec[i];
    }
    return NULL;
}

internal str8 args_default_metavar_(ArgKind kind)
{
    switch (kind)
    {
        case ArgKind_Str:  return STR("STRING"); 
        case ArgKind_U8:   return STR("U8");
        case ArgKind_U16:  return STR("U16");
        case ArgKind_U32:  return STR("U32");
        case ArgKind_U64:  return STR("U64");
        case ArgKind_I8:   return STR("I8");
        case ArgKind_I16:  return STR("I16");
        case ArgKind_I32:  return STR("I32");
        case ArgKind_I64:  return STR("I64");
        case ArgKind_F64:  return STR("FLOAT");
        default:           return STR("");
    }
}

internal str8 args_usage_label_(Arena* arena, str8 name)
{
    return str8_replace(arena, str8_to_upper(arena, name), STR(" "), STR("-"));
}

AETHER_API b8 args_has_flag(int argc, char** argv, str8 name, str8 alias)
{
    for (int i = 1; i < argc; ++i)
    {
        str8 arg = str8_from_c_str(argv[i]);
        if (str8_eq(arg, name)) return true;
        if (alias.size && str8_eq(arg, alias)) return true;
    }
    return false;
}

AETHER_API b8 args_has_option(int argc, char** argv, str8 name, str8 alias, str8* out_val)
{
    for (int i = 1; i < argc; ++i)
    {
        str8 arg = str8_from_c_str(argv[i]);

        str8 key, inline_val;
        b8 has_inline = args_split_inline_value_(arg, &key, &inline_val);
        b8 matched    = str8_eq(key, name) || ( alias.size && str8_eq(key, alias) );

        if (!matched) continue;

        str8 val = {0};
        if (has_inline)        val = inline_val;
        else if (i + 1 < argc) val = str8_from_c_str(argv[i+1]);

        /* an empty "--name=" falls through to the next token same as if there were
           no "=" at all -- a real shell already splits an unquoted "--name= value"
           into exactly these two argv elements, so this is the realistic typo case.
           whitespace-only still isn't usable, whichever path produced it. */
        if (str8_trim(val).size == 0) return false;

        if (out_val) *out_val = val; /* raw, not trimmed -- str8_to_* already rejects leading whitespace */
        return true;
    }
    return false; /* no match */
}

AETHER_API b8 args_parse(int argc, char** argv, ArgSpec* specs, u64 count, Arena* arena, str8* out_err)
{
    u64 next_pos = 0;
    if (out_err) *out_err = AETHER_LITERAL_(str8){0};
    for (u64 k = 0; k < count; ++k) specs[k].was_set = false;

    for (int i = 1; i < argc; ++i)
    {

        str8 arg = str8_from_c_str(argv[i]);
        str8 val = {0};
        ArgSpec* spec = NULL;

        if (arg.size == 0 || arg.data[0] != '-')
        { /* positional: match the Nth positional-marked ArgSpec entry, in table order */
            for (u64 k = 0, seen = 0; k < count; ++k)
            {
                if (!specs[k].positional) continue;
                if (seen == next_pos) { spec = &specs[k]; break; }
                ++seen;
            }

            if (!spec)
            {
                if (arena && out_err) *out_err = str8_push_fmt(arena, "unrecognized positional argument: " STR8_FMT, STR8_ARG(arg));
                return false;
            }

            val = arg; /* positional arguments are their own value */
            ++next_pos;
        } else { /* keyword: --name / --name=value, matched by name or alias */
            str8 key, inline_val;
            /* an empty "--name=" is treated the same as no "=" at all, falling through to
               the next argv element -- a real shell already splits an unquoted "--name= value"
               typo into exactly these two elements, so this is the realistic case, not an edge one */
            b8 has_inline = args_split_inline_value_(arg, &key, &inline_val);

            spec = args_find_option_(specs, count, key);
            if (!spec)
            {
                if (arena && out_err) *out_err = str8_push_fmt(arena, "unrecognized option: " STR8_FMT, STR8_ARG(key));
                return false;
            }

            if (spec->kind != ArgKind_Flag)
            {
                if (has_inline) val = inline_val;
                else if (i + 1 < argc) val = str8_from_c_str(argv[++i]);
                else { if (arena && out_err) *out_err = str8_push_fmt(arena, STR8_FMT " requires a value", STR8_ARG(spec->name)); return false; }
            }
            else if (has_inline)
            {
                if (arena && out_err) *out_err = str8_push_fmt(arena, STR8_FMT " is a flag and takes no value, passed " STR8_FMT, STR8_ARG(spec->name), STR8_ARG(inline_val));
                return false;
            }
        }

        switch (spec->kind)
        {
            case ArgKind_Flag: *(b8*)spec->out   = true; break;
            case ArgKind_Str:  *(str8*)spec->out = val;  break;
            case ArgKind_U8:
            {
                u8 v;
                if (!str8_to_u8(val, &v))
                {
                    if (arena && out_err) *out_err = str8_push_fmt(arena, STR8_FMT " value must be a valid u8 (i.e [0, %llu]), passed " STR8_FMT, STR8_ARG(spec->name), (unsigned long long)AETHER_U8_MAX_, STR8_ARG(val));
                    return false;
                }
                *(u8*)spec->out = v;
            } break;
            case ArgKind_U16:
            {
                u16 v;
                if (!str8_to_u16(val, &v))
                {
                    if (arena && out_err) *out_err = str8_push_fmt(arena, STR8_FMT " value must be a valid u16 (i.e [0, %llu]), passed " STR8_FMT, STR8_ARG(spec->name), (unsigned long long)AETHER_U16_MAX_, STR8_ARG(val));
                    return false;
                }
                *(u16*)spec->out = v;
            } break;
            case ArgKind_U32:
            {
                u32 v;
                if (!str8_to_u32(val, &v))
                {
                    if (arena && out_err) *out_err = str8_push_fmt(arena, STR8_FMT " value must be a valid u32 (i.e [0, %llu]), passed " STR8_FMT, STR8_ARG(spec->name), (unsigned long long)AETHER_U32_MAX_, STR8_ARG(val));
                    return false;
                }
                *(u32*)spec->out = v;
            } break;
            case ArgKind_U64:
            {
                u64 v;
                if (!str8_to_u64(val, &v))
                {
                    if (arena && out_err) *out_err = str8_push_fmt(arena, STR8_FMT " value must be a valid u64 (i.e [0, %llu]), passed " STR8_FMT, STR8_ARG(spec->name), (unsigned long long)AETHER_U64_MAX_, STR8_ARG(val));
                    return false;
                }
                *(u64*)spec->out = v;
            } break;
            case ArgKind_I8:
            {
                i8 v;
                if (!str8_to_i8(val, &v))
                {
                    if (arena && out_err) *out_err = str8_push_fmt(arena, STR8_FMT " value must be a valid i8 (i.e [%lld, %lld]), passed " STR8_FMT, STR8_ARG(spec->name), (long long)AETHER_I8_MIN_, (long long)AETHER_I8_MAX_, STR8_ARG(val));
                    return false;
                }
                *(i8*)spec->out = v;
            } break;
            case ArgKind_I16:
            {
                i16 v;
                if (!str8_to_i16(val, &v))
                {
                    if (arena && out_err) *out_err = str8_push_fmt(arena, STR8_FMT " value must be a valid i16 (i.e [%lld, %lld]), passed " STR8_FMT, STR8_ARG(spec->name), (long long)AETHER_I16_MIN_, (long long)AETHER_I16_MAX_, STR8_ARG(val));
                    return false;
                }
                *(i16*)spec->out = v;
            } break;
            case ArgKind_I32:
            {
                i32 v;
                if (!str8_to_i32(val, &v))
                {
                    if (arena && out_err) *out_err = str8_push_fmt(arena, STR8_FMT " value must be a valid i32 (i.e [%lld, %lld]), passed " STR8_FMT, STR8_ARG(spec->name), (long long)AETHER_I32_MIN_, (long long)AETHER_I32_MAX_, STR8_ARG(val));
                    return false;
                }
                *(i32*)spec->out = v;
            } break;
            case ArgKind_I64:
            {
                i64 v;
                if (!str8_to_i64(val, &v))
                {
                    if (arena && out_err) *out_err = str8_push_fmt(arena, STR8_FMT " value must be a valid i64 (i.e [%lld, %lld]), passed " STR8_FMT, STR8_ARG(spec->name), (long long)AETHER_I64_MIN_, (long long)AETHER_I64_MAX_, STR8_ARG(val));
                    return false;
                }
                *(i64*)spec->out = v;
            } break;
            case ArgKind_F64:
            {
                f64 v;
                if (!str8_to_f64(val, &v))
                {
                    if (arena && out_err) *out_err = str8_push_fmt(arena, STR8_FMT " value must be a valid float, passed " STR8_FMT, STR8_ARG(spec->name), STR8_ARG(val));
                    return false;
                }
                *(f64*)spec->out = v;
            } break;
            default:
            {
                if (arena && out_err) *out_err = str8_push_fmt(arena, "unknown option kind");
                return false;
            }
        }
        spec->was_set = true;
    }
    /* check that all required arguments were set */
    for (u64 k = 0; k < count; ++k)
    {
        if (specs[k].required && !specs[k].was_set)
        {
            if (arena && out_err) *out_err = str8_push_fmt(arena, "missing required argument: " STR8_FMT, STR8_ARG(specs[k].name));
            return false;
        }
    }
    return true;
}

AETHER_API b8 args_validate(ArgSpec* specs, u64 count, Arena* arena, str8* out_err)
{
    if (out_err) *out_err = AETHER_LITERAL_(str8){0};

    b8 seen_optional_positional = false;

    for (u64 i = 0; i < count; ++i)
    {
        ArgSpec* a = &specs[i];

        if (a->kind > ArgKind_F64)
        {
            if (arena && out_err) *out_err = str8_push_fmt(arena, STR8_FMT ": unknown argument ArgKind", STR8_ARG(a->name));
            return false;
        }

        if (!a->out)
        {
            if (arena && out_err) *out_err = str8_push_fmt(arena, STR8_FMT ": argument out pointer is NULL", STR8_ARG(a->name));
            return false;
        }

        if (a->positional && a->kind == ArgKind_Flag)
        {
            if (arena && out_err) *out_err = str8_push_fmt(arena, STR8_FMT ": a positional argument cannot be ArgKind_Flag -- args_parse's Flag case always sets the output true and discards the token", STR8_ARG(a->name));
            return false;
        }

        if (a->positional)
        {
            if (!a->required) seen_optional_positional = true;
            else if (seen_optional_positional)
            {
                if (arena && out_err) *out_err = str8_push_fmt(arena, STR8_FMT ": required positional argument follows an optional one", STR8_ARG(a->name));
                return false;
            }
        }

        for (u64 j = i + 1; j < count; ++j)
        {
            ArgSpec* b = &specs[j];

            if (str8_eq(a->name, b->name))
            {
                if (arena && out_err) *out_err = str8_push_fmt(arena, "duplicate argument name: " STR8_FMT, STR8_ARG(a->name));
                return false;
            }
            if (a->alias.size && str8_eq(a->alias, b->alias))
            {
                if (arena && out_err) *out_err = str8_push_fmt(arena, "duplicate argument alias: " STR8_FMT, STR8_ARG(a->alias));
                return false;
            }
            if (a->alias.size && str8_eq(a->alias, b->name))
            {
                if (arena && out_err) *out_err = str8_push_fmt(arena, STR8_FMT ": argument alias collides with another entry's name", STR8_ARG(a->alias));
                return false;
            }
            if (b->alias.size && str8_eq(a->name, b->alias))
            {
                if (arena && out_err) *out_err = str8_push_fmt(arena, STR8_FMT ": argument name collides with another entry's alias", STR8_ARG(a->name));
                return false;
            }
        }
    }
    return true;
}

AETHER_API str8 args_help_text(Arena* arena, str8 prog_name, ArgSpec* specs, u64 count)
{
    Str8List usage = {0};
    str8_list_push(arena, &usage, prog_name);

    for (u64 i = 0; i < count; ++i)
    {
        const ArgSpec* s = &specs[i];
        if (s->positional)
        {
            str8 label = args_usage_label_(arena, s->name);
            if (s->required) str8_list_push_fmt(arena, &usage, "<"  STR8_FMT ">",  STR8_ARG(label));
            else             str8_list_push_fmt(arena, &usage, "[<" STR8_FMT ">]", STR8_ARG(label));
        }
        else if (s->kind == ArgKind_Flag)
        {
            /* required is meaningless for Flag -- always optional in the synopsis */
            str8_list_push_fmt(arena, &usage, "[" STR8_FMT "]", STR8_ARG(s->name));
        }
        else
        {
            str8 metavar = s->metavar.size ? s->metavar : args_default_metavar_(s->kind);
            if (s->required) str8_list_push_fmt(arena, &usage,    STR8_FMT "=<" STR8_FMT ">",  STR8_ARG(s->name), STR8_ARG(metavar));
            else             str8_list_push_fmt(arena, &usage,"[" STR8_FMT "=<" STR8_FMT ">]", STR8_ARG(s->name), STR8_ARG(metavar));
        }
    }

    Str8List lines = {0};
    str8_list_push(arena, &lines, STR("USAGE"));
    str8_list_push(arena, &lines, STR("-----"));
    str8_list_push_fmt(arena, &lines, " " STR8_FMT, STR8_ARG(str8_join(arena, &usage, STR(" "))));

    str8_list_push(arena, &lines, STR(""));
    str8_list_push(arena, &lines, STR("POSITIONAL ARGUMENTS"));
    str8_list_push(arena, &lines, STR("--------------------"));
    for (u64 i = 0; i < count; ++i)
    {
        const ArgSpec* s = &specs[i];
        if (!s->positional) continue;
        str8_list_push_fmt( arena, &lines,
                           " " STR8_FMT "\t" STR8_FMT "%s",
                           STR8_ARG(s->name), STR8_ARG(s->help), s->required ? " (required)" : "");
    }
    
    str8_list_push(arena, &lines, STR(""));
    str8_list_push(arena, &lines, STR("FLAGS"));
    str8_list_push(arena, &lines, STR("-----")); 
    for (u64 i = 0; i < count; ++i)
    {
        const ArgSpec* s = &specs[i];
        if (s->positional || s->kind != ArgKind_Flag) continue;
        if (s->alias.size > 0)
            str8_list_push_fmt(arena, &lines, " " STR8_FMT ", " STR8_FMT "\t\t" STR8_FMT, STR8_ARG(s->alias), STR8_ARG(s->name), STR8_ARG(s->help));
        else
            str8_list_push_fmt(arena, &lines, "     " STR8_FMT "\t\t" STR8_FMT, STR8_ARG(s->name), STR8_ARG(s->help));
    }

    str8_list_push(arena, &lines, STR(""));
    str8_list_push(arena, &lines, STR("OPTIONS"));
    str8_list_push(arena, &lines, STR("-------")); 
    for (u64 i = 0; i < count; ++i)
    {
        const ArgSpec* s = &specs[i];
        if (s->positional || s->kind == ArgKind_Flag) continue;
        str8 metavar = s->metavar.size ? s->metavar : args_default_metavar_(s->kind);
        str8 req     = s->required ? STR(" (required)") : STR("");

        if (s->alias.size) str8_list_push_fmt(arena, &lines, " " STR8_FMT ", " STR8_FMT " <" STR8_FMT ">\t" STR8_FMT STR8_FMT, 
                                              STR8_ARG(s->alias), STR8_ARG(s->name), STR8_ARG(metavar), STR8_ARG(s->help), STR8_ARG(req));
        else               str8_list_push_fmt(arena, &lines, "     " STR8_FMT " <" STR8_FMT ">\t" STR8_FMT STR8_FMT, 
                                              STR8_ARG(s->name), STR8_ARG(metavar), STR8_ARG(s->help), STR8_ARG(req));
    }

    return str8_join(arena, &lines, STR("\n"));
}

/* ------------------------------------------------------------------------- */
/* --- F I L E - I / O ----------------------------------------------------- */
/* ------------------------------------------------------------------------- */

AETHER_API bytes  file_read(Arena* arena, const char* path)
{
    bytes result = {0};
    void* h = os_file_open_for_read(path);
    if (!h) return result;

    u64 size = 0;
    if (!os_file_size(h, &size)) { os_file_close(h); return result; } /* recoverable: missing/inaccessible file */

    u64 mark = arena->pos;

    u8* data = arena_push_array_nozero(arena, u8, size);
    if (!data)
    {
        os_file_close(h);
        arena_pop_to(arena, mark);
        return result;
    }

    b8 ok = os_file_read(h, data, size);
    os_file_close(h);

    if (!ok) {
        arena_pop_to(arena, mark);
        return result;
    }

    result.data = data;
    result.size = size;
    return result;
}

AETHER_API u64 file_write(const char* path, const void* src, u64 len)
{
    void* h = os_file_open_for_write(path);
    if (!h) return 0;

    b8 ok = os_file_write(h, src, len);
    os_file_close(h);

    return ok ? len : 0;
}

AETHER_API view file_map(const char* path)
{
    view v = {0};
    void* h = os_file_open_for_read(path);
    if (!h) { return v; }

    u64 size = 0;
    if (!os_file_size(h, &size)) { os_file_close(h); return v; } /* recoverable: missing/inaccessible file */
    if (size == 0) { os_file_close(h); return v; }

    u8* data = (u8*)os_file_map(h, size);
    os_file_close(h);

    if (!data) { return v; }

    v.data = data;
    v.size = size;
    return v;
}

AETHER_API void file_unmap(view map)
{
    os_file_unmap(map.data, map.size);
}

internal b8 file_stream_live_(FileStream* fs)
{
    return fs && fs->handle && !fs->err;
}

/* before each write, checks for a healthy stream or previous error and skips
 * subsequent writes if either are caught. */
internal b8 file_stream_guard_write_(FileStream* fs)
{
    if (!fs) return false;
    if (!fs->handle || fs->err) { fs->err = true; return false; }
    return true;
}

/* Make room for len bytes, flushing first if they don't fit.
 * Callers ensure a live, buffered stream and len <= cap */
internal u8* file_stream_reserve_(FileStream* fs, u64 len)
{
    AETHER_ASSERT_(file_stream_live_(fs) && fs->buf && len <= fs->cap);
    if (len > fs->cap - fs->len && !file_stream_flush(fs)) return NULL;
    return fs->buf + fs->len;
}

AETHER_API FileStream file_stream_open(const char* path, u8* buf, u64 buf_cap)
{
    /* passing NULL buf with a non-zero cap is likely a bug */
    AETHER_ASSERT_(buf != NULL || buf_cap == 0);

    FileStream fs = {0};
    fs.err = true;

    if (!path) return fs;
    fs.handle = os_file_open_for_write(path);
    if (!fs.handle) return fs;

    if (buf && buf_cap) { fs.buf = buf; fs.cap = buf_cap; } /* direct mode otherwise */
    fs.err = false;

    return fs;
}

AETHER_API b8 file_stream_close(FileStream* fs)
{
    if (!fs) return false;
    file_stream_flush(fs); /* a failure sets err; does nothing on dead stream */
    if (fs->handle) os_file_close(fs->handle);
    fs->handle = NULL;
    fs->buf    = NULL;
    fs->len    = 0;
    fs->cap    = 0;

    return !fs->err;
}

AETHER_API b8 file_stream_ok(FileStream* fs)
{
    if (!fs) return false;
    return !fs->err;
}

AETHER_API b8 file_stream_valid(FileStream* fs)
{
    if (!fs) return false;
    return fs->handle != NULL;
}

AETHER_API b8 file_stream_flush(FileStream* fs)
{
    if (!file_stream_live_(fs)) return false;
    if (fs->len == 0) return true;

    /* if write fails, set the error flag, but don't reset it if already set */
    if (!os_file_write(fs->handle, fs->buf, fs->len)) { fs->err = true; return false;}

    fs->len = 0;
    return true;
}

AETHER_API b8 file_stream_write(FileStream* fs, const void* src, u64 len)
{
    if (!file_stream_guard_write_(fs)) return false;
    if (len == 0) return true;
    if (!src) { fs->err = true; return false; }

    if (len >= fs->cap) /* direct mode, or too big for the buffer */
    {
        if (!file_stream_flush(fs)) return false; /* queued bytes written first to keep order */
        if (!os_file_write(fs->handle, src, len)) { fs->err = true; return false; }
        return true;
    }

    u8* dst = file_stream_reserve_(fs, len);
    if (!dst) return false;
    memcpy(dst, src, len);
    fs->len += len;
    return true;
}

/* Direct mode has no buffer to format into, so it formats into a scratch
 * array on this function's stack. Kept out of line so buffered calls never
 * reserve that spacel compilers may otherwise inline it into the caller. */
internal AETHER_NOINLINE AETHER_PRINTF(3, 0)
u64 file_stream_write_fmtv_direct_(FileStream* fs, u64 cap, AETHER_FMT_STR const char* fmt, va_list args)
{
    u8 scratch[AETHER_FILE_STREAM_FMT_SCRATCH_SIZE];
    bytes dst;
    dst.data = scratch;
    dst.size = (cap < sizeof(scratch)) ? cap : sizeof(scratch);
    str8 s = str8_fmtv_(dst, fmt, args);
    return file_stream_write(fs, s.data, s.size) ? s.size : 0;
}

internal AETHER_PRINTF(3, 0)
u64 file_stream_write_fmtv_buffered_(FileStream* fs, u64 cap, AETHER_FMT_STR const char* fmt, va_list args)
{
    if (cap > fs->cap) cap = fs->cap; /* a record can never be larger than the file stream's buffer */
    u8* p = file_stream_reserve_(fs, cap);
    if (!p) return 0;

    bytes dst;
    dst.data = p;
    dst.size = cap;
    str8 s   = str8_fmtv_(dst, fmt, args);
    fs->len += s.size;
    return s.size;
}

AETHER_API u64 file_stream_write_fmt(FileStream* fs, u64 cap, AETHER_FMT_STR const char* fmt, ...)
{
    if (!file_stream_guard_write_(fs)) return 0;
    if (!fmt) { fs->err = true; return 0; }

    va_list args;
    va_start(args, fmt);
    u64 n = (fs->cap == 0) ? file_stream_write_fmtv_direct_(fs, cap, fmt, args)
                           : file_stream_write_fmtv_buffered_(fs, cap, fmt, args);
    va_end(args);
    return n;
}

/* ------------------------------------------------------------------------- */
/* --- T I M E R S --------------------------------------------------------- */
/* ------------------------------------------------------------------------- */

AETHER_API u64 time_mark(void)
{
    return os_time_now();
}

AETHER_API f64 time_elapsed_sec(u64 start, u64 end)
{
    return (f64)(end - start) / (f64)os_time_frequency();
}

AETHER_API HighResTimer high_res_timer_alloc(f64 hz)
{
    AETHER_ASSERT_(hz > 0);

    HighResTimer t = {0};
    void* os_timer = os_timer_create();
    if (!os_timer) { FATAL("Failed to create platform timer"); return t; }

    u64 default_spin = os_time_frequency() / 1000;

    t.os_timer      = os_timer;
    t.period_ticks  = (u64)((f64)os_time_frequency() / hz + 0.5);
    /* an hz high enough relative to os_time_frequency() rounds period_ticks to 0;
       the next wait() divides by it unconditionally -- fail loudly here instead */
    if (t.period_ticks == 0) { FATAL("high_res_timer_alloc: hz too high for this timer's tick resolution"); return t; }
    t.spin_margin   = AETHER_MIN_(default_spin, t.period_ticks / 2);

    return t;
}

AETHER_API void high_res_timer_set_rate(HighResTimer* t, f64 hz)
{
    AETHER_ASSERT_(hz > 0);
    if (!t || !t->os_timer) return;

    u64 freq = os_time_frequency();
    u64 period_ticks = (u64)((f64)freq / hz + 0.5);
    if (period_ticks == 0) { FATAL("high_res_timer_set_rate: hz too high for this timer's tick resolution"); return; }
    t->period_ticks = period_ticks;
}

AETHER_API u64 high_res_timer_arm(HighResTimer* t)
{
    if (!t || !t->os_timer) return 0;
    u64 mark = os_time_now();
    t->next_deadline = mark;
    t->overrun       = 0;
    t->armed         = 1;
    t->wake_time     = mark;
    t->lateness      = 0;

    return mark;
}

AETHER_API HighResTimer high_res_timer_create(f64 hz)
{
    HighResTimer t = high_res_timer_alloc(hz);
    high_res_timer_arm(&t);
    return t;
}

AETHER_API u64 high_res_timer_wait(HighResTimer* t)
{
    if (!t || !t->armed) return 0;

    u64 now = os_time_now();
    t->next_deadline += t->period_ticks;
    u64 target = t->next_deadline;

    if (t->next_deadline <= now)
    {
        u64 misses = 1 + (now - t->next_deadline) / t->period_ticks;
        t->overrun += misses;
        t->next_deadline = now;
        t->wake_time = now;
        t->lateness = now - target;
        return misses;
    }

    if (t->next_deadline > now + t->spin_margin)
        os_timer_sleep(t->os_timer, t->next_deadline - now - t->spin_margin);

    u64 wake;
    while ((wake = os_time_now()) < t->next_deadline)
        os_cpu_relax();

    t->wake_time = wake;
    t->lateness  = wake - target;

    return 0;
}

AETHER_API void high_res_timer_release(HighResTimer* t)
{
    if (!t || !t->os_timer) return;
    os_timer_release(t->os_timer);
    t->os_timer      = NULL;
    t->period_ticks  = 0;
    t->next_deadline = 0;
    t->overrun       = 0;
    t->wake_time     = 0;
    t->lateness      = 0;
    t->armed         = 0;
    return;
}

internal b8 is_leap_year_(u32 year) { return (year % 4 == 0 && year % 100 != 0) || (year % 400 == 0); }

internal u8 days_in_month_(u32 year, u32 month)
{
    persist const u8 days[] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (month == 2 && is_leap_year_(year)) return 29;
    AETHER_ASSERT_(month >= 1 && month <= 12);
    return days[month-1];
}

/* Hinnant Algorithm */
internal i64 days_from_civil_(i32 y, u32 m, u32 d)
{
    y -= (m <= 2);
    i64 era = (y >= 0 ? y : y - 399) / 400;
    u32 yoe = (u32)(y - era * 400);
    u32 doy = (153*(m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    u32 doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era*146097 + (i64)doe - 719468; /* days since epoch (1970-01-01) */
}

internal void civil_from_days_(i64 days, i32* y, u32* m, u32* d)
{
    days += 719468;
    i64 era = (days >= 0 ? days: days - 146096) / 146097;
    u32 doe = (u32)(days - era * 146097);
    u32 yoe = (doe - doe / 1460 + doe / 36524 - doe/146096) / 365;
    i32 y_  = (i32)yoe + (i32)(era * 400);
    u32 doy = doe - (365*yoe + yoe/4 - yoe/100);
    u32 mp  = (5*doy + 2) /153;
    *d = doy - (153*mp+2)/5 + 1;
    *m = mp + (mp < 10 ? 3: 3 - 12);
    *y = y_ + (*m <= 2);
}

AETHER_API u64 wall_clock_ns(void)
{
    return os_wall_clock_ns();
}

AETHER_API datetime datetime_now(void)
{
    return datetime_from_ns_since_epoch(wall_clock_ns());
}

AETHER_API datetime datetime_from_ns_since_epoch(u64 ns)
{
    u64 secs = ns / 1000000000ull;
    u64 days = secs / 86400ull;
    u64 tod  = secs % 86400ull;

    i32 y; u32 m, d;
    civil_from_days_((i64)days, &y, &m, &d);

    datetime dt;
    dt.year   = (u16)y;
    dt.month  = (u8)m;
    dt.day    = (u8)d;
    dt.hour   = (u8)(tod / 3600);
    dt.minute = (u8)((tod % 3600) / 60);
    dt.second = (u8)(tod % 60);
    dt.ns     = ns % 1000000000ull;

    return dt;
}

AETHER_API b8 datetime_to_ns_since_epoch(datetime dt, u64* out)
{
    if (!out) return false;

    if (dt.month  < 1 || dt.month > 12) return false;
    if (dt.day    < 1 || dt.day > days_in_month_(dt.year, dt.month)) return false;
    if (dt.hour   > 23) return false;
    if (dt.minute > 59) return false;
    if (dt.second > 59) return false;
    if (dt.ns     > 999999999ull) return false;

    i64 days = days_from_civil_(dt.year, dt.month, dt.day);
    if (days < 0) return false; /* pre-1970 -- not representable as unsigned ns-since-epoch */

    u64 secs = (u64)days * 86400ull + dt.hour*3600ull + dt.minute*60ull + dt.second;
    if (secs > (U64_MAX - dt.ns) / 1000000000ull) return false; /* would overflow, e.g. year ~2554+ */

    *out = secs * 1000000000ull + dt.ns;
    return true;
}

/*---------------------------------------------------------------------------*/
/* --- T H R E A D S ------------------------------------------------------- */
/*---------------------------------------------------------------------------*/

AETHER_API Thread thread_create(thread_fn fn, void* user)
{
    Thread t = {0};
    if (!fn) return t;
    t.handle = os_thread_create(fn, user);
    return t;
}

AETHER_API b8 thread_join(Thread* t, int* out_code)
{
    if (!t || !t->handle) return false;
    int code = os_thread_join(t->handle);
    t->handle = NULL;
    if (out_code) *out_code = code;
    return true;
}

AETHER_API b8 thread_set_priority(Thread* t, ThreadPriority p)
{
    if (!t || !t->handle) return false;
    return os_thread_set_priority(t->handle, p);
}

AETHER_API b8 thread_set_affinity(Thread* t, u32 core_index)
{
    if (!t || !t->handle) return false;
    return os_thread_set_affinity(t->handle, core_index);
}

AETHER_API void thread_yield(void)
{
   os_thread_yield();
}

AETHER_API void thread_sleep_ms(u32 ms)
{
    os_thread_sleep_ms(ms);
}

AETHER_API b8 process_set_priority_class(ProcessPriorityClass c)
{
    return os_process_set_priority_class(c);
}

/*---------------------------------------------------------------------------*/
/* --- C O N S O L E - S I G N A L - H A N D L I N G ----------------------- */
/*---------------------------------------------------------------------------*/

AETHER_API b8 console_signal_install(console_signal_fn fn, void* user)
{
    if (!fn) return false;
    if (console_signal_installed_) return false; /* single active handler only */

    console_signal_fn_   = fn;
    console_signal_user_ = user;
    atomic_store_rel_u64(&console_signal_ready_, 1);

    if (!os_console_signal_install())
    {
        atomic_store_rel_u64(&console_signal_ready_, 0);
        console_signal_fn_   = NULL;
        console_signal_user_ = NULL;
        return false;
    }

    console_signal_installed_ = true;
    return true;
}

AETHER_API void console_signal_uninstall(void)
{
    if (!console_signal_installed_) return;
    os_console_signal_uninstall();
    atomic_store_rel_u64(&console_signal_ready_, 0);
    console_signal_installed_ = false;
    console_signal_fn_        = NULL;
    console_signal_user_      = NULL;
}

#if AETHER_LANG_CPP
}
#endif // AETHER_LANG_CPP

#endif // AETHER_IMPLEMENTATION
/*---------------------------------------------------------------------------*/

/*---------------------------------------------------------------------------*\
   LICENSE
   -------

   Copyright 2026 C. Sooriyakumaran

   Permission is hereby granted, free of charge, to any person obtaining a copy
   of this software and associated documentation files (the “Software”), to deal
   in the Software without restriction, including without limitation the rights
   to use, copy, modify, merge, publish, distribute, sublicense, and/or sell co-
   pies of the Software, and to permit persons to whom the Software is furnished
   to do so, subject to the following conditions:

   The above copyright notice and this permission notice shall be included in
   all copies or substantial portions of the Software.

   THE SOFTWARE IS PROVIDED “AS IS”, WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
   IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FIT-
   NESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUT-
   HORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY,
   WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR
   IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.

\*---------------------------------------------------------------------------*/
