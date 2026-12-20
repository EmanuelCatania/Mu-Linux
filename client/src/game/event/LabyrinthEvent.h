#pragma once
// LabyrinthEvent.h — Laberinto del Minotauro (0.97.57, evento propio).
//
// El server manda el estado con el 0x0B, evento 4, una vez por segundo
// mientras el jugador está en el laberinto:
//
//     [C1][07][0B][state][event = 4][segundos que quedan:2]
//
// Mientras llega, el cliente esconde el minimapa y la lista de mapas (M) y
// muestra el reloj del evento (el mismo cartel que Blood Castle). Si deja de
// llegar (se salió del mapa o terminó), se apaga solo a los 3 segundos.

#include <cstdint>

namespace LabyrinthEvent {

void OnState(int state, int seconds);

bool Active();

} // namespace LabyrinthEvent
