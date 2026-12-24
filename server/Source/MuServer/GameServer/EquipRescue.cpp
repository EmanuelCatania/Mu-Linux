// EquipRescue.cpp: ver EquipRescue.h.

#include "stdafx.h"
#include "EquipRescue.h"

#if MU_VERSION >= MU_VERSION_099

#include "DSProtocol.h"
#include "Friend.h"
#include "GameMain.h"
#include "ItemManager.h"
#include "Log.h"
#include "Message.h"
#include "Notice.h"
#include "ObjectManager.h"
#include "ServerInfo.h"
#include "Util.h"
#include "Warehouse.h"

CEquipRescue gEquipRescue;

// Textos (Message_*.txt).
enum
{
	MSG_LETTER_SUBJECT = 220,
	MSG_LETTER_INTRO_1 = 221,
	MSG_LETTER_INTRO_2 = 222,
	MSG_LETTER_PIECES = 223,
	MSG_LETTER_TO_INVENTORY = 224,
	MSG_LETTER_TO_WAREHOUSE = 225,
	MSG_LETTER_TO_WAREHOUSE_N = 226,
	MSG_LETTER_TO_TEMP = 227,
	MSG_LETTER_TEMP_EXPIRES = 228,
	MSG_TEMP_DELETED_ON_EXPIRE = 229,
	MSG_LETTER_CLOSING = 230,
	MSG_TEMP_EXPIRES_IN = 231,
	MSG_TEMP_WITHDRAW_ONLY = 232,
};

static std::string Format(const char* format, int value)
{
	char text[256] = {};

	snprintf(text, sizeof(text), format, value);

	return text;
}

std::string CEquipRescue::ItemName(const CItem& item)
{
	ITEM_INFO* lpInfo = gItemManager.GetInfoPtr(item.m_Index);

	std::string name = (lpInfo != 0) ? lpInfo->Name : "?";

	if (item.m_Level > 0)
	{
		name += " +" + std::to_string((int)item.m_Level);
	}

	return name;
}

void CEquipRescue::Clear(int aIndex)
{
	this->m_State.erase(aIndex);
}

void CEquipRescue::AddMisfit(int aIndex, int slot)
{
	this->m_State[aIndex].Pending.push_back(slot);
}

// Con la bolsa ya cargada: lo que entra en la bolsa va ahí.  Corre antes de
// mandarle la lista de ítems al cliente, así que las ve directamente en la
// bolsa.
void CEquipRescue::OnInventoryLoaded(int aIndex)
{
	std::map<int, STATE>::iterator it = this->m_State.find(aIndex);

	if (it == this->m_State.end())
	{
		return;
	}

	LPOBJ lpObj = &gObj[aIndex];

	STATE& state = it->second;

	std::vector<int> left;

	for (int slot : state.Pending)
	{
		CItem item = lpObj->Inventory[slot];

		if (gItemManager.InventoryInsertItem(aIndex, item) == 0xFF)
		{
			left.push_back(slot);

			continue;
		}

		lpObj->Inventory[slot].Clear();

		state.Moved[-1].push_back(ItemName(item));

		gLog.Output(LOG_GENERAL, "[EquipRescue][%s][%s] %s (serial %08X): del equipo (slot %d) a la bolsa", lpObj->Account, lpObj->Name, ItemName(item).c_str(), item.m_Serial, slot);
	}

	state.Pending = left;
}

void CEquipRescue::OnEnter(LPOBJ lpObj)
{
	SDHP_TEMP_WAREHOUSE_INFO_SEND pMsg;

	pMsg.header.set(0x02, 0x05, sizeof(pMsg));

	pMsg.index = (WORD)lpObj->Index;

	TextField::CopyString(pMsg.account, lpObj->Account);

	gDataServerConnection.DataSend((BYTE*)&pMsg, pMsg.header.size);

	std::map<int, STATE>::iterator it = this->m_State.find(lpObj->Index);

	if (it == this->m_State.end())
	{
		return;
	}

	it->second.SavedNumber = lpObj->WarehouseNumber;

	if (it->second.Pending.empty() == false && this->TryWarehouse(lpObj, it->second, 0))
	{
		return;
	}

	this->Finish(lpObj);
}

bool CEquipRescue::IsBusy(int aIndex) const
{
	return this->m_State.count(aIndex) != 0;
}

bool CEquipRescue::IsLoadingWarehouse(LPOBJ lpObj) const
{
	std::map<int, STATE>::const_iterator it = this->m_State.find(lpObj->Index);

	return it != this->m_State.end() && it->second.Loading;
}

// Pide el baúl que toca: los de la cuenta en orden y, al final, el temporal.
// false si ya no queda ninguno por probar.
bool CEquipRescue::TryWarehouse(LPOBJ lpObj, STATE& state, int step)
{
	const int count = gWarehouse.GetWarehouseCount(lpObj);

	if (step > count || lpObj->LoadWarehouse != 0 || lpObj->Interface.use != 0)
	{
		return false;
	}

	state.Step = step;

	state.Loading = true;

	lpObj->WarehouseNumber = (step < count) ? step : TEMP_WAREHOUSE_NUMBER;

	gWarehouse.GDWarehouseItemSend(lpObj->Index, lpObj->Account);

	return true;
}

// El baúl pedido por TryWarehouse ya está cargado en lpObj->Warehouse.
void CEquipRescue::OnWarehouseLoaded(LPOBJ lpObj)
{
	std::map<int, STATE>::iterator it = this->m_State.find(lpObj->Index);

	if (it == this->m_State.end())
	{
		return;
	}

	STATE& state = it->second;

	state.Loading = false;

	// El personaje salió del juego antes de que llegara el baúl: no se toca
	// nada.  Las piezas siguen puestas y se prueba de nuevo cuando entre.
	if (gObjIsConnectedGP(lpObj->Index) == 0)
	{
		lpObj->LoadWarehouse = 0;

		lpObj->WarehouseNumber = state.SavedNumber;

		this->m_State.erase(it);

		return;
	}

	const int number = lpObj->WarehouseNumber;

	std::vector<int> left;

	std::vector<int> changed;

	for (int slot : state.Pending)
	{
		CItem& worn = lpObj->Inventory[slot];

		// Mientras tanto el jugador pudo sacarla él: ya no hay nada que mover.
		if (worn.IsItem() == 0 || gItemManager.CheckItemRequireClass(lpObj, worn.m_Index) != 0)
		{
			continue;
		}

		CItem item = worn;

		if (gItemManager.WarehouseInsertItem(lpObj->Index, item) == 0xFF)
		{
			left.push_back(slot);

			continue;
		}

		worn.Clear();

		gItemManager.GCItemDeleteSend(lpObj->Index, (BYTE)slot, 0);

		changed.push_back(slot);

		state.Moved[number].push_back(ItemName(item));

		gLog.Output(LOG_GENERAL, "[EquipRescue][%s][%s] %s (serial %08X): del equipo (slot %d) al baul %d", lpObj->Account, lpObj->Name, ItemName(item).c_str(), item.m_Serial, slot, number);
	}

	state.Pending = left;

	if (changed.empty() == false)
	{
		gObjectManager.CharacterMakePreviewCharSet(lpObj->Index);

		for (int slot : changed)
		{
			gItemManager.GCItemChangeSend(lpObj->Index, (BYTE)slot);
		}

		// El baúl antes que la bolsa: si se corta entre los dos, la pieza
		// queda repetida y no perdida.
		gWarehouse.GDWarehouseItemSaveSend(lpObj->Index);

		GDInventoryItemSaveSend(lpObj->Index);

		if (number == TEMP_WAREHOUSE_NUMBER && lpObj->TempWarehouseDays < 0)
		{
			lpObj->TempWarehouseDays = gServerInfo.m_TempWarehouseDays;
		}
	}

	memset(lpObj->WarehouseMap, 0xFF, WAREHOUSE_SIZE);

	for (int n = 0; n < WAREHOUSE_SIZE; n++)
	{
		lpObj->Warehouse[n].Clear();
	}

	lpObj->WarehouseMoney = 0;

	lpObj->LoadWarehouse = 0;

	if (state.Pending.empty() == false && this->TryWarehouse(lpObj, state, state.Step + 1))
	{
		return;
	}

	this->Finish(lpObj);
}

void CEquipRescue::Finish(LPOBJ lpObj)
{
	std::map<int, STATE>::iterator it = this->m_State.find(lpObj->Index);

	if (it == this->m_State.end())
	{
		return;
	}

	STATE state = it->second;

	this->m_State.erase(it);

	lpObj->WarehouseNumber = state.SavedNumber;

	if (state.Pending.empty() == false)
	{
		// Ni la bolsa, ni los baúles, ni el temporal: siguen puestas y se
		// vuelve a probar en el próximo ingreso.
		gLog.Output(LOG_GENERAL, "[EquipRescue][%s][%s] sin lugar para %d pieza(s): siguen puestas", lpObj->Account, lpObj->Name, (int)state.Pending.size());
	}

	for (const std::pair<const int, std::vector<std::string>>& moved : state.Moved)
	{
		this->SendLetter(lpObj, moved.first, moved.second);
	}
}

void CEquipRescue::SendLetter(LPOBJ lpObj, int destination, const std::vector<std::string>& names)
{
	if (names.empty())
	{
		return;
	}

	const int lang = lpObj->Lang;

	std::string body;

	body += gMessage.GetTextMessage(MSG_LETTER_INTRO_1, lang);

	body += " ";

	body += gMessage.GetTextMessage(MSG_LETTER_INTRO_2, lang);

	body += "\n\n";

	body += gMessage.GetTextMessage(MSG_LETTER_PIECES, lang);

	body += "\n";

	for (const std::string& name : names)
	{
		body += "- " + name + "\n";
	}

	body += "\n";

	if (destination < 0)
	{
		body += gMessage.GetTextMessage(MSG_LETTER_TO_INVENTORY, lang);
	}
	else if (destination == TEMP_WAREHOUSE_NUMBER)
	{
		body += gMessage.GetTextMessage(MSG_LETTER_TO_TEMP, lang);

		body += " ";

		body += Format(gMessage.GetTextMessage(MSG_LETTER_TEMP_EXPIRES, lang), (lpObj->TempWarehouseDays > 0) ? lpObj->TempWarehouseDays : gServerInfo.m_TempWarehouseDays);

		body += " ";

		body += gMessage.GetTextMessage(MSG_TEMP_DELETED_ON_EXPIRE, lang);
	}
	else if (destination == 0)
	{
		body += gMessage.GetTextMessage(MSG_LETTER_TO_WAREHOUSE, lang);
	}
	else
	{
		body += Format(gMessage.GetTextMessage(MSG_LETTER_TO_WAREHOUSE_N, lang), destination);
	}

	body += "\n\n";

	body += gMessage.GetTextMessage(MSG_LETTER_CLOSING, lang);

	gFriend.SendSystemMail(lpObj->Name, gMessage.GetTextMessage(MSG_LETTER_SUBJECT, lang), body.c_str());
}

void CEquipRescue::DGTempWarehouseInfoRecv(SDHP_TEMP_WAREHOUSE_INFO_RECV* lpMsg)
{
	if (gObjIsAccountValid(lpMsg->index, lpMsg->account) == 0)
	{
		return;
	}

	LPOBJ lpObj = &gObj[lpMsg->index];

	// El recorrido de baúles pudo haber creado el temporal antes de que llegue
	// esta respuesta, que es de antes: no se pisa.
	if (lpMsg->days < 0 && lpObj->TempWarehouseDays >= 0)
	{
		return;
	}

	lpObj->TempWarehouseDays = lpMsg->days;

	if (lpMsg->days < 0 || gObjIsConnectedGP(lpMsg->index) == 0)
	{
		return;
	}

	const std::string expires = Format(gMessage.GetTextMessage(MSG_TEMP_EXPIRES_IN, lpObj->Lang), lpMsg->days);

	gNotice.GCNoticeSend(lpObj->Index, 1, "%s", expires.c_str());

	gNotice.GCNoticeSend(lpObj->Index, 1, "%s", gMessage.GetTextMessage(MSG_TEMP_DELETED_ON_EXPIRE, lpObj->Lang));

	// Cartas de recordatorio: una a los 7 días y otra a los 2.  El DataServer
	// lleva la cuenta de cuáles ya salieron.
	if (lpMsg->notice != 0)
	{
		std::string body = expires;

		body += "\n";

		body += gMessage.GetTextMessage(MSG_TEMP_DELETED_ON_EXPIRE, lpObj->Lang);

		gFriend.SendSystemMail(lpObj->Name, expires.c_str(), body.c_str());
	}
}

bool CEquipRescue::IsTempWarehouse(LPOBJ lpObj)
{
	return lpObj->WarehouseNumber == TEMP_WAREHOUSE_NUMBER;
}

// El jugador cierra el baúl o pasa a otro, con el baúl todavía cargado.  Si
// era el temporal y quedó vacío, deja de existir (el DataServer lo borra al
// guardarlo vacío).
void CEquipRescue::OnWarehouseUnload(LPOBJ lpObj)
{
	if (IsTempWarehouse(lpObj) == false)
	{
		return;
	}

	for (int n = 0; n < WAREHOUSE_SIZE; n++)
	{
		if (lpObj->Warehouse[n].IsItem() != 0)
		{
			return;
		}
	}

	lpObj->TempWarehouseDays = -1;
}

#endif
