#include "stdafx.h"
#include "SeasonItem.h"
#include "DSProtocol.h"
#include "ItemManager.h"
#include "ServerInfo.h"
#include "Util.h"

#if MU_VERSION >= MU_VERSION_099

CSeasonItem gSeasonItem;

bool CSeasonItem::HeartMap(int map)
{
	// Lista separada por comas ("0,2,3").  Vacía = ningún mapa.
	const char* p = gServerInfo.m_DarkLordHeartDropMaps;

	while (*p != 0)
	{
		while (*p == ' ' || *p == ',')
		{
			p++;
		}

		if (*p < '0' || *p > '9')
		{
			break;
		}

		int value = 0;

		while (*p >= '0' && *p <= '9')
		{
			value = (value * 10) + (*p - '0');

			p++;
		}

		if (value == map)
		{
			return true;
		}
	}

	return false;
}

bool CSeasonItem::HeartAllowed(LPOBJ lpObj)
{
	return lpObj->Level <= gServerInfo.m_DarkLordHeartMaxLevel && lpObj->Reset <= gServerInfo.m_DarkLordHeartMaxReset;
}

int CSeasonItem::HeartRate(LPOBJ lpMonster, LPOBJ lpTarget)
{
	if (gServerInfo.m_DarkLordHeartEvent == 0 || this->HeartMap(lpMonster->Map) == false)
	{
		return 0;
	}

	return (this->HeartAllowed(lpTarget) == false) ? 0 : gServerInfo.m_DarkLordHeartDropRate;
}

int CSeasonItem::MoonCakeRate(LPOBJ lpMonster)
{
	// La fecha sale del reloj del server: el cliente no interviene.
	if (gServerInfo.m_MoonCakeEvent == 0 || gServerInfo.m_MoonCakeMonth == 0 || lpMonster->Level < gServerInfo.m_MoonCakeMonsterLevel)
	{
		return 0;
	}

	SYSTEMTIME now;

	GetLocalTime(&now);

	if (now.wMonth != gServerInfo.m_MoonCakeMonth)
	{
		return 0;
	}

	int rate = gServerInfo.m_MoonCakeMonthRate;

	if (gServerInfo.m_MoonCakeDay != 0 && now.wDay == gServerInfo.m_MoonCakeDay && gServerInfo.m_MoonCakeDayRate > rate)
	{
		rate = gServerInfo.m_MoonCakeDayRate;
	}

	return rate;
}

bool CSeasonItem::MonsterDrop(LPOBJ lpMonster, LPOBJ lpTarget)
{
	if (lpTarget->Type != OBJECT_USER)
	{
		return false;
	}

	const struct
	{
		int rate;
		int item;
		int level;
	} drops[] =
	{
		{ this->HeartRate(lpMonster, lpTarget), GET_ITEM(14, 11), DARK_LORD_HEART_LEVEL },
		{ this->MoonCakeRate(lpMonster), GET_ITEM(14, 11), MOON_CAKE_LEVEL },
		{ gServerInfo.m_SignOfLordDropRate, GET_ITEM(14, 21), SIGN_OF_LORD_LEVEL },
	};

	for (const auto& drop : drops)
	{
		if (drop.rate <= 0 || (int)(GetLargeRand() % 1000000) >= drop.rate)
		{
			continue;
		}

		GDCreateItemSend(lpTarget->Index, lpMonster->Map, (BYTE)lpMonster->X, (BYTE)lpMonster->Y, drop.item, (BYTE)drop.level, (BYTE)gItemManager.GetItemDurability(drop.item, drop.level, 0), 0, 0, 0, lpTarget->Index, 0);

		return true;
	}

	return false;
}

bool CSeasonItem::IsDarkLordHeart(CItem* lpItem)
{
	return lpItem->m_Index == GET_ITEM(14, 11) && lpItem->m_Level == DARK_LORD_HEART_LEVEL;
}

#endif
