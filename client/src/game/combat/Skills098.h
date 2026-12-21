#pragma once
// Skills de la 0.98 (Webzen 0.97.12): Decay (38), Ice Storm (39) y Nova (40,
// que se carga con 58).  El 0.97.11 no los tiene, así que no hay port de IDA:
// la lógica sale del cliente de MU 5.2 (ZzzCharacter.cpp, ZzzEffect.cpp,
// ZzzInterface.cpp) y los efectos se arman con los sprites y partículas que el
// 0.97 ya tiene, sin tocar los ports de CreateEffect, MoveEffect ni MoveJoint.

#include "app/config/MuVersion.h"

#if MU_VERSION >= MU_VERSION_098

#include <cstdint>

using BYTE = unsigned char;

constexpr int SKILL098_DECAY = 38;
constexpr int SKILL098_ICE_STORM = 39;
constexpr int SKILL098_NOVA = 40;
constexpr int SKILL098_NOVA_START = 58;
// Combo del Dark Knight: el server lo manda como 0x19 con este skill (5.2 AT_SKILL_COMBO).
constexpr int SKILL098_COMBO = 59;
// Infinity Arrow de la elfa (5.2 AT_SKILL_INFINITY_ARROW): buff propio que
// premia la quest 2 de Marlon.  No existe en ningún parche de Webzen.
constexpr int SKILL098_INFINITY_ARROW = 77;
// Su efecto en el server (EffectManager EFFECT_INFINITY_ARROW, 0x07 / barra de buffs).
constexpr int SKILL098_INFINITY_ARROW_EFFECT = 6;

// Acciones de la carga de Nova en player.bmd (Webzen 0.97.16): 68 en bucle
// mientras se carga, 69 al soltarla.
constexpr int PLAYER_SKILL_HELL_BEGIN = 68;
constexpr int PLAYER_SKILL_HELL_START = 69;

// Sonidos (Content/audio/sound/sounds.toml).
constexpr int SOUND098_DECAY1 = 111;
constexpr int SOUND098_DECAY2 = 112;
constexpr int SOUND098_ICE1 = 113;
constexpr int SOUND098_ICE2 = 114;
constexpr int SOUND098_NOVA1 = 115;
constexpr int SOUND098_NOVA2 = 116;
constexpr int SOUND098_RAGEBLOW1 = 117;
constexpr int SOUND098_RAGEBLOW2 = 61;
constexpr int SOUND098_RAGEBLOW3 = 62;
constexpr int SOUND098_PIERCING = 63;
constexpr int SOUND098_LEVEL_UP = 58;
constexpr int SOUND098_COMBO = 57;
constexpr int SOUND098_INFINITY_ARROW = 64;
// Golpes de Webzen 0.98.10 (eMeleeHit1-5 y eMissileHit1-4).  En el 0.99 van en
// 70..78; acá en los slots del cliente (SOUND_MAX_VANILLA en adelante).
constexpr int SOUND098_MELEE_HIT = 420;     // 5 variantes
constexpr int SOUND098_MISSILE_HIT = 425;   // 4 variantes

// Sonido del golpe que aplica el daño (MoveCharacter de Webzen 0.99,
// 0x0049D748): con arco o ballesta en las dos manos del héroe suena un
// eMissileHit, si no un eMeleeHit.
void SkillFx098_PlayHitSound(const void* object);

// Eco del 0x1E del server para Decay e Ice Storm (le llega también al que castea).
void SkillFx098_OnAreaCast(BYTE* caster, int skill, int tileX, int tileY);

// 0x19 con 58 (empieza la carga) o 40 (la suelta), y 0xBA con el nivel.
void SkillFx098_OnNovaPacket(BYTE* caster, int skill);
void SkillFx098_OnNovaCount(int key, int count);

// 0x19 con el skill 59: el combo del Dark Knight.
void SkillFx098_OnCombo(BYTE* caster);

// 0x17 con el skill que mató (byte 5) y el que lo lanzó (bytes 6-7): el Nova y
// el combo empujan al muerto lejos del atacante, y el Nova además lo deja
// soltando luces azules (5.2 ReceiveDie + DeadCharacter).
void SkillFx098_OnDie(BYTE* entity, int skill, const BYTE* killer);

// 0x19 con el skill 77: el Infinity Arrow de la elfa.
void SkillFx098_OnInfinityArrow(BYTE* caster);
int SkillFx098_NovaCount(const BYTE* entity);

// Carga del propio jugador: la arranca y la suelta Combat.cpp.
bool SkillFx098_HeroCharging();
void SkillFx098_SetHeroCharging(bool charging);

void SkillFx098_Tick();                          // una vez por frame de juego
void SkillFx098_RenderCharacter(BYTE* entity);   // brillo de la carga en los huesos
void SkillFx098_Clear();                         // cambio de mapa / salida

#endif
