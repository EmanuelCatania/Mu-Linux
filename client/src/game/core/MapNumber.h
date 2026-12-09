#pragma once

#include "app/config/MuVersion.h"

// Números de mapa del 0.97k (el `World` del binario, hoy
// gMapManager.GetCurrentMap()). Coinciden con los del server.
enum eMapNumber
{
    MAP_LORENCIA      = 0,
    MAP_DUNGEON       = 1,
    MAP_DEVIAS        = 2,
    MAP_NORIA         = 3,
    MAP_LOST_TOWER    = 4,
    MAP_EXILE         = 5,
    MAP_ARENA         = 6,
    MAP_ATLANS        = 7,
    MAP_TARKAN        = 8,
    MAP_DEVIL_SQUARE1 = 9,
    MAP_ICARUS        = 10,
    MAP_BLOOD_CASTLE1 = 11,
    MAP_BLOOD_CASTLE2 = 12,
    MAP_BLOOD_CASTLE3 = 13,
    MAP_BLOOD_CASTLE4 = 14,
    MAP_BLOOD_CASTLE5 = 15,
    MAP_BLOOD_CASTLE6 = 16,
    // 0.98: Chaos Castle 1..6 (5.2 WD_18CHAOS_CASTLE..WD_18CHAOS_CASTLE_END).
    MAP_CHAOS_CASTLE1 = 18,
    MAP_CHAOS_CASTLE6 = 23,
};

// Los seis niveles de Blood Castle comparten World12 y Object12.
inline bool IsBloodCastleMap(int map)
{
    return map >= MAP_BLOOD_CASTLE1 && map <= MAP_BLOOD_CASTLE6;
}

// Los seis niveles de Chaos Castle comparten World19 y Object19.  En la 0.97 el
// evento no existe: siempre false, así los caminos que lo consultan no cambian.
inline bool IsChaosCastleMap(int map)
{
#if MU_VERSION >= MU_VERSION_098
    return map >= MAP_CHAOS_CASTLE1 && map <= MAP_CHAOS_CASTLE6;
#else
    (void)map;
    return false;
#endif
}
