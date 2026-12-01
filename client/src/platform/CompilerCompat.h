#pragma once

// El cliente es sólo de 64 bits (x86-64 y arm64), donde hay una sola
// convención de llamada por plataforma: __cdecl, __stdcall, __fastcall y
// __thiscall no significan nada.  MSVC las ignora; para GCC/Clang quedan
// vacías (como atributos, GCC avisaría en cada una de las miles de
// declaraciones heredadas del binario de 32 bits).
#if defined(__GNUC__) && !defined(_MSC_VER)

#ifndef __forceinline
#define __forceinline inline __attribute__((always_inline))
#endif
#ifndef __cdecl
#define __cdecl
#endif
#ifndef __stdcall
#define __stdcall
#endif
#ifndef __fastcall
#define __fastcall
#endif
#ifndef __thiscall
#define __thiscall
#endif
#endif
