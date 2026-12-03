#pragma once

// Mezclas agregadas del Chaos, en TOML:
//
//   Data/ChaosMix/Recipes.toml  las recetas
//   Data/ChaosMix/Npcs.toml     los NPC de mezclas además del Chaos Goblin
//
// Las nueve recetas del 0.97k (CHAOS_MIX_* del GameServer) siguen en el código,
// con sus porcentajes en GameServerInfo - ChaosMix.dat, y sólo las ofrece el
// Chaos Goblin.  Cada receta agregada dice qué NPC la ofrece (`npc`, por
// defecto el Chaos Goblin): un NPC de Npcs.toml abre el mismo chaos box, pero
// el server sólo reconoce sus recetas.  El server le manda al cliente el nombre
// y la ayuda de cada receta, y el título y el menú de cada NPC, en el idioma de
// cada jugador.
//
// Este módulo no depende del GameServer: lo usan CChaosBox y mu-data.

#include <string>
#include <vector>

#define CHAOS_RECIPE_FIRST_ID 20       // 1..11 son las del 0.97k
#define CHAOS_RECIPE_LAST_ID 127       // el cliente guarda el número en un byte con signo
#define CHAOS_RECIPE_LANGUAGES 3       // Eng, Spn, Por (eLanguages del GameServer)
#define CHAOS_RECIPE_TEXT_SIZE 48      // nombre y cada línea de ayuda: 47 bytes y el 0
#define CHAOS_RECIPE_HELP_LINES 3
#define CHAOS_RECIPE_MAX_INGREDIENTS 8

#define CHAOS_MIX_GOBLIN_NPC 238       // el Chaos Goblin: las recetas del 0.97k y las que no dicen `npc`
#define CHAOS_STATION_MENU_ITEMS 2     // el selector del cliente tiene dos botones
#define CHAOS_STATION_MENU_HELP 2      // y dos líneas de explicación arriba de cada uno

enum eChaosRecipeKind
{
	CHAOS_RECIPE_CREATE = 0,           // vacía el chaos box y crea `result`
	CHAOS_RECIPE_ADD_SKILL = 1,        // le pone el skill al arma o escudo que acompaña a los ingredientes
	CHAOS_RECIPE_DYE = 2,              // tiñe el brillo del arma, escudo o armadura que acompaña al cristal
	CHAOS_RECIPE_UNDYE = 3,            // le saca el color al item teñido, que va solo en el chaos box
};

#define CHAOS_RECIPE_GLOW_MAX 24       // los colores de los Glow Crystals (ITEM_GLOW_MAX del GameServer)

struct ChaosRecipeIngredient
{
	int Section = 0;                   // [sección, índice] de Item.txt
	int Index = 0;
	int Count = 1;                     // cuántos tiene que haber exactamente
	int MinLevel = 0;
	int MaxLevel = 15;
};

struct ChaosRecipeDef
{
	int Id = 0;

	int Npc = CHAOS_MIX_GOBLIN_NPC;    // índice de Monster.txt del NPC que la ofrece

	// Botón del selector del NPC (1 o 2, Npcs.toml) en cuya guía de recetas
	// aparece; 0 = en todos.  Es sólo para la guía: el server reconoce la
	// receta por lo que hay en el chaos box, con cualquier botón.
	int Menu = 0;

	int Kind = CHAOS_RECIPE_CREATE;

	// Por idioma (0 Eng, 1 Spn, 2 Por).  Un idioma sin texto usa el inglés.
	std::string Name[CHAOS_RECIPE_LANGUAGES];

	std::vector<std::string> Help[CHAOS_RECIPE_LANGUAGES];

	int Rate = 0;                      // porcentaje de éxito, 0 a 100

	// Sólo add_skill: lo que suma cada +N del arma y el luck.  El total se
	// recorta a 100.
	int RatePerLevel = 0;

	int RateLuck = 0;

	int Glow = 0;                      // sólo dye: el color, de 1 a CHAOS_RECIPE_GLOW_MAX

	int Money = 0;                     // zen que cuesta mezclar

	std::vector<ChaosRecipeIngredient> Ingredients;

	int ResultSection = 0;             // create: el item que sale
	int ResultIndex = 0;

	int ResultLevel = 0;               // sale un solo item: el server vacía el chaos box al crearlo

	std::string Source;                // archivo:línea, para los mensajes de error
};

// Un botón del selector que el cliente muestra al hablar con el NPC.  Como el
// del Chaos Goblin, es una guía: la receta la reconoce el server por lo que hay
// en el chaos box.  Uno deshabilitado sale en gris y no se puede elegir.
struct ChaosStationMenuItem
{
	std::string Name[CHAOS_RECIPE_LANGUAGES];

	std::vector<std::string> Help[CHAOS_RECIPE_LANGUAGES];

	bool Enabled = true;
};

struct ChaosStationDef
{
	int Npc = 0;                       // índice de Monster.txt

	std::string Name[CHAOS_RECIPE_LANGUAGES];   // título del selector y del panel

	std::vector<ChaosStationMenuItem> Menu;

	std::string Source;
};

struct ChaosMixData
{
	std::vector<ChaosRecipeDef> Recipes;

	std::vector<ChaosStationDef> Stations;
};

std::string ChaosRecipes_Path(const std::string& dataDir);

std::string ChaosStations_Path(const std::string& dataDir);

// Lee Recipes.toml y Npcs.toml.  Sin los archivos no hay mezclas agregadas (y
// no es error).  Falla si un número se repite, un texto no entra en el cliente
// o una receta dice un `npc` que no es el Chaos Goblin ni está en Npcs.toml.
bool ChaosRecipes_Load(const std::string& dataDir, ChaosMixData& out, std::string& error);
