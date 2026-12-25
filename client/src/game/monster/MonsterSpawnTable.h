#pragma once

#include <string>

// Cómo se crea cada tipo de monstruo o NPC (Content/monster/spawn.toml).
//
// Cada tipo es un índice de Monster.txt. Los campos que quedan en su valor
// por defecto no se escriben sobre el CHARACTER: conservan lo que dejó
// CreateCharacter.

enum class SpawnLoader { None, Monster, Npc };

constexpr int KeepSpawnValue = -32768;

struct MonsterSpawn {
    int         Model = 270;
    SpawnLoader Loader = SpawnLoader::Monster;
    int         Resource = 0;
    int         ExtraResource = -1;
    float       Scale = 0.0f;
    int         Right = -1, Left = -1;          // modelo del item de cada mano
    int         RightLevel = -1, LeftLevel = -1, RightExcellent = -1;
    int         BlendMesh = KeepSpawnValue;
    float       BlendLight = -1.0f;
    int         Subtype = -1, HiddenMesh = KeepSpawnValue;
    int         State446 = -1, Flag766 = -1;    // CHARACTER::Level y CHARACTER::Blood
    bool        Talk = false;                   // NPC con el que se habla aunque su índice sea < 230
    int         Sounds = -1;                    // modelo de models.toml del que toma los sonidos (custom)
    int         Armor = -1, ArmorLevel = 0;     // set de armadura (casco a botas) de un NPC con modelo de jugador
    int         MoveSpeed = -1;                 // CHARACTER::MoveSpeed (10 = 400 ms por tile del server)
    int         RightBone = -1, LeftBone = -1;  // hueso del que cuelga el arma de cada mano (PART_t::LinkBone)
    std::string Init;                           // ajuste extra: una función de Monster.cpp
};

// Definición del tipo; los tipos sin sección devuelven la de por defecto.
const MonsterSpawn& MonsterSpawn_Get(int type);
