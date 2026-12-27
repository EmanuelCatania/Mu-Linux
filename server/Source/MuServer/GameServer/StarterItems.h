#pragma once

// Ítems iniciales (0.98): packs que recibe un personaje la primera vez que
// entra al juego.  Salen de Data/Util/StarterItems.toml y se editan desde el
// panel web; por defecto trae los dos anillos de inicio (13,20 +1 y +2).
//
// Data/Util/StarterItems.toml:
//
//   [[pack]]
//   name    = "Anillos de inicio"
//   classes = ["DW", "DK", "FE", "MG"]     qué clases lo reciben (sin la clave, todas)
//   items   = [
//     { item = [13, 20], level = 1 },
//     { item = [0, 1], level = 3, skill = true, luck = true, option = 1, excellent = 0, durability = 0 },
//   ]
//
// Del ítem sólo `item` es obligatorio.  `option` va de 0 a 7 (cada punto son
// +4), `excellent` es la máscara de opciones excelentes (0 a 63) y
// `durability` en 0 deja la que le toca al ítem.
//
// Que no se cobre dos veces lo cuida el DataServer: la columna
// Character.StarterGiven se marca al cargar el personaje por primera vez y el
// GameServer recibe el aviso en SDHP_CHARACTER_INFO_RECV::StarterPending.
//
// Se recarga con el resto de Util.

#include <string>
#include <vector>

#include "DefaultClassInfo.h"
#include "User.h"

#define MAX_STARTER_PACK 32
#define MAX_STARTER_PACK_ITEM 32

struct STARTER_ITEM
{
	int Section = 0;
	int Type = 0;
	int Level = 0;
	bool Skill = false;
	bool Luck = false;
	int Option = 0;
	int Excellent = 0;
	int Durability = 0;
};

struct STARTER_PACK
{
	std::string Name;
	bool Class[MAX_CLASS] = {};
	std::vector<STARTER_ITEM> Items;
};

class CStarterItems
{
public:

	void Load(const char* path);

	// Primer ingreso del personaje: le crea los ítems de los packs de su clase.
	void Give(LPOBJ lpObj);

private:

	std::vector<STARTER_PACK> m_Packs;
};

extern CStarterItems gStarterItems;
