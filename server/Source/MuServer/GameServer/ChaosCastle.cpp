#include "stdafx.h"
#include "ChaosCastle.h"
#include "DSProtocol.h"
#include "ItemSet.h"

#if MU_VERSION >= MU_VERSION_098

#include "EventSpawnMonster.h"
#include "Guild.h"
#include "ItemBagManager.h"
#include "ItemManager.h"
#include "Map.h"
#include "Message.h"
#include "Monster.h"
#include "MonsterSetBase.h"
#include "Notice.h"
#include "ObjectManager.h"
#include "Protocol.h"
#include "RandomManager.h"
#include "ReadScript.h"
#include "ScheduleManager.h"
#include "ServerInfo.h"
#include "TextField.h"
#include "Util.h"

// Diferencias con el ChaosCastle.cpp de SSeMU 2.1.7, que sirvió de referencia:
//  - DelCenterHollowZone llamaba SetAttr: los pozos del centro no se cerraban
//    nunca y, tras el primer evento, quedaban abiertos en la sala de espera.
//  - Sin el séptimo castillo (gate 272, inalcanzable con seis niveles).
//  - Experiencia del castillo 2 corregida en el .dat (decía 1500/100).
//  - El C1:AF:02 ponía al jugador en cualquier coordenada que mandara el
//    cliente.  Acá sólo se acepta si es un hueco del server y está cerca: el
//    único efecto posible es caerse.
//  - Los empujones se aplican sin pasar por CGPositionRecv (que con MoveCheck
//    los rechazaba) y no meten al jugador adentro de una pared.
//  - Los minutos del C1:91 van en dos bytes (SSeMU sólo llenaba el bajo).

CChaosCastle gChaosCastle;

namespace
{
	// Valores de SSeMU, por si falta Event/ChaosCastle.dat (Data/ es un volumen
	// en Docker y un .dat nuevo no llega solo).
	const int kDefaultExperience[MAX_CC_LEVEL][2] = { { 1000, 500 }, { 1500, 1000 }, { 2000, 1500 }, { 2500, 2000 }, { 3000, 2500 }, { 3500, 3000 } };

	const int kDefaultRequiredLevel[MAX_CC_LEVEL][4] = {
		{ 15, 49, 15, 29 }, { 50, 119, 30, 99 }, { 120, 179, 100, 159 },
		{ 180, 239, 160, 219 }, { 240, 299, 220, 279 }, { 300, 99999, 280, 99999 },
	};

	const int kDefaultEnterMoney[MAX_CC_LEVEL] = { 25000, 80000, 150000, 250000, 400000, 650000 };

	// Premio del ganador: joyas por nivel y, del castillo 2 en adelante, una
	// Box of Kundun +1..+5.  El item ancient del original va aparte, desde la
	// 0.99 (GiveUserRewardItem, Data/Items/Sets.toml).
	// Si el evento arrancó con un solo jugador sólo se dan Bless y Soul.
	const int kDefaultReward[MAX_CC_LEVEL][4] = {
		{ 1, 1, 1, 0 }, { 1, 1, 0, 1 }, { 1, 1, 0, 2 },
		{ 1, 1, 0, 3 }, { 1, 2, 0, 4 }, { 1, 2, 0, 5 },
	};

	const int kEnterGate[MAX_CC_LEVEL] = { 82, 83, 84, 85, 86, 87 };

	// Devias: adonde van todos cuando el castillo se vacía.
	const int kExitGate = 22;

	// Total de jugadores + monstruos que hace caer cada anillo.
	const int kStageThreshold[4] = { 0, 40, 30, 20 };
}

CChaosCastle::CChaosCastle()
{
	for (int n = 0; n < MAX_CC_LEVEL; n++)
	{
		CHAOS_CASTLE_LEVEL* lpLevel = &this->m_ChaosCastleLevel[n];

		lpLevel->Level = n;

		lpLevel->State = CC_STATE_BLANK;

		lpLevel->Map = (MAP_CHAOS_CASTLE1 + n);

		lpLevel->RemainTime = 0;

		lpLevel->TargetTime = 0;

		lpLevel->TickCount = GetTickCount();

		lpLevel->EnterEnabled = 0;

		lpLevel->MinutesLeft = -1;

		lpLevel->TimeCount = 0;

		lpLevel->Stage = 0;

		lpLevel->MaxMonster = 0;

		lpLevel->WinnerIndex = -1;

		lpLevel->StartUserCount = 0;

		this->CleanUser(lpLevel);

		this->CleanMonster(lpLevel);
	}

	this->m_WarningTime = 5;

	this->m_NotifyTime = 1;

	this->m_EventTime = 10;

	this->m_CloseTime = 4;

	memcpy(this->m_ChaosCastleExperienceTable, kDefaultExperience, sizeof(this->m_ChaosCastleExperienceTable));

	memcpy(this->m_ChaosCastleRequiredLevel, kDefaultRequiredLevel, sizeof(this->m_ChaosCastleRequiredLevel));

	memcpy(this->m_ChaosCastleEnterMoney, kDefaultEnterMoney, sizeof(this->m_ChaosCastleEnterMoney));

	memcpy(this->m_ChaosCastleReward, kDefaultReward, sizeof(this->m_ChaosCastleReward));
}

CChaosCastle::~CChaosCastle()
{

}

void CChaosCastle::Init()
{
	for (int n = 0; n < MAX_CC_LEVEL; n++)
	{
		if (gServerInfo.m_ChaosCastleEvent == 0)
		{
			this->SetState(&this->m_ChaosCastleLevel[n], CC_STATE_BLANK);
		}
		else
		{
			this->SetState(&this->m_ChaosCastleLevel[n], CC_STATE_EMPTY);
		}
	}
}

void CChaosCastle::Load(const char* path)
{
	FILE* file = 0;

	if (fopen_s(&file, path, "r") != 0 || file == 0)
	{
		LogAdd(LOG_EVENT, "[Chaos Castle] Falta %s: quedan los horarios vacíos y las tablas de SSeMU", path);

		this->m_ChaosCastleStartTime.clear();

		return;
	}

	fclose(file);

	CReadScript* lpReadScript = new CReadScript;

	if (lpReadScript == NULL)
	{
		ErrorMessageBox(READ_SCRIPT_ALLOC_ERROR, path);

		return;
	}

	if (!lpReadScript->Load(path))
	{
		ErrorMessageBox(READ_SCRIPT_FILE_ERROR, path);

		delete lpReadScript;

		return;
	}

	this->m_ChaosCastleStartTime.clear();

	memcpy(this->m_ChaosCastleExperienceTable, kDefaultExperience, sizeof(this->m_ChaosCastleExperienceTable));

	memcpy(this->m_ChaosCastleRequiredLevel, kDefaultRequiredLevel, sizeof(this->m_ChaosCastleRequiredLevel));

	memcpy(this->m_ChaosCastleEnterMoney, kDefaultEnterMoney, sizeof(this->m_ChaosCastleEnterMoney));

	memcpy(this->m_ChaosCastleReward, kDefaultReward, sizeof(this->m_ChaosCastleReward));

	try
	{
		eTokenResult token;

		while (true)
		{
			token = lpReadScript->GetToken();

			if (token == TOKEN_END || token == TOKEN_END_SECTION)
			{
				break;
			}

			int section = lpReadScript->GetNumber();

			while (true)
			{
				token = lpReadScript->GetToken();

				if (token == TOKEN_END || token == TOKEN_END_SECTION)
				{
					break;
				}

				if (section == 0)
				{
					this->m_WarningTime = lpReadScript->GetNumber();

					this->m_NotifyTime = lpReadScript->GetAsNumber();

					this->m_EventTime = lpReadScript->GetAsNumber();

					this->m_CloseTime = lpReadScript->GetAsNumber();
				}
				else if (section == 1)
				{
					CHAOS_CASTLE_START_TIME info;

					info.Year = lpReadScript->GetNumber();

					info.Month = lpReadScript->GetAsNumber();

					info.Day = lpReadScript->GetAsNumber();

					info.DayOfWeek = lpReadScript->GetAsNumber();

					info.Hour = lpReadScript->GetAsNumber();

					info.Minute = lpReadScript->GetAsNumber();

					info.Second = lpReadScript->GetAsNumber();

					this->m_ChaosCastleStartTime.push_back(info);
				}
				else if (section == 2)
				{
					int level = lpReadScript->GetNumber();

					int value1 = lpReadScript->GetAsNumber();

					int value2 = lpReadScript->GetAsNumber();

					if (CC_LEVEL_RANGE(level) != 0)
					{
						this->m_ChaosCastleExperienceTable[level][0] = value1;

						this->m_ChaosCastleExperienceTable[level][1] = value2;
					}
				}
				else if (section == 3)
				{
					int level = lpReadScript->GetNumber();

					int value[4];

					for (int n = 0; n < 4; n++)
					{
						value[n] = lpReadScript->GetAsNumber();
					}

					if (CC_LEVEL_RANGE(level) != 0)
					{
						memcpy(this->m_ChaosCastleRequiredLevel[level], value, sizeof(value));
					}
				}
				else if (section == 4)
				{
					int level = lpReadScript->GetNumber();

					int money = lpReadScript->GetAsNumber();

					if (CC_LEVEL_RANGE(level) != 0)
					{
						this->m_ChaosCastleEnterMoney[level] = ((money < 0) ? 0 : money);
					}
				}
				else if (section == 5)
				{
					int level = lpReadScript->GetNumber();

					int value[4];

					for (int n = 0; n < 4; n++)
					{
						value[n] = lpReadScript->GetAsNumber();
					}

					if (CC_LEVEL_RANGE(level) != 0)
					{
						memcpy(this->m_ChaosCastleReward[level], value, sizeof(value));
					}
				}
			}
		}
	}
	catch (...)
	{
		ErrorMessageBox(lpReadScript->GetError());
	}

	delete lpReadScript;
}

void CChaosCastle::MainProc()
{
	for (int n = 0; n < MAX_CC_LEVEL; n++)
	{
		CHAOS_CASTLE_LEVEL* lpLevel = &this->m_ChaosCastleLevel[n];

		if ((GetTickCount() - lpLevel->TickCount) < 1000)
		{
			continue;
		}

		lpLevel->TickCount = GetTickCount();

		lpLevel->RemainTime = (int)difftime(lpLevel->TargetTime, time(0));

		switch (lpLevel->State)
		{
			case CC_STATE_EMPTY:
			{
				this->ProcState_EMPTY(lpLevel);

				break;
			}

			case CC_STATE_STAND:
			{
				this->ProcState_STAND(lpLevel);

				break;
			}

			case CC_STATE_START:
			{
				this->ProcState_START(lpLevel);

				break;
			}

			case CC_STATE_CLEAN:
			{
				this->ProcState_CLEAN(lpLevel);

				break;
			}
		}

		this->CheckDelayScore(lpLevel);
	}
}

void CChaosCastle::SendTimeCount(CHAOS_CASTLE_LEVEL* lpLevel, int type, bool everyone)
{
	if (lpLevel->RemainTime <= 0 || lpLevel->RemainTime > 30 || lpLevel->TimeCount != 0)
	{
		return;
	}

	PMSG_TIME_COUNT_SEND pMsg;

	pMsg.header.set(0x92, sizeof(pMsg));

	pMsg.type = type;

	if (everyone)
	{
		DataSendAll((BYTE*)&pMsg, pMsg.header.size);
	}
	else
	{
		this->DataSendToAll(lpLevel, (BYTE*)&pMsg, pMsg.header.size);
	}

	lpLevel->TimeCount = 1;
}

void CChaosCastle::ProcState_EMPTY(CHAOS_CASTLE_LEVEL* lpLevel)
{
	if (lpLevel->RemainTime > 0 && lpLevel->RemainTime <= (this->m_WarningTime * 60))
	{
		this->CheckUser(lpLevel);

		int minutes = lpLevel->RemainTime / 60;

		if ((lpLevel->RemainTime % 60) == 0)
		{
			minutes--;
		}

		if (lpLevel->MinutesLeft != minutes)
		{
			lpLevel->MinutesLeft = minutes;

			if (lpLevel->Level == 0)
			{
				gNotice.GCNoticeSendToAll(0, 116, (lpLevel->MinutesLeft + 1));
			}
		}

		lpLevel->EnterEnabled = 1;
	}

	// 10: la entrada está abierta; va a todo el server (los de afuera también).
	this->SendTimeCount(lpLevel, 10, true);

	if (lpLevel->RemainTime <= 0)
	{
		if (lpLevel->Level == 0)
		{
			gNotice.GCNoticeSendToAll(0, 117);
		}

		this->NoticeSendToAll(lpLevel, 1, 118, (lpLevel->Level + 1), this->m_NotifyTime);

		this->SetState(lpLevel, CC_STATE_STAND);
	}
}

void CChaosCastle::ProcState_STAND(CHAOS_CASTLE_LEVEL* lpLevel)
{
	this->CheckUser(lpLevel);

	if (this->GetUserCount(lpLevel) < ((gServerInfo.m_ChaosCastleMinUser < 1) ? 1 : gServerInfo.m_ChaosCastleMinUser))
	{
		LogAdd(LOG_EVENT, "[Chaos Castle] (%d) Not enough users", (lpLevel->Level + 1));

		this->NoticeSendToAll(lpLevel, 0, 121);

		this->SetState(lpLevel, CC_STATE_EMPTY);

		return;
	}

	this->SendTimeCount(lpLevel, 11, false);

	if (lpLevel->RemainTime <= 0)
	{
		this->NoticeSendToAll(lpLevel, 0, 119);

		this->SetState(lpLevel, CC_STATE_START);
	}
}

void CChaosCastle::ProcState_START(CHAOS_CASTLE_LEVEL* lpLevel)
{
	this->CheckUser(lpLevel);

	if (this->GetUserCount(lpLevel) == 0)
	{
		LogAdd(LOG_EVENT, "[Chaos Castle] (%d) Not enough users", (lpLevel->Level + 1));

		this->SetState(lpLevel, CC_STATE_EMPTY);

		return;
	}

	this->CheckStage(lpLevel);

	this->CheckUserPosition(lpLevel);

	this->CheckMonsterPosition(lpLevel);

	this->CheckItemPosition(lpLevel);

	this->GCChaosCastleStateSend(lpLevel, CC_CLIENT_STATE_TICK);

	if (this->GetUserCount(lpLevel) <= 1 && this->GetMonsterCount(lpLevel) == 0)
	{
		this->NoticeSendToAll(lpLevel, 0, 120);

		this->SetState(lpLevel, CC_STATE_CLEAN);

		return;
	}

	this->SendTimeCount(lpLevel, 12, false);

	if (lpLevel->RemainTime <= 0)
	{
		this->NoticeSendToAll(lpLevel, 0, 120);

		this->SetState(lpLevel, CC_STATE_CLEAN);
	}
}

void CChaosCastle::ProcState_CLEAN(CHAOS_CASTLE_LEVEL* lpLevel)
{
	this->CheckUser(lpLevel);

	this->SendTimeCount(lpLevel, 13, false);

	if (lpLevel->RemainTime <= 0)
	{
		this->SetState(lpLevel, CC_STATE_EMPTY);
	}
}

void CChaosCastle::SetState(CHAOS_CASTLE_LEVEL* lpLevel, int state)
{
	lpLevel->State = state;

	switch (lpLevel->State)
	{
		case CC_STATE_BLANK:
		{
			this->SetState_BLANK(lpLevel);

			break;
		}

		case CC_STATE_EMPTY:
		{
			this->SetState_EMPTY(lpLevel);

			break;
		}

		case CC_STATE_STAND:
		{
			this->SetState_STAND(lpLevel);

			break;
		}

		case CC_STATE_START:
		{
			this->SetState_START(lpLevel);

			break;
		}

		case CC_STATE_CLEAN:
		{
			this->SetState_CLEAN(lpLevel);

			break;
		}
	}
}

void CChaosCastle::SetState_BLANK(CHAOS_CASTLE_LEVEL* lpLevel)
{
	LogAdd(LOG_EVENT, "[Chaos Castle] (%d) SetState BLANK", (lpLevel->Level + 1));
}

void CChaosCastle::SetState_EMPTY(CHAOS_CASTLE_LEVEL* lpLevel)
{
	lpLevel->EnterEnabled = 0;

	lpLevel->MinutesLeft = -1;

	lpLevel->TimeCount = 0;

	lpLevel->Stage = 0;

	lpLevel->MaxMonster = 0;

	lpLevel->WinnerIndex = -1;

	lpLevel->StartUserCount = 0;

	this->GCChaosCastleSimpleStateSend(lpLevel, CC_CLIENT_STATE_END, -1);

	this->ClearUser(lpLevel);

	this->ClearMonster(lpLevel);

	this->SetSafeZone(lpLevel);

	for (int stage = 1; stage <= 3; stage++)
	{
		this->DelHollowZone(lpLevel, stage);
	}

	this->DelCenterHollowZone(lpLevel);

	this->CheckSync(lpLevel);

	LogAdd(LOG_EVENT, "[Chaos Castle] (%d) SetState EMPTY", (lpLevel->Level + 1));
}

void CChaosCastle::SetState_STAND(CHAOS_CASTLE_LEVEL* lpLevel)
{
	lpLevel->EnterEnabled = 0;

	lpLevel->MinutesLeft = -1;

	lpLevel->TimeCount = 0;

	this->GiveUserRewardMoney(lpLevel);

	this->SetCenterHollowZone(lpLevel);

	lpLevel->RemainTime = this->m_NotifyTime * 60;

	lpLevel->TargetTime = (int)(time(0) + lpLevel->RemainTime);

	LogAdd(LOG_EVENT, "[Chaos Castle] (%d) SetState STAND", (lpLevel->Level + 1));
}

void CChaosCastle::SetState_START(CHAOS_CASTLE_LEVEL* lpLevel)
{
	lpLevel->EnterEnabled = 0;

	lpLevel->MinutesLeft = -1;

	lpLevel->TimeCount = 0;

	lpLevel->Stage = 0;

	// MaxMonster = jugadores + monstruos que entraron; SetMonster lo sube con
	// cada monstruo hasta MAX_CC_MONSTER (100).
	lpLevel->MaxMonster = this->GetUserCount(lpLevel);

	lpLevel->StartUserCount = this->GetUserCount(lpLevel);

	this->DelSafeZone(lpLevel);

	this->StageSpawn(lpLevel, 0);

	this->GCChaosCastleSimpleStateSend(lpLevel, CC_CLIENT_STATE_START, -1);

	lpLevel->RemainTime = this->m_EventTime * 60;

	lpLevel->TargetTime = (int)(time(0) + lpLevel->RemainTime);

	LogAdd(LOG_EVENT, "[Chaos Castle] (%d) SetState START: %d jugadores, %d monstruos", (lpLevel->Level + 1), this->GetUserCount(lpLevel), this->GetMonsterCount(lpLevel));
}

void CChaosCastle::SetState_CLEAN(CHAOS_CASTLE_LEVEL* lpLevel)
{
	lpLevel->EnterEnabled = 0;

	lpLevel->MinutesLeft = -1;

	lpLevel->TimeCount = 0;

	lpLevel->WinnerIndex = this->GetUserWinner(lpLevel);

	this->ClearMonster(lpLevel);

	for (int n = 0; n < MAX_CC_USER; n++)
	{
		int aIndex = lpLevel->User[n].Index;

		if (OBJECT_RANGE(aIndex) == 0)
		{
			continue;
		}

		this->GiveUserRewardExperience(lpLevel, aIndex);

		if (aIndex == lpLevel->WinnerIndex)
		{
			this->GiveUserRewardItem(lpLevel, aIndex);

			this->GCChaosCastleScoreSend(lpLevel, aIndex, 1);
		}
		else
		{
			this->GCChaosCastleScoreSend(lpLevel, aIndex, 0);
		}
	}

	if (OBJECT_RANGE(lpLevel->WinnerIndex) != 0)
	{
		this->NoticeSendToAll(lpLevel, 0, 125, gObj[lpLevel->WinnerIndex].Name);

		LogAdd(LOG_EVENT, "[Chaos Castle] (%d) Ganador: %s", (lpLevel->Level + 1), gObj[lpLevel->WinnerIndex].Name);
	}

	this->GCChaosCastleSimpleStateSend(lpLevel, CC_CLIENT_STATE_END, -1);

	lpLevel->RemainTime = this->m_CloseTime * 60;

	lpLevel->TargetTime = (int)(time(0) + lpLevel->RemainTime);

	LogAdd(LOG_EVENT, "[Chaos Castle] (%d) SetState CLEAN", (lpLevel->Level + 1));
}

void CChaosCastle::CheckStage(CHAOS_CASTLE_LEVEL* lpLevel)
{
	if (lpLevel->Stage >= 3)
	{
		return;
	}

	int next = lpLevel->Stage + 1;

	if ((this->GetUserCount(lpLevel) + this->GetMonsterCount(lpLevel)) > kStageThreshold[next])
	{
		return;
	}

	lpLevel->Stage = next;

	// 8/9/10: cae el anillo 1/2/3.  El cliente lo dibuja y marca los tiles él
	// mismo (como el original): el server no manda el 0x46 de los anillos.
	this->GCChaosCastleSimpleStateSend(lpLevel, (CC_CLIENT_STATE_STAGE1 + next - 1), -1);

	this->SetHollowZone(lpLevel, next);
}

void CChaosCastle::CheckSync(CHAOS_CASTLE_LEVEL* lpLevel)
{
	if (this->m_ChaosCastleStartTime.empty() != 0)
	{
		this->SetState(lpLevel, CC_STATE_BLANK);

		return;
	}

	CTime ScheduleTime;

	CScheduleManager ScheduleManager;

	for (std::vector<CHAOS_CASTLE_START_TIME>::iterator it = this->m_ChaosCastleStartTime.begin(); it != this->m_ChaosCastleStartTime.end(); it++)
	{
		ScheduleManager.AddSchedule(it->Year, it->Month, it->Day, it->Hour, it->Minute, it->Second, it->DayOfWeek);
	}

	if (ScheduleManager.GetSchedule(&ScheduleTime) == 0)
	{
		this->SetState(lpLevel, CC_STATE_BLANK);

		return;
	}

	lpLevel->RemainTime = (int)difftime(ScheduleTime.GetTime(), time(0));

	lpLevel->TargetTime = (int)ScheduleTime.GetTime();

	LogAdd(LOG_EVENT, "[Chaos Castle] (%d) Sync Start Time. [%d] min remain", (lpLevel->Level + 1), (lpLevel->RemainTime / 60));
}

int CChaosCastle::GetState(int level)
{
	if (CC_LEVEL_RANGE(level) == 0)
	{
		return CC_STATE_BLANK;
	}

	return this->m_ChaosCastleLevel[level].State;
}

int CChaosCastle::GetCurrentRemainTime(int level)
{
	if (CC_LEVEL_RANGE(level) == 0)
	{
		return 0;
	}

	return this->m_ChaosCastleLevel[level].RemainTime;
}

int CChaosCastle::GetRemainTime(int level)
{
	if (CC_LEVEL_RANGE(level) == 0)
	{
		return 0;
	}

	if (this->m_ChaosCastleStartTime.empty() != 0)
	{
		return 0;
	}

	CTime ScheduleTime;

	CScheduleManager ScheduleManager;

	for (std::vector<CHAOS_CASTLE_START_TIME>::iterator it = this->m_ChaosCastleStartTime.begin(); it != this->m_ChaosCastleStartTime.end(); it++)
	{
		ScheduleManager.AddSchedule(it->Year, it->Month, it->Day, it->Hour, it->Minute, it->Second, it->DayOfWeek);
	}

	if (ScheduleManager.GetSchedule(&ScheduleTime) == 0)
	{
		return 0;
	}

	int RemainTime = (int)difftime(ScheduleTime.GetTime(), time(0));

	return (((RemainTime % 60) == 0) ? (RemainTime / 60) : ((RemainTime / 60) + 1));
}

int CChaosCastle::GetEnterEnabled(int level)
{
	if (CC_LEVEL_RANGE(level) == 0)
	{
		return 0;
	}

	return this->m_ChaosCastleLevel[level].EnterEnabled;
}

int CChaosCastle::GetEnteredUserCount(int level)
{
	if (CC_LEVEL_RANGE(level) == 0)
	{
		return 0;
	}

	return this->GetUserCount(&this->m_ChaosCastleLevel[level]);
}

bool CChaosCastle::AddUser(CHAOS_CASTLE_LEVEL* lpLevel, int aIndex)
{
	if (OBJECT_RANGE(aIndex) == 0)
	{
		return 0;
	}

	if (this->GetUser(lpLevel, aIndex) != 0)
	{
		return 0;
	}

	for (int n = 0; n < MAX_CC_USER; n++)
	{
		if (OBJECT_RANGE(lpLevel->User[n].Index) != 0)
		{
			continue;
		}

		lpLevel->User[n].Index = aIndex;

		lpLevel->User[n].Score = 0;

		lpLevel->User[n].UserKillCount = 0;

		lpLevel->User[n].MonsterKillCount = 0;

		lpLevel->User[n].RewardExperience = 0;

		return 1;
	}

	return 0;
}

bool CChaosCastle::DelUser(CHAOS_CASTLE_LEVEL* lpLevel, int aIndex)
{
	CHAOS_CASTLE_USER* lpUser = this->GetUser(lpLevel, aIndex);

	if (lpUser == 0)
	{
		return 0;
	}

	lpUser->Index = -1;

	lpUser->Score = 0;

	lpUser->UserKillCount = 0;

	lpUser->MonsterKillCount = 0;

	lpUser->RewardExperience = 0;

	return 1;
}

CHAOS_CASTLE_USER* CChaosCastle::GetUser(CHAOS_CASTLE_LEVEL* lpLevel, int aIndex)
{
	if (OBJECT_RANGE(aIndex) == 0)
	{
		return 0;
	}

	for (int n = 0; n < MAX_CC_USER; n++)
	{
		if (lpLevel->User[n].Index == aIndex)
		{
			return &lpLevel->User[n];
		}
	}

	return 0;
}

void CChaosCastle::CleanUser(CHAOS_CASTLE_LEVEL* lpLevel)
{
	for (int n = 0; n < MAX_CC_USER; n++)
	{
		lpLevel->User[n].Index = -1;

		lpLevel->User[n].Score = 0;

		lpLevel->User[n].UserKillCount = 0;

		lpLevel->User[n].MonsterKillCount = 0;

		lpLevel->User[n].RewardExperience = 0;
	}
}

void CChaosCastle::ClearUser(CHAOS_CASTLE_LEVEL* lpLevel)
{
	for (int n = 0; n < MAX_CC_USER; n++)
	{
		if (OBJECT_RANGE(lpLevel->User[n].Index) == 0)
		{
			continue;
		}

		gObjMoveGate(lpLevel->User[n].Index, kExitGate);

		lpLevel->User[n].Index = -1;

		lpLevel->User[n].Score = 0;

		lpLevel->User[n].UserKillCount = 0;

		lpLevel->User[n].MonsterKillCount = 0;

		lpLevel->User[n].RewardExperience = 0;
	}
}

void CChaosCastle::CheckUser(CHAOS_CASTLE_LEVEL* lpLevel)
{
	for (int n = 0; n < MAX_CC_USER; n++)
	{
		if (OBJECT_RANGE(lpLevel->User[n].Index) == 0)
		{
			continue;
		}

		if (gObjIsConnected(lpLevel->User[n].Index) == 0)
		{
			this->DelUser(lpLevel, lpLevel->User[n].Index);

			continue;
		}

		if (gObj[lpLevel->User[n].Index].Map != lpLevel->Map)
		{
			this->DelUser(lpLevel, lpLevel->User[n].Index);

			continue;
		}
	}
}

int CChaosCastle::GetUserCount(CHAOS_CASTLE_LEVEL* lpLevel)
{
	int count = 0;

	for (int n = 0; n < MAX_CC_USER; n++)
	{
		if (OBJECT_RANGE(lpLevel->User[n].Index) != 0)
		{
			count++;
		}
	}

	return count;
}

int CChaosCastle::GetUserAbleLevel(LPOBJ lpObj)
{
	int MinLevelIndex = (lpObj->Class == CLASS_MG || lpObj->Class == CLASS_DL) ? 2 : 0;

	int MaxLevelIndex = (lpObj->Class == CLASS_MG || lpObj->Class == CLASS_DL) ? 3 : 1;

	for (int Level = 0; Level < MAX_CC_LEVEL; Level++)
	{
		int min = this->m_ChaosCastleRequiredLevel[Level][MinLevelIndex];

		int max = this->m_ChaosCastleRequiredLevel[Level][MaxLevelIndex];

		if ((min == -1 || lpObj->Level >= min) && (max == -1 || lpObj->Level <= max))
		{
			return Level;
		}
	}

	return -1;
}

int CChaosCastle::GetUserWinner(CHAOS_CASTLE_LEVEL* lpLevel)
{
	// Con monstruos vivos no gana nadie (vale también si se acabó el tiempo).
	if (this->GetMonsterCount(lpLevel) > 0)
	{
		return -1;
	}

	int WinnerIndex = -1;

	int WinnerScore = -1;

	for (int n = 0; n < MAX_CC_USER; n++)
	{
		if (OBJECT_RANGE(lpLevel->User[n].Index) == 0)
		{
			continue;
		}

		if (lpLevel->User[n].Score > WinnerScore)
		{
			WinnerIndex = lpLevel->User[n].Index;

			WinnerScore = lpLevel->User[n].Score;
		}
	}

	return WinnerIndex;
}

void CChaosCastle::GiveUserRewardMoney(CHAOS_CASTLE_LEVEL* lpLevel)
{
	if (gServerInfo.m_ChaosCastleMoneyRate <= 0)
	{
		return;
	}

	int UserCount = this->GetUserCount(lpLevel);

	if (UserCount == 0)
	{
		return;
	}

	CRandomManager RandomManager;

	for (int n = 0; n < MAX_CC_USER; n++)
	{
		if (OBJECT_RANGE(lpLevel->User[n].Index) != 0)
		{
			RandomManager.AddElement(lpLevel->User[n].Index, 1);
		}
	}

	int WinnerIndex = -1;

	if (RandomManager.GetRandomElement(&WinnerIndex) == 0 || OBJECT_RANGE(WinnerIndex) == 0)
	{
		return;
	}

	DWORD Money = (DWORD)(((long long)UserCount * this->m_ChaosCastleEnterMoney[lpLevel->Level] * gServerInfo.m_ChaosCastleMoneyRate) / 100);

	if (gObjCheckMaxMoney(WinnerIndex, Money) == 0)
	{
		gObj[WinnerIndex].Money = MAX_MONEY;
	}
	else
	{
		gObj[WinnerIndex].Money += Money;
	}

	GCMoneySend(WinnerIndex, gObj[WinnerIndex].Money);

	this->NoticeSendToAll(lpLevel, 1, 124, gObj[WinnerIndex].Name, (int)Money);

	LogAdd(LOG_EVENT, "[Chaos Castle] (%d) Pozo de %u zen para %s", (lpLevel->Level + 1), Money, gObj[WinnerIndex].Name);
}

void CChaosCastle::GiveUserRewardExperience(CHAOS_CASTLE_LEVEL* lpLevel, int aIndex)
{
	CHAOS_CASTLE_USER* lpUser = this->GetUser(lpLevel, aIndex);

	if (lpUser == 0)
	{
		return;
	}

	int experience = (lpUser->UserKillCount * this->m_ChaosCastleExperienceTable[lpLevel->Level][0]) + (lpUser->MonsterKillCount * this->m_ChaosCastleExperienceTable[lpLevel->Level][1]);

	lpUser->RewardExperience = experience * gServerInfo.m_AddEventExperienceRate[gObj[lpUser->Index].AccountLevel];

	if (lpUser->RewardExperience <= 0)
	{
		return;
	}

	if (gObjectManager.CharacterLevelUp(&gObj[lpUser->Index], lpUser->RewardExperience, gServerInfo.m_MaxLevelUpEvent, EXPERIENCE_CHAOS_CASTLE) != 0)
	{
		return;
	}

	GCRewardExperienceSend(lpUser->Index, lpUser->RewardExperience);
}

void CChaosCastle::GiveUserRewardItem(CHAOS_CASTLE_LEVEL* lpLevel, int aIndex)
{
	CHAOS_CASTLE_USER* lpUser = this->GetUser(lpLevel, aIndex);

	if (lpUser == 0)
	{
		return;
	}

	LPOBJ lpObj = &gObj[lpUser->Index];

	const int* reward = this->m_ChaosCastleReward[lpLevel->Level];

	const bool solo = lpLevel->StartUserCount <= 1;

	const int count[3] = { reward[0], reward[1], solo ? 0 : reward[2] };

	const int jewel[3] = { GET_ITEM(14, 13), GET_ITEM(14, 14), GET_ITEM(14, 16) };

	for (int n = 0; n < 3; n++)
	{
		for (int i = 0; i < count[n]; i++)
		{
			GDCreateItemSend(lpObj->Index, lpObj->Map, (BYTE)lpObj->X, (BYTE)lpObj->Y, jewel[n], 0, 0, 0, 0, 0, lpObj->Index, 0);
		}
	}

	if (solo == false && reward[3] >= 1 && reward[3] <= 5)
	{
		GDCreateItemSend(lpObj->Index, lpObj->Map, (BYTE)lpObj->X, (BYTE)lpObj->Y, GET_ITEM(14, 11), (BYTE)(7 + reward[3]), 0, 0, 0, 0, lpObj->Index, 0);
	}

#if MU_VERSION >= MU_VERSION_099
	// 0.99: además, a veces, un ancient al azar (Data/Items/Sets.toml).
	const int setRate = gItemSet.GetChaosCastleRate(lpLevel->Level);

	if (solo == false && setRate > 0 && (GetLargeRand() % 100) < setRate)
	{
		gItemSet.MakeRandomItem(lpObj->Index, lpObj->Map, lpObj->X, lpObj->Y);
	}
#endif

	LogAdd(LOG_EVENT, "[Chaos Castle] (%d) Premio para %s (%d jugadores al arrancar)", (lpLevel->Level + 1), lpObj->Name, lpLevel->StartUserCount);
}

bool CChaosCastle::AddMonster(CHAOS_CASTLE_LEVEL* lpLevel, int aIndex)
{
	if (OBJECT_RANGE(aIndex) == 0)
	{
		return 0;
	}

	if (this->GetMonster(lpLevel, aIndex) != 0)
	{
		return 0;
	}

	for (int n = 0; n < MAX_CC_MONSTER; n++)
	{
		if (OBJECT_RANGE(lpLevel->MonsterIndex[n]) != 0)
		{
			continue;
		}

		lpLevel->MonsterIndex[n] = aIndex;

		return 1;
	}

	return 0;
}

bool CChaosCastle::DelMonster(CHAOS_CASTLE_LEVEL* lpLevel, int aIndex)
{
	int* index = this->GetMonster(lpLevel, aIndex);

	if (index == 0)
	{
		return 0;
	}

	(*index) = -1;

	return 1;
}

int* CChaosCastle::GetMonster(CHAOS_CASTLE_LEVEL* lpLevel, int aIndex)
{
	if (OBJECT_RANGE(aIndex) == 0)
	{
		return 0;
	}

	for (int n = 0; n < MAX_CC_MONSTER; n++)
	{
		if (lpLevel->MonsterIndex[n] == aIndex)
		{
			return &lpLevel->MonsterIndex[n];
		}
	}

	return 0;
}

void CChaosCastle::CleanMonster(CHAOS_CASTLE_LEVEL* lpLevel)
{
	for (int n = 0; n < MAX_CC_MONSTER; n++)
	{
		lpLevel->MonsterIndex[n] = -1;
	}
}

void CChaosCastle::ClearMonster(CHAOS_CASTLE_LEVEL* lpLevel)
{
	for (int n = 0; n < MAX_CC_MONSTER; n++)
	{
		if (OBJECT_RANGE(lpLevel->MonsterIndex[n]) != 0)
		{
			gObjDel(lpLevel->MonsterIndex[n]);

			lpLevel->MonsterIndex[n] = -1;
		}
	}
}

int CChaosCastle::GetMonsterCount(CHAOS_CASTLE_LEVEL* lpLevel)
{
	int count = 0;

	for (int n = 0; n < MAX_CC_MONSTER; n++)
	{
		if (OBJECT_RANGE(lpLevel->MonsterIndex[n]) != 0)
		{
			count++;
		}
	}

	return count;
}

bool CChaosCastle::IsEventMonster(LPOBJ lpObj)
{
	int level = GET_CC_LEVEL(lpObj->Map);

	if (CC_LEVEL_RANGE(level) == 0)
	{
		return 0;
	}

	return this->GetMonster(&this->m_ChaosCastleLevel[level], lpObj->Index) != 0;
}

void CChaosCastle::StageSpawn(CHAOS_CASTLE_LEVEL* lpLevel, int Stage)
{
	for (std::vector<EVENT_SPAWN_MONSTER_INFO>::iterator it = gEventSpawnMonster.m_EventSpawnMonsterInfo.begin(); it != gEventSpawnMonster.m_EventSpawnMonsterInfo.end(); it++)
	{
		if (it->Event != EVENT_SPAWN_CHAOSCASTLE || it->Level != lpLevel->Level || it->Stage != Stage)
		{
			continue;
		}

		this->SetMonster(lpLevel, it->Monster);
	}
}

void CChaosCastle::SetMonster(CHAOS_CASTLE_LEVEL* lpLevel, int MonsterClass)
{
	for (int n = 0; n < gMonsterSetBase.m_count; n++)
	{
		if (lpLevel->MaxMonster >= MAX_CC_MONSTER)
		{
			break;
		}

		MONSTER_SET_BASE_INFO* lpInfo = &gMonsterSetBase.m_MonsterSetBaseInfo[n];

		if (lpInfo->Type != 4 || lpInfo->MonsterClass != MonsterClass || lpInfo->Map != lpLevel->Map)
		{
			continue;
		}

		int index = gObjAddMonster(lpLevel->Map);

		if (OBJECT_RANGE(index) == 0)
		{
			continue;
		}

		if (gObjSetPosMonster(index, n) == 0)
		{
			gObjDel(index);

			continue;
		}

		if (gObjSetMonster(index, lpInfo->MonsterClass) == 0)
		{
			gObjDel(index);

			continue;
		}

		if (this->AddMonster(lpLevel, index) == 0)
		{
			gObjDel(index);

			continue;
		}

		lpLevel->MaxMonster++;
	}
}

void CChaosCastle::SetSafeZone(CHAOS_CASTLE_LEVEL* lpLevel)
{
	for (int x = gChaosCastleSafeZone[0]; x <= gChaosCastleSafeZone[2]; x++)
	{
		for (int y = gChaosCastleSafeZone[1]; y <= gChaosCastleSafeZone[3]; y++)
		{
			gMap[lpLevel->Map].SetAttr(x, y, MAP_ATTR_SAFTYZONE);
		}
	}

	for (int n = 0; n < MAX_CC_USER; n++)
	{
		if (OBJECT_RANGE(lpLevel->User[n].Index) != 0)
		{
			GCMapAttrSend(lpLevel->User[n].Index, 0, MAP_ATTR_SAFTYZONE, 0, 1, (PMSG_MAP_ATTR*)gChaosCastleSafeZone);
		}
	}
}

void CChaosCastle::DelSafeZone(CHAOS_CASTLE_LEVEL* lpLevel)
{
	for (int x = gChaosCastleSafeZone[0]; x <= gChaosCastleSafeZone[2]; x++)
	{
		for (int y = gChaosCastleSafeZone[1]; y <= gChaosCastleSafeZone[3]; y++)
		{
			gMap[lpLevel->Map].DelAttr(x, y, MAP_ATTR_SAFTYZONE);
		}
	}

	for (int n = 0; n < MAX_CC_USER; n++)
	{
		if (OBJECT_RANGE(lpLevel->User[n].Index) != 0)
		{
			GCMapAttrSend(lpLevel->User[n].Index, 0, MAP_ATTR_SAFTYZONE, 1, 1, (PMSG_MAP_ATTR*)gChaosCastleSafeZone);
		}
	}
}

void CChaosCastle::SetHollowZone(CHAOS_CASTLE_LEVEL* lpLevel, int stage)
{
	for (int n = 0; n < MAX_CC_HOLLOW_ZONE; n++)
	{
		for (int x = gChaosCastleHollowZone[stage][n][0]; x <= gChaosCastleHollowZone[stage][n][2]; x++)
		{
			for (int y = gChaosCastleHollowZone[stage][n][1]; y <= gChaosCastleHollowZone[stage][n][3]; y++)
			{
				gMap[lpLevel->Map].SetAttr(x, y, MAP_ATTR_HOLLOW);
			}
		}
	}
}

void CChaosCastle::DelHollowZone(CHAOS_CASTLE_LEVEL* lpLevel, int stage)
{
	for (int n = 0; n < MAX_CC_HOLLOW_ZONE; n++)
	{
		for (int x = gChaosCastleHollowZone[stage][n][0]; x <= gChaosCastleHollowZone[stage][n][2]; x++)
		{
			for (int y = gChaosCastleHollowZone[stage][n][1]; y <= gChaosCastleHollowZone[stage][n][3]; y++)
			{
				gMap[lpLevel->Map].DelAttr(x, y, MAP_ATTR_HOLLOW);
			}
		}
	}
}

void CChaosCastle::SetCenterHollowZone(CHAOS_CASTLE_LEVEL* lpLevel)
{
	for (int n = 0; n < MAX_CC_CENTER_HOLLOW_ZONE; n++)
	{
		for (int x = gChaosCastleCenterHollowZone[n][0]; x <= gChaosCastleCenterHollowZone[n][2]; x++)
		{
			for (int y = gChaosCastleCenterHollowZone[n][1]; y <= gChaosCastleCenterHollowZone[n][3]; y++)
			{
				gMap[lpLevel->Map].SetAttr(x, y, MAP_ATTR_HOLLOW);
			}
		}
	}
}

void CChaosCastle::DelCenterHollowZone(CHAOS_CASTLE_LEVEL* lpLevel)
{
	for (int n = 0; n < MAX_CC_CENTER_HOLLOW_ZONE; n++)
	{
		for (int x = gChaosCastleCenterHollowZone[n][0]; x <= gChaosCastleCenterHollowZone[n][2]; x++)
		{
			for (int y = gChaosCastleCenterHollowZone[n][1]; y <= gChaosCastleCenterHollowZone[n][3]; y++)
			{
				gMap[lpLevel->Map].DelAttr(x, y, MAP_ATTR_HOLLOW);
			}
		}
	}
}

void CChaosCastle::KillUserInHollow(CHAOS_CASTLE_LEVEL* lpLevel, int aIndex)
{
	LPOBJ lpObj = &gObj[aIndex];

	if (lpObj->Live == 0 || lpObj->DieRegen != 0)
	{
		return;
	}

	lpObj->Life = 0;

	lpObj->Live = 0;

	lpObj->State = OBJECT_DYING;

	lpObj->KillerType = 1;

	lpObj->RegenTime = GetTickCount();

	lpObj->DieRegen = 1;

	lpObj->PathCount = 0;

	if (OBJECT_RANGE(lpObj->SummonIndex) != 0)
	{
		gObjSummonKill(aIndex);
	}

	GCUserDieSend(lpObj, aIndex, 0, 0);

	this->GiveUserRewardExperience(lpLevel, aIndex);

	this->GCChaosCastleDelayScoreSend(lpLevel, aIndex, 0);

	this->DelUser(lpLevel, aIndex);
}

void CChaosCastle::CheckUserPosition(CHAOS_CASTLE_LEVEL* lpLevel)
{
	for (int n = 0; n < MAX_CC_USER; n++)
	{
		int aIndex = lpLevel->User[n].Index;

		if (OBJECT_RANGE(aIndex) == 0)
		{
			continue;
		}

		if (gMap[lpLevel->Map].CheckAttr(gObj[aIndex].X, gObj[aIndex].Y, MAP_ATTR_HOLLOW) != 0)
		{
			this->KillUserInHollow(lpLevel, aIndex);
		}
	}
}

void CChaosCastle::CheckMonsterPosition(CHAOS_CASTLE_LEVEL* lpLevel)
{
	for (int n = 0; n < MAX_CC_MONSTER; n++)
	{
		int aIndex = lpLevel->MonsterIndex[n];

		if (OBJECT_RANGE(aIndex) == 0)
		{
			continue;
		}

		LPOBJ lpObj = &gObj[aIndex];

		if (gMap[lpLevel->Map].CheckAttr(lpObj->X, lpObj->Y, MAP_ATTR_HOLLOW) == 0)
		{
			continue;
		}

		// Mu-Linux: el monstruo que queda sobre el piso que cayó se cae y muere,
		// igual que el jugador.  MuEmu y SSeMU lo teletransportaban adentro y,
		// en la práctica, quedaban parados afuera.
		if (lpObj->Live == 0 || lpObj->Life <= 0)
		{
			continue;
		}

		lpObj->Life = 0;

		gObjectManager.CharacterLifeCheck(lpObj, lpObj, 0, 0, 0, 0, 0);
	}
}

void CChaosCastle::CheckItemPosition(CHAOS_CASTLE_LEVEL* lpLevel)
{
	for (int n = 0; n < MAX_MAP_ITEM; n++)
	{
		CMapItem* lpItem = &gMap[lpLevel->Map].m_Item[n];

		if (lpItem->IsItem() == 0)
		{
			continue;
		}

		if (gMap[lpLevel->Map].CheckAttr(lpItem->m_X, lpItem->m_Y, MAP_ATTR_HOLLOW) != 0)
		{
			lpItem->m_Live = 0;

			lpItem->m_Give = 1;

			lpItem->m_State = OBJECT_DIECMD;
		}
	}
}

void CChaosCastle::SearchUserAndBlow(CHAOS_CASTLE_LEVEL* lpLevel, int x, int y)
{
	for (int n = 0; n < MAX_CC_USER; n++)
	{
		int aIndex = lpLevel->User[n].Index;

		if (OBJECT_RANGE(aIndex) == 0)
		{
			continue;
		}

		LPOBJ lpObj = &gObj[aIndex];

		if (lpObj->Live == 0 || lpObj->DieRegen != 0 || lpObj->Teleport != 0)
		{
			continue;
		}

		// Mu-Linux: un empujón por segundo como mucho.  Con varios monstruos
		// muertos de un golpe (Triple Shot, Twister...) los empujones se sumaban
		// y tiraban al jugador del castillo.
		if ((GetTickCount() - lpObj->ChaosCastleBlowTime) < 1000)
		{
			continue;
		}

		if (lpObj->X >= (x - 3) && lpObj->X <= (x + 3) && lpObj->Y >= (y - 3) && lpObj->Y <= (y + 3))
		{
			this->BlowUserFromPoint(lpLevel, aIndex, x, y);
		}
	}
}

void CChaosCastle::BlowUserFromPoint(CHAOS_CASTLE_LEVEL* lpLevel, int aIndex, int x, int y)
{
	LPOBJ lpObj = &gObj[aIndex];

	int px = lpObj->X - x;

	int py = lpObj->Y - y;

	int SignX = ((px < 0) ? -1 : ((px > 0) ? 1 : 0));

	if (SignX == 0)
	{
		SignX = (((GetLargeRand() % 2) == 0) ? 1 : -1);
	}

	int SignY = ((py < 0) ? -1 : ((py > 0) ? 1 : 0));

	if (SignY == 0)
	{
		SignY = (((GetLargeRand() % 2) == 0) ? 1 : -1);
	}

	int dis = (int)sqrt((float)(px * px) + (float)(py * py));

	int stepX = ((4 - dis) + (GetLargeRand() % 2));

	int stepY = ((4 - dis) + (GetLargeRand() % 2));

	stepX = ((stepX < 0) ? 0 : stepX);

	stepY = ((stepY < 0) ? 0 : stepY);

	// Se acorta el empujón hasta que el destino no sea pared (sí puede ser un
	// hueco: caerse es parte del evento).
	while (stepX > 0 || stepY > 0)
	{
		int tx = lpObj->X + (stepX * SignX);

		int ty = lpObj->Y + (stepY * SignY);

		if (tx >= 0 && tx < MAX_MAP_WIDTH && ty >= 0 && ty < MAX_MAP_HEIGHT && gMap[lpLevel->Map].CheckAttr(tx, ty, MAP_ATTR_BLOCK) == 0)
		{
			this->SetUserPosition(aIndex, tx, ty);

			return;
		}

		stepX = ((stepX > 0) ? (stepX - 1) : 0);

		stepY = ((stepY > 0) ? (stepY - 1) : 0);
	}
}

void CChaosCastle::SetUserPosition(int aIndex, int x, int y)
{
	// Lo mismo que el final de CGPositionRecv, sin sus controles de velocidad:
	// el movimiento lo decide el server.
	LPOBJ lpObj = &gObj[aIndex];

	gMap[lpObj->Map].DelStandAttr(lpObj->OldX, lpObj->OldY);

	lpObj->X = x;

	lpObj->Y = y;

	lpObj->TX = x;

	lpObj->TY = y;

	lpObj->OldX = x;

	lpObj->OldY = y;

	lpObj->PathCount = 0;

	lpObj->Rest = 0;

	gMap[lpObj->Map].SetStandAttr(x, y);

	lpObj->ChaosCastleBlowTime = GetTickCount();

	PMSG_POSITION_SEND pMsg;

	pMsg.header.set(PROTOCOL_CODE3, sizeof(pMsg));

	pMsg.index[0] = SET_NUMBERHB(aIndex);

	pMsg.index[1] = SET_NUMBERLB(aIndex);

	pMsg.x = (BYTE)x;

	pMsg.y = (BYTE)y;

	DataSend(aIndex, (BYTE*)&pMsg, pMsg.header.size);

	MsgSendV2(lpObj, (BYTE*)&pMsg, pMsg.header.size);
}

bool CChaosCastle::GetFreePosition(CHAOS_CASTLE_LEVEL* lpLevel, int* ox, int* oy)
{
	for (int x = ((*ox) - 8); x < ((*ox) + 8); x++)
	{
		for (int y = ((*oy) - 8); y < ((*oy) + 8); y++)
		{
			if (x < 0 || x >= MAX_MAP_WIDTH || y < 0 || y >= MAX_MAP_HEIGHT)
			{
				continue;
			}

			if (gMap[lpLevel->Map].CheckAttr(x, y, MAP_ATTR_STAND) == 0 && gMap[lpLevel->Map].CheckAttr(x, y, MAP_ATTR_BLOCK) == 0 && gMap[lpLevel->Map].CheckAttr(x, y, MAP_ATTR_HOLLOW) == 0)
			{
				(*ox) = x;

				(*oy) = y;

				return 1;
			}
		}
	}

	return 0;
}

void CChaosCastle::UserDieProc(LPOBJ lpObj, LPOBJ lpTarget)
{
	int level = GET_CC_LEVEL(lpObj->Map);

	if (CC_LEVEL_RANGE(level) == 0)
	{
		return;
	}

	CHAOS_CASTLE_LEVEL* lpLevel = &this->m_ChaosCastleLevel[level];

	if (lpLevel->State != CC_STATE_START)
	{
		return;
	}

	if (this->GetUser(lpLevel, lpObj->Index) == 0)
	{
		return;
	}

	this->GiveUserRewardExperience(lpLevel, lpObj->Index);

	this->GCChaosCastleDelayScoreSend(lpLevel, lpObj->Index, 0);

	this->DelUser(lpLevel, lpObj->Index);

	if (lpTarget == 0 || lpTarget->Type != OBJECT_USER || lpTarget->Index == lpObj->Index)
	{
		return;
	}

	CHAOS_CASTLE_USER* lpUser = this->GetUser(lpLevel, lpTarget->Index);

	if (lpUser == 0)
	{
		return;
	}

	lpUser->Score += 1;

	lpUser->UserKillCount++;
}

void CChaosCastle::MonsterDieProc(LPOBJ lpObj, LPOBJ lpTarget)
{
	int aIndex = gObjMonsterGetTopHitDamageUser(lpObj);

	if (OBJECT_RANGE(aIndex) != 0)
	{
		lpTarget = &gObj[aIndex];
	}

	int level = GET_CC_LEVEL(lpObj->Map);

	if (CC_LEVEL_RANGE(level) == 0)
	{
		return;
	}

	CHAOS_CASTLE_LEVEL* lpLevel = &this->m_ChaosCastleLevel[level];

	if (lpLevel->State != CC_STATE_START)
	{
		return;
	}

	if (this->GetMonster(lpLevel, lpObj->Index) == 0)
	{
		return;
	}

	if ((GetLargeRand() % 100) < gServerInfo.m_ChaosCastleBlowUserRate)
	{
		this->SearchUserAndBlow(lpLevel, lpObj->X, lpObj->Y);
	}

	this->DelMonster(lpLevel, lpObj->Index);

	if (lpTarget == 0 || lpTarget->Type != OBJECT_USER)
	{
		return;
	}

	CHAOS_CASTLE_USER* lpUser = this->GetUser(lpLevel, lpTarget->Index);

	if (lpUser == 0)
	{
		return;
	}

	lpUser->Score += 2;

	lpUser->MonsterKillCount++;
}

void CChaosCastle::CheckDelayScore(CHAOS_CASTLE_LEVEL* lpLevel)
{
	for (std::vector<CHAOS_CASTLE_DELAY_SCORE>::iterator it = lpLevel->DelayScore.begin(); it != lpLevel->DelayScore.end();)
	{
		if ((GetTickCount() - it->Delay) < 8000)
		{
			it++;

			continue;
		}

		if (gObjIsConnected(it->Index) != 0)
		{
			DataSend(it->Index, (BYTE*)&it->Score, it->Score.header.size);
		}

		it = lpLevel->DelayScore.erase(it);
	}
}

void CChaosCastle::NoticeSendToAll(CHAOS_CASTLE_LEVEL* lpLevel, int type, int message, ...)
{
	for (int n = 0; n < MAX_CC_USER; n++)
	{
		if (OBJECT_RANGE(lpLevel->User[n].Index) == 0)
		{
			continue;
		}

		char buff[256];

		va_list arg;

		va_start(arg, message);

		vsprintf_s(buff, gMessage.GetTextMessage(message, gObj[lpLevel->User[n].Index].Lang), arg);

		va_end(arg);

		gNotice.GCNoticeSend(lpLevel->User[n].Index, type, buff);
	}
}

void CChaosCastle::DataSendToAll(CHAOS_CASTLE_LEVEL* lpLevel, BYTE* lpMsg, int size)
{
	for (int n = 0; n < MAX_CC_USER; n++)
	{
		if (OBJECT_RANGE(lpLevel->User[n].Index) != 0)
		{
			DataSend(lpLevel->User[n].Index, lpMsg, size);
		}
	}
}

void CChaosCastle::GCEnterResultSend(int aIndex, int result)
{
	PMSG_CHAOS_CASTLE_ENTER_SEND pMsg;

	pMsg.header.set(0xAF, 0x01, sizeof(pMsg));

	pMsg.result = result;

	DataSend(aIndex, (BYTE*)&pMsg, pMsg.header.size);
}

void CChaosCastle::CGChaosCastleEnterRecv(PMSG_CHAOS_CASTLE_ENTER_RECV* lpMsg, int aIndex)
{
	if (gServerInfo.m_ChaosCastleEvent == 0)
	{
		return;
	}

	if (gObjIsConnectedGP(aIndex) == 0)
	{
		return;
	}

	LPOBJ lpObj = &gObj[aIndex];

	// El castillo lo decide el nivel del personaje; el del paquete no cuenta.
	int level = this->GetUserAbleLevel(lpObj);

	if (CC_LEVEL_RANGE(level) == 0)
	{
		gNotice.GCNoticeSend(aIndex, 1, gMessage.GetTextMessage(122, lpObj->Lang));

		this->GCEnterResultSend(aIndex, CC_ENTER_DENIED);

		return;
	}

	CHAOS_CASTLE_LEVEL* lpLevel = &this->m_ChaosCastleLevel[level];

	if (INVENTORY_FULL_RANGE(lpMsg->slot) == 0 || lpObj->Inventory[lpMsg->slot].IsItem() == 0 || lpObj->Inventory[lpMsg->slot].GetKind() != GET_ITEM(13, 29))
	{
		this->GCEnterResultSend(aIndex, CC_ENTER_DENIED);

		return;
	}

	int helper = gItemManager.GetBehavior(lpObj->Inventory[8].m_Index);

	if (lpObj->Inventory[8].IsItem() != 0 && (helper == GET_ITEM(13, 2) || helper == GET_ITEM(13, 3)))
	{
		gNotice.GCNoticeSend(aIndex, 1, gMessage.GetTextMessage(123, lpObj->Lang));

		this->GCEnterResultSend(aIndex, CC_ENTER_DENIED);

		return;
	}

	if (lpObj->Change != -1)
	{
		gNotice.GCNoticeSend(aIndex, 1, gMessage.GetTextMessage(123, lpObj->Lang));

		this->GCEnterResultSend(aIndex, CC_ENTER_DENIED);

		return;
	}

	if (OBJECT_RANGE(lpObj->PartyNumber) != 0)
	{
		this->GCEnterResultSend(aIndex, CC_ENTER_DENIED);

		return;
	}

	if (lpObj->Guild != 0 && lpObj->Guild->WarState != GUILD_WAR_STATE_NONE)
	{
		this->GCEnterResultSend(aIndex, CC_ENTER_DENIED);

		return;
	}

	if (gObjPShopOpen(lpObj) != 0)
	{
		this->GCEnterResultSend(aIndex, CC_ENTER_DENIED);

		return;
	}

	if (this->GetEnterEnabled(level) == 0)
	{
		this->GCEnterResultSend(aIndex, CC_ENTER_CLOSED);

		return;
	}

	if (lpObj->Money < (DWORD)this->m_ChaosCastleEnterMoney[level])
	{
		this->GCEnterResultSend(aIndex, CC_ENTER_NO_MONEY);

		return;
	}

	if (lpObj->PKLevel >= PKLVL_OUTLAW && gServerInfo.m_ChaosCastleAllowPK == 0)
	{
		this->GCEnterResultSend(aIndex, CC_ENTER_PK);

		return;
	}

	int MaxUser = ((gServerInfo.m_ChaosCastleMaxUser <= 0 || gServerInfo.m_ChaosCastleMaxUser > MAX_CC_USER) ? MAX_CC_USER : gServerInfo.m_ChaosCastleMaxUser);

	if (this->GetUserCount(lpLevel) >= MaxUser || this->AddUser(lpLevel, aIndex) == 0)
	{
		this->GCEnterResultSend(aIndex, CC_ENTER_FULL);

		return;
	}

	lpObj->Money -= this->m_ChaosCastleEnterMoney[level];

	GCMoneySend(aIndex, lpObj->Money);

	gItemManager.InventoryDelItem(aIndex, lpMsg->slot);

	gItemManager.GCItemDeleteSend(aIndex, lpMsg->slot, 1);

	this->GCEnterResultSend(aIndex, CC_ENTER_OK);

	if (OBJECT_RANGE(lpObj->SummonIndex) != 0)
	{
		gObjSummonKill(aIndex);

		GCSummonLifeSend(aIndex, 0, 1);
	}

	lpObj->Interface.use = 0;

	lpObj->Interface.type = INTERFACE_NONE;

	lpObj->Interface.state = 0;

	LogAdd(LOG_EVENT, "[Chaos Castle] (%d) Entra %s (nivel %d)", (level + 1), lpObj->Name, lpObj->Level);

	if (gObjMoveGate(aIndex, kEnterGate[level]) == 0)
	{
		this->DelUser(lpLevel, aIndex);
	}
}

void CChaosCastle::CGChaosCastlePositionRecv(PMSG_CHAOS_CASTLE_POSITION_RECV* lpMsg, int aIndex)
{
	if (gObjIsConnectedGP(aIndex) == 0)
	{
		return;
	}

	LPOBJ lpObj = &gObj[aIndex];

	int level = GET_CC_LEVEL(lpObj->Map);

	if (CC_LEVEL_RANGE(level) == 0)
	{
		return;
	}

	CHAOS_CASTLE_LEVEL* lpLevel = &this->m_ChaosCastleLevel[level];

	if (lpLevel->State != CC_STATE_START || this->GetUser(lpLevel, aIndex) == 0)
	{
		return;
	}

	if (lpObj->Live == 0 || lpObj->DieRegen != 0 || lpObj->Teleport != 0)
	{
		return;
	}

	// El cliente lo manda cuando lleva 10 s quieto sobre un tile sin piso.  Sólo
	// se acepta si ese tile es un hueco también para el server y está cerca: no
	// sirve para moverse.
	if (abs(lpMsg->x - lpObj->X) > 3 || abs(lpMsg->y - lpObj->Y) > 3)
	{
		return;
	}

	if (gMap[lpLevel->Map].CheckAttr(lpMsg->x, lpMsg->y, MAP_ATTR_HOLLOW) == 0)
	{
		return;
	}

	this->SetUserPosition(aIndex, lpMsg->x, lpMsg->y);

	this->KillUserInHollow(lpLevel, aIndex);
}

void CChaosCastle::GCChaosCastleRemainTimeSend(int aIndex)
{
	LPOBJ lpObj = &gObj[aIndex];

	int level = this->GetUserAbleLevel(lpObj);

	if (gServerInfo.m_ChaosCastleEvent == 0 || CC_LEVEL_RANGE(level) == 0)
	{
		gNotice.GCNoticeSend(aIndex, 1, gMessage.GetTextMessage(122, lpObj->Lang));

		return;
	}

	PMSG_CHAOS_CASTLE_REMAIN_TIME_SEND pMsg;

	pMsg.header.set(0x91, sizeof(pMsg));

	pMsg.EventType = CC_EVENT_REMAIN_TIME_TYPE;

	pMsg.RemainTimeH = 0;

	pMsg.EnteredUser = 0;

	pMsg.RemainTimeL = 0;

	int minutes = 0;

	if (this->GetState(level) == CC_STATE_EMPTY && this->GetEnterEnabled(level) != 0)
	{
		int count = this->GetEnteredUserCount(level);

		pMsg.EnteredUser = (BYTE)((count > 255) ? 255 : count);
	}
	else
	{
		minutes = this->GetRemainTime(level);
	}

	minutes = ((minutes < 0) ? 0 : ((minutes > 0xFFFF) ? 0xFFFF : minutes));

	pMsg.RemainTimeH = SET_NUMBERHB(minutes);

	pMsg.RemainTimeL = SET_NUMBERLB(minutes);

	DataSend(aIndex, (BYTE*)&pMsg, pMsg.header.size);
}

void CChaosCastle::FillScore(CHAOS_CASTLE_USER* lpUser, int type, PMSG_CHAOS_CASTLE_SCORE_SEND* lpMsg)
{
	lpMsg->header.set(0x93, sizeof(*lpMsg));

	lpMsg->type = type;

	lpMsg->flag = 0xFE;

	TextField::Copy(lpMsg->name, gObj[lpUser->Index].Name);

	lpMsg->MonsterKillCount = lpUser->MonsterKillCount;

	lpMsg->RewardExperience = lpUser->RewardExperience;

	lpMsg->UserKillCount = lpUser->UserKillCount;
}

void CChaosCastle::GCChaosCastleScoreSend(CHAOS_CASTLE_LEVEL* lpLevel, int aIndex, int type)
{
	CHAOS_CASTLE_USER* lpUser = this->GetUser(lpLevel, aIndex);

	if (lpUser == 0)
	{
		return;
	}

	PMSG_CHAOS_CASTLE_SCORE_SEND pMsg;

	this->FillScore(lpUser, type, &pMsg);

	DataSend(aIndex, (BYTE*)&pMsg, pMsg.header.size);
}

void CChaosCastle::GCChaosCastleDelayScoreSend(CHAOS_CASTLE_LEVEL* lpLevel, int aIndex, int type)
{
	CHAOS_CASTLE_USER* lpUser = this->GetUser(lpLevel, aIndex);

	if (lpUser == 0)
	{
		return;
	}

	CHAOS_CASTLE_DELAY_SCORE DelayScore;

	DelayScore.Delay = GetTickCount();

	DelayScore.Index = lpUser->Index;

	this->FillScore(lpUser, type, &DelayScore.Score);

	lpLevel->DelayScore.push_back(DelayScore);
}

void CChaosCastle::GCChaosCastleStateSend(CHAOS_CASTLE_LEVEL* lpLevel, int state)
{
	PMSG_BLOOD_CASTLE_STATE_SEND pMsg;

	pMsg.header.set(0x9B, sizeof(pMsg));

	pMsg.state = state;

	pMsg.time = (WORD)((lpLevel->RemainTime < 0) ? 0 : lpLevel->RemainTime);

	pMsg.MaxMonster = lpLevel->MaxMonster;

	pMsg.CurMonster = this->GetUserCount(lpLevel) + this->GetMonsterCount(lpLevel);

	pMsg.EventItemOwner = 0;

	pMsg.EventItemLevel = 0xFF;

	this->DataSendToAll(lpLevel, (BYTE*)&pMsg, pMsg.header.size);
}

void CChaosCastle::GCChaosCastleSimpleStateSend(CHAOS_CASTLE_LEVEL* lpLevel, int state, int aIndex)
{
	PMSG_BLOOD_CASTLE_STATE_SEND pMsg;

	pMsg.header.set(0x9B, sizeof(pMsg));

	pMsg.state = state;

	pMsg.time = 0;

	pMsg.MaxMonster = 0;

	pMsg.CurMonster = 0;

	pMsg.EventItemOwner = 0;

	pMsg.EventItemLevel = 0xFF;

	if (OBJECT_RANGE(aIndex) == 0)
	{
		this->DataSendToAll(lpLevel, (BYTE*)&pMsg, pMsg.header.size);
	}
	else
	{
		DataSend(aIndex, (BYTE*)&pMsg, pMsg.header.size);
	}
}

bool CChaosCastle::StartCC()
{
	if (gServerInfo.m_ChaosCastleEvent == 0)
	{
		return false;
	}

	for (int n = 0; n < MAX_CC_LEVEL; n++)
	{
		if (this->m_ChaosCastleLevel[n].State >= CC_STATE_STAND || this->m_ChaosCastleLevel[n].EnterEnabled != 0)
		{
			return false;
		}
	}

	// Una sola vez, dentro de 2 minutos (la entrada abre en el acto: el aviso
	// es de WarningTime minutos y 2 entra adentro).
	time_t theTime = time(NULL) + 120;

	tm aTime;

	localtime_s(&aTime, &theTime);

	CHAOS_CASTLE_START_TIME info;

	info.Year = aTime.tm_year + 1900;

	info.Month = aTime.tm_mon + 1;

	info.Day = aTime.tm_mday;

	info.DayOfWeek = -1;

	info.Hour = aTime.tm_hour;

	info.Minute = aTime.tm_min;

	info.Second = 0;

	this->m_ChaosCastleStartTime.push_back(info);

	LogAdd(LOG_EVENT, "[Set CC Start] At %2d:%2d:00", info.Hour, info.Minute);

	this->Init();

	return true;
}

#endif
