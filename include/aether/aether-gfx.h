/*---------------------------------------------------------------------------*\
  AETHER-GFX

  Minimal Graphical library built on top of the core aether.h library

  Author      : C. Sooriyakumaran
  Created     : 2026-10-23
  License     : MIT

  https://github.com/csooriyakumaran/aether

  DESCRIPTIONS
  ------------

  Window creation/management, render primitives, 

  do this:
      #define AETHER_IMPLEMENTATION
  before you include this file in *one* C or C++ file to create the
  implementation

  //i.e., 
  #include ...
  #include ...

  #define AETHER_IMPLEMENTATION
  #include "aether/aether.h"     // Optional: included directly by aether-gfx.h
  #include "aether/aether-gfx.h"

  LINKAGE DEFINES
  --------------

  Inherits directly from aether.h, i.e.:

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
#ifndef AETHER_GFX_H_
#define AETHER_GFX_H_

#ifndef AETHER_H_
#include "aether/aether.h"
#endif

#if AETHER_LANG_CPP
extern "C"
{
#endif // AETHER_LANG_CPP

typedef struct GfxWin GfxWin;

AETHER_API b8   gfx_create_win(Arena* arena, GfxWin* win, str8 title, u32 width, u32 height);
AETHER_API void gfx_destroy_win(GfxWin* win);

#if AETHER_LANG_CPP
}
#endif // AETHER_LANG_CPP

#endif // AETHER_GFX_H_

/*---------------------------------------------------------------------------*/


#if defined(AETHER_IMPLEMENTATION) && !defined(AETHER_GFX_IMPLEMENTATION_DONE)
#define AETHER_GFX_IMPLEMENTATION_DONE

#if AETHER_LANG_CPP
extern "C"
{
#endif // AETHER_LANG_CPP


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
