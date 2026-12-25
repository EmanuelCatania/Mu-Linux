#pragma once

// 0.99: sets ancient.
//
// Un ítem ancient es un ítem común con CItem::m_SetOption distinto de 0 (los
// valores están en Item.h).  Los datos -qué ítems forman cada set, qué da cada
// cantidad de piezas, de dónde salen- están en Data/Items/Sets.toml
// (Common/ItemSets.h) y viajan al cliente por el catálogo.
//
// Este módulo:
//   - dice si un ítem puede ser ancient y a qué set pertenece;
//   - genera un ancient al azar (el drop de Kundun y el premio del Chaos
//     Castle);
//   - suma al personaje el bono de stat de cada pieza y las opciones del set
//     según cuántas piezas distintas lleva puestas.
//
// Las reglas son las del server de Webzen 0.99.60; el código es propio.  No
// tiene paquete propio: la opción de set va en el byte 4 de cada ítem.

#include "MuVersion.h"

#include "ItemSets.h"
#include "User.h"

#include <map>

#if MU_VERSION >= MU_VERSION_099

class CItem;

class CItemSet
{
public:

	CItemSet();

	void Load(const char* dataDir);

	const ItemSetData& GetData() const { return this->m_Data; }

	// Set del ítem (0 si no es de ninguno) y stat del bono de la pieza.
	int GetSetId(int index) const;

	int GetStat(int index) const;

	// La opción de set si sus bits son los de un ancient; si no, 0.
	static BYTE CheckOption(BYTE setOption);

	// true si con esa opción de set el ítem es ancient: la opción vale y el
	// ítem es de algún set.
	bool IsSetItem(int index, BYTE setOption) const;

	// Opción de set de un ancient nuevo: el set del ítem con el bono +5 o +10.
	BYTE MakeOption(int index) const;

	// Crea un ancient al azar en el piso, para ese jugador.
	bool MakeRandomItem(int aIndex, int map, int x, int y);

	// % de que un ítem de la bolsa de ese monstruo salga ancient.
	int GetMonsterRate(int monsterClass) const;

	// % de que el ganador de ese Chaos Castle (0..5) reciba un ancient.
	int GetChaosCastleRate(int level) const;

	// Bono de stat de la pieza (0, 5 o 10), ya con el desgaste del ítem.
	int GetItemStatBonus(const CItem* lpItem) const;

	// Recálculo del personaje.  CalcStat va dentro de la vuelta que valida los
	// requisitos (deja AddStrength, AddDexterity, AddVitality y AddEnergy);
	// CalcOption, al final, con el resto de las opciones.
	void CalcStat(LPOBJ lpObj);

	void CalcOption(LPOBJ lpObj);

private:

	struct ItemEntry
	{
		int Set = -1;                  // posición en m_Data.Sets
		int Stat = ITEM_SET_STAT_NONE;
	};

	// Piezas distintas y válidas de cada set que lleva puestas (posición en
	// m_Data.Sets -> cantidad).
	void CountPieces(LPOBJ lpObj, std::map<int, int>& count) const;

	void ApplyOption(LPOBJ lpObj, const ItemSetOption& option, bool stats) const;

	void ApplySets(LPOBJ lpObj, bool stats) const;

	ItemSetData m_Data;

	std::map<int, ItemEntry> m_Items;  // índice del ítem -> set y stat
};

extern CItemSet gItemSet;

#endif
