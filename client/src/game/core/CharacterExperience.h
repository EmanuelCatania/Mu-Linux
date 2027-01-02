#pragma once
// CharacterExperience.h - experiencia del personaje local en 64 bits.
//
// El protocolo 20 manda Experience/NextExperience como QWORD. El layout legado
// de CharacterAttribute sigue con DWORD en +0x10 (actual) y +0x34 (proximo):
// mantenemos el low DWORD espejado en esos offsets para codigo antiguo y
// guardamos el valor completo aqui. Todo consumidor nuevo (HUD, panel C, recv)
// usa estos accesores en vez de leer los DWORDs directo.

#include <cstdint>
#include <cstring>

extern void* CharacterAttribute;

namespace CharacterExperience {

constexpr int kLegacyCurrentOffset = 0x10;
constexpr int kLegacyNextOffset = 0x34;

inline std::uint64_t& CurrentSlot()
{
    static std::uint64_t value = 0;
    return value;
}

inline std::uint64_t& NextSlot()
{
    static std::uint64_t value = 0;
    return value;
}

inline std::uint64_t LoadU64(const void* p)
{
    std::uint64_t value = 0;
    std::memcpy(&value, p, sizeof(value));
    return value;
}

inline void SyncLegacy()
{
    unsigned char* ca = static_cast<unsigned char*>(CharacterAttribute);
    if (!ca) return;
    const std::uint32_t current = static_cast<std::uint32_t>(CurrentSlot());
    const std::uint32_t next = static_cast<std::uint32_t>(NextSlot());
    std::memcpy(ca + kLegacyCurrentOffset, &current, sizeof(current));
    std::memcpy(ca + kLegacyNextOffset, &next, sizeof(next));
}

inline void Set(std::uint64_t current, std::uint64_t next)
{
    CurrentSlot() = current;
    NextSlot() = next;
    SyncLegacy();
}

inline void SetCurrent(std::uint64_t current)
{
    CurrentSlot() = current;
    SyncLegacy();
}

inline void AddCurrent(std::uint64_t delta)
{
    CurrentSlot() += delta;
    SyncLegacy();
}

inline std::uint64_t Current()
{
    return CurrentSlot();
}

inline std::uint64_t Next()
{
    return NextSlot();
}

inline void Reset()
{
    Set(0, 0);
}

} // namespace CharacterExperience
