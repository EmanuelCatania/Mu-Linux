#pragma once

// 0.99: Kalima (Webzen 0.99.21).  Seis niveles, mapas 24 a 29 sobre el mismo
// terreno.
//
// Se entra por un portal.  El portal es un NPC (clase 152 + nivel) que aparece
// al tirar un Lost Map (14,28 +1 a +6) o al morir la Illusion of Kundun de un
// nivel (lleva al siguiente).  Quien se para al lado y cumple las reglas pasa
// al gate de ese nivel (88 a 93).
//
// El mecanismo (portal = objeto con dueño, cupo y duración) es el de Webzen
// 0.99.60; las reglas de quién entra y cuándo se cierra son las que decidió el
// admin y viven en Data/Events/Kalima/Kalima.toml.  El código es propio.
//
// No guarda nada en la base ni tiene paquete propio: el portal viaja por el
// viewport como cualquier NPC.

#include "MuVersion.h"

#include "Map.h"
#include "User.h"

#include <map>
#include <vector>

#define KALIMA_LEVELS 6

#define MAP_KALIMA1 24
#define MAP_KALIMA6 29

#if MU_VERSION >= MU_VERSION_099
#define KALIMA_MAP_RANGE(x) (((x) < MAP_KALIMA1) ? 0 : ((x) > MAP_KALIMA6) ? 0 : 1)
#else
#define KALIMA_MAP_RANGE(x) 0
#endif

#if MU_VERSION >= MU_VERSION_099

// Quién puede usar un portal además del dueño.
enum eKalimaPortalUse
{
	KALIMA_USE_PARTY_OR_ANYONE = 0,	// el party del dueño; si no tiene party, cualquiera
	KALIMA_USE_OWNER_PARTY = 1,		// sólo el dueño y su party (Webzen)
	KALIMA_USE_ANYONE = 2,			// cualquiera
};

// Estado de combate de un jefe (por índice de objeto).
struct KALIMA_BOSS
{
	DWORD MagicImmuneEnd;
	DWORD PhysicalImmuneEnd;
	DWORD PauseEnd;
	std::vector<int> Summons;
};

struct KALIMA_PORTAL
{
	int Index;				// objeto del portal
	int Owner;				// objeto del dueño
	char OwnerName[11];
	int Level;				// 0 a 5
	int Map;
	DWORD CreateTime;
	int Entries;
	bool OwnerEntered;
	std::map<int, DWORD> NoticeTime;	// último aviso de rechazo por jugador
};

class CKalima
{
public:

	CKalima();

	void Load(const char* path);

	// Una vez por tick de eventos: entradas y cierre de los portales.
	void MainProc();

	// El jugador tiró un Lost Map en x,y.  true = el portal se abrió y el ítem
	// se consume; false = no se abrió (ya se le avisó por qué).
	bool UseLostMap(LPOBJ lpObj, int level, int x, int y);

	// Murió un monstruo: si es la Illusion of Kundun de un nivel, abre el portal
	// al siguiente para el que la mató.
	void MonsterDie(LPOBJ lpMonster, LPOBJ lpKiller);

	bool IsPortal(LPOBJ lpObj) const;

	// Clase del monstruo jefe del último nivel (Kundun).
	int KundunClass() const { return this->m_Kundun; }

	bool IsBoss(int monsterClass) const;

	// false si el Symbol of Kundun no cae en ese mapa (dentro de Kalima).
	bool MarkDropsHere(int map) const { return this->m_MarkDropsInside != false || KALIMA_MAP_RANGE(map) == 0; }

	// Vida que recupera Kundun por segundo (0 = nada).
	void KundunSecondProc(LPOBJ lpMonster);

	// Un monstruo va a atacar.  Los jefes de Kalima, además del golpe, por
	// momentos invocan ayuda o se vuelven inmunes.  false = no ataca (Kundun en
	// pausa).
	bool BossAttack(LPOBJ lpMonster);

	// Están por pegarle a un monstruo.  true = el golpe no le hace nada (jefe
	// inmune a ese tipo de ataque, o Kundun en pausa).
	bool BossBlocksAttack(LPOBJ lpMonster, bool skill);

private:

	void SetDefaults();

	bool CheckLevel(LPOBJ lpObj, int level, bool notify, KALIMA_PORTAL* portal);

	bool CreatePortal(LPOBJ lpOwner, int level, int x, int y);

	void ClosePortal(size_t n, bool notifyOwner);

	KALIMA_PORTAL* FindByOwner(int aIndex);

	bool OwnerValid(const KALIMA_PORTAL& portal) const;

	void Notify(KALIMA_PORTAL* portal, LPOBJ lpObj, int message, int a = 0, int b = 0, const char* text = nullptr);

	void Enter(KALIMA_PORTAL& portal, LPOBJ lpObj);

	int BossLevel(LPOBJ lpMonster) const;

	void BossSummon(LPOBJ lpMonster, int level);

private:

	bool m_Enabled;
	int m_MinLevel[KALIMA_LEVELS];
	int m_MinLevelSpecial[KALIMA_LEVELS];	// Magic Gladiator y Dark Lord
	int m_MaxLevel[KALIMA_LEVELS];			// -1 = sin tope
	int m_MaxLevelSpecial[KALIMA_LEVELS];
	int m_Gate[KALIMA_LEVELS];
	int m_Illusion[KALIMA_LEVELS];			// jefe de cada nivel; el del último es Kundun
	bool m_NextPortal[KALIMA_LEVELS];
	int m_PortalMonster;					// clase del portal del nivel 1
	int m_PortalUse;
	bool m_CloseOnOwnerEnter;
	bool m_CloseOnOwnerLeaveMap;
	bool m_CloseOnOwnerDeath;
	bool m_MarkDropsInside;
	int m_PortalDuration;					// segundos
	int m_PortalMaxEntries;
	int m_EnterRange;						// tiles
	int m_EnterDelay;						// segundos antes de que pase alguien
	int m_OwnerEnterDelay;					// segundos antes de que pase el dueño
	std::vector<int> m_BlockedMaps;
	int m_Kundun;
	int m_KundunRefillSecond;				// vida por segundo
	int m_KundunRefillTime;					// cada cuántos segundos suma el extra
	int m_KundunRefillExtra;				// extra al azar (0..N-1)
	int m_BossSummon[KALIMA_LEVELS][2];		// los dos monstruos que invoca cada jefe
	int m_BossSummonRate;					// 1 de cada N intentos
	int m_BossSummonMax;					// invocados vivos por jefe
	int m_BossSummonLifetime;				// segundos
	int m_BossImmuneTime;					// segundos de cada inmunidad
	int m_KundunPauseRate;					// 1 de cada N golpes recibidos
	int m_KundunPauseTime;					// segundos
	DWORD m_LastProc;
	std::vector<KALIMA_PORTAL> m_Portals;
	std::map<int, KALIMA_BOSS> m_Boss;
};

extern CKalima gKalima;

#endif
