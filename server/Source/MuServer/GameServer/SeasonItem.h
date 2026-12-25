#pragma once

#include "User.h"
#include "Item.h"

#if MU_VERSION >= MU_VERSION_099

// Ítems de evento de la 0.99 que caen de los monstruos con reglas propias.
//
// Corazón del Dark Lord (14,11 +13, Webzen 0.99.15): cae en los mapas de una
// lista a los personajes que todavía no pasaron un tope de nivel y de resets;
// al tirarlo abre su bolsa (sets y armas iniciales), y a quien ya pasó el tope
// le da zen.  Webzen miraba el tope sólo al abrirlo; acá también en el drop,
// para que no lo junten personajes altos.
//
// Torta de luna (14,11 +14, Webzen 0.99.26): evento de un mes, con un día
// opcional de más chance, igual que la Friendship Stone.  Viene apagado.
//
// Sign of Lord (14,21 +3, Webzen 0.99.33): sólo el drop, apagado.  Su registro
// es la inscripción al asedio de la 1.00.
#define DARK_LORD_HEART_LEVEL 13
#define MOON_CAKE_LEVEL 14
#define SIGN_OF_LORD_LEVEL 3

class CSeasonItem
{
public:
	// Prueba los tres drops; true si cayó algo (el monstruo no tira nada más).
	bool MonsterDrop(LPOBJ lpMonster, LPOBJ lpTarget);

	bool IsDarkLordHeart(CItem* lpItem);

	// El personaje está dentro del tope del Corazón (nivel y resets).
	bool HeartAllowed(LPOBJ lpObj);

private:
	// Chance de 1.000.000 de cada uno para este monstruo y este jugador.
	int HeartRate(LPOBJ lpMonster, LPOBJ lpTarget);

	int MoonCakeRate(LPOBJ lpMonster);

	bool HeartMap(int map);
};

extern CSeasonItem gSeasonItem;

#endif
