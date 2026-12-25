#pragma once

// Sets ancient (0.99), en TOML:
//
//   Data/Items/Sets.toml
//
// Un ítem ancient es un ítem común con una opción de set (CItem::m_SetOption
// del GameServer): pertenece al set que diga este archivo y, además de dar un
// bono de stat propio (+5 o +10), suma las opciones del set según cuántas
// piezas distintas del mismo set lleve puestas el personaje.
//
// El archivo dice qué ítems forman cada set, qué da cada cantidad de piezas y
// de dónde salen los ancient (cómo se generan y quién los suelta).  El server
// le manda al cliente los sets por el catálogo, así que se editan sin
// recompilar.
//
// Este módulo no depende del GameServer: lo usan CItemSet y mu-data.

#include <string>
#include <vector>

#define ITEM_SET_FIRST_ID 1
#define ITEM_SET_LAST_ID 63            // el cliente guarda el número en 6 bits
#define ITEM_SET_NAME_SIZE 24          // nombre del set: 23 bytes y el 0
#define ITEM_SET_MAX_PIECES 12         // los doce lugares del equipo
#define ITEM_SET_MAX_TIERS 6           // con 2, 3 ... 7 piezas
#define ITEM_SET_TIER_OPTIONS 2        // opciones por cantidad de piezas
#define ITEM_SET_FULL_OPTIONS 5        // opciones del set completo
#define ITEM_SET_CHAOS_CASTLES 6

// Opciones de set.  Los números son los del 0.99 original: el cliente los usa
// para elegir el texto.  Los que faltan (4, 8 y de 23 en adelante) no existen
// en esa versión.
enum eItemSetOption
{
	ITEM_SET_OPTION_STRENGTH = 0,
	ITEM_SET_OPTION_AGILITY = 1,
	ITEM_SET_OPTION_ENERGY = 2,
	ITEM_SET_OPTION_VITALITY = 3,
	ITEM_SET_OPTION_MIN_DAMAGE = 5,
	ITEM_SET_OPTION_MAX_DAMAGE = 6,
	ITEM_SET_OPTION_MAGIC_DAMAGE_PCT = 7,
	ITEM_SET_OPTION_ATTACK_RATE_PCT = 9,
	ITEM_SET_OPTION_DEFENSE = 10,
	ITEM_SET_OPTION_MAX_LIFE = 11,
	ITEM_SET_OPTION_MAX_MANA = 12,
	ITEM_SET_OPTION_MAX_AG = 13,
	ITEM_SET_OPTION_AG_RECOVERY = 14,
	ITEM_SET_OPTION_CRITICAL_RATE = 15,
	ITEM_SET_OPTION_CRITICAL_DAMAGE = 16,
	ITEM_SET_OPTION_EXCELLENT_RATE = 17,
	ITEM_SET_OPTION_EXCELLENT_DAMAGE = 18,
	ITEM_SET_OPTION_SKILL_DAMAGE = 19,
	ITEM_SET_OPTION_DOUBLE_DAMAGE_RATE = 20,
	ITEM_SET_OPTION_IGNORE_DEFENSE_RATE = 21,
	ITEM_SET_OPTION_SHIELD_DEFENSE_PCT = 22,
	ITEM_SET_OPTION_COUNT = 23,
};

// Stat del bono propio de la pieza (+5 o +10).
enum eItemSetStat
{
	ITEM_SET_STAT_NONE = -1,
	ITEM_SET_STAT_STRENGTH = 0,
	ITEM_SET_STAT_AGILITY = 1,
	ITEM_SET_STAT_ENERGY = 2,
	ITEM_SET_STAT_VITALITY = 3,
};

struct ItemSetOption
{
	int Option = -1;                   // eItemSetOption
	int Value = 0;
};

struct ItemSetPiece
{
	int Section = 0;                   // [sección, índice] de Item.txt
	int Index = 0;
	int Stat = ITEM_SET_STAT_NONE;     // eItemSetStat
};

struct ItemSetDef
{
	int Id = 0;

	std::string Name;

	std::vector<ItemSetPiece> Pieces;

	// Tiers[0] lo que da llevar 2 piezas, Tiers[1] con 3...  Se acumulan.
	std::vector<std::vector<ItemSetOption>> Tiers;

	// Lo que se suma con todas las piezas puestas.
	std::vector<ItemSetOption> Full;

	std::string Source;                // "archivo:línea", para los mensajes
};

struct ItemSetMonsterDrop
{
	int Class = 0;                     // índice de Monster.txt
	int Rate = 0;                      // % de que cada ítem de su bolsa salga ancient
};

struct ItemSetData
{
	std::vector<ItemSetDef> Sets;

	// Cómo sale un ancient generado al azar.
	bool Skill = true;                 // con el skill del ítem, si tiene
	int LuckRate = 4;                  // % de salir con suerte
	int OptionRate[3] = { 400, 267, 133 };   // de 10000: opción +4, +8 y +12
	int Bonus10Rate = 20;              // % de que el bono de stat sea +10 (si no, +5)

	// Quién los suelta.
	std::vector<ItemSetMonsterDrop> Monsters;

	int ChaosCastleRate[ITEM_SET_CHAOS_CASTLES] = { 0, 0, 0, 0, 0, 0 };   // % por castillo, para el ganador
};

// Nombre de la opción en el archivo ("strength", "max_life"...), o nullptr.
const char* ItemSets_OptionKey(int option);

// Nombre del stat en el archivo ("strength", "agility", "energy", "vitality").
const char* ItemSets_StatKey(int stat);

std::string ItemSets_Path(const std::string& dataDir);

bool ItemSets_Exists(const std::string& dataDir);

// Lee Items/Sets.toml.  Sin el archivo no hay sets y no es un error.  Devuelve
// false con el motivo en `error` si algo no se puede leer.
bool ItemSets_Load(const std::string& dataDir, ItemSetData& out, std::string& error);
