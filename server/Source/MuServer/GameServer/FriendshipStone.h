#pragma once

#include "User.h"
#include "Item.h"

// Friendship Stone (14,21 +2).  Webzen la tuvo como evento de febrero y marzo
// de 2004 (textos 1090..1099); acá es un evento propio: cae a los party
// completos todo el año, a cualquiera durante un mes y con más chance un día
// (por defecto julio y el 20 de julio, el día del amigo).  El Golden Archer la
// cuenta como varias Stone.
#define FRIENDSHIP_STONE_LEVEL 2

class CFriendshipStone
{
public:
	// Chance de 1.000.000 que tiene hoy este monstruo muerto por lpTarget.
	int GetDropRate(LPOBJ lpMonster, LPOBJ lpTarget);

	// Prueba el drop; true si cayó una (el monstruo no tira nada más).
	bool MonsterDrop(LPOBJ lpMonster, LPOBJ lpTarget);

	bool IsStone(CItem* lpItem);

	// El saludo del día especial a quien levanta una.
	void OnPickup(LPOBJ lpObj);

private:
	bool IsEventMonth();

	bool IsEventDay();
};

extern CFriendshipStone gFriendshipStone;
