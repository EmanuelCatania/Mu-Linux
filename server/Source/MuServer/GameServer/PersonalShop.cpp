#include "stdafx.h"
#include "PersonalShop.h"
#include "DSProtocol.h"
#include "ItemMove.h"
#include "Log.h"
#include "Protocol.h"
#include "ServerInfo.h"
#include "TextField.h"
#include "User.h"
#include "Util.h"
#include "Viewport.h"

#if MU_VERSION >= MU_VERSION_098

CPersonalShop gPersonalShop;

namespace
{
	// El nombre del paquete tiene que ser el del personaje: el índice solo no
	// alcanza, porque entre que el cliente lo vio y lo pide el slot pudo cambiar
	// de dueño.
	bool SameName(const char* packetName, const char* objectName)
	{
		char name[CHARACTER_NAME_BUFFER] = { 0 };

		memcpy(name, packetName, CHARACTER_NAME_SIZE);

		return strcmp(name, objectName) == 0;
	}
}

bool CPersonalShop::IsEmpty(int aIndex)
{
	for (int n = INVENTORY_MAIN_SIZE; n < INVENTORY_SIZE; n++)
	{
		if (gObj[aIndex].Inventory[n].IsItem() != 0)
		{
			return false;
		}
	}

	return true;
}

// Se abre con al menos un ítem, y todos con precio.
bool CPersonalShop::CanOpen(int aIndex)
{
	int count = 0;

	for (int n = INVENTORY_MAIN_SIZE; n < INVENTORY_SIZE; n++)
	{
		if (gObj[aIndex].Inventory[n].IsItem() != 0)
		{
			if (gObj[aIndex].Inventory[n].m_PShopValue <= 0)
			{
				return false;
			}

			count++;
		}
	}

	return count > 0;
}

void CPersonalShop::Close(int aIndex)
{
	LPOBJ lpObj = &gObj[aIndex];

	if (lpObj->PShopOpen == 0)
	{
		return;
	}

	lpObj->PShopOpen = 0;

	memset(lpObj->PShopText, 0, sizeof(lpObj->PShopText));

	this->GCPShopCloseSend(aIndex, 1);
}

bool CPersonalShop::CheckViewport(int aIndex, int bIndex)
{
	for (int n = 0; n < gObj[aIndex].VpPShopPlayerCount; n++)
	{
		if (gObj[aIndex].VpPShopPlayer[n] == bIndex)
		{
			return false;
		}
	}

	return true;
}

void CPersonalShop::CGPShopSetItemPriceRecv(PMSG_PSHOP_SET_ITEM_PRICE_RECV* lpMsg, int aIndex)
{
	LPOBJ lpObj = &gObj[aIndex];

	if (gObjIsConnectedGP(aIndex) == 0)
	{
		return;
	}

	if (INVENTORY_SHOP_RANGE(lpMsg->slot) == 0)
	{
		this->GCPShopSetItemPriceSend(aIndex, 2, lpMsg->slot);
		return;
	}

	if (lpObj->Inventory[lpMsg->slot].IsItem() == 0)
	{
		this->GCPShopSetItemPriceSend(aIndex, 3, lpMsg->slot);
		return;
	}

	int price = (int)MAKE_NUMBERDW(MAKE_NUMBERW(lpMsg->price[3], lpMsg->price[2]), MAKE_NUMBERW(lpMsg->price[1], lpMsg->price[0]));

	if (price <= 0 || price > MAX_PERSONAL_SHOP_MONEY)
	{
		this->GCPShopSetItemPriceSend(aIndex, 4, lpMsg->slot);
		return;
	}

	if (lpObj->Level <= 5)
	{
		this->GCPShopSetItemPriceSend(aIndex, 5, lpMsg->slot);
		return;
	}

	// Lo que no se puede comerciar (ItemMove.txt) tampoco se pone a la venta.
	if (gItemMove.CheckItemMoveAllowTrade(lpObj->Inventory[lpMsg->slot].m_Index) == 0)
	{
		this->GCPShopSetItemPriceSend(aIndex, 3, lpMsg->slot);
		return;
	}

	lpObj->Inventory[lpMsg->slot].m_PShopValue = price;

	this->GCPShopSetItemPriceSend(aIndex, 1, lpMsg->slot);
}

void CPersonalShop::CGPShopOpenRecv(PMSG_PSHOP_OPEN_RECV* lpMsg, int aIndex)
{
	LPOBJ lpObj = &gObj[aIndex];

	if (gObjIsConnectedGP(aIndex) == 0)
	{
		return;
	}

	if (gServerInfo.m_PersonalShopSwitch == 0)
	{
		this->GCPShopOpenSend(aIndex, 0);
		return;
	}

	if (lpObj->Interface.use != 0 || lpObj->Teleport != 0 || lpObj->DieRegen != 0)
	{
		this->GCPShopOpenSend(aIndex, 0);
		return;
	}

	if (this->CanOpen(aIndex) == false)
	{
		this->GCPShopOpenSend(aIndex, 0);
		return;
	}

	if (lpObj->Level <= 5)
	{
		this->GCPShopOpenSend(aIndex, 2);
		return;
	}

	bool wasOpen = lpObj->PShopOpen != 0;

	lpObj->PShopOpen = 1;

	memcpy(lpObj->PShopText, lpMsg->text, sizeof(lpMsg->text));

	lpObj->PShopText[sizeof(lpObj->PShopText) - 1] = 0;

	// Ya abierta: sólo cambia el título para los que la ven.
	if (wasOpen)
	{
		this->GCPShopTextChangeSend(aIndex);
	}

	this->GCPShopOpenSend(aIndex, 1);
}

void CPersonalShop::CGPShopCloseRecv(int aIndex)
{
	if (gObjIsConnectedGP(aIndex) == 0)
	{
		return;
	}

	this->Close(aIndex);
}

void CPersonalShop::CGPShopItemListRecv(PMSG_PSHOP_ITEM_LIST_RECV* lpMsg, int aIndex)
{
	LPOBJ lpObj = &gObj[aIndex];

	if (gObjIsConnectedGP(aIndex) == 0)
	{
		return;
	}

	int bIndex = MAKE_NUMBERW(lpMsg->index[0], lpMsg->index[1]);

	if (OBJECT_USER_RANGE(bIndex) == 0 || bIndex == aIndex || gObjIsConnectedGP(bIndex) == 0)
	{
		return;
	}

	LPOBJ lpTarget = &gObj[bIndex];

	if (lpTarget->PShopOpen == 0)
	{
		this->GCPShopItemListSend(aIndex, bIndex, 3, 0);
		return;
	}

	if (SameName(lpMsg->name, lpTarget->Name) == false)
	{
		this->GCPShopItemListSend(aIndex, bIndex, 2, 0);
		return;
	}

	lpObj->PShopWantDeal = 1;
	lpObj->PShopDealerIndex = bIndex;
	TextField::Copy(lpObj->PShopDealerName, lpTarget->Name);

	this->GCPShopItemListSend(aIndex, bIndex, 1, 0);
}

void CPersonalShop::CGPShopBuyItemRecv(PMSG_PSHOP_BUY_ITEM_RECV* lpMsg, int aIndex)
{
	LPOBJ lpObj = &gObj[aIndex];

	if (gObjIsConnectedGP(aIndex) == 0)
	{
		return;
	}

	int bIndex = MAKE_NUMBERW(lpMsg->index[0], lpMsg->index[1]);

	if (OBJECT_USER_RANGE(bIndex) == 0 || bIndex == aIndex || gObjIsConnectedGP(bIndex) == 0)
	{
		return;
	}

	LPOBJ lpTarget = &gObj[bIndex];

	if (lpTarget->PShopOpen == 0)
	{
		this->GCPShopBuyItemSend(aIndex, bIndex, 0, 3);
		return;
	}

	if (lpTarget->PShopTransaction != 0)
	{
		this->GCPShopBuyItemSend(aIndex, bIndex, 0, 4);
		return;
	}

	if (INVENTORY_SHOP_RANGE(lpMsg->slot) == 0)
	{
		this->GCPShopBuyItemSend(aIndex, bIndex, 0, 5);
		return;
	}

	gObjFixInventoryPointer(aIndex);

	if (lpObj->Transaction == 1 || lpObj->Interface.use != 0)
	{
		this->GCPShopBuyItemSend(aIndex, bIndex, 0, 6);
		return;
	}

	if (SameName(lpMsg->name, lpTarget->Name) == false)
	{
		this->GCPShopBuyItemSend(aIndex, bIndex, 0, 6);
		return;
	}

	CItem* lpItem = &lpTarget->Inventory[lpMsg->slot];

	if (lpItem->IsItem() == 0 || lpItem->m_PShopValue <= 0)
	{
		this->GCPShopBuyItemSend(aIndex, bIndex, 0, 6);
		return;
	}

	DWORD price = (DWORD)lpItem->m_PShopValue;

	if (lpObj->Money < price)
	{
		this->GCPShopBuyItemSend(aIndex, bIndex, 0, 7);
		return;
	}

	if (gObjCheckMaxMoney(bIndex, price) == 0)
	{
		this->GCPShopBuyItemSend(aIndex, bIndex, 0, 8);
		return;
	}

	lpTarget->PShopTransaction = 1;

	BYTE result = gItemManager.InventoryInsertItem(aIndex, *lpItem);

	if (result == 0xFF)
	{
		// El 5.2 dejaba PShopTransaction en 1 acá y la tienda quedaba trabada.
		lpTarget->PShopTransaction = 0;
		this->GCPShopBuyItemSend(aIndex, bIndex, 0, 8);
		return;
	}

	// El comprador no hereda el precio del vendedor.
	lpObj->Inventory[result].m_PShopValue = -1;

	gLog.Output(LOG_TRADE, "[SellPersonalShopItem][%s][%s] - (Account: %s, Name: %s, Value: %u, Index: %04d, Level: %02d, Serial: %08X, Option1: %01d, Option2: %01d, Option3: %01d, ExceOption: %03d)", lpTarget->Account, lpTarget->Name, lpObj->Account, lpObj->Name, price, lpItem->m_Index, lpItem->m_Level, lpItem->m_Serial, lpItem->m_SkillOption, lpItem->m_LuckOption, lpItem->m_AddOption, lpItem->m_ExceOption);

	lpObj->Money -= price;

	GCMoneySend(aIndex, lpObj->Money);

	this->GCPShopBuyItemSend(aIndex, bIndex, result, 1);

	GDCharacterInfoSaveSend(aIndex);

	lpTarget->Money += price;

	GCMoneySend(bIndex, lpTarget->Money);

	this->GCPShopSellItemSend(bIndex, aIndex, lpMsg->slot);

	gItemManager.InventoryDelItem(bIndex, lpMsg->slot);

	gItemManager.GCItemDeleteSend(bIndex, lpMsg->slot, 1);

	GDCharacterInfoSaveSend(bIndex);

	// Vacía: se cierra sola.  Si no, los que la miran reciben la lista nueva.
	if (this->IsEmpty(bIndex))
	{
		this->Close(bIndex);
	}
	else
	{
		lpTarget->PShopItemChange = 1;
	}

	lpTarget->PShopTransaction = 0;
}

void CPersonalShop::CGPShopLeaveRecv(PMSG_PSHOP_LEAVE_RECV* lpMsg, int aIndex)
{
	LPOBJ lpObj = &gObj[aIndex];

	if (gObjIsConnectedGP(aIndex) == 0)
	{
		return;
	}

	lpObj->PShopWantDeal = 0;
	lpObj->PShopDealerIndex = -1;
	memset(lpObj->PShopDealerName, 0, sizeof(lpObj->PShopDealerName));
}

// Una vez por vuelta de viewport: manda los carteles nuevos y refresca la lista
// del que está mirando una tienda.
void CPersonalShop::GCPShopViewportSend(int aIndex)
{
	if (gObjIsConnectedGP(aIndex) == 0)
	{
		return;
	}

	LPOBJ lpObj = &gObj[aIndex];

	if (lpObj->RegenOk > 0)
	{
		return;
	}

	if (lpObj->PShopRedrawAbs != 0)
	{
		lpObj->VpPShopPlayerCount = 0;
		lpObj->PShopRedrawAbs = 0;
	}

	int IndexTable[MAX_VIEWPORT];
	int IndexCount = 0;

	BYTE send[4096];

	PMSG_PSHOP_VIEWPORT_SEND pMsg;

	pMsg.header.set(0x3F, 0x00, 0);

	int size = sizeof(pMsg);

	pMsg.count = 0;

	for (int n = 0; n < MAX_VIEWPORT; n++)
	{
		if (lpObj->VpPlayer[n].state != VIEWPORT_WAIT || lpObj->VpPlayer[n].type != OBJECT_USER)
		{
			continue;
		}

		int bIndex = lpObj->VpPlayer[n].index;

		if (OBJECT_USER_RANGE(bIndex) == 0 || gObj[bIndex].PShopOpen == 0)
		{
			continue;
		}

		IndexTable[IndexCount++] = bIndex;

		if (this->CheckViewport(aIndex, bIndex) == false)
		{
			continue;
		}

		PMSG_PSHOP_VIEWPORT info;

		info.index[0] = SET_NUMBERHB(bIndex);
		info.index[1] = SET_NUMBERLB(bIndex);

		memcpy(info.text, gObj[bIndex].PShopText, sizeof(info.text));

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

	for (int n = 0; n < IndexCount; n++)
	{
		lpObj->VpPShopPlayer[n] = IndexTable[n];
	}

	lpObj->VpPShopPlayerCount = IndexCount;

	if (lpObj->PShopWantDeal != 0)
	{
		int dealer = lpObj->PShopDealerIndex;

		if (OBJECT_USER_RANGE(dealer) == 0 || gObjIsConnectedGP(dealer) == 0 || gObj[dealer].PShopOpen == 0)
		{
			lpObj->PShopWantDeal = 0;
			lpObj->PShopDealerIndex = -1;
			memset(lpObj->PShopDealerName, 0, sizeof(lpObj->PShopDealerName));

			// El 5.2 mandaba el índice ya en -1.
			this->GCPShopLeaveSend(aIndex, dealer);
		}
		else if (gObj[dealer].PShopItemChange != 0)
		{
			this->GCPShopItemListSend(aIndex, dealer, 1, 1);
		}
	}
}

void CPersonalShop::GCPShopSetItemPriceSend(int aIndex, BYTE result, BYTE slot)
{
	PMSG_PSHOP_SET_ITEM_PRICE_SEND pMsg;

	pMsg.header.set(0x3F, 0x01, sizeof(pMsg));

	pMsg.result = result;

	pMsg.slot = slot;

	DataSend(aIndex, (BYTE*)&pMsg, pMsg.header.size);
}

void CPersonalShop::GCPShopOpenSend(int aIndex, BYTE result)
{
	PMSG_PSHOP_OPEN_SEND pMsg;

	pMsg.header.set(0x3F, 0x02, sizeof(pMsg));

	pMsg.result = result;

	DataSend(aIndex, (BYTE*)&pMsg, pMsg.header.size);
}

void CPersonalShop::GCPShopCloseSend(int aIndex, BYTE result)
{
	PMSG_PSHOP_CLOSE_SEND pMsg;

	pMsg.header.set(0x3F, 0x03, sizeof(pMsg));

	pMsg.result = result;

	pMsg.index[0] = SET_NUMBERHB(aIndex);
	pMsg.index[1] = SET_NUMBERLB(aIndex);

	DataSend(aIndex, (BYTE*)&pMsg, pMsg.header.size);

	if (pMsg.result != 0)
	{
		MsgSendV2(&gObj[aIndex], (BYTE*)&pMsg, pMsg.header.size);
	}
}

void CPersonalShop::GCPShopItemListSend(int aIndex, int bIndex, BYTE result, BYTE type)
{
	LPOBJ lpObj = &gObj[bIndex];

	BYTE send[4096];

	PMSG_PSHOP_ITEM_LIST_SEND pMsg;

	pMsg.header.set(0x3F, ((type == 0) ? 0x05 : 0x13), 0);

	int size = sizeof(pMsg);

	pMsg.result = result;

	pMsg.index[0] = SET_NUMBERHB(bIndex);
	pMsg.index[1] = SET_NUMBERLB(bIndex);

	memset(pMsg.name, 0, sizeof(pMsg.name));
	memset(pMsg.text, 0, sizeof(pMsg.text));

	pMsg.count = 0;

	if (result == 1)
	{
		memcpy(pMsg.name, lpObj->Name, sizeof(pMsg.name));
		memcpy(pMsg.text, lpObj->PShopText, sizeof(pMsg.text));

		for (int n = INVENTORY_MAIN_SIZE; n < INVENTORY_SIZE; n++)
		{
			if (lpObj->Inventory[n].IsItem() == 0)
			{
				continue;
			}

			PMSG_PSHOP_ITEM_LIST info;

			info.slot = n;

			gItemManager.ItemByteConvert(info.ItemInfo, lpObj->Inventory[n]);

			info.value = (DWORD)lpObj->Inventory[n].m_PShopValue;

			memcpy(&send[size], &info, sizeof(info));

			size += sizeof(info);

			pMsg.count++;
		}
	}

	pMsg.header.size[0] = SET_NUMBERHB(size);
	pMsg.header.size[1] = SET_NUMBERLB(size);

	memcpy(send, &pMsg, sizeof(pMsg));

	DataSend(aIndex, send, size);
}

void CPersonalShop::GCPShopBuyItemSend(int aIndex, int bIndex, int slot, BYTE result)
{
	PMSG_PSHOP_BUY_ITEM_SEND pMsg;

	pMsg.header.set(0x3F, 0x06, sizeof(pMsg));

	pMsg.result = result;

	pMsg.index[0] = SET_NUMBERHB(bIndex);
	pMsg.index[1] = SET_NUMBERLB(bIndex);

	memset(pMsg.ItemInfo, 0xFF, sizeof(pMsg.ItemInfo));

	if (result == 1)
	{
		gItemManager.ItemByteConvert(pMsg.ItemInfo, gObj[aIndex].Inventory[slot]);
	}

	pMsg.slot = slot;

	DataSend(aIndex, (BYTE*)&pMsg, pMsg.header.size);
}

void CPersonalShop::GCPShopSellItemSend(int aIndex, int bIndex, int slot)
{
	PMSG_PSHOP_SELL_ITEM_SEND pMsg;

	pMsg.header.set(0x3F, 0x08, sizeof(pMsg));

	pMsg.slot = slot;

	memcpy(pMsg.name, gObj[bIndex].Name, sizeof(pMsg.name));

	DataSend(aIndex, (BYTE*)&pMsg, pMsg.header.size);
}

void CPersonalShop::GCPShopTextChangeSend(int aIndex)
{
	PMSG_PSHOP_TEXT_CHANGE_SEND pMsg;

	pMsg.header.set(0x3F, 0x10, sizeof(pMsg));

	pMsg.index[0] = SET_NUMBERHB(aIndex);
	pMsg.index[1] = SET_NUMBERLB(aIndex);

	memcpy(pMsg.text, gObj[aIndex].PShopText, sizeof(pMsg.text));
	memcpy(pMsg.name, gObj[aIndex].Name, sizeof(pMsg.name));

	MsgSendV2(&gObj[aIndex], (BYTE*)&pMsg, pMsg.header.size);
}

void CPersonalShop::GCPShopLeaveSend(int aIndex, int bIndex)
{
	PMSG_PSHOP_LEAVE_SEND pMsg;

	pMsg.header.set(0x3F, 0x12, sizeof(pMsg));

	pMsg.index[0] = SET_NUMBERHB(bIndex);
	pMsg.index[1] = SET_NUMBERLB(bIndex);

	DataSend(aIndex, (BYTE*)&pMsg, pMsg.header.size);
}

#endif
