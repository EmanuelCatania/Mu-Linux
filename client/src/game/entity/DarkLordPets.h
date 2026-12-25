#pragma once
// Mascotas del Dark Lord (0.99, Webzen 0.99.15): el Dark Horse (13,4, slot del
// helper) y el Dark Raven (13,5, mano izquierda).  El 0.97.11 no las tiene, así
// que no hay port de IDA: el comportamiento sale del cliente de MU 5.2
// (GOBoid.cpp, CSPetSystem.cpp, GIPetManager.cpp) y los modelos del cliente
// coreano 0.99B+.
//
// El caballo es un "bug" del pool de monturas (así se interpola igual que su
// jinete); el cuervo vive en un pool propio de este módulo.  Los dos se crean
// solos a partir del equipo de cada personaje (Helper.Type 820, Weapon[1].Type
// 821): no hace falta tocar cada camino por el que llega el equipo.

#include "app/config/MuVersion.h"

#if MU_VERSION >= MU_VERSION_099

struct ITEM;
using BYTE = unsigned char;

namespace DarkLordPets {

constexpr int ITEM_DARK_HORSE = 13 * 32 + 4;      // 420
constexpr int ITEM_DARK_RAVEN = 13 * 32 + 5;      // 421
constexpr int MODEL_DARK_HORSE_ITEM = 820;        // MODEL_HELPER + 4: el cuerno
constexpr int MODEL_DARK_RAVEN_ITEM = 821;        // MODEL_HELPER + 5: la garra
constexpr int MODEL_DARK_HORSE = 983;             // skill/models.toml: DarkHorse.bmd
constexpr int MODEL_DARK_SPIRIT = 984;            // skill/models.toml: darkspirit.bmd

// Sonidos (Content/audio/sound/sounds.toml).
constexpr int SOUND_HORSE_STEP = 440;             // pHorseStep1..3.wav
constexpr int SOUND_RAVEN_MISSILE = 443;          // DSpirit_Missile.wav
constexpr int SOUND_RAVEN_RUSH = 444;             // DSpirit_Rush.wav
constexpr int SOUND_RAVEN_SHOUT = 445;            // DSpirit_Shout.wav

// Modos del cuervo (C1:A7), como en el server (DarkLordPet.h).
enum Command { CmdDefault = 0, CmdRandom, CmdOwner, CmdTarget, CmdCount };

inline bool IsPetItem(int type) { return type == ITEM_DARK_HORSE || type == ITEM_DARK_RAVEN; }

// ── Mundo ────────────────────────────────────────────────────────────────────
void Tick();                               // una vez por tick, desde MoveBugs
void MoveHorse(char* bug, BYTE* owner);    // rama del caballo de MoveBugs
void Render();                             // después de RenderBugs
bool DrawModel(void* object, void* model); // Draw_RenderObject: true si lo dibujó
void Clear();                              // cambio de mapa / salida

// ── Red ──────────────────────────────────────────────────────────────────────
void OnCommand(const BYTE* msg, int size); // C1:A7: modo del cuervo
void OnAttack(const BYTE* msg, int size);  // C1:A8: el cuervo ataca
void OnInfo(const BYTE* msg, int size);    // C1:A9: nivel y experiencia
void Reset();                              // personaje nuevo / otro server

// ── Datos de una mascota ─────────────────────────────────────────────────────
struct Info {
    int level;
    unsigned experience;    // la que tiene
    unsigned next;          // la del nivel siguiente
};
// Lo que se sabe de la mascota de ese casillero; si falta o es viejo lo pide.
bool GetInfo(const ITEM* item, Info& out);
// Requisito del ítem según el nivel de la mascota (0 si todavía no se sabe).
int RequireLevel(const ITEM* item);        // Dark Horse
int RequireLeadership(const ITEM* item);   // Dark Raven

// ── Interfaz ─────────────────────────────────────────────────────────────────
int RenderHud();                           // vida y modos del cuervo del héroe; devuelve hasta qué y ocupa (0 = nada)
void UpdateMouse();                        // botones de modo y del entrenador
bool Contains(int x, int y);
void RenderTrainer(int panelX, int panelY);   // botón de reparar del entrenador

}  // namespace DarkLordPets

#endif
