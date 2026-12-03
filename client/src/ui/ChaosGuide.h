#pragma once
#include "net/Protocol/GameServerProtocol.h"

// Guía de recetas de un NPC de mezclas (Data/ChaosMix/Npcs.toml): el botón
// "Recetas" del panel del chaos box abre, a su izquierda, la lista de lo que
// se puede mezclar ahí, con los ítems en 3D como la ventana de quest.  La
// lista la manda el server (C2:F3:DC) junto con el selector del NPC (F3:E5);
// sin el paquete (el Chaos Goblin, o un server anterior) no hay botón.
namespace ChaosGuide {

// C2:F3:DC.
void Receive(const BYTE* msg, int size);

// Llegó un F3:E5 nuevo: la lista anterior era de otro NPC.
void Clear();

bool Available();   // hay recetas para el NPC del chaos box abierto
bool IsOpen();
void Close();

// Dentro de RenderChaosMix: el botón y, si está abierta, el panel (2D).
void RenderButton(int chaosX, int chaosY);
void Render();

// En el pase de ítems 3D (Render_HotbarItems3D_), como los de la quest.
void Render3D();

// Antes de los hit-tests de los paneles: el botón, el panel y su paginación.
void UpdateMouse();

}  // namespace ChaosGuide
