#include "stdafx.h"
#include "Kalima.h"

#if MU_VERSION >= MU_VERSION_099

#include "DefaultClassInfo.h"
#include "Gate.h"
#include "Log.h"
#include "Message.h"
#include "Monster.h"
#include "MonsterManager.h"
#include "Notice.h"
#include "Party.h"
#include "Protocol.h"
#include "Utf8Path.h"
#include "Util.h"

#include <algorithm>
#include <cstring>
#include <filesystem>

#define TOML_EXCEPTIONS 0
#include "tomlplusplus/toml.hpp"

CKalima gKalima;

// Mensajes de Message_*.txt (con texto incorporado en Message.cpp).
enum
{
	MSG_KALIMA_BAD_PLACE = 243,		// acá no se puede abrir
	MSG_KALIMA_ALREADY = 244,		// ya tenés un portal
	MSG_KALIMA_MIN_LEVEL = 245,		// nivel %d para Kalima %d
	MSG_KALIMA_MAX_LEVEL = 246,		// nivel máximo %d para Kalima %d
	MSG_KALIMA_PARTY = 247,			// es del party de %s
	MSG_KALIMA_FULL = 248,			// cupo completo
	MSG_KALIMA_OPEN = 249,			// portal a Kalima %d abierto por %d segundos
	MSG_KALIMA_CLOSED = 250,		// se cerró tu portal a Kalima %d
	MSG_KALIMA_NEXT = 251,			// se abrió un portal a Kalima %d
};

namespace
{
	const toml::array kEmptyArray;

	// Segundos entre dos avisos de rechazo al mismo jugador parado junto al
	// portal.
	const DWORD NOTICE_INTERVAL = 5000;

	// Cada cuánto se revisan los portales.
	const DWORD PROC_INTERVAL = 500;

	void ReadLevels(const toml::table& t, const char* key, int* out)
	{
		const toml::array* list = t[key].as_array();

		for (size_t n = 0; list != nullptr && n < list->size() && n < KALIMA_LEVELS; n++)
		{
			out[n] = (*list)[n].value_or(out[n]);
		}
	}

	bool IsSpecialClass(LPOBJ lpObj)
	{
		return lpObj->Class == CLASS_MG || lpObj->Class == CLASS_DL;
	}

	// Segundos de vida recuperada que lleva cada Kundun (por índice de objeto).
	std::map<int, int> g_KundunSeconds;
}

CKalima::CKalima()
{
	this->m_LastProc = 0;

	this->SetDefaults();
}

void CKalima::SetDefaults()
{
	this->m_Enabled = false;

	static const int MinLevel[KALIMA_LEVELS] = { 15, 50, 120, 180, 240, 300 };
	static const int MinSpecial[KALIMA_LEVELS] = { 15, 30, 100, 160, 220, 280 };
	static const int Boss[KALIMA_LEVELS] = { 161, 199, 189, 197, 208, 216 };

	for (int n = 0; n < KALIMA_LEVELS; n++)
	{
		this->m_MinLevel[n] = MinLevel[n];
		this->m_MinLevelSpecial[n] = MinSpecial[n];
		this->m_MaxLevel[n] = -1;
		this->m_MaxLevelSpecial[n] = -1;
		this->m_Gate[n] = 88 + n;
		this->m_Illusion[n] = Boss[n];
		this->m_NextPortal[n] = (n < KALIMA_LEVELS - 1);
	}

	this->m_PortalMonster = 153;
	this->m_PortalUse = KALIMA_USE_PARTY_OR_ANYONE;
	this->m_CloseOnOwnerEnter = true;
	this->m_CloseOnOwnerLeaveMap = true;
	this->m_CloseOnOwnerDeath = true;
	this->m_MarkDropsInside = false;
	this->m_PortalDuration = 180;
	this->m_PortalMaxEntries = 5;
	this->m_EnterRange = 1;
	this->m_EnterDelay = 2;
	this->m_OwnerEnterDelay = 10;
	this->m_BlockedMaps.clear();
	this->m_Kundun = 216;
	this->m_KundunRefillSecond = 0;
	this->m_KundunRefillTime = 0;
	this->m_KundunRefillExtra = 0;

	static const int Summon[KALIMA_LEVELS][2] = { { 147, 148 }, { 177, 178 }, { 185, 186 }, { 193, 194 }, { 204, 205 }, { 212, 213 } };

	memcpy(this->m_BossSummon, Summon, sizeof(this->m_BossSummon));

	this->m_BossSummonRate = 15;
	this->m_BossSummonMax = 10;
	this->m_BossSummonLifetime = 600;
	this->m_BossImmuneTime = 10;
	this->m_KundunPauseRate = 15;
	this->m_KundunPauseTime = 5;
}

void CKalima::Load(const char* path)
{
	// Recargar no cierra los portales abiertos: siguen con las reglas nuevas.
	this->SetDefaults();

	std::error_code ec;

	if (!std::filesystem::is_regular_file(Utf8Path(path), ec))
	{
		return;
	}

	toml::parse_result parsed = toml::parse_file(PathToUtf8(Utf8Path(path)));

	if (!parsed)
	{
		ErrorMessageBox("%s:%d: %s", path, (int)parsed.error().source().begin.line, std::string(parsed.error().description()).c_str());

		return;
	}

	const toml::table& t = parsed.table();

	this->m_Enabled = t["enabled"].value_or(true);

	ReadLevels(t, "min_level", this->m_MinLevel);
	ReadLevels(t, "min_level_mg_dl", this->m_MinLevelSpecial);
	ReadLevels(t, "max_level", this->m_MaxLevel);
	ReadLevels(t, "max_level_mg_dl", this->m_MaxLevelSpecial);
	ReadLevels(t, "gates", this->m_Gate);
	ReadLevels(t, "bosses", this->m_Illusion);

	if (const toml::array* list = t["next_portal"].as_array())
	{
		for (size_t n = 0; n < list->size() && n < KALIMA_LEVELS; n++)
		{
			this->m_NextPortal[n] = (*list)[n].value_or(this->m_NextPortal[n]);
		}
	}

	this->m_PortalMonster = t["portal_monster"].value_or(this->m_PortalMonster);

	const std::string use = t["portal_use"].value_or(std::string("party_or_anyone"));

	this->m_PortalUse = (use == "owner_party") ? KALIMA_USE_OWNER_PARTY : (use == "anyone") ? KALIMA_USE_ANYONE : KALIMA_USE_PARTY_OR_ANYONE;

	this->m_CloseOnOwnerEnter = t["close_on_owner_enter"].value_or(true);
	this->m_CloseOnOwnerLeaveMap = t["close_on_owner_leave_map"].value_or(true);
	this->m_CloseOnOwnerDeath = t["close_on_owner_death"].value_or(true);
	this->m_MarkDropsInside = t["mark_drops_inside"].value_or(false);
	this->m_PortalDuration = t["portal_duration"].value_or(this->m_PortalDuration);
	this->m_PortalMaxEntries = t["portal_max_entries"].value_or(this->m_PortalMaxEntries);
	this->m_EnterRange = t["enter_range"].value_or(this->m_EnterRange);
	this->m_EnterDelay = t["enter_delay"].value_or(this->m_EnterDelay);
	this->m_OwnerEnterDelay = t["owner_enter_delay"].value_or(this->m_OwnerEnterDelay);

	this->m_BlockedMaps.clear();

	const toml::array* blocked = t["blocked_maps"].as_array();

	for (const toml::node& node : blocked ? *blocked : kEmptyArray)
	{
		this->m_BlockedMaps.push_back(node.value_or(-1));
	}

	this->m_Kundun = this->m_Illusion[KALIMA_LEVELS - 1];

	if (const toml::table* kundun = t["kundun"].as_table())
	{
		this->m_KundunRefillSecond = (*kundun)["refill_per_second"].value_or(0);
		this->m_KundunRefillTime = (*kundun)["refill_extra_every"].value_or(0);
		this->m_KundunRefillExtra = (*kundun)["refill_extra"].value_or(0);
		this->m_KundunPauseRate = (*kundun)["pause_rate"].value_or(this->m_KundunPauseRate);
		this->m_KundunPauseTime = (*kundun)["pause_time"].value_or(this->m_KundunPauseTime);
	}

	if (const toml::table* boss = t["boss"].as_table())
	{
		this->m_BossSummonRate = (*boss)["summon_rate"].value_or(this->m_BossSummonRate);
		this->m_BossSummonMax = (*boss)["summon_max"].value_or(this->m_BossSummonMax);
		this->m_BossSummonLifetime = (*boss)["summon_lifetime"].value_or(this->m_BossSummonLifetime);
		this->m_BossImmuneTime = (*boss)["immune_time"].value_or(this->m_BossImmuneTime);

		const toml::array* summons = (*boss)["summons"].as_array();

		for (size_t n = 0; summons != nullptr && n < summons->size() && n < KALIMA_LEVELS; n++)
		{
			const toml::array* pair = (*summons)[n].as_array();

			if (pair != nullptr && pair->size() >= 2)
			{
				this->m_BossSummon[n][0] = (*pair)[0].value_or(this->m_BossSummon[n][0]);
				this->m_BossSummon[n][1] = (*pair)[1].value_or(this->m_BossSummon[n][1]);
			}
		}
	}
}

bool CKalima::IsPortal(LPOBJ lpObj) const
{
	return lpObj->Type != OBJECT_USER && lpObj->Class >= this->m_PortalMonster && lpObj->Class < this->m_PortalMonster + KALIMA_LEVELS;
}

bool CKalima::IsBoss(int monsterClass) const
{
	for (int n = 0; n < KALIMA_LEVELS; n++)
	{
		if (this->m_Illusion[n] == monsterClass)
		{
			return true;
		}
	}

	return false;
}

KALIMA_PORTAL* CKalima::FindByOwner(int aIndex)
{
	for (KALIMA_PORTAL& portal : this->m_Portals)
	{
		if (portal.Owner == aIndex)
		{
			return &portal;
		}
	}

	return nullptr;
}

bool CKalima::OwnerValid(const KALIMA_PORTAL& portal) const
{
	if (gObjIsConnectedGP(portal.Owner) == 0)
	{
		return false;
	}

	// El índice se reusa: el nombre confirma que sigue siendo el mismo.
	return strncmp(gObj[portal.Owner].Name, portal.OwnerName, sizeof(portal.OwnerName) - 1) == 0;
}

void CKalima::Notify(KALIMA_PORTAL* portal, LPOBJ lpObj, int message, int a, int b, const char* text)
{
	if (portal != nullptr)
	{
		// Parado junto al portal el rechazo se repite en cada revisión.
		DWORD now = GetTickCount();

		std::map<int, DWORD>::iterator it = portal->NoticeTime.find(lpObj->Index);

		if (it != portal->NoticeTime.end() && (now - it->second) < NOTICE_INTERVAL)
		{
			return;
		}

		portal->NoticeTime[lpObj->Index] = now;
	}

	if (text != nullptr)
	{
		gNotice.GCNoticeSend(lpObj->Index, 1, gMessage.GetTextMessage(message, lpObj->Lang), text);
	}
	else
	{
		gNotice.GCNoticeSend(lpObj->Index, 1, gMessage.GetTextMessage(message, lpObj->Lang), a, b);
	}
}

// Una sola comprobación de nivel para abrir y para entrar: por eso el dueño
// siempre puede usar el portal que abrió.
bool CKalima::CheckLevel(LPOBJ lpObj, int level, bool notify, KALIMA_PORTAL* portal)
{
	const bool special = IsSpecialClass(lpObj);

	const int minimum = special ? this->m_MinLevelSpecial[level] : this->m_MinLevel[level];
	const int maximum = special ? this->m_MaxLevelSpecial[level] : this->m_MaxLevel[level];

	if (lpObj->Level < minimum)
	{
		if (notify)
		{
			this->Notify(portal, lpObj, MSG_KALIMA_MIN_LEVEL, minimum, level + 1);
		}

		return false;
	}

	if (maximum >= 0 && lpObj->Level > maximum)
	{
		if (notify)
		{
			this->Notify(portal, lpObj, MSG_KALIMA_MAX_LEVEL, maximum, level + 1);
		}

		return false;
	}

	return true;
}

bool CKalima::UseLostMap(LPOBJ lpObj, int level, int x, int y)
{
	level -= 1;

	if (this->m_Enabled == false || level < 0 || level >= KALIMA_LEVELS)
	{
		this->Notify(nullptr, lpObj, MSG_KALIMA_BAD_PLACE);

		return false;
	}

	if (std::find(this->m_BlockedMaps.begin(), this->m_BlockedMaps.end(), lpObj->Map) != this->m_BlockedMaps.end() || gMap[lpObj->Map].CheckAttr(lpObj->X, lpObj->Y, MAP_ATTR_SAFTYZONE) != 0)
	{
		this->Notify(nullptr, lpObj, MSG_KALIMA_BAD_PLACE);

		return false;
	}

	if (KALIMA_PORTAL* mine = this->FindByOwner(lpObj->Index); mine != nullptr && this->OwnerValid(*mine))
	{
		this->Notify(nullptr, lpObj, MSG_KALIMA_ALREADY);

		return false;
	}

	if (this->CheckLevel(lpObj, level, true, nullptr) == false)
	{
		return false;
	}

	if (this->CreatePortal(lpObj, level, x, y) == false)
	{
		this->Notify(nullptr, lpObj, MSG_KALIMA_BAD_PLACE);

		return false;
	}

	this->Notify(nullptr, lpObj, MSG_KALIMA_OPEN, level + 1, this->m_PortalDuration);

	return true;
}

void CKalima::MonsterDie(LPOBJ lpMonster, LPOBJ lpKiller)
{
	if (this->m_Enabled == false || KALIMA_MAP_RANGE(lpMonster->Map) == 0)
	{
		return;
	}

	g_KundunSeconds.erase(lpMonster->Index);

	this->m_Boss.erase(lpMonster->Index);

	const int level = lpMonster->Map - MAP_KALIMA1;

	if (lpMonster->Class != this->m_Illusion[level] || this->m_NextPortal[level] == false || level + 1 >= KALIMA_LEVELS)
	{
		return;
	}

	// El invocado o la mascota le pasan el mérito a su dueño.
	if (lpKiller->Type != OBJECT_USER && OBJECT_RANGE(lpKiller->SummonIndex) != 0)
	{
		lpKiller = &gObj[lpKiller->SummonIndex];
	}

	if (lpKiller->Type != OBJECT_USER || gObjIsConnectedGP(lpKiller->Index) == 0)
	{
		return;
	}

	// El portal nuevo reemplaza al que tuviera abierto.
	for (size_t n = 0; n < this->m_Portals.size(); n++)
	{
		if (this->m_Portals[n].Owner == lpKiller->Index)
		{
			this->ClosePortal(n, false);

			break;
		}
	}

	if (this->CreatePortal(lpKiller, level + 1, lpMonster->X, lpMonster->Y) != false)
	{
		this->Notify(nullptr, lpKiller, MSG_KALIMA_NEXT, level + 2, this->m_PortalDuration);
	}
}

bool CKalima::CreatePortal(LPOBJ lpOwner, int level, int x, int y)
{
	int px = x;
	int py = y;

	if (gMap[lpOwner->Map].CheckAttr(px, py, 255) != 0)
	{
		px = lpOwner->X;
		py = lpOwner->Y;

		if (gObjGetRandomFreeLocation(lpOwner->Map, &px, &py, 5, 5, 100) == 0)
		{
			return false;
		}
	}

	int index = gObjAddMonster(lpOwner->Map);

	if (OBJECT_RANGE(index) == 0)
	{
		return false;
	}

	LPOBJ lpPortal = &gObj[index];

	lpPortal->PosNum = -1;
	lpPortal->X = px;
	lpPortal->Y = py;
	lpPortal->TX = px;
	lpPortal->TY = py;
	lpPortal->OldX = px;
	lpPortal->OldY = py;
	lpPortal->StartX = px;
	lpPortal->StartY = py;
	lpPortal->Dir = 1;
	lpPortal->Map = lpOwner->Map;

	if (gObjSetMonster(index, this->m_PortalMonster + level) == 0)
	{
		gObjDel(index);

		return false;
	}

	lpPortal->MoveRange = 0;
	lpPortal->DieRegen = 0;
	lpPortal->MaxRegenTime = 0;

	KALIMA_PORTAL portal;

	portal.Index = index;
	portal.Owner = lpOwner->Index;
	memset(portal.OwnerName, 0, sizeof(portal.OwnerName));
	strncpy(portal.OwnerName, lpOwner->Name, sizeof(portal.OwnerName) - 1);
	portal.Level = level;
	portal.Map = lpOwner->Map;
	portal.CreateTime = GetTickCount();
	portal.Entries = 0;
	portal.OwnerEntered = false;

	this->m_Portals.push_back(portal);

	gLog.Output(LOG_GENERAL, "[Kalima] %s abre un portal a Kalima %d en el mapa %d (%d,%d)", lpOwner->Name, level + 1, lpOwner->Map, px, py);

	return true;
}

void CKalima::ClosePortal(size_t n, bool notifyOwner)
{
	KALIMA_PORTAL portal = this->m_Portals[n];

	this->m_Portals.erase(this->m_Portals.begin() + n);

	if (OBJECT_RANGE(portal.Index) != 0 && gObj[portal.Index].Connected != OBJECT_OFFLINE && this->IsPortal(&gObj[portal.Index]) != false)
	{
		GCUserDieSend(&gObj[portal.Index], portal.Index, 0, 0);

		gObjDel(portal.Index);
	}

	if (notifyOwner != false && this->OwnerValid(portal) != false)
	{
		this->Notify(nullptr, &gObj[portal.Owner], MSG_KALIMA_CLOSED, portal.Level + 1);
	}
}

void CKalima::Enter(KALIMA_PORTAL& portal, LPOBJ lpObj)
{
	if (gObjMoveGate(lpObj->Index, this->m_Gate[portal.Level]) == 0)
	{
		return;
	}

	portal.Entries++;

	if (lpObj->Index == portal.Owner)
	{
		portal.OwnerEntered = true;
	}

	gLog.Output(LOG_GENERAL, "[Kalima] %s entra a Kalima %d por el portal de %s (%d de %d)", lpObj->Name, portal.Level + 1, portal.OwnerName, portal.Entries, this->m_PortalMaxEntries);
}

void CKalima::MainProc()
{
	DWORD now = GetTickCount();

	if ((now - this->m_LastProc) < PROC_INTERVAL)
	{
		return;
	}

	this->m_LastProc = now;

	for (size_t n = 0; n < this->m_Portals.size();)
	{
		KALIMA_PORTAL& portal = this->m_Portals[n];

		// El objeto del portal ya no es el nuestro (lo borró otra cosa).
		if (OBJECT_RANGE(portal.Index) == 0 || gObj[portal.Index].Connected == OBJECT_OFFLINE || this->IsPortal(&gObj[portal.Index]) == false || gObj[portal.Index].Map != portal.Map)
		{
			this->m_Portals.erase(this->m_Portals.begin() + n);

			continue;
		}

		const bool owner = this->OwnerValid(portal);

		if (owner == false)
		{
			this->ClosePortal(n, false);

			continue;
		}

		LPOBJ lpPortal = &gObj[portal.Index];
		LPOBJ lpOwner = &gObj[portal.Owner];

		// El dueño cambió de mapa por cualquier vía.  Si entró por su portal
		// y el portal no se cierra con él, sigue abierto para los que faltan.
		if (this->m_CloseOnOwnerLeaveMap != false && portal.OwnerEntered == false && lpOwner->Map != portal.Map)
		{
			this->ClosePortal(n, true);

			continue;
		}

		if (this->m_CloseOnOwnerDeath != false && portal.OwnerEntered == false && (lpOwner->Live == 0 || lpOwner->DieRegen != 0))
		{
			this->ClosePortal(n, true);

			continue;
		}

		if ((now - portal.CreateTime) >= (DWORD)this->m_PortalDuration * 1000)
		{
			this->ClosePortal(n, portal.OwnerEntered == false);

			continue;
		}

		if ((now - portal.CreateTime) < (DWORD)this->m_EnterDelay * 1000)
		{
			n++;

			continue;
		}

		// El último lugar del cupo es del dueño mientras no haya entrado.
		const int reserved = (portal.OwnerEntered == false) ? 1 : 0;

		bool closed = false;

		for (int i = OBJECT_START_USER; i < MAX_OBJECT && closed == false; i++)
		{
			LPOBJ lpObj = &gObj[i];

			if (gObjIsConnectedGP(i) == 0 || lpObj->Map != portal.Map || lpObj->Live == 0 || lpObj->State != OBJECT_PLAYING)
			{
				continue;
			}

			if (lpObj->Teleport != 0 || lpObj->RegenOk != 0 || lpObj->DieRegen != 0 || lpObj->Interface.use != 0)
			{
				continue;
			}

			if (abs(lpObj->X - lpPortal->X) > this->m_EnterRange || abs(lpObj->Y - lpPortal->Y) > this->m_EnterRange)
			{
				continue;
			}

			if (i == portal.Owner)
			{
				if (portal.OwnerEntered != false || (now - portal.CreateTime) < (DWORD)this->m_OwnerEnterDelay * 1000)
				{
					continue;
				}

				if (this->CheckLevel(lpObj, portal.Level, true, &portal) == false)
				{
					continue;
				}

				this->Enter(portal, lpObj);

				if (portal.OwnerEntered != false && this->m_CloseOnOwnerEnter != false)
				{
					closed = true;
				}

				continue;
			}

			// Si el dueño está o no en party se mira en cada intento.
			const bool ownerParty = OBJECT_RANGE(lpOwner->PartyNumber) != 0;
			const bool sameParty = ownerParty && lpObj->PartyNumber == lpOwner->PartyNumber;

			if ((this->m_PortalUse == KALIMA_USE_OWNER_PARTY && sameParty == false) || (this->m_PortalUse == KALIMA_USE_PARTY_OR_ANYONE && ownerParty != false && sameParty == false))
			{
				this->Notify(&portal, lpObj, MSG_KALIMA_PARTY, 0, 0, portal.OwnerName);

				continue;
			}

			if (this->CheckLevel(lpObj, portal.Level, true, &portal) == false)
			{
				continue;
			}

			if (portal.Entries >= this->m_PortalMaxEntries - reserved)
			{
				this->Notify(&portal, lpObj, MSG_KALIMA_FULL);

				continue;
			}

			this->Enter(portal, lpObj);
		}

		if (closed != false || portal.Entries >= this->m_PortalMaxEntries)
		{
			this->ClosePortal(n, false);

			continue;
		}

		n++;
	}
}

// Nivel de Kalima (0 a 5) del que este monstruo es el jefe, o -1.
int CKalima::BossLevel(LPOBJ lpMonster) const
{
	if (this->m_Enabled == false || lpMonster->Type != OBJECT_MONSTER || KALIMA_MAP_RANGE(lpMonster->Map) == 0)
	{
		return -1;
	}

	const int level = lpMonster->Map - MAP_KALIMA1;

	return (lpMonster->Class == this->m_Illusion[level]) ? level : -1;
}

void CKalima::BossSummon(LPOBJ lpMonster, int level)
{
	if (this->m_BossSummonRate <= 0 || (GetLargeRand() % this->m_BossSummonRate) != 0)
	{
		return;
	}

	KALIMA_BOSS& boss = this->m_Boss[lpMonster->Index];

	// Quedan en la cuenta sólo los que siguen vivos.
	boss.Summons.erase(std::remove_if(boss.Summons.begin(), boss.Summons.end(), [](int index)
	{
		return OBJECT_RANGE(index) == 0 || gObj[index].Connected == OBJECT_OFFLINE || gObj[index].Live == 0;
	}), boss.Summons.end());

	if ((int)boss.Summons.size() >= this->m_BossSummonMax)
	{
		return;
	}

	int x = lpMonster->X;
	int y = lpMonster->Y;

	if (gObjGetRandomFreeLocation(lpMonster->Map, &x, &y, 2, 2, 10) == 0)
	{
		return;
	}

	int index = gObjAddMonster(lpMonster->Map);

	if (OBJECT_RANGE(index) == 0)
	{
		return;
	}

	LPOBJ lpSummon = &gObj[index];

	lpSummon->PosNum = -1;
	lpSummon->X = x;
	lpSummon->Y = y;
	lpSummon->TX = x;
	lpSummon->TY = y;
	lpSummon->OldX = x;
	lpSummon->OldY = y;
	lpSummon->StartX = x;
	lpSummon->StartY = y;
	lpSummon->Dir = (BYTE)(GetLargeRand() % 8);
	lpSummon->Map = lpMonster->Map;

	if (gObjSetMonster(index, this->m_BossSummon[level][GetLargeRand() % 2]) == 0)
	{
		gObjDel(index);

		return;
	}

	// No reaparece: se borra al rato, haya muerto o no.
	lpSummon->MaxRegenTime = 24 * 60 * 60 * 1000;
	lpSummon->MonsterDeleteTime = GetTickCount() + (DWORD)this->m_BossSummonLifetime * 1000;

	boss.Summons.push_back(index);
}

bool CKalima::BossAttack(LPOBJ lpMonster)
{
	const int level = this->BossLevel(lpMonster);

	if (level < 0)
	{
		return true;
	}

	DWORD now = GetTickCount();

	KALIMA_BOSS& boss = this->m_Boss[lpMonster->Index];

	if (boss.PauseEnd != 0 && now < boss.PauseEnd)
	{
		return false;
	}

	// En cada ataque elige una de seis cosas (Webzen gObjMonsterMagicAttack):
	// las dos primeras son golpes, y con ellas Kundun malherido pide ayuda.
	switch (GetLargeRand() % 6)
	{
		case 0:
		{
			this->BossSummon(lpMonster, level);

			[[fallthrough]];
		}

		case 1:
		{
			if (lpMonster->Class == this->m_Kundun)
			{
				if (lpMonster->Life < (lpMonster->MaxLife / 5))
				{
					this->BossSummon(lpMonster, level);
				}

				if (lpMonster->Life < (lpMonster->MaxLife / 25))
				{
					this->BossSummon(lpMonster, level);
				}
			}

			break;
		}

		case 2:
		{
			// Las dos inmunidades no se pisan.
			if (now >= boss.PhysicalImmuneEnd)
			{
				boss.MagicImmuneEnd = now + (DWORD)this->m_BossImmuneTime * 1000;
			}

			break;
		}

		case 3:
		{
			if (now >= boss.MagicImmuneEnd)
			{
				boss.PhysicalImmuneEnd = now + (DWORD)this->m_BossImmuneTime * 1000;
			}

			break;
		}
	}

	return true;
}

bool CKalima::BossBlocksAttack(LPOBJ lpMonster, bool skill)
{
	if (this->BossLevel(lpMonster) < 0)
	{
		return false;
	}

	DWORD now = GetTickCount();

	KALIMA_BOSS& boss = this->m_Boss[lpMonster->Index];

	if (boss.PauseEnd != 0 && now < boss.PauseEnd)
	{
		return true;
	}

	if (now < ((skill != false) ? boss.MagicImmuneEnd : boss.PhysicalImmuneEnd))
	{
		return true;
	}

	// Kundun, al recibir un golpe, a veces se detiene: no ataca ni se lo puede
	// dañar por un rato.
	if (lpMonster->Class == this->m_Kundun && this->m_KundunPauseRate > 0 && (GetLargeRand() % this->m_KundunPauseRate) == 0)
	{
		boss.PauseEnd = now + (DWORD)this->m_KundunPauseTime * 1000;
	}

	return false;
}

void CKalima::KundunSecondProc(LPOBJ lpMonster)
{
	if (lpMonster->Class != this->m_Kundun || KALIMA_MAP_RANGE(lpMonster->Map) == 0 || lpMonster->Live == 0)
	{
		return;
	}

	if (this->m_KundunRefillSecond <= 0 && this->m_KundunRefillExtra <= 0)
	{
		return;
	}

	if (lpMonster->Life >= lpMonster->MaxLife)
	{
		g_KundunSeconds.erase(lpMonster->Index);

		return;
	}

	float add = (float)this->m_KundunRefillSecond;

	int& seconds = g_KundunSeconds[lpMonster->Index];

	if (this->m_KundunRefillTime > 0 && this->m_KundunRefillExtra > 0 && ++seconds > this->m_KundunRefillTime)
	{
		seconds = 0;

		add += (float)(GetLargeRand() % this->m_KundunRefillExtra);
	}

	lpMonster->Life = ((lpMonster->Life + add) > lpMonster->MaxLife) ? lpMonster->MaxLife : (lpMonster->Life + add);
}

#endif
