#pragma once
// Skills de la 0.99: los del Dark Lord (60 a 66).  El 0.97.11 no los tiene, así
// que no hay port de IDA: la lógica sale del cliente de MU 5.2 (ZzzInterface,
// WSclient, ZzzCharacter, ZzzEffect) y los efectos se arman acá, con los modelos
// propios del Dark Lord en slots del cliente y con sprites de un frame, sin
// tocar los ports de CreateEffect, MoveEffect ni MoveJoint.

#include "app/config/MuVersion.h"

#if MU_VERSION >= MU_VERSION_099

using BYTE = unsigned char;

constexpr int SKILL099_FORCE = 60;             // 5.2 AT_SKILL_STRONG_PIER
constexpr int SKILL099_FIRE_BURST = 61;        // 5.2 AT_SKILL_LONGPIER_ATTACK
constexpr int SKILL099_EARTHSHAKE = 62;        // 5.2 AT_SKILL_DARK_HORSE
constexpr int SKILL099_SUMMON = 63;            // 5.2 AT_SKILL_PARTY_TELEPORT
constexpr int SKILL099_CRITICAL_DAMAGE = 64;   // 5.2 AT_SKILL_ADD_CRITICAL
constexpr int SKILL099_ELECTRIC_SPIKE = 65;    // 5.2 AT_SKILL_THUNDER_STRIKE
// Force Wave no se lanza ni se recibe: es el Force con un cetro con skill, y lo
// resuelve el server.  El número sólo aparece en la opción del ítem.
constexpr int SKILL099_FORCE_WAVE = 66;        // 5.2 AT_SKILL_LONG_SPEAR

// Efecto del server (EffectManager EFFECT_CRITICAL_DAMAGE) y su bit de estado.
constexpr int SKILL099_CRITICAL_DAMAGE_EFFECT = 5;
constexpr unsigned SKILL099_CRITICAL_DAMAGE_STATE = 0x0800;

// Acciones del Dark Lord en player.bmd: las 72..83 del Player.bmd de Webzen
// 0.99B+, agregadas al final del nuestro (tools/patch_player_actions.py).
constexpr int PLAYER_DARKLORD_STAND = 141;
constexpr int PLAYER_DARKLORD_WALK = 142;
constexpr int PLAYER_STOP_RIDE_HORSE = 143;
constexpr int PLAYER_RUN_RIDE_HORSE = 144;
constexpr int PLAYER_ATTACK_STRIKE = 145;              // Force, Fire Burst
constexpr int PLAYER_ATTACK_TELEPORT = 146;            // Summon
constexpr int PLAYER_ATTACK_RIDE_STRIKE = 147;
constexpr int PLAYER_ATTACK_RIDE_TELEPORT = 148;
constexpr int PLAYER_ATTACK_RIDE_HORSE_SWORD = 149;
constexpr int PLAYER_ATTACK_RIDE_ATTACK_FLASH = 150;   // Electric Spike a caballo
constexpr int PLAYER_ATTACK_RIDE_ATTACK_MAGIC = 151;   // Critical Damage a caballo
constexpr int PLAYER_ATTACK_DARKHORSE = 152;           // Earthshake
constexpr int PLAYER_ACTIONS_099 = 153;                // acciones de player.bmd en el 0.99

// Acción de ataque del Dark Lord: termina sola, no se repite.
inline bool PlayerAction099_IsAttack(int action)
{
    return action >= PLAYER_ATTACK_STRIKE && action <= PLAYER_ATTACK_DARKHORSE;
}

// Sonidos (Content/audio/sound/sounds.toml).
constexpr int SOUND099_FORCE = 429;            // sDarkSpear.wav
constexpr int SOUND099_FIRE_BURST = 430;       // eFirebust.wav
constexpr int SOUND099_FIRE_BURST_BOOM = 431;  // eFirebustBoom.wav
constexpr int SOUND099_SUMMON = 432;           // eSummon.wav
constexpr int SOUND099_CRITICAL = 433;         // sDarkCritical.wav
constexpr int SOUND099_SPIKE_READY = 434;      // sDarkElecSpikeReady.wav
constexpr int SOUND099_SPIKE = 435;            // sDarkElecSpike.wav
constexpr int SOUND099_EARTHSHAKE = 436;       // sDarkEarthQuake.wav

inline bool SkillFx099_IsDarkLordSkill(int skill)
{
    return skill >= SKILL099_FORCE && skill <= SKILL099_FORCE_WAVE;
}

// El Dark Lord va montado en el Dark Horse (lo que cambia sus animaciones).
bool SkillFx099_OnDarkHorse(const BYTE* entity);

// 0x19 con un skill del Dark Lord: animación, sonido y efecto.  Le llega
// también al que lo lanza (5.2 ReceiveMagic no distingue al héroe).
void SkillFx099_OnMagic(BYTE* caster, int skill, BYTE* target);

// 0x1E con Earthshake o Electric Spike.  Al que lo lanza le llega el eco:
// la animación ya la puso al enviar.
void SkillFx099_OnContinue(BYTE* caster, int skill);

// El héroe lanza Earthshake o Electric Spike: animación local (5.2 AttackKnight).
void SkillFx099_HeroCast(BYTE* hero, int skill);

// Velocidad de animación de las acciones del Dark Lord (5.2 SetAttackSpeed) en
// una tabla de acciones con `count` entradas.
void SkillFx099_WriteActionSpeeds(char* actions, int count, int attackSpeed, int magicSpeed);

// Frenos de 5.2 CharacterAnimation: la pose de Summon y la carga de Electric Spike.
float SkillFx099_AnimationSpeed(const BYTE* entity, float speed);

void SkillFx099_Tick();                          // una vez por frame de juego
void SkillFx099_RenderCharacter(BYTE* entity);   // luces en los huesos
void SkillFx099_Clear();                         // cambio de mapa / salida

#endif
