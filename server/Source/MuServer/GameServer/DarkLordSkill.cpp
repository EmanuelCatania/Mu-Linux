// DarkLordSkill.cpp: ver DarkLordSkill.h.

#include "stdafx.h"
#include "DarkLordSkill.h"

#if MU_VERSION >= MU_VERSION_099

#include "Attack.h"
#include "DarkLordPet.h"
#include "Kalima.h"
#include "EffectManager.h"
#include "Gate.h"
#include "ItemManager.h"
#include "Map.h"
#include "Message.h"
#include "Move.h"
#include "Notice.h"
#include "Party.h"
#include "Protocol.h"
#include "ServerInfo.h"
#include "SkillHitBox.h"
#include "SkillManager.h"
#include "Util.h"
#include "Viewport.h"

CDarkLordSkill gDarkLordSkill;

// Textos (Message_*.txt).
enum
{
	MSG_SUMMON_BAD_MAP = 233,
	MSG_SUMMON_BUSY = 234,
	MSG_SUMMON_WINDOW = 235,
	MSG_SUMMON_CANNOT = 236,
	MSG_SUMMON_COUNTDOWN = 237,
	MSG_SUMMON_CANCELLED = 238,
	MSG_CRITICAL_DAMAGE = 239,
	MSG_SUMMON_NO_PARTY = 240,
};

// Distancia a la que el party cuenta para Critical Damage y Electric Spike.
static const int PARTY_SKILL_DISTANCE = 10;

static bool IsEventMap(int map)
{
	return DS_MAP_RANGE(map) != 0 || BC_MAP_RANGE(map) != 0 || CC_MAP_RANGE(map) != 0 || KALIMA_MAP_RANGE(map) != 0;
}

int CDarkLordSkill::HitAngle(int x, int y, int tx, int ty)
{
	// La tabla está armada con 0 hacia Y creciente y 90 hacia X decreciente.
	int angle = (int)(atan2((double)(y - ty), (double)(x - tx)) * 180.0 / 3.14159265358979 + 90.0);

	if (angle < 0)
	{
		angle += 360;
	}

	return angle % 360;
}

int CDarkLordSkill::NearPartyCount(LPOBJ lpObj)
{
	if (gParty.IsParty(lpObj->PartyNumber) == 0)
	{
		return 0;
	}

	int count = 0;

	for (int n = 0; n < MAX_PARTY_USER; n++)
	{
		int index = gParty.m_PartyInfo[lpObj->PartyNumber].Index[n];

		if (OBJECT_RANGE(index) == 0 || gObjIsConnectedGP(index) == 0)
		{
			continue;
		}

		if (gObj[index].Map != lpObj->Map || gObjCalcDistance(lpObj, &gObj[index]) >= PARTY_SKILL_DISTANCE)
		{
			continue;
		}

		count++;
	}

	return count;
}

bool CDarkLordSkill::Force(int aIndex, int bIndex, CSkill* lpSkill)
{
	LPOBJ lpObj = &gObj[aIndex];

	if (OBJECT_RANGE(bIndex) == 0)
	{
		return false;
	}

	LPOBJ lpTarget = &gObj[bIndex];

	if (lpObj->Type == OBJECT_USER && !gSkillManager.CheckSkillRange(lpSkill->m_index, lpObj->X, lpObj->Y, lpTarget->X, lpTarget->Y))
	{
		return false;
	}

	// Con un cetro con skill en la mano derecha el Force es Force Wave: pega
	// en línea y con el daño de la fila 66.  El skill que se usa, se cobra y
	// se le muestra al resto es siempre el 60, como en Webzen y en 5.2.
	CItem* lpWeapon = &lpObj->Inventory[0];

	if (lpObj->Type != OBJECT_USER || lpWeapon->IsItem() == 0 || lpWeapon->m_IsValidItem == 0 || lpWeapon->m_SkillOption == 0 || lpWeapon->GetItemSkill() != SKILL_FORCE_WAVE)
	{
		gAttack.Attack(lpObj, lpTarget, lpSkill, true, 0, 0);

		return true;
	}

	CSkill wave;

	wave.Set(SKILL_FORCE_WAVE, lpSkill->m_level);

	CSkill* lpWave = &wave;

	gSkillManager.GCSkillAttackSend(lpObj, lpSkill->m_index, bIndex, 1);

	int angle = this->HitAngle(lpObj->X, lpObj->Y, lpTarget->X, lpTarget->Y);

	for (int n = 0; n < MAX_VIEWPORT; n++)
	{
		if (lpObj->VpPlayer2[n].state == VIEWPORT_NONE)
		{
			continue;
		}

		int index = lpObj->VpPlayer2[n].index;

		if (!gSkillManager.CheckSkillTarget(lpObj, index, bIndex, lpObj->VpPlayer2[n].type))
		{
			continue;
		}

		if (gSkillHitBoxSpear.HitCheck(angle, lpObj->X, lpObj->Y, gObj[index].X, gObj[index].Y) == 0)
		{
			continue;
		}

		gAttack.Attack(lpObj, &gObj[index], lpWave, false, 0, 0);
	}

	return true;
}

bool CDarkLordSkill::FireBurst(int aIndex, int bIndex, CSkill* lpSkill)
{
	LPOBJ lpObj = &gObj[aIndex];

	if (OBJECT_RANGE(bIndex) == 0)
	{
		return false;
	}

	LPOBJ lpTarget = &gObj[bIndex];

	if (lpObj->Type == OBJECT_USER && !gSkillManager.CheckSkillRange(lpSkill->m_index, lpObj->X, lpObj->Y, lpTarget->X, lpTarget->Y))
	{
		return false;
	}

	gAttack.Attack(lpObj, lpTarget, lpSkill, true, 0, 0);

	// La explosión: lo que esté a menos de 3 casillas del objetivo.
	for (int n = 0; n < MAX_VIEWPORT; n++)
	{
		if (lpObj->VpPlayer2[n].state == VIEWPORT_NONE)
		{
			continue;
		}

		int index = lpObj->VpPlayer2[n].index;

		if (index == bIndex || !gSkillManager.CheckSkillTarget(lpObj, index, bIndex, lpObj->VpPlayer2[n].type))
		{
			continue;
		}

		if (gObjCalcDistance(lpTarget, &gObj[index]) >= 3)
		{
			continue;
		}

		gObjAddAttackProcMsgSendDelay(lpObj, 50, index, 500 + (GetLargeRand() % 300), lpSkill->m_index, 0);
	}

	return true;
}

bool CDarkLordSkill::Earthshake(int aIndex, int bIndex, CSkill* lpSkill)
{
	LPOBJ lpObj = &gObj[aIndex];

	for (int n = 0; n < MAX_VIEWPORT; n++)
	{
		if (lpObj->VpPlayer2[n].state == VIEWPORT_NONE)
		{
			continue;
		}

		int index = lpObj->VpPlayer2[n].index;

		if (!gSkillManager.CheckSkillTarget(lpObj, index, bIndex, lpObj->VpPlayer2[n].type))
		{
			continue;
		}

		int dx = lpObj->X - gObj[index].X;

		int dy = lpObj->Y - gObj[index].Y;

		if (((dx * dx) + (dy * dy)) >= 25)
		{
			continue;
		}

		// El empuje va con el golpe (Attack.cpp, ApplySkillEffect).
		gObjAddAttackProcMsgSendDelay(lpObj, 50, index, 500, lpSkill->m_index, 0);
	}

	return true;
}

bool CDarkLordSkill::CriticalDamage(int aIndex, CSkill* lpSkill)
{
	LPOBJ lpObj = &gObj[aIndex];

	if (lpObj->Type != OBJECT_USER || lpObj->Class != CLASS_DL)
	{
		return false;
	}

	int value = (lpObj->Leadership / 25) + ((lpObj->Energy + lpObj->AddEnergy) / 30);

	int count = 60 + ((lpObj->Energy + lpObj->AddEnergy) / 10);

	int targets[MAX_PARTY_USER + 1];

	int total = 0;

	if (gParty.IsParty(lpObj->PartyNumber) == 0)
	{
		targets[total++] = aIndex;
	}
	else
	{
		for (int n = 0; n < MAX_PARTY_USER; n++)
		{
			int index = gParty.m_PartyInfo[lpObj->PartyNumber].Index[n];

			if (OBJECT_RANGE(index) == 0 || gObjIsConnectedGP(index) == 0)
			{
				continue;
			}

			if (gObj[index].Map != lpObj->Map || gObjCalcDistance(lpObj, &gObj[index]) >= PARTY_SKILL_DISTANCE)
			{
				continue;
			}

			targets[total++] = index;
		}
	}

	for (int n = 0; n < total; n++)
	{
		LPOBJ lpTarget = &gObj[targets[n]];

		gEffectManager.AddEffect(lpTarget, 0, gSkillManager.GetSkillEffect(lpSkill->m_index), count, (WORD)value, 0, 0, 0, aIndex);

		gSkillManager.GCSkillAttackSend(lpObj, lpSkill->m_index, lpTarget->Index, 1);

		gNotice.GCNoticeSend(lpTarget->Index, 1, gMessage.GetTextMessage(MSG_CRITICAL_DAMAGE, lpTarget->Lang), value, count);
	}

	return (total > 0);
}

bool CDarkLordSkill::ElectricSpike(int aIndex, int bIndex, CSkill* lpSkill, BYTE angle)
{
	LPOBJ lpObj = &gObj[aIndex];

	// El ángulo del paquete es el de la tabla de golpe, en 255 partes (el
	// cliente manda la dirección en la que mira más 180 grados).
	int dir = ((int)angle * 360) / 255;

	dir = ((dir >= 360) ? 359 : dir);

	bool hit = false;

	for (int n = 0; n < MAX_VIEWPORT; n++)
	{
		if (lpObj->VpPlayer2[n].state == VIEWPORT_NONE)
		{
			continue;
		}

		int index = lpObj->VpPlayer2[n].index;

		if (!gSkillManager.CheckSkillTarget(lpObj, index, bIndex, lpObj->VpPlayer2[n].type))
		{
			continue;
		}

		if (gSkillHitBox.HitCheck(dir, lpObj->X, lpObj->Y, gObj[index].X, gObj[index].Y) == 0)
		{
			continue;
		}

		gObjAddAttackProcMsgSendDelay(lpObj, 50, index, 500, lpSkill->m_index, 0);

		hit = true;
	}

	// Si alcanzó a alguien, el party cercano paga: 20 % de la vida y 5 % del
	// maná que tiene en ese momento (el Dark Lord no).
	if (hit && lpObj->Type == OBJECT_USER && gParty.IsParty(lpObj->PartyNumber) != 0)
	{
		for (int n = 0; n < MAX_PARTY_USER; n++)
		{
			int index = gParty.m_PartyInfo[lpObj->PartyNumber].Index[n];

			if (index == aIndex || OBJECT_RANGE(index) == 0 || gObjIsConnectedGP(index) == 0)
			{
				continue;
			}

			LPOBJ lpMember = &gObj[index];

			if (lpMember->Live == 0 || lpMember->Map != lpObj->Map || gObjCalcDistance(lpObj, lpMember) >= PARTY_SKILL_DISTANCE)
			{
				continue;
			}

			lpMember->Life -= (lpMember->Life * 20) / 100;

			lpMember->Mana -= (lpMember->Mana * 5) / 100;

			GCLifeSend(index, 0xFF, (int)lpMember->Life);

			GCManaSend(index, 0xFF, (int)lpMember->Mana, lpMember->BP);
		}
	}

	return true;
}

int CDarkLordSkill::ExtraDamage(LPOBJ lpObj, CSkill* lpSkill)
{
	if (lpSkill == 0 || lpObj->Type != OBJECT_USER)
	{
		return 0;
	}

	switch (lpSkill->m_skill)
	{
		case SKILL_FORCE:
		case SKILL_FORCE_WAVE:
		case SKILL_FIRE_BURST:
		{
			return ((lpObj->Strength + lpObj->AddStrength) / 25) + ((lpObj->Energy + lpObj->AddEnergy) / 50);
		}

		case SKILL_EARTHSHAKE:
		{
			// Sólo montado en el Dark Horse (13,4); su nivel suma 10 por nivel.
			if (lpObj->Inventory[8].IsItem() == 0 || gItemManager.GetBehavior(lpObj->Inventory[8].m_Index) != GET_ITEM(13, 4))
			{
				return 0;
			}

			return ((lpObj->Strength + lpObj->AddStrength) / 10) + (lpObj->Leadership / 5) + gDarkLordPet.GetHorseSkillDamage(lpObj);
		}

		case SKILL_ELECTRIC_SPIKE:
		{
			return (lpObj->Leadership / 10) + (this->NearPartyCount(lpObj) * 50);
		}
	}

	return 0;
}

bool CDarkLordSkill::UsesDamageMultiplier(int skill)
{
	return skill == SKILL_FORCE || skill == SKILL_FORCE_WAVE || skill == SKILL_FIRE_BURST || skill == SKILL_EARTHSHAKE || skill == SKILL_ELECTRIC_SPIKE;
}

int CDarkLordSkill::MoveLevelForMap(LPOBJ lpMember, int map)
{
	// El nivel que el comando de mover pide para ese mapa (el menor, si hay
	// más de una entrada).  Un mapa sin entrada no pide nivel.
	int level = -1;

	for (const auto& it : gMove.GetList())
	{
		const MOVE_INFO& info = it.second;

		if (info.MinLevel == -1 || gGate.GetGateMap(info.Gate) != map)
		{
			continue;
		}

		if (level == -1 || info.MinLevel < level)
		{
			level = info.MinLevel;
		}
	}

	return ((level == -1) ? 0 : gGate.GetMoveLevel(lpMember, map, level));
}

bool CDarkLordSkill::CanBeSummoned(LPOBJ lpObj, LPOBJ lpMember)
{
	if (lpMember->Live == 0 || lpMember->State != OBJECT_PLAYING || lpMember->Teleport != 0 || lpMember->DieRegen != 0 || lpMember->RegenOk != 0)
	{
		return false;
	}

	if (lpMember->Interface.use != 0 || gObjPShopOpen(lpMember))
	{
		return false;
	}

	if (IsEventMap(lpMember->Map))
	{
		return false;
	}

	if (gServerInfo.m_PKLimitFree == 0 && lpMember->PKLevel >= PKLVL_OUTLAW)
	{
		return false;
	}

	if (lpMember->Level < this->MoveLevelForMap(lpMember, lpObj->Map))
	{
		return false;
	}

	// El equipo que piden Atlans e Icarus, como en el comando de mover.
	int helper = (lpMember->Inventory[8].IsItem() ? gItemManager.GetBehavior(lpMember->Inventory[8].m_Index) : -1);

	if (lpObj->Map == MAP_ATLANS && (helper == GET_ITEM(13, 2) || helper == GET_ITEM(13, 3)))
	{
		return false;
	}

	if (lpObj->Map == MAP_ICARUS && ((lpMember->Inventory[7].IsItem() == 0 && helper != GET_ITEM(13, 3)) || helper == GET_ITEM(13, 2)))
	{
		return false;
	}

	return true;
}

bool CDarkLordSkill::SummonParty(int aIndex, CSkill* lpSkill)
{
	LPOBJ lpObj = &gObj[aIndex];

	if (lpObj->Type != OBJECT_USER || lpObj->Class != CLASS_DL)
	{
		return false;
	}

	if (gParty.IsParty(lpObj->PartyNumber) == 0)
	{
		gNotice.GCNoticeSend(aIndex, 1, gMessage.GetTextMessage(MSG_SUMMON_NO_PARTY, lpObj->Lang));

		return false;
	}

	if (IsEventMap(lpObj->Map))
	{
		gNotice.GCNoticeSend(aIndex, 1, gMessage.GetTextMessage(MSG_SUMMON_BAD_MAP, lpObj->Lang));

		return false;
	}

	if (lpObj->Interface.use != 0 || gObjPShopOpen(lpObj))
	{
		gNotice.GCNoticeSend(aIndex, 1, gMessage.GetTextMessage(MSG_SUMMON_WINDOW, lpObj->Lang));

		return false;
	}

	// Una invocación por vez en el party.
	for (int n = 0; n < MAX_PARTY_USER; n++)
	{
		int index = gParty.m_PartyInfo[lpObj->PartyNumber].Index[n];

		if (OBJECT_RANGE(index) != 0 && gObjIsConnectedGP(index) != 0 && gObj[index].SummonPartyTime > 0)
		{
			gNotice.GCNoticeSend(aIndex, 1, gMessage.GetTextMessage(MSG_SUMMON_BUSY, lpObj->Lang));

			return false;
		}
	}

	gSkillManager.GCSkillAttackSend(lpObj, lpSkill->m_index, aIndex, 1);

	for (int n = 0; n < MAX_PARTY_USER; n++)
	{
		int index = gParty.m_PartyInfo[lpObj->PartyNumber].Index[n];

		if (index == aIndex || OBJECT_RANGE(index) == 0 || gObjIsConnectedGP(index) == 0)
		{
			continue;
		}

		LPOBJ lpMember = &gObj[index];

		if (!this->CanBeSummoned(lpObj, lpMember))
		{
			gNotice.GCNoticeSend(index, 1, gMessage.GetTextMessage(MSG_SUMMON_CANNOT, lpMember->Lang));

			continue;
		}

		// Una casilla libre a no más de 4 del Dark Lord; si no hay, la suya.
		int x = lpObj->X;

		int y = lpObj->Y;

		if (gObjGetRandomFreeLocation(lpObj->Map, &x, &y, 4, 4, 50) == 0)
		{
			x = lpObj->X;

			y = lpObj->Y;
		}

		lpMember->SummonPartyTime = SUMMON_PARTY_COUNTDOWN;

		lpMember->SummonPartyMap = lpObj->Map;

		lpMember->SummonPartyX = x;

		lpMember->SummonPartyY = y;

		lpMember->SummonPartyFromMap = lpMember->Map;

		lpMember->SummonPartyFromX = lpMember->X;

		lpMember->SummonPartyFromY = lpMember->Y;
	}

	// Se cobra aunque no venga nadie, como en el original.
	return true;
}

void CDarkLordSkill::ClearSummon(LPOBJ lpObj)
{
	lpObj->SummonPartyTime = 0;

	lpObj->SummonPartyMap = 0;

	lpObj->SummonPartyX = 0;

	lpObj->SummonPartyY = 0;

	lpObj->SummonPartyFromMap = 0;

	lpObj->SummonPartyFromX = 0;

	lpObj->SummonPartyFromY = 0;
}

void CDarkLordSkill::SecondProc(LPOBJ lpObj)
{
	if (lpObj->SummonPartyTime <= 0)
	{
		return;
	}

	// Caminar o cambiar de mapa cancela la invocación; también morir, abrir
	// una ventana o entrar a un evento.
	if (lpObj->Map != lpObj->SummonPartyFromMap || lpObj->X != lpObj->SummonPartyFromX || lpObj->Y != lpObj->SummonPartyFromY
		|| lpObj->Live == 0 || lpObj->Teleport != 0 || lpObj->Interface.use != 0 || gObjPShopOpen(lpObj) || IsEventMap(lpObj->Map))
	{
		this->ClearSummon(lpObj);

		gNotice.GCNoticeSend(lpObj->Index, 1, gMessage.GetTextMessage(MSG_SUMMON_CANCELLED, lpObj->Lang));

		return;
	}

	if (--lpObj->SummonPartyTime > 0)
	{
		gNotice.GCNoticeSend(lpObj->Index, 1, gMessage.GetTextMessage(MSG_SUMMON_COUNTDOWN, lpObj->Lang), lpObj->SummonPartyTime);

		return;
	}

	int map = lpObj->SummonPartyMap;

	int x = lpObj->SummonPartyX;

	int y = lpObj->SummonPartyY;

	this->ClearSummon(lpObj);

	if (map == lpObj->Map)
	{
		gObjTeleportMagicUse(lpObj->Index, x, y);
	}
	else
	{
		gObjTeleport(lpObj->Index, map, x, y);
	}
}

#endif
