#include "stdafx.h"
#include "Duel.h"
#include "AccountSecurity.h"
#include "DSProtocol.h"
#include "GameMain.h"
#include "Log.h"
#include "Map.h"
#include "Message.h"
#include "Monster.h"
#include "Notice.h"
#include "ObjectManager.h"
#include "Protocol.h"
#include "Trade.h"
#include "Util.h"

CDuel gDuel;

namespace
{
	// Arriba de dos plataformas opuestas de la arena (Data/Terrain/Terrain18.att).
	const short SpawnX[2] = { 153, 157 };
	const short SpawnY[2] = { 103, 140 };

	// Gate de Lorencia al que vuelven al terminar.
	constexpr int HomeGate = 17;

	// Cuánto se espera, ya terminado el duelo, antes de sacarlos de la arena.
	constexpr DWORD LeaveDelayMs = 4000;
	constexpr DWORD LeaveForceMs = 15000;

	// Un cliente que mandó algo hace menos que esto y se desconecta, se fue por
	// su cuenta; si llevaba más tiempo callado, se le cortó la conexión.
	constexpr DWORD AliveMs = 3000;

	// Latido del cliente: no cuenta como actividad.
	constexpr BYTE HeadLiveClient = 0x0E;

	bool Online(int aIndex)
	{
		return OBJECT_USER_RANGE(aIndex) != 0 && gObjIsConnectedGP(aIndex) != 0;
	}
}

void CDuel::Init()
{
	for (int n = 0; n < MAX_OBJECT; n++)
	{
		gObj[n].DuelRoom = 0;
	}

	this->m_Rooms.clear();
}

CDuel::Room* CDuel::Find(int aIndex, int* slot)
{
	for (Room& room : this->m_Rooms)
	{
		for (int n = 0; n < 2; n++)
		{
			if (room.player[n].index == aIndex)
			{
				if (slot != nullptr)
				{
					*slot = n;
				}

				return &room;
			}
		}
	}

	return nullptr;
}

void CDuel::Remove(int id)
{
	for (size_t n = 0; n < this->m_Rooms.size(); n++)
	{
		if (this->m_Rooms[n].id == id)
		{
			this->m_Rooms.erase(this->m_Rooms.begin() + n);

			return;
		}
	}
}

bool CDuel::IsDueling(int aIndex)
{
	return this->Find(aIndex) != nullptr;
}

bool CDuel::IsLocked(int aIndex)
{
	const Room* room = this->Find(aIndex);

	return room != nullptr && room->state >= StateCountdown;
}

int CDuel::PrepLeft(const Room& room) const
{
	const DWORD elapsed = (GetTickCount() - room.prepTick) / 1000;

	return (elapsed >= (DWORD)Duel::PrepSeconds) ? 0 : (int)(Duel::PrepSeconds - elapsed);
}

void CDuel::Send(int aIndex, BYTE event, BYTE value, int time, const Room* room, int slot)
{
	if (Online(aIndex) == false)
	{
		return;
	}

	PMSG_DUEL_SEND pMsg;

	memset(&pMsg, 0, sizeof(pMsg));

	pMsg.header.set(0xF3, 0xC1, sizeof(pMsg));

	pMsg.event = event;

	pMsg.value = value;

	pMsg.time = (WORD)time;

	if (room != nullptr)
	{
		pMsg.mode = (BYTE)room->mode;

		pMsg.score[0] = (BYTE)room->player[slot].score;

		pMsg.score[1] = (BYTE)room->player[slot ^ 1].score;

		memcpy(pMsg.name, room->player[slot ^ 1].name, sizeof(pMsg.name));
	}

	DataSend(aIndex, (BYTE*)&pMsg, pMsg.header.size);
}

void CDuel::SendScore(Room& room)
{
	for (int n = 0; n < 2; n++)
	{
		this->Send(room.player[n].index, Duel::EventScore, 0, 0, &room, n);
	}
}

void CDuel::CGDuelRecv(PMSG_DUEL_RECV* lpMsg, int aIndex, int size)
{
	if (size < (int)sizeof(PMSG_DUEL_RECV) || Online(aIndex) == false)
	{
		return;
	}

	switch (lpMsg->op)
	{
		case Duel::OpRequest:
		{
			this->Request(aIndex, MAKE_NUMBERW(lpMsg->index[0], lpMsg->index[1]));

			break;
		}

		case Duel::OpAnswer:
		{
			this->Answer(aIndex, lpMsg->value != 0);

			break;
		}

		case Duel::OpChoose:
		{
			this->Choose(aIndex, lpMsg->value);

			break;
		}

		case Duel::OpLeave:
		{
			int slot = 0;

			Room* room = this->Find(aIndex, &slot);

			if (room == nullptr || room->state == StateFinished)
			{
				break;
			}

			if (room->state >= StateCountdown)
			{
				this->Finish(*room, slot ^ 1, Duel::ReasonLeft);
			}
			else
			{
				this->Cancel(*room, Duel::ReasonLeft);
			}

			break;
		}
	}
}

void CDuel::Request(int aIndex, int bIndex)
{
	LPOBJ lpObj = &gObj[aIndex];

	if (Online(bIndex) == false || aIndex == bIndex)
	{
		this->Send(aIndex, Duel::EventError, Duel::ErrorNoTarget);

		return;
	}

	LPOBJ lpTarget = &gObj[bIndex];

	if (lpObj->Level < Duel::MinLevel)
	{
		this->Send(aIndex, Duel::EventError, Duel::ErrorLevel);

		return;
	}

	if (lpTarget->Level < Duel::MinLevel)
	{
		this->Send(aIndex, Duel::EventError, Duel::ErrorTargetLevel);

		return;
	}

	if (this->IsDueling(aIndex) != false || lpObj->Interface.use != 0 || lpObj->DieRegen != 0 || lpObj->Live == 0)
	{
		this->Send(aIndex, Duel::EventError, Duel::ErrorBusy);

		return;
	}

	if (this->IsDueling(bIndex) != false || lpTarget->Interface.use != 0 || lpTarget->DieRegen != 0 || lpTarget->Live == 0)
	{
		this->Send(aIndex, Duel::EventError, Duel::ErrorTargetBusy);

		return;
	}

	// Los dos en el mismo mapa y a la vista, y nunca desde un evento.
	if (lpObj->Map != lpTarget->Map || DS_MAP_RANGE(lpObj->Map) != 0 || BC_MAP_RANGE(lpObj->Map) != 0 || lpObj->Map == MAP_DUEL_ARENA || abs(lpObj->X - lpTarget->X) > 15 || abs(lpObj->Y - lpTarget->Y) > 15)
	{
		this->Send(aIndex, Duel::EventError, Duel::ErrorPlace);

		return;
	}

	Room room;

	room.id = this->m_NextId++;

	if (this->m_NextId > 0x3FFFFFFF)
	{
		this->m_NextId = 1;
	}

	room.state = StateRequest;

	room.stateTick = GetTickCount();

	room.player[0].index = aIndex;

	room.player[1].index = bIndex;

	memcpy(room.player[0].name, lpObj->Name, sizeof(room.player[0].name));

	memcpy(room.player[1].name, lpTarget->Name, sizeof(room.player[1].name));

	this->m_Rooms.push_back(room);

	this->Send(bIndex, Duel::EventRequest, 0, Duel::RequestSeconds, &this->m_Rooms.back(), 1);
}

void CDuel::Answer(int aIndex, bool accept)
{
	int slot = 0;

	Room* room = this->Find(aIndex, &slot);

	if (room == nullptr || room->state != StateRequest || slot != 1)
	{
		return;
	}

	if (accept == false)
	{
		this->Send(room->player[0].index, Duel::EventEnd, Duel::EndCancelled, Duel::ReasonDeclined, room, 0);

		this->Remove(room->id);

		return;
	}

	room->state = StateChoose;

	room->stateTick = GetTickCount();

	room->prepTick = room->stateTick;

	for (int n = 0; n < 2; n++)
	{
		this->Send(room->player[n].index, Duel::EventChoose, 0, Duel::PrepSeconds, room, n);
	}
}

void CDuel::Choose(int aIndex, int mode)
{
	int slot = 0;

	Room* room = this->Find(aIndex, &slot);

	if (room == nullptr || room->state != StateChoose || mode < Duel::ModeBet || mode > Duel::ModePractice)
	{
		return;
	}

	// La apuesta mueve ítems: pide la contraseña secundaria como el trade.
	if (mode == Duel::ModeBet && gAccountSecurity.Allow(&gObj[aIndex]) == false)
	{
		return;
	}

	room->player[slot].choice = mode;

	if (room->player[slot ^ 1].choice < 0)
	{
		this->Send(aIndex, Duel::EventWait, (BYTE)mode, this->PrepLeft(*room), room, slot);

		return;
	}

	this->ResolveMode(*room);
}

void CDuel::ResolveMode(Room& room)
{
	const int a = room.player[0].choice;

	const int b = room.player[1].choice;

	if (a == Duel::ModePractice || b == Duel::ModePractice)
	{
		room.mode = Duel::ModePractice;
	}
	else if (a == b)
	{
		room.mode = a;
	}
	else
	{
		room.mode = Duel::ModePoints;
	}

	for (int n = 0; n < 2; n++)
	{
		this->Send(room.player[n].index, Duel::EventMode, (BYTE)room.mode, this->PrepLeft(room), &room, n);
	}

	if (room.mode != Duel::ModeBet)
	{
		this->EnterArena(room);

		return;
	}

	if (this->OpenBet(room) == false)
	{
		this->Cancel(room, Duel::ReasonBetFailed);
	}
}

bool CDuel::OpenBet(Room& room)
{
	const int aIndex = room.player[0].index;

	const int bIndex = room.player[1].index;

	if (Online(aIndex) == false || Online(bIndex) == false)
	{
		return false;
	}

	if (gTrade.OpenDirect(aIndex, bIndex) == false)
	{
		return false;
	}

	room.state = StateBet;

	room.stateTick = GetTickCount();

	return true;
}

bool CDuel::OnBetConfirmed(int aIndex, int bIndex)
{
	int slot = 0;

	Room* room = this->Find(aIndex, &slot);

	if (room == nullptr || room->state != StateBet || room->player[slot ^ 1].index != bIndex)
	{
		return false;
	}

	LPOBJ lpObj[2] = { &gObj[room->player[0].index], &gObj[room->player[1].index] };

	// Los dos tienen que dejar algo.
	for (int n = 0; n < 2; n++)
	{
		bool any = lpObj[n]->TradeMoney > 0;

		for (int i = 0; i < TRADE_SIZE && any == false; i++)
		{
			any = lpObj[n]->Trade[i].IsItem() != 0;
		}

		if (any == false)
		{
			for (int k = 0; k < 2; k++)
			{
				lpObj[k]->TradeOk = 0;

				gTrade.GCTradeOkButtonSend(lpObj[k]->Index, 0);

				this->Send(lpObj[k]->Index, Duel::EventError, Duel::ErrorNeedStake);
			}

			return true;
		}
	}

	bool fits = lpObj[0]->Money >= (DWORD)lpObj[0]->TradeMoney && lpObj[1]->Money >= (DWORD)lpObj[1]->TradeMoney;

	fits = fits && gObjCheckMaxMoney(lpObj[0]->Index, lpObj[1]->TradeMoney) != 0 && gObjCheckMaxMoney(lpObj[1]->Index, lpObj[0]->TradeMoney) != 0;

	// Lo apostado se anota y vuelve al inventario de cada uno: recién cambia
	// de manos cuando hay un ganador.
	for (int n = 0; n < 2; n++)
	{
		Player& player = room->player[n];

		player.stake.clear();

		for (int i = 0; i < TRADE_SIZE; i++)
		{
			if (lpObj[n]->Trade[i].IsItem() != 0)
			{
				player.stake.push_back(lpObj[n]->Trade[i]);
			}
		}

		player.stakeMoney = (DWORD)lpObj[n]->TradeMoney;
	}

	// Prueba que a cada uno le entra lo del otro.  El trade sigue dentro de su
	// transacción, así que ResetTrade deshace la prueba.
	fits = fits && gTrade.ExchangeTradeItem(lpObj[0], lpObj[1]) != 0 && gTrade.ExchangeTradeItem(lpObj[1], lpObj[0]) != 0;

	for (int n = 0; n < 2; n++)
	{
		gTrade.ResetTrade(lpObj[n]->Index);

		gTrade.GCTradeResultSend(lpObj[n]->Index, (fits != false) ? 1 : 2);
	}

	if (fits == false)
	{
		for (int n = 0; n < 2; n++)
		{
			this->Send(lpObj[n]->Index, Duel::EventError, Duel::ErrorNoSpace);
		}

		this->Cancel(*room, Duel::ReasonBetFailed);

		return true;
	}

	this->EnterArena(*room);

	return true;
}

void CDuel::OnBetCancelled(int aIndex)
{
	Room* room = this->Find(aIndex);

	if (room != nullptr && room->state == StateBet)
	{
		// El trade ya se deshizo: sólo falta avisar y borrar la sala.
		room->state = StateChoose;

		this->Cancel(*room, Duel::ReasonBetFailed);
	}
}

void CDuel::EnterArena(Room& room)
{
	const DWORD now = GetTickCount();

	for (int n = 0; n < 2; n++)
	{
		if (Online(room.player[n].index) == false || gObj[room.player[n].index].DieRegen != 0)
		{
			this->Cancel(room, Duel::ReasonDisconnect);

			return;
		}
	}

	room.state = StateCountdown;

	room.stateTick = now;

	room.settleTick = 0;

	for (int n = 0; n < 2; n++)
	{
		Player& player = room.player[n];

		LPOBJ lpObj = &gObj[player.index];

		player.score = 0;
		player.lastAction = now;
		player.lastPacket = now;
		player.lastDeath = 0;
		player.lastAward = 0;
		player.lastX = SpawnX[n];
		player.lastY = SpawnY[n];

		// La invocación no entra a la sala: quedaría sin dueño a la vista.
		if (OBJECT_RANGE(lpObj->SummonIndex) != 0)
		{
			gObjSummonKill(player.index);
		}

		lpObj->DuelRoom = room.id;

		lpObj->Life = lpObj->MaxLife + lpObj->AddLife;

		lpObj->Mana = lpObj->MaxMana + lpObj->AddMana;

		lpObj->BP = lpObj->MaxBP + lpObj->AddBP;

		gObjTeleport(player.index, MAP_DUEL_ARENA, SpawnX[n], SpawnY[n]);

		GCLifeSend(player.index, 0xFF, (int)lpObj->Life);

		GCManaSend(player.index, 0xFF, (int)lpObj->Mana, lpObj->BP);

		this->Send(player.index, Duel::EventStart, (BYTE)room.mode, Duel::CountdownSeconds, &room, n);
	}

	gLog.Output(LOG_GENERAL, "[Duel][%d] '%s' vs '%s' (mode %d)", room.id, room.player[0].name, room.player[1].name, room.mode);
}

void CDuel::Cancel(Room& room, BYTE reason)
{
	const int id = room.id;

	if (room.state == StateBet)
	{
		for (int n = 0; n < 2; n++)
		{
			const int index = room.player[n].index;

			if (Online(index) != false && gObj[index].Interface.use != 0 && gObj[index].Interface.type == INTERFACE_TRADE)
			{
				gTrade.ResetTrade(index);

				gTrade.GCTradeResultSend(index, 0);
			}
		}
	}

	for (int n = 0; n < 2; n++)
	{
		this->Send(room.player[n].index, Duel::EventEnd, Duel::EndCancelled, reason, &room, n);
	}

	this->Remove(id);
}

void CDuel::Finish(Room& room, int winner, BYTE reason)
{
	if (room.state == StateFinished)
	{
		return;
	}

	room.state = StateFinished;

	room.stateTick = GetTickCount();

	for (int n = 0; n < 2; n++)
	{
		const BYTE result = (winner < 0) ? Duel::EndCancelled : ((n == winner) ? Duel::EndWon : Duel::EndLost);

		this->Send(room.player[n].index, Duel::EventEnd, result, reason, &room, n);
	}

	if (winner < 0)
	{
		gLog.Output(LOG_GENERAL, "[Duel][%d] cancelled (reason %d, %d-%d)", room.id, reason, room.player[0].score, room.player[1].score);

		return;
	}

	const Player& won = room.player[winner];

	const Player& lost = room.player[winner ^ 1];

	gLog.Output(LOG_GENERAL, "[Duel][%d] '%s' beat '%s' %d-%d (mode %d, reason %d)", room.id, won.name, lost.name, won.score, lost.score, room.mode, reason);

	if (room.mode == Duel::ModePractice)
	{
		return;
	}

	if (room.mode == Duel::ModeBet)
	{
		this->PayStake(room, winner);

		gNotice.GCNoticeSendToAll(0, 114, won.name, lost.name);
	}
	else
	{
		gNotice.GCNoticeSendToAll(0, 115, won.name, lost.name, Duel::RankingScore);
	}

	// Los puntos de ranking son del modo por puntos; la apuesta sólo cuenta
	// la victoria.
	GDRankingDuelSaveSend(won.name, true, (room.mode == Duel::ModePoints) ? Duel::RankingScore : 0);

	GDRankingDuelSaveSend(lost.name, false, 0);
}

void CDuel::PayStake(Room& room, int winner)
{
	Player& lost = room.player[winner ^ 1];

	const int wIndex = room.player[winner].index;

	const int lIndex = lost.index;

	if (Online(wIndex) == false || Online(lIndex) == false)
	{
		return;
	}

	LPOBJ lpWinner = &gObj[wIndex];

	LPOBJ lpLoser = &gObj[lIndex];

	for (const CItem& stake : lost.stake)
	{
		// El ítem apostado se busca por tipo y número de serie: pudo cambiar
		// de casilla durante la pelea.
		int slot = -1;

		for (int n = 0; n < INVENTORY_SIZE; n++)
		{
			if (lpLoser->Inventory[n].IsItem() != 0 && lpLoser->Inventory[n].m_Index == stake.m_Index && lpLoser->Inventory[n].m_Serial == stake.m_Serial && lpLoser->Inventory[n].m_Level == stake.m_Level)
			{
				slot = n;

				break;
			}
		}

		if (slot < 0)
		{
			gLog.Output(LOG_GENERAL, "[Duel][%d] stake of '%s' not found (Index: %04d, Serial: %08X)", room.id, lost.name, stake.m_Index, stake.m_Serial);

			continue;
		}

		const BYTE target = gItemManager.InventoryInsertItem(wIndex, lpLoser->Inventory[slot]);

		if (target == 0xFF)
		{
			gLog.Output(LOG_GENERAL, "[Duel][%d] no room in '%s' for the stake (Index: %04d, Serial: %08X)", room.id, room.player[winner].name, stake.m_Index, stake.m_Serial);

			continue;
		}

		gLog.Output(LOG_TRADE, "[DuelStake][%s][%s] - (Index: %04d, Level: %02d, Serial: %08X)", lpLoser->Name, lpWinner->Name, stake.m_Index, stake.m_Level, stake.m_Serial);

		gItemManager.InventoryDelItem(lIndex, slot);

		gItemManager.GCItemDeleteSend(lIndex, (BYTE)slot, 1);
	}

	const DWORD money = (lpLoser->Money < lost.stakeMoney) ? lpLoser->Money : lost.stakeMoney;

	if (money > 0 && gObjCheckMaxMoney(wIndex, money) != 0)
	{
		lpLoser->Money -= money;

		lpWinner->Money += money;

		GCMoneySend(lIndex, lpLoser->Money);

		GCMoneySend(wIndex, lpWinner->Money);
	}

	gItemManager.GCItemListSend(wIndex);

	gItemManager.GCItemListSend(lIndex);

	gObjectManager.CharacterMakePreviewCharSet(lIndex);

	gItemManager.GCItemEquipmentSend(lIndex);

	GDCharacterInfoSaveSend(wIndex);

	GDCharacterInfoSaveSend(lIndex);
}

void CDuel::SendHome(int aIndex)
{
	if (Online(aIndex) == false)
	{
		return;
	}

	LPOBJ lpObj = &gObj[aIndex];

	lpObj->DuelRoom = 0;

	if (lpObj->Map == MAP_DUEL_ARENA)
	{
		gObjMoveGate(aIndex, HomeGate);
	}
}

void CDuel::OnPacket(int aIndex, BYTE head)
{
	if (this->m_Rooms.empty() != false)
	{
		return;
	}

	int slot = 0;

	Room* room = this->Find(aIndex, &slot);

	if (room == nullptr)
	{
		return;
	}

	const DWORD now = GetTickCount();

	room->player[slot].lastPacket = now;

	if (head != HeadLiveClient)
	{
		room->player[slot].lastAction = now;
	}
}

bool CDuel::OnUserDie(LPOBJ lpTarget, LPOBJ lpKiller)
{
	if (lpTarget->Type != OBJECT_USER || lpTarget->DuelRoom == 0)
	{
		return false;
	}

	int slot = 0;

	Room* room = this->Find(lpTarget->Index, &slot);

	if (room == nullptr)
	{
		return false;
	}

	if (room->state != StateFight)
	{
		return true;
	}

	const DWORD now = GetTickCount();

	Player& victim = room->player[slot];

	Player& other = room->player[slot ^ 1];

	if (other.lastDeath != 0 && now - other.lastDeath <= (DWORD)Duel::DoubleKillMs && other.lastAward == Duel::KillScore)
	{
		// El rival murió recién: los dos cayeron juntos y es un punto para
		// cada uno, en vez de dos para el que pegó primero.
		victim.score -= (Duel::KillScore - Duel::DrawScore);

		other.score += Duel::DrawScore;

		other.lastAward = Duel::DrawScore;

		victim.lastAward = Duel::DrawScore;
	}
	else
	{
		other.score += Duel::KillScore;

		victim.lastAward = Duel::KillScore;
	}

	victim.lastDeath = now;

	room->settleTick = now;

	this->SendScore(*room);

	return true;
}

bool CDuel::GetRespawn(LPOBJ lpObj, short* x, short* y)
{
	int slot = 0;

	if (lpObj->DuelRoom == 0 || this->Find(lpObj->Index, &slot) == nullptr)
	{
		return false;
	}

	*x = SpawnX[slot];

	*y = SpawnY[slot];

	return true;
}

bool CDuel::CanAttack(LPOBJ lpObj, LPOBJ lpTarget)
{
	if (lpObj->DuelRoom == 0 || lpObj->DuelRoom != lpTarget->DuelRoom)
	{
		return false;
	}

	const Room* room = this->Find(lpObj->Index);

	return room != nullptr && room->state == StateFight;
}

void CDuel::OnCloseRequest(int aIndex)
{
	int slot = 0;

	Room* room = this->Find(aIndex, &slot);

	if (room == nullptr || room->state == StateFinished)
	{
		return;
	}

	if (room->state >= StateCountdown)
	{
		room->player[slot].closing = true;

		this->Finish(*room, slot ^ 1, Duel::ReasonLeft);
	}
	else
	{
		this->Cancel(*room, Duel::ReasonLeft);
	}
}

void CDuel::OnUserLeave(int aIndex)
{
	int slot = 0;

	Room* room = this->Find(aIndex, &slot);

	if (room == nullptr)
	{
		return;
	}

	if (room->state == StateFinished)
	{
		room->player[slot].index = -1;

		return;
	}

	if (room->state < StateCountdown)
	{
		// Con el trade de la apuesta abierto, la desconexión ya lo deshizo.
		if (room->state == StateBet)
		{
			room->state = StateChoose;
		}

		room->player[slot].index = -1;

		this->Cancel(*room, Duel::ReasonDisconnect);

		return;
	}

	// En la arena: el que cerró el juego pierde; al que se le cortó la
	// conexión se le cancela.  Si los desconecta el server (cierre programado,
	// caída del DataServer/JoinServer), sale uno por uno por acá con los dos
	// activos: no se puede tomar como abandono, o el primero perdería.
	const bool byServer = gGameServerLogOut != 0 || gGameServerDisconnect != 0;

	const bool alive = byServer == false && GetTickCount() - room->player[slot].lastPacket < AliveMs;

	if (alive != false)
	{
		this->Finish(*room, slot ^ 1, Duel::ReasonLeft);
	}
	else
	{
		this->Finish(*room, -1, Duel::ReasonDisconnect);
	}

	// El objeto deja de existir: la sala no lo vuelve a tocar.
	room = this->Find(aIndex, &slot);

	if (room != nullptr)
	{
		room->player[slot].index = -1;
	}

	gObj[aIndex].DuelRoom = 0;
}

void CDuel::MainProc()
{
	if (this->m_Rooms.empty() != false)
	{
		return;
	}

	const DWORD now = GetTickCount();

	// Se recorre por id: Cancel y Finish pueden borrar salas.
	std::vector<int> ids;

	for (const Room& room : this->m_Rooms)
	{
		ids.push_back(room.id);
	}

	for (const int id : ids)
	{
		Room* room = nullptr;

		for (Room& candidate : this->m_Rooms)
		{
			if (candidate.id == id)
			{
				room = &candidate;
			}
		}

		if (room == nullptr)
		{
			continue;
		}

		switch (room->state)
		{
			case StateRequest:
			{
				if (now - room->stateTick >= (DWORD)Duel::RequestSeconds * 1000)
				{
					this->Cancel(*room, Duel::ReasonDeclined);
				}

				break;
			}

			case StateChoose:
			case StateBet:
			{
				if (this->PrepLeft(*room) <= 0)
				{
					this->Cancel(*room, Duel::ReasonPrepTimeout);

					break;
				}

				// Si alguno se fue lejos, murió o cambió de mapa, no hay duelo.
				const int aIndex = room->player[0].index;

				const int bIndex = room->player[1].index;

				if (Online(aIndex) == false || Online(bIndex) == false || gObj[aIndex].Map != gObj[bIndex].Map || gObj[aIndex].DieRegen != 0 || gObj[bIndex].DieRegen != 0)
				{
					this->Cancel(*room, Duel::ReasonLeft);
				}

				break;
			}

			case StateCountdown:
			case StateFight:
			{
				bool ended = false;

				for (int n = 0; n < 2 && ended == false; n++)
				{
					Player& player = room->player[n];

					if (Online(player.index) == false)
					{
						this->Finish(*room, -1, Duel::ReasonDisconnect);

						ended = true;

						break;
					}

					LPOBJ lpObj = &gObj[player.index];

					// Salió de la arena por su cuenta: pierde.
					if (lpObj->Map != MAP_DUEL_ARENA)
					{
						this->Finish(*room, n ^ 1, Duel::ReasonLeft);

						ended = true;

						break;
					}

					if (lpObj->X != player.lastX || lpObj->Y != player.lastY)
					{
						player.lastX = lpObj->X;
						player.lastY = lpObj->Y;
						player.lastAction = now;
					}
				}

				if (ended != false)
				{
					break;
				}

				if (room->state == StateCountdown)
				{
					if (now - room->stateTick >= (DWORD)Duel::CountdownSeconds * 1000)
					{
						room->state = StateFight;

						room->stateTick = now;

						for (int n = 0; n < 2; n++)
						{
							room->player[n].lastAction = now;

							this->Send(room->player[n].index, Duel::EventFight, 0, 0, room, n);
						}
					}

					break;
				}

				// Una muerte se da por cerrada cuando pasó la ventana de la
				// doble muerte: recién ahí puede haber ganador.
				if (room->settleTick != 0 && now - room->settleTick > (DWORD)Duel::DoubleKillMs)
				{
					room->settleTick = 0;

					const int a = room->player[0].score;

					const int b = room->player[1].score;

					if ((a >= Duel::WinScore || b >= Duel::WinScore) && a != b)
					{
						this->Finish(*room, (a > b) ? 0 : 1, Duel::ReasonScore);

						break;
					}
				}

				for (int n = 0; n < 2; n++)
				{
					if (now - room->player[n].lastAction >= (DWORD)Duel::IdleSeconds * 1000)
					{
						this->Finish(*room, -1, Duel::ReasonIdle);

						break;
					}
				}

				break;
			}

			case StateFinished:
			{
				const DWORD elapsed = now - room->stateTick;

				if (elapsed < LeaveDelayMs)
				{
					break;
				}

				bool waiting = false;

				for (int n = 0; n < 2; n++)
				{
					const int index = room->player[n].index;

					if (Online(index) != false && gObj[index].DieRegen != 0 && elapsed < LeaveForceMs)
					{
						waiting = true;
					}
				}

				if (waiting != false)
				{
					break;
				}

				for (int n = 0; n < 2; n++)
				{
					this->SendHome(room->player[n].index);
				}

				this->Remove(id);

				break;
			}
		}
	}
}
