#include "stdafx.h"
#include "Warehouse.h"
#include "MinotaurEvent.h"
#include "DSProtocol.h"
#include "GameMain.h"
#include "Log.h"
#include "NpcTalk.h"
#include "PacketTrace.h"
#include "ServerInfo.h"
#include "Shop.h"
#include "Util.h"
#include "EquipRescue.h"
#include "DarkLordPet.h"
#include "Message.h"
#include "Notice.h"

CWarehouse gWarehouse;

CWarehouse::CWarehouse()
{

}

CWarehouse::~CWarehouse()
{

}

int CWarehouse::GetWarehouseTaxMoney(int level, int lock)
{
	// GameServerInfo - Common.dat; con 40 y 2 es la cuenta del 0.97k
	// ((level * level) * 0.1 * 0.4, m√°s 2 por nivel con el candado).
	int tax = (int)(((long long)level * level * gServerInfo.m_WarehouseTaxRate) / 1000);

	if (lock != 0)
	{
		tax += (level * gServerInfo.m_WarehouseLockTax);
	}

	if (tax <= 0)
	{
		tax = 1;
	}

	if (tax >= 1000)
	{
		tax = (tax / 100) * 100;
	}
	else if (tax >= 100)
	{
		tax = (tax / 10) * 10;
	}

	return tax;
}

void CWarehouse::CGWarehouseMoneyRecv(PMSG_WAREHOUSE_MONEY_RECV* lpMsg, int aIndex)
{
	LPOBJ lpObj = &gObj[aIndex];

	if (gObjIsConnectedGP(aIndex) == 0)
	{
		return;
	}

	if (lpObj->Interface.use == 0 || lpObj->Interface.type != INTERFACE_WAREHOUSE || lpObj->Interface.state == 0)
	{
		return;
	}

	if (gNpcTalk.CheckInterfaceNpc(lpObj, 0x81) == 0)
	{
		return;
	}

	if (lpMsg->type != 0 && lpMsg->type != 1)
	{
		return;
	}

	if (lpMsg->type == 0)
	{
#if MU_VERSION >= MU_VERSION_099

		// El ba˙l temporal es sÛlo para retirar.
		if (CEquipRescue::IsTempWarehouse(lpObj))
		{
			gNotice.GCNoticeSend(aIndex, 1, "%s", gMessage.GetTextMessage(232, lpObj->Lang));

			this->GCWarehouseMoneySend(aIndex, 0, 0, 0);

			return;
		}

#endif

		if (lpMsg->money <= 0 || lpMsg->money > MAX_WAREHOUSE_MONEY)
		{
			this->GCWarehouseMoneySend(aIndex, 0, 0, 0);

			return;
		}

		if ((lpObj->WarehouseMoney + lpMsg->money) > MAX_WAREHOUSE_MONEY)
		{
			this->GCWarehouseMoneySend(aIndex, 0, 0, 0);

			return;
		}

		if (lpMsg->money > lpObj->Money)
		{
			this->GCWarehouseMoneySend(aIndex, 0, 0, 0);

			return;
		}

		lpObj->Money -= lpMsg->money;

		lpObj->WarehouseMoney += lpMsg->money;
	}
	else if (lpMsg->type == 1)
	{
		if (lpObj->WarehouseLock == 1)
		{
			this->GCWarehouseMoneySend(aIndex, 0, 0, 0);

			return;
		}

		if (lpMsg->money <= 0 || lpMsg->money > MAX_WAREHOUSE_MONEY)
		{
			this->GCWarehouseMoneySend(aIndex, 0, 0, 0);

			return;
		}

		if (lpMsg->money > ((DWORD)lpObj->WarehouseMoney))
		{
			this->GCWarehouseMoneySend(aIndex, 0, 0, 0);

			return;
		}

		if ((lpObj->Money + lpMsg->money) > MAX_MONEY)
		{
			this->GCWarehouseMoneySend(aIndex, 0, 0, 0);

			return;
		}

		lpObj->WarehouseMoney -= lpMsg->money;

		lpObj->Money += lpMsg->money;

		int tax = this->GetWarehouseTaxMoney(lpObj->Level, lpObj->WarehousePW);

		if (lpObj->Money >= ((DWORD)tax))
		{
			lpObj->Money -= tax;
		}
		else if (lpObj->WarehouseMoney >= tax)
		{
			lpObj->WarehouseMoney -= tax;
		}
		else
		{
			lpObj->WarehouseMoney += lpMsg->money;

			lpObj->Money -= lpMsg->money;

			this->GCWarehouseMoneySend(aIndex, 0, 0, 0);

			return;
		}
	}

	lpObj->WarehouseCount++;

	this->GCWarehouseMoneySend(aIndex, 1, lpObj->Money, lpObj->WarehouseMoney);
}

void CWarehouse::CGWarehouseClose(int aIndex)
{
	LPOBJ lpObj = &gObj[aIndex];

	if (gObjIsConnectedGP(aIndex) == 0)
	{
		return;
	}

	if (lpObj->Interface.use == 0 || lpObj->Interface.type != INTERFACE_WAREHOUSE || lpObj->Interface.state == 0)
	{
		return;
	}

	if (lpObj->LoadWarehouse == 0)
	{
		return;
	}

	GDInventoryItemSaveSend(aIndex);

	this->GDWarehouseItemSaveSend(aIndex);

#if MU_VERSION >= MU_VERSION_099

	// Al cerrar el ba˙l temporal se vuelve al com˙n: el temporal se elige
	// cada vez, con las flechas de la ventana.
	if (CEquipRescue::IsTempWarehouse(lpObj))
	{
		gEquipRescue.OnWarehouseUnload(lpObj);

		lpObj->WarehouseNumber = 0;
	}

#endif

	memset(lpObj->WarehouseMap, 0xFF, WAREHOUSE_SIZE);

	for (int n = 0; n < WAREHOUSE_SIZE; n++)
	{
		lpObj->Warehouse[n].Clear();
	}

	lpObj->WarehouseMoney = 0;

	lpObj->Interface.use = 0;

	lpObj->Interface.type = INTERFACE_NONE;

	lpObj->Interface.state = 0;

	lpObj->LoadWarehouse = 0;

	PBMSG_HEAD pMsg;

	pMsg.set(0x82, sizeof(pMsg));

	DataSend(aIndex, (BYTE*)&pMsg, pMsg.size);
}

void CWarehouse::CGWarehousePasswordRecv(PMSG_WAREHOUSE_PASSWORD_RECV* lpMsg, int aIndex)
{
	LPOBJ lpObj = &gObj[aIndex];

	if (gObjIsConnectedGP(aIndex) == 0)
	{
		return;
	}

	if (lpObj->Interface.use == 0 || lpObj->Interface.type != INTERFACE_WAREHOUSE || lpObj->Interface.state == 0)
	{
		return;
	}

	if (lpMsg->type == 0)
	{
		if (lpObj->WarehouseLock != 0)
		{
			if (lpObj->WarehousePW == lpMsg->password)
			{
				lpObj->WarehouseLock = 0;

				this->GCWarehouseStateSend(aIndex, 12);
			}
			else
			{
				this->GCWarehouseStateSend(aIndex, 10);
			}
		}
	}
	else if (lpMsg->type == 1)
	{
		if (lpObj->WarehouseLock == 0 || lpObj->WarehouseLock == 0xFF)
		{
			if (gObjCheckPersonalCode(aIndex, lpMsg->PersonalCode) == 0)
			{
				this->GCWarehouseStateSend(aIndex, 13);

				return;
			}

			lpObj->WarehousePW = lpMsg->password;

			lpObj->WarehouseLock = 1;

			this->GCWarehouseStateSend(aIndex, 1);
		}
		else
		{
			this->GCWarehouseStateSend(aIndex, 11);
		}
	}
	else if (lpMsg->type == 2)
	{
		if (gObjCheckPersonalCode(aIndex, lpMsg->PersonalCode) == 0)
		{
			this->GCWarehouseStateSend(aIndex, 13);

			return;
		}

		lpObj->WarehousePW = 0;

		lpObj->WarehouseLock = 0;

		this->GCWarehouseStateSend(aIndex, 0);
	}
}

int CWarehouse::GetWarehouseCount(LPOBJ lpObj)
{
	if (lpObj->AccountLevel < 0 || lpObj->AccountLevel >= MAX_ACCOUNT_LEVEL)
	{
		return 1;
	}

	int count = gServerInfo.m_CommandWareNumber[lpObj->AccountLevel];

	return (count < 1) ? 1 : ((count > 255) ? 255 : count);
}

// Con el ba√∫l abierto, pasar a otro: lo mismo que cerrarlo, "/ware N" y
// volver a abrirlo, sin pasar por el NPC.  Se guarda el ba√∫l de ahora y se
// pide el otro al DataServer, que contesta en orden (DGWarehouseItemRecv o
// DGWarehouseFreeRecv) y lo abre de nuevo.
void CWarehouse::CGWarehouseNumberRecv(PMSG_WAREHOUSE_NUMBER_RECV* lpMsg, int aIndex)
{
	if (gObjIsConnectedGP(aIndex) == 0)
	{
		return;
	}

	LPOBJ lpObj = &gObj[aIndex];

	if (lpObj->Interface.use == 0 || lpObj->Interface.type != INTERFACE_WAREHOUSE || lpObj->Interface.state == 0 || lpObj->LoadWarehouse == 0)
	{
		return;
	}

#if MU_VERSION >= MU_VERSION_099

	// El 255 es el ba˙l temporal: sÛlo si la cuenta tiene uno.
	const bool temp = (lpMsg->number == TEMP_WAREHOUSE_NUMBER && lpObj->TempWarehouseDays >= 0);

	if ((temp == false && lpMsg->number >= this->GetWarehouseCount(lpObj)) || lpMsg->number == lpObj->WarehouseNumber)
	{
		return;
	}

#else

	if (lpMsg->number >= this->GetWarehouseCount(lpObj) || lpMsg->number == lpObj->WarehouseNumber)
	{
		return;
	}

#endif

	// Cada cambio guarda y carga un ba√∫l entero en el DataServer.
	if ((GetTickCount() - lpObj->WarehouseSwitchTime) < 1000)
	{
		return;
	}

	lpObj->WarehouseSwitchTime = GetTickCount();

	GDInventoryItemSaveSend(aIndex);

	this->GDWarehouseItemSaveSend(aIndex);

#if MU_VERSION >= MU_VERSION_099
	gEquipRescue.OnWarehouseUnload(lpObj);
#endif

	memset(lpObj->WarehouseMap, 0xFF, WAREHOUSE_SIZE);

	for (int n = 0; n < WAREHOUSE_SIZE; n++)
	{
		lpObj->Warehouse[n].Clear();
	}

	lpObj->WarehouseMoney = 0;

	lpObj->WarehouseNumber = lpMsg->number;

	// Sigue en la interfaz del ba√∫l, cargando: as√≠ lo aceptan las respuestas
	// del DataServer y nada mueve items mientras tanto.
	lpObj->Interface.state = 0;

	lpObj->LoadWarehouse = 0;

	this->GDWarehouseItemSend(aIndex, lpObj->Account);

	gLog.Output(LOG_COMMAND, "[WarehouseSwitch][%s][%s] - (Number: %d)", lpObj->Account, lpObj->Name, lpObj->WarehouseNumber);
}

void CWarehouse::GCWarehouseNumberSend(int aIndex)
{
	if (OBJECT_RANGE(aIndex) == 0)
	{
		return;
	}

	PMSG_WAREHOUSE_NUMBER_SEND pMsg;

	pMsg.header.set(0xF3, 0xDD, sizeof(pMsg));

	pMsg.number = (BYTE)gObj[aIndex].WarehouseNumber;

	pMsg.count = (BYTE)this->GetWarehouseCount(&gObj[aIndex]);

#if MU_VERSION >= MU_VERSION_099
	pMsg.temp = (BYTE)((gObj[aIndex].TempWarehouseDays < 0) ? 0 : ((gObj[aIndex].TempWarehouseDays >= 254) ? 255 : (gObj[aIndex].TempWarehouseDays + 1)));
#endif

	DataSend(aIndex, (BYTE*)&pMsg, pMsg.header.size);
}

void CWarehouse::GCWarehouseListSend(LPOBJ lpObj)
{
	BYTE send[4096];

	PMSG_SHOP_ITEM_LIST_SEND pMsg;

	pMsg.header.set(0x31, 0);

	int size = sizeof(pMsg);

	pMsg.type = 0;

	pMsg.count = 0;

	PMSG_SHOP_ITEM_LIST info;

	for (int n = 0; n < WAREHOUSE_SIZE; n++)
	{
		if (lpObj->Warehouse[n].IsItem() == 0)
		{
			continue;
		}

		info.slot = n;

		gItemManager.ItemByteConvert(info.ItemInfo, lpObj->Warehouse[n]);

		memcpy(&send[size], &info, sizeof(info));

		size += sizeof(info);

		pMsg.count++;
	}

	pMsg.header.size[0] = SET_NUMBERHB(size);

	pMsg.header.size[1] = SET_NUMBERLB(size);

	memcpy(send, &pMsg, sizeof(pMsg));

	DataSend(lpObj->Index, send, size);

	this->GCWarehouseMoneySend(lpObj->Index, 1, lpObj->Money, lpObj->WarehouseMoney);
}

void CWarehouse::GCWarehouseMoneySend(int aIndex, BYTE result, int InventoryMoney, int WarehouseMoney)
{
	PMSG_WAREHOUSE_MONEY_SEND pMsg;

	pMsg.header.set(0x81, sizeof(pMsg));

	pMsg.result = result;

	pMsg.WarehouseMoney = WarehouseMoney;

	pMsg.InventoryMoney = InventoryMoney;

	DataSend(aIndex, (BYTE*)&pMsg, pMsg.header.size);

	// El impuesto depende del nivel: va cada vez que cambia el zen del ba√∫l.
	this->GCWarehouseTaxSend(aIndex);
}

void CWarehouse::GCWarehouseStateSend(int aIndex, BYTE state)
{
	PMSG_WAREHOUSE_STATE_SEND pMsg;

	pMsg.header.set(0x83, sizeof(pMsg));

	pMsg.state = state;

	DataSend(aIndex, (BYTE*)&pMsg, pMsg.header.size);

	// Con el candado puesto el impuesto sube.
	this->GCWarehouseTaxSend(aIndex);
}

void CWarehouse::GCWarehouseTaxSend(int aIndex)
{
	if (OBJECT_RANGE(aIndex) == 0)
	{
		return;
	}

	PMSG_WAREHOUSE_TAX_SEND pMsg;

	pMsg.header.set(0xF3, 0xE3, sizeof(pMsg));

	pMsg.tax = (DWORD)this->GetWarehouseTaxMoney(gObj[aIndex].Level, gObj[aIndex].WarehousePW);

	DataSend(aIndex, (BYTE*)&pMsg, pMsg.header.size);
}

void CWarehouse::DGWarehouseItemRecv(SDHP_WAREHOUSE_ITEM_RECV* lpMsg)
{
	if (gObjIsAccountValid(lpMsg->index, lpMsg->account) == 0)
	{
		LogAdd(LOG_RED, "[DGWarehouseItemRecv] Invalid Account [%d](%s)", lpMsg->index, lpMsg->account);

		CloseClient(lpMsg->index);

		return;
	}

	LPOBJ lpObj = &gObj[lpMsg->index];

	// Premio del Laberinto del Minotauro: el ba˙l se carga sin abrirse.
#if MU_VERSION >= MU_VERSION_099
	// Y el de EquipRescue, que le busca lugar al equipo que la clase ya no usa.
	// (SÛlo si la respuesta es del ba˙l que pidiÛ: una vieja se descarta.)
	const bool rescue = gEquipRescue.IsLoadingWarehouse(lpObj) && lpMsg->WarehouseNumber == (UINT)lpObj->WarehouseNumber;
#else
	const bool rescue = false;
#endif

	if (rescue || gMinotaurEvent.IsLoadingWarehouse(lpObj) != 0)
	{
		if (lpObj->LoadWarehouse == 0)
		{
			memset(lpObj->WarehouseMap, 0xFF, WAREHOUSE_SIZE);

			for (int n = 0; n < WAREHOUSE_SIZE; n++)
			{
				CItem item;

				lpObj->Warehouse[n].Clear();

				if (gItemManager.ConvertItemByte(&item, lpMsg->WarehouseItem[n]) != 0)
				{
					gItemManager.WarehouseAddItem(lpObj->Index, item, n);
				}
			}

			lpObj->WarehouseMoney = lpMsg->WarehouseMoney;

			lpObj->WarehousePW = lpMsg->WarehousePassword;

			lpObj->LoadWarehouse = 1;
		}

#if MU_VERSION >= MU_VERSION_099

		if (rescue)
		{
			gEquipRescue.OnWarehouseLoaded(lpObj);

			return;
		}

#endif

		gMinotaurEvent.OnWarehouseLoaded(lpObj);

		return;
	}

	if (lpObj->Interface.use == 0 || lpObj->Interface.type != INTERFACE_WAREHOUSE || lpObj->Interface.state != 0)
	{
		return;
	}

	if (lpObj->LoadWarehouse != 0)
	{
		return;
	}

	memset(lpObj->WarehouseMap, 0xFF, WAREHOUSE_SIZE);

	for (int n = 0; n < WAREHOUSE_SIZE; n++)
	{
		CItem item;

		lpObj->Warehouse[n].Clear();

		if (gItemManager.ConvertItemByte(&item, lpMsg->WarehouseItem[n]) != 0)
		{
			gItemManager.WarehouseAddItem(lpObj->Index, item, n);
		}
	}

	lpObj->WarehouseMoney = lpMsg->WarehouseMoney;

	lpObj->WarehousePW = lpMsg->WarehousePassword;

	PMSG_NPC_TALK_SEND pMsg;

	pMsg.header.setE(0x30, sizeof(pMsg));

	pMsg.result = 2;

	DataSend(lpObj->Index, (BYTE*)&pMsg, pMsg.header.size);

	gWarehouse.GCWarehouseNumberSend(lpObj->Index);

	gWarehouse.GCWarehouseListSend(lpObj);

	gWarehouse.GCWarehouseStateSend(lpObj->Index, ((lpObj->WarehousePW > 0) ? ((lpObj->WarehouseLock == 0) ? 12 : 1) : 0));

	lpObj->Interface.use = 1;

	lpObj->Interface.type = INTERFACE_WAREHOUSE;

	lpObj->Interface.state = 1;

	lpObj->LoadWarehouse = 1;
}

void CWarehouse::DGWarehouseFreeRecv(SDHP_WAREHOUSE_FREE_RECV* lpMsg)
{
	if (gObjIsAccountValid(lpMsg->index, lpMsg->account) == 0)
	{
		LogAdd(LOG_RED, "[DGWarehouseFreeRecv] Invalid Account [%d](%s)", lpMsg->index, lpMsg->account);

		CloseClient(lpMsg->index);

		return;
	}

	LPOBJ lpObj = &gObj[lpMsg->index];

	// Premio del Laberinto del Minotauro con el ba˙l todavÌa sin crear.
#if MU_VERSION >= MU_VERSION_099
	// Y el de EquipRescue, que le busca lugar al equipo que la clase ya no usa.
	// (SÛlo si la respuesta es del ba˙l que pidiÛ: una vieja se descarta.)
	const bool rescue = gEquipRescue.IsLoadingWarehouse(lpObj) && lpMsg->WarehouseNumber == (UINT)lpObj->WarehouseNumber;
#else
	const bool rescue = false;
#endif

	if (rescue || gMinotaurEvent.IsLoadingWarehouse(lpObj) != 0)
	{
		if (lpObj->LoadWarehouse == 0)
		{
			memset(lpObj->WarehouseMap, 0xFF, WAREHOUSE_SIZE);

			for (int n = 0; n < WAREHOUSE_SIZE; n++)
			{
				lpObj->Warehouse[n].Clear();
			}

			lpObj->WarehouseMoney = 0;

			lpObj->LoadWarehouse = 1;
		}

#if MU_VERSION >= MU_VERSION_099

		if (rescue)
		{
			gEquipRescue.OnWarehouseLoaded(lpObj);

			return;
		}

#endif

		gMinotaurEvent.OnWarehouseLoaded(lpObj);

		return;
	}

	if (lpObj->Interface.use == 0 || lpObj->Interface.type != INTERFACE_WAREHOUSE || lpObj->Interface.state != 0)
	{
		return;
	}

	if (lpObj->LoadWarehouse != 0)
	{
		return;
	}

	memset(lpObj->WarehouseMap, 0xFF, WAREHOUSE_SIZE);

	for (int n = 0; n < WAREHOUSE_SIZE; n++)
	{
		lpObj->Warehouse[n].Clear();
	}

	lpObj->WarehouseMoney = 0;

	PMSG_NPC_TALK_SEND pMsg;

	pMsg.header.setE(0x30, sizeof(pMsg));

	pMsg.result = 2;

	DataSend(lpObj->Index, (BYTE*)&pMsg, pMsg.header.size);

	gWarehouse.GCWarehouseNumberSend(lpObj->Index);

	// La lista vac√≠a (y el zen): al pasar desde otro ba√∫l, el cliente tiene
	// que soltar los items del anterior.
	gWarehouse.GCWarehouseListSend(lpObj);

	lpObj->Interface.use = 1;

	lpObj->Interface.type = INTERFACE_WAREHOUSE;

	lpObj->Interface.state = 1;

	lpObj->LoadWarehouse = 1;
}

void CWarehouse::GDWarehouseItemSend(int aIndex, char* account)
{
	if (gObjIsAccountValid(aIndex, gObj[aIndex].Account) == 0)
	{
		return;
	}

	if (gObj[aIndex].LoadWarehouse != 0)
	{
		return;
	}

	SDHP_WAREHOUSE_ITEM_SEND pMsg;

	pMsg.header.set(0x02, 0x02, sizeof(pMsg));

	pMsg.index = aIndex;

	TextField::CopyString(pMsg.account, account);

	pMsg.WarehouseNumber = gObj[aIndex].WarehouseNumber;

	gDataServerConnection.DataSend((BYTE*)&pMsg, pMsg.header.size);
}

void CWarehouse::GDWarehouseItemSaveSend(int aIndex)
{
	LPOBJ lpObj = &gObj[aIndex];

	if (lpObj->LoadWarehouse == 0)
	{
		return;
	}

	SDHP_WAREHOUSE_ITEM_SAVE_SEND pMsg;

	pMsg.header.set(0x02, 0x04, sizeof(pMsg));

	pMsg.index = aIndex;

	TextField::Copy(pMsg.account, lpObj->Account);

	for (int n = 0; n < WAREHOUSE_SIZE; n++)
	{
		gItemManager.DBItemByteConvert(pMsg.WarehouseItem[n], &lpObj->Warehouse[n]);
	}

	pMsg.WarehouseMoney = lpObj->WarehouseMoney;

	pMsg.WarehousePassword = lpObj->WarehousePW;

	pMsg.WarehouseNumber = lpObj->WarehouseNumber;

#if MU_VERSION >= MU_VERSION_099
	pMsg.TempWarehouseDays = (UINT)gServerInfo.m_TempWarehouseDays;
#endif

	gDataServerConnection.DataSend((BYTE*)&pMsg, sizeof(pMsg));

#if MU_VERSION >= MU_VERSION_099
	gDarkLordPet.SaveWarehouse(lpObj);
#endif
}