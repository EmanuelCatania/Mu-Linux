#pragma once

// 0.99: skills del Dark Lord (60 a 66).
//
//   60 Force            un golpe al objetivo.  Lo trae la clase.
//   66 Force Wave       el Force de un cetro con skill: una línea delante del
//                       Dark Lord (tabla SkillSpear.hit).
//   61 Fire Burst       golpe al objetivo y, medio segundo después, a lo que
//                       esté a menos de 3 casillas de él.
//   62 Earthshake       golpe con empuje alrededor del Dark Lord.  Lo da el
//                       Dark Horse (etapa 4).
//   63 Summon           trae al party a su lado, con cuenta regresiva.
//   64 Critical Damage  suma daño a los golpes críticos y excelentes del party.
//   65 Electric Spike   una franja delante del Dark Lord (tabla
//                       SkillElect.hit); le cuesta vida y maná al party.
//
// Las reglas y los números salen del server de Webzen 0.99.60; el código es
// propio.

#include "MuVersion.h"

#if MU_VERSION >= MU_VERSION_099

#include "User.h"
#include "Skill.h"

// Cuenta regresiva de Summon, en segundos (Webzen: 7 ticks, avisa de 5 a 1).
#define SUMMON_PARTY_COUNTDOWN 6

class CDarkLordSkill
{
public:

	// Force: con un cetro con skill en la mano pega en línea (Force Wave).
	bool Force(int aIndex, int bIndex, CSkill* lpSkill);

	bool FireBurst(int aIndex, int bIndex, CSkill* lpSkill);

	bool Earthshake(int aIndex, int bIndex, CSkill* lpSkill);

	bool SummonParty(int aIndex, CSkill* lpSkill);

	bool CriticalDamage(int aIndex, CSkill* lpSkill);

	bool ElectricSpike(int aIndex, int bIndex, CSkill* lpSkill, BYTE angle);

	// Daño que el skill suma al del arma, además del de su fila (Attack.cpp).
	int ExtraDamage(LPOBJ lpObj, CSkill* lpSkill);

	// true: al skill se le aplica el multiplicador 200 + Energía / 20.
	bool UsesDamageMultiplier(int skill);

	// Una vez por segundo, por jugador: cuenta regresiva de Summon.
	void SecondProc(LPOBJ lpObj);

	void ClearSummon(LPOBJ lpObj);

private:

	// Miembros del party en el mismo mapa a menos de 10 casillas (cuenta al
	// propio Dark Lord); 0 sin party.
	int NearPartyCount(LPOBJ lpObj);

	// Ángulo de la tabla de golpe hacia un punto (0 = hacia Y creciente).
	int HitAngle(int x, int y, int tx, int ty);

	bool CanBeSummoned(LPOBJ lpObj, LPOBJ lpMember);

	int MoveLevelForMap(LPOBJ lpMember, int map);
};

extern CDarkLordSkill gDarkLordSkill;

#endif
