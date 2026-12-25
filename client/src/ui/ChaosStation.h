#pragma once
#include "net/Protocol/GameServerProtocol.h"
#include <string>

// NPC de mezclas del server (Data/ChaosMix/Npcs.toml).  El server manda su
// título y su menú (C2:F3:E5) justo antes del 0x30 que abre el chaos box; con
// eso el selector local (ErrorMessage 143) muestra el del NPC en lugar del del
// Chaos Goblin, y el panel usa su título.  Sin el paquete (el Chaos Goblin, o
// un server anterior) todo queda como en el 0.97k.
namespace ChaosStation {

struct MenuItem {
    bool Enabled = true;
    std::string Name;
    std::string Help[Proto::CHAOS_STATION_MENU_HELP];
    int Lines = 0;
};

void Receive(const BYTE* msg, int size);

// El 0x30 abrió el chaos box: queda activo si el F3:E5 llegó antes.
void OnChaosOpened();

// Para el chaos box del Chaos Goblin, o al desconectar.
void Reset();

bool Active();
int Npc();                  // índice del NPC de la estación abierta, o -1
const char* Title();
int MenuCount();
const MenuItem* Menu(int index);

// La opción del selector que eligió el jugador (0 o 1).
void Select(int index);
int Selected();

// Con un NPC de mezclas sólo valen sus recetas, que reconoce el server: una
// receta del 0.97k que el cliente reconozca en la grilla no se muestra.
int EffectiveMixType(int localType, bool serverRecipe);

}  // namespace ChaosStation
