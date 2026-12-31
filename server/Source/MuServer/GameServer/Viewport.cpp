#include "stdafx.h"
#include "Viewport.h"
#include "DarkLordPet.h"
#include "SkinSystem.h"
#include "GameMaster.h"
#include "EffectManager.h"
#include "Guild.h"
#include "GuildManager.h"
#include "GuildUnion.h"
#include "Map.h"
#include "MapManager.h"
#include "Util.h"
#include "ItemManager.h"

CViewport gViewport;

// CharSet expandido (Fase 5, C2): equipo agregado (índice >= 512) de los
// slots 0..8.  El CharSet de 11 bytes sólo lleva vanilla (y el ala custom); con
// esto los demás clientes saben con qué modelo dibujar un arma, armadura, pet o
// montura del catálogo.  Antes viajaba aparte en el F3:EB.
void gObjFillExtItems(LPOBJ lpObj, WORD* item)
{
	for (int n = 0; n < 9; n++)
	{
		item[n] = 0xFFFF;

		if (lpObj->Inventory[n].IsItem() != 0 && lpObj->Inventory[n].m_Index >= MAX_ITEM_VANILLA)
		{
			item[n] = (WORD)lpObj->Inventory[n].m_Index;
		}
#if MU_VERSION >= MU_VERSION_099
		// Mascotas del Dark Lord: van acá porque el CharSet no las puede llevar.
		else if (lpObj->Inventory[n].IsItem() != 0 && PetIsExtItem(n, lpObj->Inventory[n].GetKind()))
		{
			item[n] = (WORD)lpObj->Inventory[n].GetKind();
		}
#endif
	}
}

CViewport::CViewport()
{

}

CViewport::~CViewport()
{

}

bool CViewport::CheckViewportObjectPosition(int aIndex, int map, int x, int y, int view)
{
	LPOBJ lpObj = &gObj[aIndex];

	if (lpObj->Map != map)
	{
		return 0;
	}

	if (lpObj->X < (x - view) || lpObj->X >(x + view) || lpObj->Y < (y - view) || lpObj->Y >(y + view))
	{
		return 0;
	}

	return 1;
}

bool CViewport::CheckViewportObject1(int aIndex, int bIndex, int type)
{
	LPOBJ lpObj = &gObj[aIndex];

	for (int n = 0; n < MAX_VIEWPORT; n++)
	{
		if (lpObj->VpPlayer[n].state != VIEWPORT_NONE && lpObj->VpPlayer[n].index == bIndex && lpObj->VpPlayer[n].type == type)
		{
			return 0;
		}
	}

	return 1;
}

bool CViewport::CheckViewportObject2(int aIndex, int bIndex, int type)
{
	LPOBJ lpObj = &gObj[aIndex];

	for (int n = 0; n < MAX_VIEWPORT; n++)
	{
		if (lpObj->VpPlayer2[n].state != VIEWPORT_NONE && lpObj->VpPlayer2[n].index == bIndex && lpObj->VpPlayer2[n].type == type)
		{
			return 0;
		}
	}

	return 1;
}

bool CViewport::CheckViewportObjectItem(int aIndex, int bIndex, int type)
{
	LPOBJ lpObj = &gObj[aIndex];

	for (int n = 0; n < MAX_VIEWPORT; n++)
	{
		if (lpObj->VpPlayerItem[n].state != VIEWPORT_NONE && lpObj->VpPlayerItem[n].index == bIndex && lpObj->VpPlayerItem[n].type == type)
		{
			return 0;
		}
	}

	return 1;
}

bool CViewport::AddViewportObject1(int aIndex, int bIndex, int type)
{
	LPOBJ lpObj = &gObj[aIndex];

	if (this->CheckViewportObject1(aIndex, bIndex, type) == 0 || (type == OBJECT_MONSTER && gObj[bIndex].Class == 523))
	{
		return 0;
	}

	for (int n = 0; n < MAX_VIEWPORT; n++)
	{
		if (lpObj->VpPlayer[n].state == VIEWPORT_NONE)
		{
			lpObj->VpPlayer[n].state = VIEWPORT_SEND;

			lpObj->VpPlayer[n].index = bIndex;

			lpObj->VpPlayer[n].type = type;

			lpObj->VPCount++;

			return 1;
		}
	}

	return 0;
}

bool CViewport::AddViewportObject2(int aIndex, int bIndex, int type)
{
	LPOBJ lpObj = &gObj[aIndex];

	if (this->CheckViewportObject2(aIndex, bIndex, type) == 0)
	{
		return 0;
	}

	for (int n = 0; n < MAX_VIEWPORT; n++)
	{
		if (lpObj->VpPlayer2[n].state == VIEWPORT_NONE)
		{
			lpObj->VpPlayer2[n].state = VIEWPORT_SEND;

			lpObj->VpPlayer2[n].index = bIndex;

			lpObj->VpPlayer2[n].type = type;

			lpObj->VPCount2++;

			return 1;
		}
	}

	return 0;
}

bool CViewport::AddViewportObjectItem(int aIndex, int bIndex, int type)
{
	LPOBJ lpObj = &gObj[aIndex];

	if (this->CheckViewportObjectItem(aIndex, bIndex, type) == 0)
	{
		return 0;
	}

	for (int n = 0; n < MAX_VIEWPORT; n++)
	{
		if (lpObj->VpPlayerItem[n].state == VIEWPORT_NONE)
		{
			lpObj->VpPlayerItem[n].state = VIEWPORT_SEND;

			lpObj->VpPlayerItem[n].index = bIndex;

			lpObj->VpPlayerItem[n].type = type;

			lpObj->VPCountItem++;

			return 1;
		}
	}

	return 0;
}

void CViewport::DestroyViewportPlayer1(int aIndex)
{
	LPOBJ lpObj = &gObj[aIndex];

	for (int n = 0; n < MAX_VIEWPORT; n++)
	{
		if (lpObj->VpPlayer[n].state != VIEWPORT_SEND && lpObj->VpPlayer[n].state != VIEWPORT_WAIT)
		{
			continue;
		}

		if (lpObj->VpPlayer[n].type != OBJECT_USER)
		{
			continue;
		}

		if (OBJECT_RANGE(lpObj->VpPlayer[n].index) == 0)
		{
			continue;
		}

		LPOBJ lpTarget = &gObj[lpObj->VpPlayer[n].index];

		if (lpTarget->State == OBJECT_CREATE && lpTarget->Live == 0)
		{
			lpObj->VpPlayer[n].state = VIEWPORT_DESTROY;

			continue;
		}

		if (lpTarget->Connected != OBJECT_ONLINE || lpTarget->Teleport != 0)
		{
			lpObj->VpPlayer[n].state = VIEWPORT_DESTROY;

			continue;
		}

		if (lpTarget->State == OBJECT_DIECMD || lpTarget->State == OBJECT_DELCMD)
		{
			lpObj->VpPlayer[n].state = VIEWPORT_DESTROY;

			continue;
		}

		if (lpObj->DuelRoom != lpTarget->DuelRoom || this->CheckViewportObjectPosition(aIndex, lpTarget->Map, lpTarget->X, lpTarget->Y, gMapManager.GetMapViewRange(lpObj->Map)) == 0)
		{
			lpObj->VpPlayer[n].state = VIEWPORT_DESTROY;

			continue;
		}
	}
}

void CViewport::DestroyViewportPlayer2(int aIndex)
{
	LPOBJ lpObj = &gObj[aIndex];

	for (int n = 0; n < MAX_VIEWPORT; n++)
	{
		if (lpObj->VpPlayer2[n].state != VIEWPORT_SEND && lpObj->VpPlayer2[n].state != VIEWPORT_WAIT)
		{
			continue;
		}

		if (lpObj->VpPlayer2[n].type != OBJECT_USER)
		{
			continue;
		}

		if (OBJECT_RANGE(lpObj->VpPlayer2[n].index) == 0)
		{
			continue;
		}

		LPOBJ lpTarget = &gObj[lpObj->VpPlayer2[n].index];

		if (lpTarget->Connected != OBJECT_ONLINE)
		{
			lpObj->VpPlayer2[n].state = VIEWPORT_NONE;

			lpObj->VpPlayer2[n].index = -1;

			lpObj->VPCount2--;

			continue;
		}

		if (lpObj->DuelRoom != lpTarget->DuelRoom || this->CheckViewportObjectPosition(aIndex, lpTarget->Map, lpTarget->X, lpTarget->Y, gMapManager.GetMapViewRange(lpObj->Map)) == 0)
		{
			lpObj->VpPlayer2[n].state = VIEWPORT_NONE;

			lpObj->VpPlayer2[n].index = -1;

			lpObj->VPCount2--;

			continue;
		}
	}
}

void CViewport::DestroyViewportMonster1(int aIndex)
{
	LPOBJ lpObj = &gObj[aIndex];

	for (int n = 0; n < MAX_VIEWPORT; n++)
	{
		if (lpObj->VpPlayer[n].state != VIEWPORT_SEND && lpObj->VpPlayer[n].state != VIEWPORT_WAIT)
		{
			continue;
		}

		if (lpObj->VpPlayer[n].type != OBJECT_MONSTER && lpObj->VpPlayer[n].type != OBJECT_NPC)
		{
			continue;
		}

		if (OBJECT_RANGE(lpObj->VpPlayer[n].index) == 0)
		{
			continue;
		}

		LPOBJ lpTarget = &gObj[lpObj->VpPlayer[n].index];

		if (lpTarget->State == OBJECT_CREATE && lpTarget->Live == 0)
		{
			lpObj->VpPlayer[n].state = VIEWPORT_DESTROY;

			continue;
		}

		if (lpTarget->Connected != OBJECT_ONLINE || lpTarget->Teleport != 0)
		{
			lpObj->VpPlayer[n].state = VIEWPORT_DESTROY;

			continue;
		}

		if (lpTarget->State == OBJECT_DIECMD || lpTarget->State == OBJECT_DELCMD)
		{
			lpObj->VpPlayer[n].state = VIEWPORT_DESTROY;

			continue;
		}

		if (lpObj->DuelRoom != lpTarget->DuelRoom || this->CheckViewportObjectPosition(aIndex, lpTarget->Map, lpTarget->X, lpTarget->Y, gMapManager.GetMapViewRange(lpObj->Map)) == 0)
		{
			lpObj->VpPlayer[n].state = VIEWPORT_DESTROY;

			continue;
		}
	}
}

void CViewport::DestroyViewportMonster2(int aIndex)
{
	LPOBJ lpObj = &gObj[aIndex];

	for (int n = 0; n < MAX_VIEWPORT; n++)
	{
		if (lpObj->VpPlayer2[n].state != VIEWPORT_SEND && lpObj->VpPlayer2[n].state != VIEWPORT_WAIT)
		{
			continue;
		}

		if (lpObj->VpPlayer2[n].type != OBJECT_MONSTER && lpObj->VpPlayer2[n].type != OBJECT_NPC)
		{
			continue;
		}

		if (OBJECT_RANGE(lpObj->VpPlayer2[n].index) == 0)
		{
			continue;
		}

		LPOBJ lpTarget = &gObj[lpObj->VpPlayer2[n].index];

		if (lpTarget->Connected != OBJECT_ONLINE)
		{
			lpObj->VpPlayer2[n].state = VIEWPORT_NONE;

			lpObj->VpPlayer2[n].index = -1;

			lpObj->VPCount2--;

			continue;
		}

		if (lpObj->DuelRoom != lpTarget->DuelRoom || this->CheckViewportObjectPosition(aIndex, lpTarget->Map, lpTarget->X, lpTarget->Y, gMapManager.GetMapViewRange(lpObj->Map)) == 0)
		{
			lpObj->VpPlayer2[n].state = VIEWPORT_NONE;

			lpObj->VpPlayer2[n].index = -1;

			lpObj->VPCount2--;

			continue;
		}
	}
}

void CViewport::DestroyViewportItem(int aIndex)
{
	LPOBJ lpObj = &gObj[aIndex];

	for (int n = 0; n < MAX_VIEWPORT; n++)
	{
		if (lpObj->VpPlayerItem[n].state != VIEWPORT_SEND && lpObj->VpPlayerItem[n].state != VIEWPORT_WAIT)
		{
			continue;
		}

		if (lpObj->VpPlayerItem[n].type != OBJECT_ITEM)
		{
			continue;
		}

		if (MAP_ITEM_RANGE(lpObj->VpPlayerItem[n].index) == 0)
		{
			continue;
		}

		CMapItem* lpMapItem = &gMap[lpObj->Map].m_Item[lpObj->VpPlayerItem[n].index];

		if (lpMapItem->IsItem() == 0)
		{
			lpObj->VpPlayerItem[n].state = VIEWPORT_DESTROY;

			continue;
		}

		if (lpMapItem->m_State == OBJECT_DIECMD)
		{
			lpObj->VpPlayerItem[n].state = VIEWPORT_DESTROY;

			continue;
		}

		if (this->CheckViewportObjectPosition(aIndex, lpObj->Map, lpMapItem->m_X, lpMapItem->m_Y, gMapManager.GetMapViewRange(lpObj->Map)) == 0)
		{
			lpObj->VpPlayerItem[n].state = VIEWPORT_DESTROY;

			continue;
		}
	}
}

void CViewport::CreateViewportPlayer(int aIndex)
{
	LPOBJ lpObj = &gObj[aIndex];

	if (lpObj->Type != OBJECT_USER)
	{
		return;
	}

	for (int n = OBJECT_START_MONSTER; n < MAX_OBJECT; n++)
	{
		if (gObj[n].Connected != OBJECT_ONLINE || n == aIndex)
		{
			continue;
		}

		if (gObj[n].State != OBJECT_CREATE && gObj[n].State != OBJECT_PLAYING)
		{
			continue;
		}

		if (lpObj->DuelRoom == gObj[n].DuelRoom && this->CheckViewportObjectPosition(aIndex, gObj[n].Map, gObj[n].X, gObj[n].Y, gMapManager.GetMapViewRange(lpObj->Map)) != 0)
		{
			this->AddViewportObject1(aIndex, n, gObj[n].Type);

			this->AddViewportObject2(n, aIndex, gObj[aIndex].Type);
		}
	}
}

void CViewport::CreateViewportMonster(int aIndex)
{
	LPOBJ lpObj = &gObj[aIndex];

	if (lpObj->Type != OBJECT_MONSTER && lpObj->Type != OBJECT_NPC)
	{
		return;
	}

	for (int n = MAX_OBJECT_MONSTER; n < MAX_OBJECT; n++)
	{
		if (gObj[n].Connected != OBJECT_ONLINE || n == aIndex)
		{
			continue;
		}

		if (gObj[n].State != OBJECT_CREATE && gObj[n].State != OBJECT_PLAYING)
		{
			continue;
		}

		if (lpObj->DuelRoom == gObj[n].DuelRoom && this->CheckViewportObjectPosition(aIndex, gObj[n].Map, gObj[n].X, gObj[n].Y, gMapManager.GetMapViewRange(lpObj->Map)) != 0)
		{
			this->AddViewportObject1(aIndex, n, gObj[n].Type);

			this->AddViewportObject2(n, aIndex, gObj[aIndex].Type);
		}
	}
}

void CViewport::CreateViewportItem(int aIndex)
{
	LPOBJ lpObj = &gObj[aIndex];

	if (lpObj->Type != OBJECT_USER)
	{
		return;
	}

	for (int n = 0; n < MAX_MAP_ITEM; n++)
	{
		if (gMap[lpObj->Map].m_Item[n].m_Live == 0)
		{
			continue;
		}

		if (gMap[lpObj->Map].m_Item[n].m_State != OBJECT_CREATE && gMap[lpObj->Map].m_Item[n].m_State != OBJECT_PLAYING)
		{
			continue;
		}

		if (this->CheckViewportObjectPosition(aIndex, lpObj->Map, gMap[lpObj->Map].m_Item[n].m_X, gMap[lpObj->Map].m_Item[n].m_Y, gMapManager.GetMapViewRange(lpObj->Map)) != 0)
		{
			this->AddViewportObjectItem(aIndex, n, OBJECT_ITEM);
		}
	}
}

void CViewport::GCViewportDestroySend(int aIndex)
{
	LPOBJ lpObj = &gObj[aIndex];

	BYTE send[256];

	PMSG_VIEWPORT_DESTROY_SEND pMsg;

	pMsg.header.set(0x14, 0);

	int size = sizeof(pMsg);

	pMsg.count = 0;

	PMSG_VIEWPORT_DESTROY info;

	for (int n = 0; n < MAX_VIEWPORT; n++)
	{
		if (lpObj->VpPlayer[n].state != VIEWPORT_DESTROY)
		{
			continue;
		}

		if (lpObj->VpPlayer[n].type != OBJECT_USER && lpObj->VpPlayer[n].type != OBJECT_MONSTER && lpObj->VpPlayer[n].type != OBJECT_NPC)
		{
			continue;
		}

		if (OBJECT_RANGE(lpObj->VpPlayer[n].index) == 0)
		{
			continue;
		}

		info.index[0] = SET_NUMBERHB(lpObj->VpPlayer[n].index);

		info.index[1] = SET_NUMBERLB(lpObj->VpPlayer[n].index);

		memcpy(&send[size], &info, sizeof(info));

		size += sizeof(info);

		pMsg.count++;
	}

	if (pMsg.count > 0)
	{
		pMsg.header.size = size;

		memcpy(send, &pMsg, sizeof(pMsg));

		DataSend(aIndex, send, size);
	}
}

void CViewport::GCViewportDestroyItemSend(int aIndex)
{
	LPOBJ lpObj = &gObj[aIndex];

	BYTE send[1024];

	PMSG_VIEWPORT_DESTROY_ITEM_SEND pMsg;

	pMsg.header.set(0x21, 0);

	int size = sizeof(pMsg);

	pMsg.count = 0;

	PMSG_VIEWPORT_DESTROY info;

	for (int n = 0; n < MAX_VIEWPORT; n++)
	{
		if (lpObj->VpPlayerItem[n].state != VIEWPORT_DESTROY)
		{
			continue;
		}

		if (lpObj->VpPlayerItem[n].type != OBJECT_ITEM)
		{
			continue;
		}

		if (MAP_ITEM_RANGE(lpObj->VpPlayerItem[n].index) == 0)
		{
			continue;
		}

		info.index[0] = SET_NUMBERHB(lpObj->VpPlayerItem[n].index);

		info.index[1] = SET_NUMBERLB(lpObj->VpPlayerItem[n].index);

		memcpy(&send[size], &info, sizeof(info));

		size += sizeof(info);

		pMsg.count++;
	}

	if (pMsg.count > 0)
	{
		pMsg.header.size[0] = SET_NUMBERHB(size);

		pMsg.header.size[1] = SET_NUMBERLB(size);

		memcpy(send, &pMsg, sizeof(pMsg));

		DataSend(aIndex, send, size);
	}
}

void CViewport::GCViewportPlayerSend(int aIndex)
{
	LPOBJ lpObj = &gObj[aIndex];

	BYTE send[8192];

	PMSG_VIEWPORT_SEND pMsg;

	pMsg.header.set(0x12, 0);

	int size = sizeof(pMsg);

	pMsg.count = 0;

	PMSG_VIEWPORT_PLAYER info;

	for (int n = 0; n < MAX_VIEWPORT; n++)
	{
		if (lpObj->VpPlayer[n].state != VIEWPORT_SEND)
		{
			continue;
		}

		if (lpObj->VpPlayer[n].type != OBJECT_USER)
		{
			continue;
		}

		if (OBJECT_RANGE(lpObj->VpPlayer[n].index) == 0)
		{
			continue;
		}

		LPOBJ lpTarget = &gObj[lpObj->VpPlayer[n].index];

		if (gObjIsChangeSkin(lpTarget->Index) != 0)
		{
			continue;
		}

		info.index[0] = SET_NUMBERHB(lpTarget->Index);

		info.index[1] = SET_NUMBERLB(lpTarget->Index);

		if (lpTarget->State == OBJECT_CREATE && lpTarget->Teleport == 0)
		{
			info.index[0] |= 0x80;
		}

		info.x = (BYTE)lpTarget->X;

		info.y = (BYTE)lpTarget->Y;

		lpTarget->CharSet[0] &= 0xF0;

		lpTarget->CharSet[0] |= lpTarget->ViewState & 0x0F;

		memcpy(info.CharSet, lpTarget->CharSet, sizeof(info.CharSet));

		TextField::Copy(info.name, lpTarget->Name);

		info.tx = (BYTE)lpTarget->TX;

		info.ty = (BYTE)lpTarget->TY;

		info.DirAndPkLevel = (lpTarget->Dir * 16) | (lpTarget->PKLevel & 0x0F);

		info.PhysiSpeed = (WORD)lpTarget->PhysiSpeed;

		info.MagicSpeed = (WORD)lpTarget->MagicSpeed;

		gObjFillExtItems(lpTarget, info.ExtItem);

		info.GmLevel = (BYTE)gGameMaster.GetGameMasterLevel(lpTarget);

		info.GmReserved = 0;

		int InfoSize = sizeof(info);

		info.ViewSkillState = lpTarget->ViewSkillState;

		memcpy(&send[size], &info, sizeof(info));

		size += InfoSize;

		pMsg.count++;
	}

	if (pMsg.count > 0)
	{
		pMsg.header.size[0] = SET_NUMBERHB(size);

		pMsg.header.size[1] = SET_NUMBERLB(size);

		memcpy(send, &pMsg, sizeof(pMsg));

		DataSend(aIndex, send, size);

		// Después del 0x12: el color de los Glow Crystals de cada uno.
		for (int n = 0; n < MAX_VIEWPORT; n++)
		{
			if (lpObj->VpPlayer[n].state != VIEWPORT_SEND || lpObj->VpPlayer[n].type != OBJECT_USER || OBJECT_RANGE(lpObj->VpPlayer[n].index) == 0)
			{
				continue;
			}

			if (gObjIsChangeSkin(lpObj->VpPlayer[n].index) == 0)
			{
				gItemManager.GCGlowViewportSend(lpObj->VpPlayer[n].index, aIndex, false);

				gSkinSystem.GCSkinViewportSend(lpObj->VpPlayer[n].index, aIndex, true);
			}
		}
	}
}

void CViewport::GCViewportMonsterSend(int aIndex)
{
	LPOBJ lpObj = &gObj[aIndex];

	BYTE send[8192];

	PMSG_VIEWPORT_SEND pMsg;

	pMsg.header.set(0x13, 0);

	int size = sizeof(pMsg);

	pMsg.count = 0;

	PMSG_VIEWPORT_MONSTER info;

	for (int n = 0; n < MAX_VIEWPORT; n++)
	{
		if (lpObj->VpPlayer[n].state != VIEWPORT_SEND)
		{
			continue;
		}

		if (lpObj->VpPlayer[n].type != OBJECT_MONSTER && lpObj->VpPlayer[n].type != OBJECT_NPC)
		{
			continue;
		}

		if (OBJECT_RANGE(lpObj->VpPlayer[n].index) == 0)
		{
			continue;
		}

		LPOBJ lpTarget = &gObj[lpObj->VpPlayer[n].index];

		if (OBJECT_RANGE(lpTarget->SummonIndex) != 0)
		{
			continue;
		}

		info.index[0] = SET_NUMBERHB(lpTarget->Index);

		info.index[1] = SET_NUMBERLB(lpTarget->Index);

		if (lpTarget->State == OBJECT_CREATE)
		{
			info.index[0] |= 0x80;

			if (lpTarget->Teleport != 0)
			{
				info.index[0] |= 0x40;
			}
		}

		info.type = lpTarget->Class;

		info.x = (BYTE)lpTarget->X;

		info.y = (BYTE)lpTarget->Y;

		info.tx = (BYTE)lpTarget->TX;

		info.ty = (BYTE)lpTarget->TY;

		info.DirAndPkLevel = (lpTarget->Dir * 16) | (lpTarget->PKLevel & 0x0F);

		info.rateHP = gObjHealthRate(lpTarget);

		int InfoSize = sizeof(info);

		info.ViewSkillState = lpTarget->ViewSkillState;

		memcpy(&send[size], &info, sizeof(info));

		size += InfoSize;

		pMsg.count++;
	}

	if (pMsg.count > 0)
	{
		pMsg.header.size[0] = SET_NUMBERHB(size);

		pMsg.header.size[1] = SET_NUMBERLB(size);

		memcpy(send, &pMsg, sizeof(pMsg));

		DataSend(aIndex, send, size);
	}
}

void CViewport::GCViewportSummonSend(int aIndex)
{
	LPOBJ lpObj = &gObj[aIndex];

	BYTE send[8192];

	PMSG_VIEWPORT_SEND pMsg;

	pMsg.header.set(0x1F, 0);

	int size = sizeof(pMsg);

	pMsg.count = 0;

	PMSG_VIEWPORT_SUMMON info;

	for (int n = 0; n < MAX_VIEWPORT; n++)
	{
		if (lpObj->VpPlayer[n].state != VIEWPORT_SEND)
		{
			continue;
		}

		if (lpObj->VpPlayer[n].type != OBJECT_MONSTER && lpObj->VpPlayer[n].type != OBJECT_NPC)
		{
			continue;
		}

		if (OBJECT_RANGE(lpObj->VpPlayer[n].index) == 0)
		{
			continue;
		}

		LPOBJ lpTarget = &gObj[lpObj->VpPlayer[n].index];

		if (OBJECT_RANGE(lpTarget->SummonIndex) == 0)
		{
			continue;
		}

		info.index[0] = SET_NUMBERHB(lpTarget->Index);

		info.index[1] = SET_NUMBERLB(lpTarget->Index);

		if (lpTarget->State == OBJECT_CREATE)
		{
			info.index[0] |= 0x80;
		}

		info.type = lpTarget->Class;

		info.x = (BYTE)lpTarget->X;

		info.y = (BYTE)lpTarget->Y;

		info.tx = (BYTE)lpTarget->TX;

		info.ty = (BYTE)lpTarget->TY;

		info.DirAndPkLevel = (lpTarget->Dir * 16) | (lpTarget->PKLevel & 0x0F);

		TextField::Copy(info.name, gObj[lpTarget->SummonIndex].Name);

		int InfoSize = sizeof(info);

		info.ViewSkillState = lpTarget->ViewSkillState;

		memcpy(&send[size], &info, sizeof(info));

		size += InfoSize;

		pMsg.count++;
	}

	if (pMsg.count > 0)
	{
		pMsg.header.size[0] = SET_NUMBERHB(size);

		pMsg.header.size[1] = SET_NUMBERLB(size);

		memcpy(send, &pMsg, sizeof(pMsg));

		DataSend(aIndex, send, size);
	}
}

void CViewport::GCViewportItemSend(int aIndex)
{
	LPOBJ lpObj = &gObj[aIndex];

	BYTE send[4096];

	PMSG_VIEWPORT_SEND pMsg;

	pMsg.header.set(0x20, 0);

	int size = sizeof(pMsg);

	pMsg.count = 0;

	PMSG_VIEWPORT_ITEM info;

	for (int n = 0; n < MAX_VIEWPORT; n++)
	{
		if (lpObj->VpPlayerItem[n].state != VIEWPORT_SEND)
		{
			continue;
		}

		if (lpObj->VpPlayerItem[n].type != OBJECT_ITEM)
		{
			continue;
		}

		if (MAP_ITEM_RANGE(lpObj->VpPlayerItem[n].index) == 0)
		{
			continue;
		}

		CMapItem* lpMapItem = &gMap[lpObj->Map].m_Item[lpObj->VpPlayerItem[n].index];

		info.index[0] = SET_NUMBERHB(lpObj->VpPlayerItem[n].index);

		info.index[1] = SET_NUMBERLB(lpObj->VpPlayerItem[n].index);

		if (lpMapItem->m_State == OBJECT_CREATE)
		{
			info.index[0] |= 0x80;
		}

		info.x = lpMapItem->m_X;

		info.y = lpMapItem->m_Y;

		memset(info.ItemInfo, 0, sizeof(info.ItemInfo));

		if (lpMapItem->GetKind() == GET_ITEM(14, 15)) // Money
		{
			info.ItemInfo[0] = lpMapItem->m_Index & 0xFF;

			info.ItemInfo[1] = SET_NUMBERLB(SET_NUMBERHW(lpMapItem->m_BuyMoney));

			info.ItemInfo[2] = SET_NUMBERHB(SET_NUMBERLW(lpMapItem->m_BuyMoney));

			info.ItemInfo[3] = (lpMapItem->m_Index & 256) >> 1;

			info.ItemInfo[4] = SET_NUMBERLB(SET_NUMBERLW(lpMapItem->m_BuyMoney));
		}
		else
		{
			gItemManager.ItemByteConvert(info.ItemInfo, (*lpMapItem));
		}

		memcpy(&send[size], &info, sizeof(info));

		size += sizeof(info);

		pMsg.count++;
	}

	if (pMsg.count > 0)
	{
		pMsg.header.size[0] = SET_NUMBERHB(size);

		pMsg.header.size[1] = SET_NUMBERLB(size);

		memcpy(send, &pMsg, sizeof(pMsg));

		DataSend(aIndex, send, size);
	}
}

void CViewport::GCViewportChangeSend(int aIndex)
{
	LPOBJ lpObj = &gObj[aIndex];

	BYTE send[8192];

	PMSG_VIEWPORT_SEND pMsg;

	pMsg.header.set(0x45, 0);

	int size = sizeof(pMsg);

	pMsg.count = 0;

	PMSG_VIEWPORT_CHANGE info;

	for (int n = 0; n < MAX_VIEWPORT; n++)
	{
		if (lpObj->VpPlayer[n].state != VIEWPORT_SEND)
		{
			continue;
		}

		if (lpObj->VpPlayer[n].type != OBJECT_USER)
		{
			continue;
		}

		if (OBJECT_RANGE(lpObj->VpPlayer[n].index) == 0)
		{
			continue;
		}

		LPOBJ lpTarget = &gObj[lpObj->VpPlayer[n].index];

		if (gObjIsChangeSkin(lpTarget->Index) == 0)
		{
			continue;
		}

		info.index[0] = SET_NUMBERHB(lpTarget->Index);

		info.index[1] = SET_NUMBERLB(lpTarget->Index);

		if (lpTarget->State == OBJECT_CREATE && lpTarget->Teleport == 0)
		{
			info.index[0] |= 0x80;
		}

		info.x = (BYTE)lpTarget->X;

		info.y = (BYTE)lpTarget->Y;

		info.skin = (WORD)lpTarget->Change;

		TextField::Copy(info.name, lpTarget->Name);

		info.tx = (BYTE)lpTarget->TX;

		info.ty = (BYTE)lpTarget->TY;

		info.DirAndPkLevel = (lpTarget->Dir * 16) | (lpTarget->PKLevel & 0x0F);

		lpTarget->CharSet[0] &= 0xF0;

		lpTarget->CharSet[0] |= lpTarget->ViewState & 0x0F;

		memcpy(info.CharSet, lpTarget->CharSet, sizeof(info.CharSet));

		int InfoSize = sizeof(info);

		info.ViewSkillState = lpTarget->ViewSkillState;

		memcpy(&send[size], &info, sizeof(info));

		size += InfoSize;

		pMsg.count++;
	}

	if (pMsg.count > 0)
	{
		pMsg.header.size[0] = SET_NUMBERHB(size);

		pMsg.header.size[1] = SET_NUMBERLB(size);

		memcpy(send, &pMsg, sizeof(pMsg));

		DataSend(aIndex, send, size);
	}
}

#if MU_VERSION >= MU_VERSION_099

// Junta las entradas del C2:65 y del C2:67 de un mismo espectador.  Salen los
// dos juntos y en ese orden: el 0x65 le quita la alianza al gremio y el 0x67 se
// la vuelve a poner.
struct GuildViewportWriter
{
	LPOBJ lpViewer;
	BYTE guild[sizeof(PMSG_VIEWPORT_SEND) + (MAX_VIEWPORT * sizeof(PMSG_VIEWPORT_GUILD))];
	BYTE alliance[sizeof(PMSG_VIEWPORT_SEND) + (MAX_VIEWPORT * sizeof(PMSG_VIEWPORT_UNION))];
	int guildCount;
	int allianceCount;

	explicit GuildViewportWriter(LPOBJ lpObj) : lpViewer(lpObj), guildCount(0), allianceCount(0)
	{
	}

	void Add(LPOBJ lpTarget)
	{
		GUILD_INFO* lpGuild = lpTarget->Guild;

		if (lpGuild == 0 || this->guildCount >= MAX_VIEWPORT)
		{
			return;
		}

		PMSG_VIEWPORT_GUILD info;

		info.number = lpGuild->Number;

		info.status = ((lpTarget->GuildStatus < 0) ? 0 : (BYTE)lpTarget->GuildStatus);

		info.type = 0;

		info.relationship = (BYTE)gGuildUnion.Relation(this->lpViewer->Guild, lpGuild);

		info.index[0] = SET_NUMBERHB(lpTarget->Index);

		info.index[1] = SET_NUMBERLB(lpTarget->Index);

		memcpy(&this->guild[sizeof(PMSG_VIEWPORT_SEND) + (this->guildCount * sizeof(info))], &info, sizeof(info));

		this->guildCount++;

		if (lpGuild->Union == 0)
		{
			return;
		}

		PMSG_VIEWPORT_UNION alliance;

		alliance.index[0] = info.index[0];

		alliance.index[1] = info.index[1];

		alliance.number = info.number;

		alliance.relationship = info.relationship;

		TextField::Copy(alliance.UnionName, lpGuild->UnionName);

		memcpy(&this->alliance[sizeof(PMSG_VIEWPORT_SEND) + (this->allianceCount * sizeof(alliance))], &alliance, sizeof(alliance));

		this->allianceCount++;
	}

	void Send()
	{
		this->SendList(this->guild, 0x65, this->guildCount, sizeof(PMSG_VIEWPORT_GUILD));

		this->SendList(this->alliance, 0x67, this->allianceCount, sizeof(PMSG_VIEWPORT_UNION));
	}

	void SendList(BYTE* send, BYTE head, int count, int entry)
	{
		if (count == 0)
		{
			return;
		}

		int size = sizeof(PMSG_VIEWPORT_SEND) + (count * entry);

		PMSG_VIEWPORT_SEND pMsg;

		pMsg.header.set(head, size);

		pMsg.count = (BYTE)count;

		memcpy(send, &pMsg, sizeof(pMsg));

		DataSend(this->lpViewer->Index, send, size);
	}
};

void CViewport::GCViewportGuildSend(int aIndex)
{
	LPOBJ lpObj = &gObj[aIndex];

	GuildViewportWriter writer(lpObj);

	for (int n = 0; n < MAX_VIEWPORT; n++)
	{
		if (lpObj->VpPlayer[n].state != VIEWPORT_SEND || lpObj->VpPlayer[n].type != OBJECT_USER || OBJECT_RANGE(lpObj->VpPlayer[n].index) == false)
		{
			continue;
		}

		writer.Add(&gObj[lpObj->VpPlayer[n].index]);
	}

	writer.Send();
}

void CViewport::GCViewportGuildSend(int aIndex, LPOBJ lpTarget)
{
	GuildViewportWriter writer(&gObj[aIndex]);

	writer.Add(lpTarget);

	writer.Send();
}

#else

void CViewport::GuildInfoFill(PMSG_VIEWPORT_GUILD_INFO* lpInfo, GUILD_INFO* lpGuild)
{
	lpInfo->index[0] = SET_NUMBERHB(lpGuild->Number);

	lpInfo->index[1] = SET_NUMBERLB(lpGuild->Number);

	TextField::Copy(lpInfo->GuildName, lpGuild->Name);

	memcpy(lpInfo->Mark, lpGuild->Mark, sizeof(lpInfo->Mark));
}

void CViewport::GuildMemberFill(PMSG_VIEWPORT_GUILD_MEMBER* lpInfo, LPOBJ lpTarget)
{
	lpInfo->userIndex[0] = SET_NUMBERHB(lpTarget->Index);

	lpInfo->userIndex[1] = SET_NUMBERLB(lpTarget->Index);

	lpInfo->guildIndex[0] = SET_NUMBERHB(lpTarget->Guild->Number);

	lpInfo->guildIndex[1] = SET_NUMBERLB(lpTarget->Guild->Number);
}

void CViewport::GCViewportGuildInfoSend(int aIndex)
{
	LPOBJ lpObj = &gObj[aIndex];

	BYTE send[8192];

	PMSG_VIEWPORT_SEND pMsg;

	pMsg.header.set(0x5A, 0);

	int size = sizeof(pMsg);

	pMsg.count = 0;

	PMSG_VIEWPORT_GUILD_INFO info;

	for (int n = 0; n < MAX_VIEWPORT; n++)
	{
		if (lpObj->VpPlayer[n].state != VIEWPORT_SEND)
		{
			continue;
		}

		if (lpObj->VpPlayer[n].type != OBJECT_USER)
		{
			continue;
		}

		if (OBJECT_RANGE(lpObj->VpPlayer[n].index) == false)
		{
			continue;
		}

		LPOBJ lpTarget = &gObj[lpObj->VpPlayer[n].index];

		if (lpTarget->Guild == 0)
		{
			continue;
		}

		this->GuildInfoFill(&info, lpTarget->Guild);

		memcpy(&send[size], &info, sizeof(info));

		size += sizeof(info);

		pMsg.count++;
	}

	if (pMsg.count > 0)
	{
		pMsg.header.size[0] = SET_NUMBERHB(size);

		pMsg.header.size[1] = SET_NUMBERLB(size);

		memcpy(send, &pMsg, sizeof(pMsg));

		DataSend(aIndex, send, size);
	}
}

// El 0x5A de cada gremio sale con el viewport (GCViewportGuildInfoSend), así
// que este pedido sólo llega de un cliente que lo perdió.  Se contesta sólo por
// un gremio que el jugador tiene a la vista: no sirve para recorrer la lista
// de gremios del server.
void CViewport::CGViewportGuildInfoRecv(PMSG_VIEWPORT_GUILD_INFO_RECV* lpMsg, int aIndex)
{
	if (gObjIsConnectedGP(aIndex) == 0)
	{
		return;
	}

	LPOBJ lpObj = &gObj[aIndex];

	GUILD_INFO* lpGuild = 0;

	if (lpObj->Guild != 0 && (DWORD)lpObj->Guild->Number == lpMsg->GuildNumber)
	{
		lpGuild = lpObj->Guild;
	}

	for (int n = 0; n < MAX_VIEWPORT && lpGuild == 0; n++)
	{
		if (lpObj->VpPlayer[n].state == VIEWPORT_NONE || lpObj->VpPlayer[n].type != OBJECT_USER || OBJECT_RANGE(lpObj->VpPlayer[n].index) == false)
		{
			continue;
		}

		LPOBJ lpTarget = &gObj[lpObj->VpPlayer[n].index];

		if (lpTarget->Guild != 0 && (DWORD)lpTarget->Guild->Number == lpMsg->GuildNumber)
		{
			lpGuild = lpTarget->Guild;
		}
	}

	if (lpGuild == 0)
	{
		return;
	}

	BYTE send[sizeof(PMSG_VIEWPORT_SEND) + sizeof(PMSG_VIEWPORT_GUILD_INFO)];

	PMSG_VIEWPORT_SEND pMsg;

	pMsg.header.set(0x5A, sizeof(send));

	pMsg.count = 1;

	PMSG_VIEWPORT_GUILD_INFO info;

	info.index[0] = SET_NUMBERHB(lpGuild->Number);

	info.index[1] = SET_NUMBERLB(lpGuild->Number);

	TextField::Copy(info.GuildName, lpGuild->Name);

	memcpy(info.Mark, lpGuild->Mark, sizeof(info.Mark));

	memcpy(send, &pMsg, sizeof(pMsg));

	memcpy(&send[sizeof(pMsg)], &info, sizeof(info));

	DataSend(aIndex, send, sizeof(send));
}

void CViewport::GCViewportGuildMemberSend(int aIndex)
{
	LPOBJ lpObj = &gObj[aIndex];

	BYTE send[4096];

	PMSG_VIEWPORT_SEND pMsg;

	pMsg.header.set(0x5B, 0);

	int size = sizeof(pMsg);

	pMsg.count = 0;

	PMSG_VIEWPORT_GUILD_MEMBER info;

	for (int n = 0; n < MAX_VIEWPORT; n++)
	{
		if (lpObj->VpPlayer[n].state != VIEWPORT_SEND)
		{
			continue;
		}

		if (lpObj->VpPlayer[n].type != OBJECT_USER)
		{
			continue;
		}

		if (OBJECT_RANGE(lpObj->VpPlayer[n].index) == false)
		{
			continue;
		}

		LPOBJ lpTarget = &gObj[lpObj->VpPlayer[n].index];

		if (lpTarget->Guild == 0)
		{
			continue;
		}

		this->GuildMemberFill(&info, lpTarget);

		memcpy(&send[size], &info, sizeof(info));

		size += sizeof(info);

		pMsg.count++;
	}

	if (pMsg.count > 0)
	{
		pMsg.header.size[0] = SET_NUMBERHB(size);

		pMsg.header.size[1] = SET_NUMBERLB(size);

		memcpy(send, &pMsg, sizeof(pMsg));

		DataSend(aIndex, send, size);
	}
}

#endif

// En la 0.99 el cliente pide así cada gremio que no conoce.  En las otras líneas
// el 0x5A sale con el viewport (GCViewportGuildInfoSend) y este pedido sólo
// llega de un cliente que lo perdió.  Se contesta sólo por un gremio que el
// jugador tiene a la vista: no sirve para recorrer la lista de gremios del server.
void CViewport::CGViewportGuildInfoRecv(PMSG_VIEWPORT_GUILD_INFO_RECV* lpMsg, int aIndex)
{
	if (gObjIsConnectedGP(aIndex) == 0)
	{
		return;
	}

	LPOBJ lpObj = &gObj[aIndex];

	GUILD_INFO* lpGuild = 0;

	if (lpObj->Guild != 0 && (DWORD)lpObj->Guild->Number == lpMsg->GuildNumber)
	{
		lpGuild = lpObj->Guild;
	}

	for (int n = 0; n < MAX_VIEWPORT && lpGuild == 0; n++)
	{
		if (lpObj->VpPlayer[n].state == VIEWPORT_NONE || lpObj->VpPlayer[n].type != OBJECT_USER || OBJECT_RANGE(lpObj->VpPlayer[n].index) == false)
		{
			continue;
		}

		LPOBJ lpTarget = &gObj[lpObj->VpPlayer[n].index];

		if (lpTarget->Guild != 0 && (DWORD)lpTarget->Guild->Number == lpMsg->GuildNumber)
		{
			lpGuild = lpTarget->Guild;
		}
	}

	if (lpGuild == 0)
	{
		return;
	}

#if MU_VERSION >= MU_VERSION_099

	PMSG_GUILD_VIEWPORT_SEND pMsg;

	pMsg.header.set(0x66, sizeof(pMsg));

	pMsg.unk = 0;

	pMsg.GuildNumber = lpGuild->Number;

	pMsg.type = 0;

	TextField::Copy(pMsg.UnionName, lpGuild->UnionName);

	TextField::Copy(pMsg.GuildName, lpGuild->Name);

	memcpy(pMsg.Mark, lpGuild->Mark, sizeof(pMsg.Mark));

	DataSend(aIndex, (BYTE*)&pMsg, sizeof(pMsg));

#else

	BYTE send[sizeof(PMSG_VIEWPORT_SEND) + sizeof(PMSG_VIEWPORT_GUILD_INFO)];

	PMSG_VIEWPORT_SEND pMsg;

	pMsg.header.set(0x5A, sizeof(send));

	pMsg.count = 1;

	PMSG_VIEWPORT_GUILD_INFO info;

	this->GuildInfoFill(&info, lpGuild);

	memcpy(send, &pMsg, sizeof(pMsg));

	memcpy(&send[sizeof(pMsg)], &info, sizeof(info));

	DataSend(aIndex, send, sizeof(send));

#endif
}

void CViewport::GCViewportSimpleDestroySend(LPOBJ lpObj)
{
	BYTE send[256];

	PMSG_VIEWPORT_DESTROY_SEND pMsg;

	pMsg.header.set(0x14, 0);

	int size = sizeof(pMsg);

	pMsg.count = 0;

	PMSG_VIEWPORT_DESTROY info;

	info.index[0] = SET_NUMBERHB(lpObj->Index);

	info.index[1] = SET_NUMBERLB(lpObj->Index);

	memcpy(&send[size], &info, sizeof(info));

	size += sizeof(info);

	pMsg.count++;

	pMsg.header.size = size;

	memcpy(send, &pMsg, sizeof(pMsg));

	MsgSendV2(lpObj, send, size);
}

void CViewport::GCViewportSimplePlayerSend(LPOBJ lpObj)
{
	if (gObjIsChangeSkin(lpObj->Index) != 0)
	{
		return;
	}

	BYTE send[256];

	PMSG_VIEWPORT_SEND pMsg;

	pMsg.header.set(0x12, 0);

	int size = sizeof(pMsg);

	pMsg.count = 0;

	PMSG_VIEWPORT_PLAYER info;

	info.index[0] = SET_NUMBERHB(lpObj->Index);

	info.index[1] = SET_NUMBERLB(lpObj->Index);

	if (lpObj->State == OBJECT_CREATE && lpObj->Teleport == 0)
	{
		info.index[0] |= 0x80;
	}

	info.x = (BYTE)lpObj->X;

	info.y = (BYTE)lpObj->Y;

	lpObj->CharSet[0] &= 0xF0;

	lpObj->CharSet[0] |= lpObj->ViewState & 0x0F;

	memcpy(info.CharSet, lpObj->CharSet, sizeof(info.CharSet));

	TextField::Copy(info.name, lpObj->Name);

	info.tx = (BYTE)lpObj->TX;

	info.ty = (BYTE)lpObj->TY;

	info.DirAndPkLevel = (lpObj->Dir * 16) | (lpObj->PKLevel & 0x0F);

	info.PhysiSpeed = (WORD)lpObj->PhysiSpeed;

	info.MagicSpeed = (WORD)lpObj->MagicSpeed;

	gObjFillExtItems(lpObj, info.ExtItem);

	info.GmLevel = (BYTE)gGameMaster.GetGameMasterLevel(lpObj);

	info.GmReserved = 0;

	int InfoSize = sizeof(info);

	info.ViewSkillState = lpObj->ViewSkillState;

	memcpy(&send[size], &info, sizeof(info));

	size += InfoSize;

	pMsg.count++;

	pMsg.header.size[0] = SET_NUMBERHB(size);

	pMsg.header.size[1] = SET_NUMBERLB(size);

	memcpy(send, &pMsg, sizeof(pMsg));

	DataSend(lpObj->Index, send, size);

	MsgSendV2(lpObj, send, size);

	gItemManager.GCGlowViewportSend(lpObj->Index, -1, false);

	gSkinSystem.GCSkinViewportSend(lpObj->Index, -1, true);
}

void CViewport::GCViewportSimpleMonsterSend(LPOBJ lpObj)
{
	if (OBJECT_RANGE(lpObj->SummonIndex) != 0)
	{
		return;
	}

	BYTE send[256];

	PMSG_VIEWPORT_SEND pMsg;

	pMsg.header.set(0x13, 0);

	int size = sizeof(pMsg);

	pMsg.count = 0;

	PMSG_VIEWPORT_MONSTER info;

	info.index[0] = SET_NUMBERHB(lpObj->Index);

	info.index[1] = SET_NUMBERLB(lpObj->Index);

	if (lpObj->State == OBJECT_CREATE)
	{
		info.index[0] |= 0x80;

		if (lpObj->Teleport != 0)
		{
			info.index[0] |= 0x40;
		}
	}

	info.type = lpObj->Class;

	info.x = (BYTE)lpObj->X;

	info.y = (BYTE)lpObj->Y;

	info.tx = (BYTE)lpObj->TX;

	info.ty = (BYTE)lpObj->TY;

	info.DirAndPkLevel = (lpObj->Dir * 16) | (lpObj->PKLevel & 0x0F);

	info.rateHP = gObjHealthRate(lpObj);

	int InfoSize = sizeof(info);

	info.ViewSkillState = lpObj->ViewSkillState;

	memcpy(&send[size], &info, sizeof(info));

	size += InfoSize;

	pMsg.count++;

	pMsg.header.size[0] = SET_NUMBERHB(size);

	pMsg.header.size[1] = SET_NUMBERLB(size);

	memcpy(send, &pMsg, sizeof(pMsg));

	MsgSendV2(lpObj, send, size);
}

void CViewport::GCViewportSimpleSummonSend(LPOBJ lpObj)
{
	if (OBJECT_RANGE(lpObj->SummonIndex) == 0)
	{
		return;
	}

	BYTE send[256];

	PMSG_VIEWPORT_SEND pMsg;

	pMsg.header.set(0x1F, 0);

	int size = sizeof(pMsg);

	pMsg.count = 0;

	PMSG_VIEWPORT_SUMMON info;

	info.index[0] = SET_NUMBERHB(lpObj->Index);

	info.index[1] = SET_NUMBERLB(lpObj->Index);

	if (lpObj->State == OBJECT_CREATE)
	{
		info.index[0] |= 0x80;
	}

	info.type = lpObj->Class;

	info.x = (BYTE)lpObj->X;

	info.y = (BYTE)lpObj->Y;

	info.tx = (BYTE)lpObj->TX;

	info.ty = (BYTE)lpObj->TY;

	info.DirAndPkLevel = (lpObj->Dir * 16) | (lpObj->PKLevel & 0x0F);

	TextField::Copy(info.name, gObj[lpObj->SummonIndex].Name);

	int InfoSize = sizeof(info);

	info.ViewSkillState = lpObj->ViewSkillState;

	memcpy(&send[size], &info, sizeof(info));

	size += InfoSize;

	pMsg.count++;

	pMsg.header.size[0] = SET_NUMBERHB(size);

	pMsg.header.size[1] = SET_NUMBERLB(size);

	memcpy(send, &pMsg, sizeof(pMsg));

	MsgSendV2(lpObj, send, size);
}

void CViewport::GCViewportSimpleChangeSend(LPOBJ lpObj)
{
	if (gObjIsChangeSkin(lpObj->Index) == 0)
	{
		return;
	}

	BYTE send[256];

	PMSG_VIEWPORT_SEND pMsg;

	pMsg.header.set(0x45, 0);

	int size = sizeof(pMsg);

	pMsg.count = 0;

	PMSG_VIEWPORT_CHANGE info;

	info.index[0] = SET_NUMBERHB(lpObj->Index) | 0x80;

	info.index[1] = SET_NUMBERLB(lpObj->Index);

	info.x = (BYTE)lpObj->X;

	info.y = (BYTE)lpObj->Y;

	info.skin = (WORD)lpObj->Change;

	TextField::Copy(info.name, lpObj->Name);

	info.tx = (BYTE)lpObj->TX;

	info.ty = (BYTE)lpObj->TY;

	info.DirAndPkLevel = (lpObj->Dir * 16) | (lpObj->PKLevel & 0x0F);

	lpObj->CharSet[0] &= 0xF0;

	lpObj->CharSet[0] |= lpObj->ViewState & 0x0F;

	memcpy(info.CharSet, lpObj->CharSet, sizeof(info.CharSet));

	int InfoSize = sizeof(info);

	info.ViewSkillState = lpObj->ViewSkillState;

	memcpy(&send[size], &info, sizeof(info));

	size += InfoSize;

	pMsg.count++;

	pMsg.header.size[0] = SET_NUMBERHB(size);

	pMsg.header.size[1] = SET_NUMBERLB(size);

	memcpy(send, &pMsg, sizeof(pMsg));

	DataSend(lpObj->Index, send, size);

	MsgSendV2(lpObj, send, size);
}

#if MU_VERSION < MU_VERSION_099

void CViewport::GCViewportSimpleGuildInfoSend(LPOBJ lpObj)
{
	if (lpObj->Guild == 0)
	{
		return;
	}

	BYTE send[256];

	PMSG_VIEWPORT_SEND pMsg;

	pMsg.header.set(0x5A, 0);

	int size = sizeof(pMsg);

	pMsg.count = 0;

	PMSG_VIEWPORT_GUILD_INFO info;

	this->GuildInfoFill(&info, lpObj->Guild);

	memcpy(&send[size], &info, sizeof(info));

	size += sizeof(info);

	pMsg.count++;

	pMsg.header.size[0] = SET_NUMBERHB(size);

	pMsg.header.size[1] = SET_NUMBERLB(size);

	memcpy(send, &pMsg, sizeof(pMsg));

	DataSend(lpObj->Index, send, size);

	MsgSendV2(lpObj, send, size);
}

void CViewport::GCViewportSimpleGuildMemberSend(LPOBJ lpObj)
{
	if (lpObj->Guild == 0)
	{
		return;
	}

	BYTE send[256];

	PMSG_VIEWPORT_SEND pMsg;

	pMsg.header.set(0x5B, 0);

	int size = sizeof(pMsg);

	pMsg.count = 0;

	PMSG_VIEWPORT_GUILD_MEMBER info;

	info.userIndex[0] = SET_NUMBERHB(lpObj->Index);

	info.userIndex[1] = SET_NUMBERLB(lpObj->Index);

	info.guildIndex[0] = SET_NUMBERHB(lpObj->Guild->Number);

	info.guildIndex[1] = SET_NUMBERLB(lpObj->Guild->Number);

	memcpy(&send[size], &info, sizeof(info));

	size += sizeof(info);

	pMsg.count++;

	pMsg.header.size[0] = SET_NUMBERHB(size);

	pMsg.header.size[1] = SET_NUMBERLB(size);

	memcpy(send, &pMsg, sizeof(pMsg));

	DataSend(lpObj->Index, send, size);

	MsgSendV2(lpObj, send, size);
}

#endif
