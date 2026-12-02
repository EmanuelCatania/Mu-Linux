#pragma once

// fopen y getenv portables, sin los avisos de MSVC (C4996) ni sus versiones
// _s, que no existen en Linux.
//
// - OpenFile: en Windows usa _fsopen con _SH_DENYNO, que comparte el archivo
//   igual que fopen.  fopen_s lo abriría sin compartir, y por ejemplo no se
//   podría leer un log mientras el juego lo escribe.
// - GetEnv: devuelve una copia del valor (vacía si la variable no está);
//   en Windows con _dupenv_s.

#include <cstdio>
#include <cstdlib>
#include <string>
#ifdef _MSC_VER
#include <share.h>
#endif

namespace Platform {

inline std::FILE* OpenFile(const char* path, const char* mode)
{
#ifdef _MSC_VER
    return _fsopen(path, mode, _SH_DENYNO);
#else
    return std::fopen(path, mode);
#endif
}

inline std::string GetEnv(const char* name)
{
#ifdef _MSC_VER
    char* value = nullptr;
    std::size_t size = 0;
    if (_dupenv_s(&value, &size, name) != 0 || !value) return std::string();
    std::string copy(value);
    std::free(value);
    return copy;
#else
    const char* value = std::getenv(name);
    return value ? std::string(value) : std::string();
#endif
}

} // namespace Platform
