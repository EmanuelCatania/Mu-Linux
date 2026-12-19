#include "stdafx.h"
#include "game/event/LabyrinthEvent.h"
#include "game/core/MapManager.h"
#include "platform/ITimer.h"


namespace LabyrinthEvent {
namespace {

constexpr DWORD kTimeout = 3000;

bool  g_Active = false;
int   g_Map = -1;
DWORD g_LastTick = 0;

} // namespace

void OnState(int state, int seconds)
{
    if (state == 0) {
        if (g_Active) clearMatchInfo();
        g_Active = false;
        return;
    }
    g_Active = true;
    g_Map = gMapManager.GetCurrentMap();
    g_LastTick = Platform::GetTimer().Ticks();
    // Tipo 1 con el contador de monstruos en 0xFFFF: el cartel muestra sólo
    // "Tiempo" y el reloj (Render_MapLoadText).
    SetMatchInfo(1, 0, seconds, 0xFFFF, 0);
}

bool Active()
{
    if (!g_Active) return false;
    if (gMapManager.GetCurrentMap() != g_Map ||
        Platform::GetTimer().Ticks() - g_LastTick > kTimeout) {
        g_Active = false;
        clearMatchInfo();
        return false;
    }
    return true;
}

} // namespace LabyrinthEvent
