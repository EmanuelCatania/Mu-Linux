#include "stdafx.h"
#include "MinotaurEvent.h"
#include "DSProtocol.h"
#include "Gate.h"
#include "ItemManager.h"
#include "Message.h"
#include "Map.h"
#include "Monster.h"
#include "MonsterSetBase.h"
#include "Notice.h"
#include "ObjectManager.h"
#include "Protocol.h"
#include "ScheduleManager.h"
#include "Utf8Path.h"
#include "Util.h"
#include "ServerInfo.h"
#include "Warehouse.h"
#include "EffectManager.h"
#include "SkillManager.h"

#include <cstring>

#define TOML_EXCEPTIONS 0
#include "tomlplusplus/toml.hpp"

CMinotaurEvent gMinotaurEvent;

// Mensajes de Message_*.txt (con texto incorporado en Message.cpp).
enum
{
	MSG_WARNING = 206,      // abre en %d minuto(s)
	MSG_START = 207,        // empezó, %d minutos
	MSG_END = 208,          // terminó
	MSG_WINNER = 209,       // %s llegó hasta Teseo
	MSG_CLOSED = 210,       // Dédalo: cerrado, abre en %d minuto(s)
	MSG_STORY = 211,        // Dédalo: el pedido de rescate
	MSG_ENTER = 212,        // Dédalo: burbuja al entrar
	MSG_QUIET = 213,        // Teseo fuera del evento
	MSG_REWARD = 214,       // Teseo: premio al inventario
	MSG_REWARD_WAREHOUSE = 215,
	MSG_NO_SPACE = 216,
	MSG_ALREADY = 217,
	MSG_MOVE_BLOCKED = 218,
	MSG_LEVEL = 219,        // Dédalo: nivel mínimo %d
};

namespace
{
	const toml::array kEmptyArray;

	// Las piezas del premio, ordenadas como InventoryInsertItem: primera
	// posición libre recorriendo filas. `map` es una copia de InventoryMap o
	// WarehouseMap (0xFF = libre).
	bool FitAll(std::vector<BYTE> map, int cols, int rows, const std::vector<std::pair<int, int>>& sizes)
	{
		for (const auto& size : sizes)
		{
			bool placed = false;

			for (int y = 0; y < rows && !placed; y++)
			{
				for (int x = 0; x < cols && !placed; x++)
				{
					if (x + size.first > cols || y + size.second > rows)
					{
						continue;
					}

					bool free = true;

					for (int dy = 0; dy < size.second && free; dy++)
					{
						for (int dx = 0; dx < size.first && free; dx++)
						{
							free = map[(y + dy) * cols + (x + dx)] == 0xFF;
						}
					}

					if (!free)
					{
						continue;
					}

					for (int dy = 0; dy < size.second; dy++)
					{
						for (int dx = 0; dx < size.first; dx++)
						{
							map[(y + dy) * cols + (x + dx)] = 0;
						}
					}

					placed = true;
				}
			}

			if (!placed)
			{
				return false;
			}
		}

		return true;
	}
}

CMinotaurEvent::CMinotaurEvent()
{
	this->m_Enabled = false;
	this->m_Map = MAP_RESERVED1;
	this->m_Duration = 30;
	this->m_Warning = 5;
	this->m_StartX = 11;
	this->m_StartY = 245;
	this->m_StartDir = 3;
	this->m_StartSafe = 20;
	this->m_ExitGate = 17;
	this->m_EntryNpc = 221;
	this->m_GoalNpc = 222;
	this->m_MinLevel = 1;
	this->m_RewardLevels = 0;
	this->m_State = MINOTAUR_STATE_BLANK;
	this->m_RemainTime = 0;
	this->m_TargetTime = 0;
	this->m_MinutesLeft = -1;
	this->m_TickCount = GetTickCount();

	memset(this->m_WarehousePending, 0, sizeof(this->m_WarehousePending));
}

void CMinotaurEvent::Load(const char* path)
{
	if (this->m_State == MINOTAUR_STATE_START)
	{
		this->EndEvent();
	}

	this->m_Enabled = false;
	this->m_Schedule.clear();
	this->m_Monsters.clear();
	this->m_RewardItems.clear();
	this->m_State = MINOTAUR_STATE_BLANK;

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
	this->m_Map = t["map"].value_or(MAP_RESERVED1);
	this->m_Duration = t["duration"].value_or(30);
	this->m_Warning = t["warning"].value_or(5);
	this->m_ExitGate = t["exit_gate"].value_or(17);
	this->m_EntryNpc = t["entry_npc"].value_or(221);
	this->m_GoalNpc = t["goal_npc"].value_or(222);
	this->m_MinLevel = t["min_level"].value_or(1);

	if (const toml::array* start = t["start"].as_array(); start && start->size() >= 2)
	{
		this->m_StartX = (*start)[0].value_or(11);
		this->m_StartY = (*start)[1].value_or(245);
		this->m_StartDir = (start->size() >= 3) ? (*start)[2].value_or(3) : 3;
	}

	this->m_StartSafe = t["start_safe"].value_or(20);

	const toml::array* schedule = t["schedule"].as_array();

	for (const toml::node& node : schedule ? *schedule : kEmptyArray)
	{
		MINOTAUR_SCHEDULE s = { -1, -1, -1 };

		if (sscanf(node.value_or(std::string()).c_str(), "%d:%d:%d", &s.Hour, &s.Minute, &s.Second) >= 2)
		{
			s.Second = (s.Second < 0) ? 0 : s.Second;

			this->m_Schedule.push_back(s);
		}
	}

	const toml::array* monsters = t["monsters"].as_array();

	for (const toml::node& node : monsters ? *monsters : kEmptyArray)
	{
		const toml::table* m = node.as_table();

		if (m == nullptr)
		{
			continue;
		}

		MINOTAUR_MONSTER info;

		info.Class = (*m)["monster"].value_or(-1);
		std::string role = (*m)["role"].value_or(std::string("killer"));
		info.Role = (role == "chaser") ? MINOTAUR_ROLE_CHASER : MINOTAUR_ROLE_KILLER;
		info.Regen = (*m)["regen"].value_or(20);
		info.Freeze = (*m)["freeze"].value_or(2);
		info.Slow = (*m)["slow"].value_or(10);
		info.Teleport = (*m)["teleport"].value_or(0);
		info.TeleportMin = 4;
		info.TeleportMax = 8;

		if (const toml::array* range = (*m)["teleport_range"].as_array(); range != nullptr && range->size() == 2)
		{
			info.TeleportMin = (*range)[0].value_or(4);
			info.TeleportMax = (*range)[1].value_or(8);
		}

		info.TeleportMin = (info.TeleportMin < 1) ? 1 : info.TeleportMin;
		info.TeleportMax = (info.TeleportMax < info.TeleportMin) ? info.TeleportMin : info.TeleportMax;

		if (info.Class >= 0)
		{
			this->m_Monsters.push_back(info);
		}
	}

	if (const toml::table* reward = t["reward"].as_table())
	{
		this->m_RewardLevels = (*reward)["levels"].value_or(0);

		const toml::array* items = (*reward)["items"].as_array();

		for (const toml::node& node : items ? *items : kEmptyArray)
		{
			const toml::table* i = node.as_table();

			const toml::array* item = i ? (*i)["item"].as_array() : nullptr;

			if (item == nullptr || item->size() < 2)
			{
				continue;
			}

			MINOTAUR_REWARD_ITEM info;

			info.Index = GET_ITEM((*item)[0].value_or(0), (*item)[1].value_or(0));
			info.Level = (*i)["level"].value_or(0);
			info.Count = (*i)["count"].value_or(1);

			if (info.Count > 0)
			{
				this->m_RewardItems.push_back(info);
			}
		}
	}

	if (this->m_Enabled && !this->m_Schedule.empty())
	{
		this->SetState(MINOTAUR_STATE_EMPTY);
	}

	LogAdd(LOG_BLUE, "[Minotaur] %s (%d horarios, %d monstruos, %d premios)", this->m_Enabled ? "Activo" : "Desactivado", (int)this->m_Schedule.size(), (int)this->m_Monsters.size(), (int)this->m_RewardItems.size());
}

void CMinotaurEvent::MainProc()
{
	if ((GetTickCount() - this->m_TickCount) < 1000)
	{
		return;
	}

	this->m_TickCount = GetTickCount();

	if (this->m_State == MINOTAUR_STATE_BLANK)
	{
		return;
	}

	this->m_RemainTime = (int)difftime(this->m_TargetTime, time(0));

	if (this->m_State == MINOTAUR_STATE_EMPTY)
	{
		this->ProcEmpty();
	}
	else if (this->m_State == MINOTAUR_STATE_START)
	{
		this->ProcStart();
	}
}

void CMinotaurEvent::ProcEmpty()
{
	if (this->m_RemainTime > 0 && this->m_RemainTime <= (this->m_Warning * 60))
	{
		int minutes = this->m_RemainTime / 60;

		if ((this->m_RemainTime % 60) == 0)
		{
			minutes--;
		}

		if (this->m_MinutesLeft != minutes)
		{
			this->m_MinutesLeft = minutes;

			this->NoticeToAll(MSG_WARNING, minutes + 1);
		}
	}

	if (this->m_RemainTime <= 0)
	{
		this->SetState(MINOTAUR_STATE_START);
	}
}

void CMinotaurEvent::ProcStart()
{
	if (this->m_RemainTime <= 0)
	{
		this->EndEvent();

		return;
	}

	this->SendStateToMap(1);

	this->ProcTeleport();
}

// Los que tienen `teleport` saltan cada tanto cerca de un jugador del
// laberinto, con la animación del Teleport del mago: el paquete del skill sale
// en un tick y el salto en el siguiente, para que se llegue a ver.  No saltan
// mientras persiguen a alguien.
void CMinotaurEvent::ProcTeleport()
{
	for (int index : this->m_MonsterIndex)
	{
		if (OBJECT_RANGE(index) == 0)
		{
			continue;
		}

		LPOBJ lpMonster = &gObj[index];

		const MINOTAUR_MONSTER* lpInfo = this->IsEventMonster(lpMonster) ? this->GetMonsterInfo(lpMonster->Class) : nullptr;

		if (lpInfo == nullptr || lpInfo->Teleport <= 0)
		{
			continue;
		}

		MINOTAUR_TELEPORT& state = this->m_Teleport[index];

		if (state.Pending)
		{
			state.Pending = false;

			if (lpMonster->Live != 0 && lpMonster->State == OBJECT_PLAYING && lpMonster->Teleport == 0)
			{
				// El cliente ya lo vio desvanecerse: si el lugar dejó de servir
				// se busca otro, y si no hay, reaparece donde estaba.
				int x = state.X;

				int y = state.Y;

				if (gMap[lpMonster->Map].CheckStandAttr(x, y) == 0 && (OBJECT_RANGE(state.Target) == 0 || this->FindTeleportSpot(&gObj[state.Target], lpInfo, &x, &y) == 0))
				{
					x = lpMonster->X;

					y = lpMonster->Y;
				}

				gObjTeleportMagicUse(index, x, y);
			}

			continue;
		}

		if (GetTickCount() < state.NextTime)
		{
			continue;
		}

		state.NextTime = GetTickCount() + (DWORD)lpInfo->Teleport * 1000;

		if (lpMonster->Live == 0 || lpMonster->State != OBJECT_PLAYING || lpMonster->Teleport != 0 || OBJECT_RANGE(lpMonster->TargetNumber) != 0)
		{
			continue;
		}

		std::vector<int> players;

		for (int n = OBJECT_START_USER; n < MAX_OBJECT; n++)
		{
			if (gObjIsConnectedGP(n) != 0 && this->IsInEvent(&gObj[n]) && gObj[n].Live != 0 && gObj[n].Teleport == 0 && gMap[gObj[n].Map].CheckAttr(gObj[n].X, gObj[n].Y, 1) == 0 && this->NearStart(gObj[n].X, gObj[n].Y) == 0)
			{
				players.push_back(n);
			}
		}

		if (players.empty())
		{
			continue;
		}

		// Si ya hay alguien cerca no salta: lo deja perseguir.
		bool near = false;

		for (int n : players)
		{
			if (gObjCalcDistance(lpMonster, &gObj[n]) <= lpInfo->TeleportMax + 2)
			{
				near = true;

				break;
			}
		}

		if (near)
		{
			continue;
		}

		// Uno de cada tipo por jugador: no va hacia quien ya tiene encima a
		// otro igual.
		std::vector<int> free;

		for (int n : players)
		{
			if (this->PlayerCovered(index, n, lpMonster->Class) == 0)
			{
				free.push_back(n);
			}
		}

		if (free.empty())
		{
			continue;
		}

		LPOBJ lpTarget = &gObj[free[GetLargeRand() % free.size()]];

		int x = 0;

		int y = 0;

		if (this->FindTeleportSpot(lpTarget, lpInfo, &x, &y) == 0)
		{
			continue;
		}

		gSkillManager.GCSkillAttackSend(lpMonster, SKILL_TELEPORT, index, 1);

		state.Pending = true;
		state.X = x;
		state.Y = y;
		state.Target = lpTarget->Index;
	}
}

// Cerca de la entrada no salta nadie: es donde aparecen todos al entrar y al
// revivir.
bool CMinotaurEvent::NearStart(int x, int y) const
{
	return abs(x - this->m_StartX) <= this->m_StartSafe && abs(y - this->m_StartY) <= this->m_StartSafe;
}

// Otro monstruo del mismo tipo ya está con ese jugador: lo persigue, está cerca
// o va a saltar hacia él.
bool CMinotaurEvent::PlayerCovered(int index, int player, int monsterClass) const
{
	for (int other : this->m_MonsterIndex)
	{
		if (other == index || OBJECT_RANGE(other) == 0)
		{
			continue;
		}

		LPOBJ lpOther = &gObj[other];

		if (lpOther->Class != monsterClass || lpOther->Live == 0)
		{
			continue;
		}

		if (lpOther->TargetNumber == player)
		{
			return true;
		}

		const MINOTAUR_MONSTER* lpInfo = this->GetMonsterInfo(lpOther->Class);

		if (lpInfo != nullptr && gObjCalcDistance(lpOther, &gObj[player]) <= lpInfo->TeleportMax + 2)
		{
			return true;
		}

		std::map<int, MINOTAUR_TELEPORT>::const_iterator it = this->m_Teleport.find(other);

		if (it != this->m_Teleport.end() && it->second.Pending && it->second.Target == player)
		{
			return true;
		}
	}

	return false;
}

bool CMinotaurEvent::FindTeleportSpot(LPOBJ lpTarget, const MINOTAUR_MONSTER* lpInfo, int* x, int* y) const
{
	for (int attempt = 0; attempt < 40; attempt++)
	{
		int dist = lpInfo->TeleportMin + (int)(GetLargeRand() % (DWORD)(lpInfo->TeleportMax - lpInfo->TeleportMin + 1));

		int dx = (int)(GetLargeRand() % (DWORD)(dist * 2 + 1)) - dist;

		int dy = (GetLargeRand() % 2) ? dist : -dist;

		if (GetLargeRand() % 2)
		{
			std::swap(dx, dy);
		}

		int tx = lpTarget->X + dx;

		int ty = lpTarget->Y + dy;

		if (tx < 0 || ty < 0 || tx > 255 || ty > 255)
		{
			continue;
		}

		// Sólo suelo libre (CheckStandAttr: sin pared, vacío ni nadie parado)
		// y fuera de la zona segura.
		if (gMap[lpTarget->Map].CheckAttr(tx, ty, 1) != 0 || gMap[lpTarget->Map].CheckStandAttr(tx, ty) == 0 || this->NearStart(tx, ty) != 0)
		{
			continue;
		}

		*x = tx;

		*y = ty;

		return true;
	}

	return false;
}

void CMinotaurEvent::SetState(int state)
{
	this->m_State = state;

	if (state == MINOTAUR_STATE_EMPTY)
	{
		this->m_MinutesLeft = -1;

		this->CheckSync();
	}
	else if (state == MINOTAUR_STATE_START)
	{
		this->m_Winners.clear();

		this->m_RemainTime = this->m_Duration * 60;

		this->m_TargetTime = (int)(time(0) + this->m_RemainTime);

		this->SpawnMonsters();

		this->NoticeToAll(MSG_START, this->m_Duration);

		this->SendStateToMap(1);

		LogAdd(LOG_EVENT, "[Minotaur] Empieza (%d minutos, %d monstruos)", this->m_Duration, (int)this->m_MonsterIndex.size());
	}
}

void CMinotaurEvent::CheckSync()
{
	CScheduleManager ScheduleManager;

	for (const MINOTAUR_SCHEDULE& s : this->m_Schedule)
	{
		ScheduleManager.AddSchedule(-1, -1, -1, s.Hour, s.Minute, s.Second, -1);
	}

	CTime ScheduleTime;

	if (ScheduleManager.GetSchedule(&ScheduleTime) == 0)
	{
		this->m_State = MINOTAUR_STATE_BLANK;

		return;
	}

	this->m_TargetTime = (int)ScheduleTime.GetTime();

	this->m_RemainTime = (int)difftime(this->m_TargetTime, time(0));
}

void CMinotaurEvent::StartNow()
{
	if (this->m_State == MINOTAUR_STATE_START)
	{
		return;
	}

	this->SetState(MINOTAUR_STATE_START);
}

void CMinotaurEvent::StopNow()
{
	if (this->m_State == MINOTAUR_STATE_START)
	{
		this->EndEvent();
	}
}

void CMinotaurEvent::EndEvent()
{
	this->NoticeToAll(MSG_END, 0);

	this->SendStateToMap(0);

	this->ClearMonsters();

	// Quien quedó adentro vuelve a Lorencia.
	for (int n = OBJECT_START_USER; n < MAX_OBJECT; n++)
	{
		if (gObjIsConnectedGP(n) != 0 && gObj[n].Map == this->m_Map && gObj[n].Authority != 32)
		{
			gObjMoveGate(n, this->m_ExitGate);
		}
	}

	LogAdd(LOG_EVENT, "[Minotaur] Termina (%d llegaron a Teseo)", (int)this->m_Winners.size());

	this->m_State = MINOTAUR_STATE_EMPTY;

	this->SetState(MINOTAUR_STATE_EMPTY);
}

void CMinotaurEvent::SpawnMonsters()
{
	this->ClearMonsters();

	for (int n = 0; n < gMonsterSetBase.m_count; n++)
	{
		MONSTER_SET_BASE_INFO* lpInfo = &gMonsterSetBase.m_MonsterSetBaseInfo[n];

		const MINOTAUR_MONSTER* lpMonster = this->GetMonsterInfo(lpInfo->MonsterClass);

		if (lpInfo->Type != 4 || lpInfo->Map != this->m_Map || lpMonster == nullptr)
		{
			continue;
		}

		int index = gObjAddMonster(lpInfo->Map);

		if (OBJECT_RANGE(index) == 0)
		{
			continue;
		}

		if (gObjSetPosMonster(index, n) == 0 || gObjSetMonster(index, lpInfo->MonsterClass) == 0)
		{
			gObjDel(index);

			continue;
		}

		// El chaser vuelve a su lugar `regen` segundos después de morir; los
		// killers no mueren.
		gObj[index].MaxRegenTime = ((lpMonster->Role == MINOTAUR_ROLE_CHASER) ? lpMonster->Regen : (this->m_Duration * 60)) * 1000;

		this->m_MonsterIndex.push_back(index);

		if (lpMonster->Teleport > 0)
		{
			// El primer salto no es enseguida: deja arrancar el evento.
			this->m_Teleport[index] = { GetTickCount() + (DWORD)lpMonster->Teleport * 1000, false, 0, 0, -1 };
		}
	}
}

void CMinotaurEvent::ClearMonsters()
{
	for (int index : this->m_MonsterIndex)
	{
		if (OBJECT_RANGE(index) != 0 && gObj[index].Type == OBJECT_MONSTER && this->GetMonsterInfo(gObj[index].Class) != nullptr)
		{
			gObjDel(index);
		}
	}

	this->m_MonsterIndex.clear();

	this->m_Teleport.clear();
}

const MINOTAUR_MONSTER* CMinotaurEvent::GetMonsterInfo(int Class) const
{
	for (const MINOTAUR_MONSTER& info : this->m_Monsters)
	{
		if (info.Class == Class)
		{
			return &info;
		}
	}

	return nullptr;
}

bool CMinotaurEvent::IsInEvent(LPOBJ lpObj) const
{
	return this->m_State == MINOTAUR_STATE_START && lpObj->Type == OBJECT_USER && lpObj->Map == this->m_Map;
}

bool CMinotaurEvent::IsEventMonster(LPOBJ lpObj) const
{
	return lpObj->Type == OBJECT_MONSTER && lpObj->Map == this->m_Map && this->GetMonsterInfo(lpObj->Class) != nullptr;
}

bool CMinotaurEvent::MonsterHit(LPOBJ lpMonster, LPOBJ lpTarget, int* damage)
{
	if (lpTarget->Type != OBJECT_USER || this->IsEventMonster(lpMonster) == 0)
	{
		return false;
	}

	const MINOTAUR_MONSTER* lpInfo = this->GetMonsterInfo(lpMonster->Class);

	if (lpInfo->Role == MINOTAUR_ROLE_KILLER)
	{
		*damage = (int)(lpTarget->Life + lpTarget->AddLife) + 1;

		return true;
	}

	// Chaser: no lastima, congela y deja lento.
	*damage = 0;

	if (lpInfo->Freeze > 0)
	{
		gEffectManager.AddEffect(lpTarget, 0, EFFECT_ICE_ARROW, lpInfo->Freeze, 0, 0, 0, 0);
	}

	if (lpInfo->Slow > 0)
	{
		gEffectManager.AddEffect(lpTarget, 0, EFFECT_ICE, lpInfo->Slow, 0, 0, 0, 0);
	}

	return true;
}

void CMinotaurEvent::AfterMonsterHit(LPOBJ lpMonster, LPOBJ lpTarget)
{
	const MINOTAUR_MONSTER* lpInfo = this->IsEventMonster(lpMonster) ? this->GetMonsterInfo(lpMonster->Class) : nullptr;

	if (lpInfo == nullptr || lpInfo->Role != MINOTAUR_ROLE_CHASER || lpMonster->Live == 0)
	{
		return;
	}

	// Muere sin dar experiencia: lo mismo que CharacterLifeCheck con un
	// monstruo, sin el reparto. Vuelve solo (MaxRegenTime).
	lpMonster->Life = 0;
	lpMonster->Live = 0;
	lpMonster->State = OBJECT_DYING;
	lpMonster->RegenTime = GetTickCount();
	lpMonster->DieRegen = 1;
	lpMonster->PathCount = 0;

	GCUserDieSend(lpMonster, lpMonster->Index, 0, lpTarget->Index);
}

void CMinotaurEvent::SendState(int aIndex, BYTE state)
{
	PMSG_MINOTAUR_STATE_SEND pMsg;

	pMsg.header.set(0x0B, sizeof(pMsg));

	pMsg.state = state;

	pMsg.event = MINOTAUR_EVENT_INDEX;

	pMsg.time = (WORD)((this->m_RemainTime > 0) ? this->m_RemainTime : 0);

	DataSend(aIndex, (BYTE*)&pMsg, pMsg.header.size);
}

void CMinotaurEvent::SendStateToMap(BYTE state)
{
	for (int n = OBJECT_START_USER; n < MAX_OBJECT; n++)
	{
		if (gObjIsConnectedGP(n) != 0 && gObj[n].Map == this->m_Map)
		{
			this->SendState(n, state);
		}
	}
}

void CMinotaurEvent::NoticeToAll(int message, int value)
{
	for (int n = OBJECT_START_USER; n < MAX_OBJECT; n++)
	{
		if (gObjIsConnectedGP(n) != 0)
		{
			gNotice.GCNoticeSend(n, 0, gMessage.GetTextMessage(message, gObj[n].Lang), value);
		}
	}
}

void CMinotaurEvent::Say(LPOBJ lpNpc, LPOBJ lpObj, int message, int value)
{
	char text[256];

	snprintf(text, sizeof(text), gMessage.GetTextMessage(message, lpObj->Lang), value);

	GCChatTargetSend(lpObj, lpNpc->Index, text);
}

std::string CMinotaurEvent::Key(LPOBJ lpObj) const
{
	return std::string(lpObj->Account) + "/" + lpObj->Name;
}

bool CMinotaurEvent::NpcTalk(LPOBJ lpNpc, LPOBJ lpObj)
{
	if (!this->m_Enabled || this->m_State == MINOTAUR_STATE_BLANK)
	{
		return false;
	}

	if (lpNpc->Class == this->m_EntryNpc)
	{
		gNotice.GCNoticeSend(lpObj->Index, 1, gMessage.GetTextMessage(MSG_STORY, lpObj->Lang));

		if (this->m_State != MINOTAUR_STATE_START)
		{
			int minutes = (this->m_RemainTime + 59) / 60;

			this->Say(lpNpc, lpObj, MSG_CLOSED, (minutes < 1) ? 1 : minutes);

			return true;
		}

		if (lpObj->Level < this->m_MinLevel)
		{
			this->Say(lpNpc, lpObj, MSG_LEVEL, this->m_MinLevel);

			return true;
		}

		this->Say(lpNpc, lpObj, MSG_ENTER);

		this->EnterLabyrinth(lpObj);

		return true;
	}

	if (lpNpc->Class == this->m_GoalNpc)
	{
		if (this->m_State != MINOTAUR_STATE_START || lpObj->Map != this->m_Map)
		{
			this->Say(lpNpc, lpObj, MSG_QUIET);

			return true;
		}

		this->GiveReward(lpNpc, lpObj);

		return true;
	}

	return false;
}

void CMinotaurEvent::EnterLabyrinth(LPOBJ lpObj)
{
	int x = this->m_StartX;

	int y = this->m_StartY;

	gObjGetRandomFreeLocation(this->m_Map, &x, &y, 1, 1, 10);

	gObjTeleport(lpObj->Index, this->m_Map, x, y);

	this->SendState(lpObj->Index, 1);
}

bool CMinotaurEvent::GetRespawnLocation(LPOBJ lpObj, int* map, int* x, int* y, int* dir)
{
	if (this->m_State != MINOTAUR_STATE_START || lpObj->Map != this->m_Map)
	{
		return false;
	}

	*map = this->m_Map;
	*x = this->m_StartX;
	*y = this->m_StartY;
	*dir = this->m_StartDir;

	return true;
}

bool CMinotaurEvent::UserDieProc(LPOBJ lpObj)
{
	return this->IsInEvent(lpObj);
}

bool CMinotaurEvent::CheckMoveBlocked(LPOBJ lpObj)
{
	if (this->IsInEvent(lpObj) == 0 || lpObj->Authority == 32)
	{
		return false;
	}

	gNotice.GCNoticeSend(lpObj->Index, 1, gMessage.GetTextMessage(MSG_MOVE_BLOCKED, lpObj->Lang));

	return true;
}

bool CMinotaurEvent::CheckTeleportBlocked(LPOBJ lpObj)
{
	return this->IsInEvent(lpObj) != 0 && lpObj->Authority != 32;
}

// ---------------------------------------------------------------------------
// Premio

bool CMinotaurEvent::InventoryFits(LPOBJ lpObj) const
{
	std::vector<std::pair<int, int>> sizes;

	for (const MINOTAUR_REWARD_ITEM& reward : this->m_RewardItems)
	{
		ITEM_INFO info;

		if (gItemManager.GetInfo(reward.Index, &info) == 0)
		{
			continue;
		}

		for (int n = 0; n < reward.Count; n++)
		{
			sizes.push_back({ info.Width, info.Height });
		}
	}

	int cells = gItemManager.GetInventoryMaxValue(lpObj) - INVENTORY_WEAR_SIZE;

	std::vector<BYTE> map(lpObj->InventoryMap, lpObj->InventoryMap + cells);

	return FitAll(map, 8, cells / 8, sizes);
}

bool CMinotaurEvent::WarehouseFits(LPOBJ lpObj) const
{
	std::vector<std::pair<int, int>> sizes;

	for (const MINOTAUR_REWARD_ITEM& reward : this->m_RewardItems)
	{
		ITEM_INFO info;

		if (gItemManager.GetInfo(reward.Index, &info) == 0)
		{
			continue;
		}

		for (int n = 0; n < reward.Count; n++)
		{
			sizes.push_back({ info.Width, info.Height });
		}
	}

	std::vector<BYTE> map(lpObj->WarehouseMap, lpObj->WarehouseMap + WAREHOUSE_SIZE);

	return FitAll(map, 8, WAREHOUSE_SIZE / 8, sizes);
}

void CMinotaurEvent::CreateRewardItems(LPOBJ lpObj, BYTE target)
{
	for (const MINOTAUR_REWARD_ITEM& reward : this->m_RewardItems)
	{
		for (int n = 0; n < reward.Count; n++)
		{
			GDCreateItemSend(lpObj->Index, target, 0, 0, reward.Index, (BYTE)reward.Level, 0, 0, 0, 0, -1, 0);
		}
	}
}

void CMinotaurEvent::GiveLevels(LPOBJ lpObj)
{
	for (int n = 0; n < this->m_RewardLevels && lpObj->Level < gServerInfo.m_MaxCharacterLevel; n++)
	{
		DWORD need = (lpObj->NextExperience > lpObj->Experience) ? (lpObj->NextExperience - lpObj->Experience) : 1;

		gObjectManager.CharacterLevelUp(lpObj, need, 1, EXPERIENCE_COMMON);
	}
}

void CMinotaurEvent::GiveReward(LPOBJ lpNpc, LPOBJ lpObj)
{
	if (this->m_Winners.count(this->Key(lpObj)) != 0)
	{
		this->Say(lpNpc, lpObj, MSG_ALREADY);

		return;
	}

	if (this->m_WarehouseLoading.count(lpObj->Index) != 0 || this->m_WarehousePending[lpObj->Index] > 0)
	{
		return;
	}

	if (this->InventoryFits(lpObj))
	{
		this->CreateRewardItems(lpObj, 0xEB);

		this->FinishReward(lpObj, lpNpc, MSG_REWARD);

		return;
	}

	// No entra en el inventario: se carga el baúl sin abrirlo y se prueba ahí.
	if (lpObj->LoadWarehouse != 0)
	{
		this->OnWarehouseLoaded(lpObj);

		return;
	}

	this->m_WarehouseLoading.insert(lpObj->Index);

	gWarehouse.GDWarehouseItemSend(lpObj->Index, lpObj->Account);
}

bool CMinotaurEvent::IsLoadingWarehouse(LPOBJ lpObj) const
{
	return this->m_WarehouseLoading.count(lpObj->Index) != 0;
}

void CMinotaurEvent::OnWarehouseLoaded(LPOBJ lpObj)
{
	const bool silent = this->m_WarehouseLoading.erase(lpObj->Index) != 0;

	LPOBJ lpNpc = nullptr;

	for (int n = 0; n < MAX_VIEWPORT && lpNpc == nullptr; n++)
	{
		int index = lpObj->VpPlayer2[n].index;

		if (OBJECT_RANGE(index) != 0 && gObj[index].Class == this->m_GoalNpc && gObj[index].Type == OBJECT_NPC)
		{
			lpNpc = &gObj[index];
		}
	}

	if (this->m_State != MINOTAUR_STATE_START || this->m_Winners.count(this->Key(lpObj)) != 0)
	{
		if (silent)
		{
			lpObj->LoadWarehouse = 0;
		}

		return;
	}

	if (this->WarehouseFits(lpObj) == 0)
	{
		if (silent)
		{
			lpObj->LoadWarehouse = 0;
		}

		gNotice.GCNoticeSend(lpObj->Index, 1, gMessage.GetTextMessage(MSG_NO_SPACE, lpObj->Lang));

		return;
	}

	int count = 0;

	for (const MINOTAUR_REWARD_ITEM& reward : this->m_RewardItems)
	{
		count += reward.Count;
	}

	// Mientras se crean, el baúl queda cargado; al llegar el último se guarda
	// y, si lo cargó el evento, se descarga (OnWarehouseItemCreated).
	this->m_WarehousePending[lpObj->Index] = silent ? count : -count;

	this->CreateRewardItems(lpObj, 0xEA);

	this->FinishReward(lpObj, lpNpc, MSG_REWARD_WAREHOUSE);
}

void CMinotaurEvent::OnWarehouseItemCreated(LPOBJ lpObj, CItem& item)
{
	int& pending = this->m_WarehousePending[lpObj->Index];

	if (pending == 0 || lpObj->LoadWarehouse == 0)
	{
		return;
	}

	gItemManager.WarehouseInsertItem(lpObj->Index, item);

	const bool silent = pending > 0;

	pending += silent ? -1 : 1;

	if (pending != 0)
	{
		return;
	}

	gWarehouse.GDWarehouseItemSaveSend(lpObj->Index);

	if (silent)
	{
		lpObj->LoadWarehouse = 0;
	}
	else
	{
		gWarehouse.GCWarehouseListSend(lpObj);
	}
}

void CMinotaurEvent::FinishReward(LPOBJ lpObj, LPOBJ lpNpc, int message)
{
	this->m_Winners.insert(this->Key(lpObj));

	this->GiveLevels(lpObj);

	if (lpNpc != nullptr)
	{
		GCChatTargetSend(lpObj, lpNpc->Index, gMessage.GetTextMessage(message, lpObj->Lang));
	}
	else
	{
		gNotice.GCNoticeSend(lpObj->Index, 1, gMessage.GetTextMessage(message, lpObj->Lang));
	}

	for (int n = OBJECT_START_USER; n < MAX_OBJECT; n++)
	{
		if (gObjIsConnectedGP(n) != 0)
		{
			gNotice.GCNoticeSend(n, 0, gMessage.GetTextMessage(MSG_WINNER, gObj[n].Lang), lpObj->Name);
		}
	}

	LogAdd(LOG_EVENT, "[Minotaur] [%s][%s] Llegó hasta Teseo (%s)", lpObj->Account, lpObj->Name, (message == MSG_REWARD) ? "inventario" : "baúl");
}
