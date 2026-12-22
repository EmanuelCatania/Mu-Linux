#include "stdafx.h"
#include "FriendshipStone.h"
#include "DSProtocol.h"
#include "ItemManager.h"
#include "Message.h"
#include "Notice.h"
#include "Party.h"
#include "ServerInfo.h"
#include "Util.h"

CFriendshipStone gFriendshipStone;

// La fecha sale del reloj del server: el cliente no interviene.
bool CFriendshipStone::IsEventMonth()
{
	SYSTEMTIME now;

	GetLocalTime(&now);

	return gServerInfo.m_FriendshipStoneMonth != 0 && now.wMonth == gServerInfo.m_FriendshipStoneMonth;
}

bool CFriendshipStone::IsEventDay()
{
	SYSTEMTIME now;

	GetLocalTime(&now);

	return this->IsEventMonth() && gServerInfo.m_FriendshipStoneDay != 0 && now.wDay == gServerInfo.m_FriendshipStoneDay;
}

int CFriendshipStone::GetDropRate(LPOBJ lpMonster, LPOBJ lpTarget)
{
	if (gServerInfo.m_FriendshipStoneEvent == 0 || lpTarget->Type != OBJECT_USER)
	{
		return 0;
	}

	if (lpMonster->Level < gServerInfo.m_FriendshipStoneMonsterLevel)
	{
		return 0;
	}

	int rate = 0;

	// Party completo: cuentan sólo los miembros que están al lado, como para
	// repartir la experiencia, así no sirve dejar cuatro personajes en el pueblo.
	if (gServerInfo.m_FriendshipStonePartyRate > 0 && gParty.IsParty(lpTarget->PartyNumber) != 0)
	{
		PARTY_INFO* lpParty = &gParty.m_PartyInfo[lpTarget->PartyNumber];

		int nearby = 0;

		for (int n = 0; n < MAX_PARTY_USER; n++)
		{
			if (OBJECT_RANGE(lpParty->Index[n]) != 0 && gObj[lpParty->Index[n]].Map == lpMonster->Map && gObjCalcDistance(lpMonster, &gObj[lpParty->Index[n]]) < MAX_PARTY_DISTANCE)
			{
				nearby++;
			}
		}

		if (nearby >= MAX_PARTY_USER)
		{
			rate = gServerInfo.m_FriendshipStonePartyRate;
		}
	}

	if (this->IsEventMonth() && gServerInfo.m_FriendshipStoneMonthRate > rate)
	{
		rate = gServerInfo.m_FriendshipStoneMonthRate;
	}

	if (this->IsEventDay() && gServerInfo.m_FriendshipStoneDayRate > rate)
	{
		rate = gServerInfo.m_FriendshipStoneDayRate;
	}

	return rate;
}

bool CFriendshipStone::MonsterDrop(LPOBJ lpMonster, LPOBJ lpTarget)
{
	int rate = this->GetDropRate(lpMonster, lpTarget);

	if (rate <= 0 || (int)(GetLargeRand() % 1000000) >= rate)
	{
		return false;
	}

	GDCreateItemSend(lpTarget->Index, lpMonster->Map, (BYTE)lpMonster->X, (BYTE)lpMonster->Y, GET_ITEM(14, 21), FRIENDSHIP_STONE_LEVEL, 1, 0, 0, 0, lpTarget->Index, 0);

	return true;
}

bool CFriendshipStone::IsStone(CItem* lpItem)
{
	return lpItem->m_Index == GET_ITEM(14, 21) && lpItem->m_Level == FRIENDSHIP_STONE_LEVEL;
}

void CFriendshipStone::OnPickup(LPOBJ lpObj)
{
	if (gServerInfo.m_FriendshipStoneEvent == 0 || this->IsEventDay() == false)
	{
		return;
	}

	gNotice.GCNoticeSend(lpObj->Index, 1, "%s", gMessage.GetTextMessage(129, lpObj->Lang));
}
