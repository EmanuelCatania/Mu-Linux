// DarkLordPet.cpp: ver DarkLordPet.h.

#include "stdafx.h"
#include "DarkLordPet.h"

#if MU_VERSION >= MU_VERSION_099

#include "Attack.h"
#include "DefaultClassInfo.h"
#include "DSProtocol.h"
#include "GameMain.h"
#include "ItemManager.h"
#include "Map.h"
#include "Message.h"
#include "Notice.h"
#include "NpcTalk.h"
#include "ObjectManager.h"
#include "Protocol.h"
#include "ServerInfo.h"
#include "SkillManager.h"
#include "Util.h"
#include "Viewport.h"

CDarkLordPet gDarkLordPet;

// Textos (Message_*.txt).
enum
{
	MSG_PET_RAVEN_NO_COMMAND = 241,
	MSG_PET_HORSE_NO_COMMAND = 242,
};

// Slots de equipo de cada mascota.
static const int RAVEN_SLOT = 1;
static const int HORSE_SLOT = 8;

// Desgaste (Webzen): puntos acumulados para perder 1 de vida.
static const int HORSE_WEAR_LIMIT = 1500;
static const int RAVEN_WEAR_LIMIT = 800;

// Cuervo: distancias (en casillas) y demora del golpe.
static const int RAVEN_RANDOM_DISTANCE = 5;   // modo 1: del dueño al objetivo
static const int RAVEN_TARGET_DISTANCE = 7;   // modos 2 y 3
static const int RAVEN_AREA_DISTANCE = 4;     // ataque de área: del objetivo a los demás
static const int RAVEN_AREA_EXTRA = 4;        // cuántos más golpea el ataque de área
static const int RAVEN_HIT_DELAY = 600;       // ms entre el anuncio y el golpe

// Cada cuánto se reintenta un pedido al DataServer que no volvió (ms).
static const DWORD PET_REQUEST_RETRY = 10000;

// Cada cuánto se repite el aviso de que la mascota no puede subir (ms).
static const DWORD PET_WARN_INTERVAL = 60000;

bool CDarkLordPet::IsHorse(CItem* lpItem)
{
	return lpItem->IsItem() != 0 && lpItem->GetKind() == GET_ITEM(13, 4);
}

bool CDarkLordPet::IsRaven(CItem* lpItem)
{
	return lpItem->IsItem() != 0 && lpItem->GetKind() == GET_ITEM(13, 5);
}

bool CDarkLordPet::IsPet(CItem* lpItem)
{
	return this->IsHorse(lpItem) || this->IsRaven(lpItem);
}

CItem* CDarkLordPet::GetHorse(LPOBJ lpObj)
{
	if (lpObj->Type != OBJECT_USER)
	{
		return 0;
	}

	CItem* lpItem = &lpObj->Inventory[HORSE_SLOT];

	if (this->IsHorse(lpItem) == 0 || lpItem->m_Durability < 1 || lpItem->m_IsValidItem == 0)
	{
		return 0;
	}

	return lpItem;
}

CItem* CDarkLordPet::GetRaven(LPOBJ lpObj)
{
	if (lpObj->Type != OBJECT_USER || lpObj->Class != CLASS_DL)
	{
		return 0;
	}

	CItem* lpItem = &lpObj->Inventory[RAVEN_SLOT];

	if (this->IsRaven(lpItem) == 0 || lpItem->m_Durability < 1 || lpItem->m_IsValidItem == 0)
	{
		return 0;
	}

	return lpItem;
}

DWORD CDarkLordPet::GetLevelExperience(int level)
{
	// Webzen: tabla[n] = (n + 10) * n^3 * 100 para n = 2..51; los niveles 0
	// y 1 empiezan en 0.  El nivel 51 (809.171.100) entra en 32 bits.
	if (level < 2)
	{
		return 0;
	}

	level = ((level > (PET_MAX_LEVEL + 1)) ? (PET_MAX_LEVEL + 1) : level);

	return (DWORD)(((unsigned __int64)(level + 10)) * level * level * level * 100);
}

void CDarkLordPet::ClearState(LPOBJ lpObj)
{
	lpObj->PetCommand = PET_COMMAND_DEFAULT;

	lpObj->PetTarget = -1;

	lpObj->PetActionTime = 0;

	lpObj->PetRequestTime = 0;

	lpObj->PetWarnTime = 0;
}

//**********************************************//
//************** DataServer ********************//
//**********************************************//

void CDarkLordPet::SecondProc(LPOBJ lpObj)
{
	this->RequestInfo(lpObj);
}

void CDarkLordPet::RequestInfo(LPOBJ lpObj)
{
	if (lpObj->Type != OBJECT_USER)
	{
		return;
	}

	const DWORD now = GetTickCount();

	// Un pedido que no volvió (el DataServer se reinició) se repite.
	const bool retry = ((now - lpObj->PetRequestTime) > PET_REQUEST_RETRY);

	SDHP_PET_INFO pMsg;

	memset(&pMsg, 0, sizeof(pMsg));

	pMsg.index = (WORD)lpObj->Index;

	TextField::CopyString(pMsg.account, lpObj->Account);

	const int headSize = (int)(sizeof(pMsg) - sizeof(pMsg.entry));

	auto flush = [&]()
	{
		if (pMsg.count == 0)
		{
			return;
		}

		const int size = headSize + ((int)pMsg.count * (int)sizeof(SDHP_PET_INFO_ENTRY));

		pMsg.header.set(PET_PROTOCOL_HEAD, PET_PROTOCOL_INFO, (BYTE)size);

		gDataServerConnection.DataSend((BYTE*)&pMsg, size);

		lpObj->PetRequestTime = now;

		pMsg.count = 0;
	};

	auto scan = [&](CItem* lpItems, int count, BYTE container)
	{
		if (lpItems == 0)
		{
			return;
		}

		for (int n = 0; n < count; n++)
		{
			CItem* lpItem = &lpItems[n];

			if (this->IsPet(lpItem) == 0 || lpItem->m_PetLoaded == PET_LOAD_DONE)
			{
				continue;
			}

			if (lpItem->m_PetLoaded == PET_LOAD_WAIT && retry == 0)
			{
				continue;
			}

			if (PetSerialIsValid(lpItem->m_Serial) == 0)
			{
				// Sin serial no hay fila: nivel 1 mientras viva en memoria.
				lpItem->m_PetLoaded = PET_LOAD_DONE;

				continue;
			}

			lpItem->m_PetLoaded = PET_LOAD_WAIT;

			SDHP_PET_INFO_ENTRY& entry = pMsg.entry[pMsg.count++];

			entry.container = container;

			entry.slot = (BYTE)n;

			entry.serial = lpItem->m_Serial;

			if (pMsg.count >= PET_INFO_MAX_ENTRIES)
			{
				flush();
			}
		}
	};

	scan(lpObj->Inventory, INVENTORY_SIZE, PET_CONTAINER_INVENTORY);

	scan(lpObj->Warehouse, WAREHOUSE_SIZE, PET_CONTAINER_WAREHOUSE);

	scan(lpObj->ChaosBox, CHAOS_BOX_SIZE, PET_CONTAINER_CHAOS_BOX);

	flush();
}

void CDarkLordPet::DGInfoRecv(SDHP_PET_INFO* lpMsg, int size)
{
	const int headSize = (int)(sizeof(SDHP_PET_INFO) - sizeof(lpMsg->entry));

	if (size < headSize || lpMsg->count > PET_INFO_MAX_ENTRIES || size < (headSize + ((int)lpMsg->count * (int)sizeof(SDHP_PET_INFO_ENTRY))))
	{
		return;
	}

	char account[11];

	memcpy(account, lpMsg->account, sizeof(account));

	account[sizeof(account) - 1] = 0;

	// La respuesta es asíncrona: el índice pudo cambiar de dueño.
	if (gObjIsAccountValid(lpMsg->index, account) == 0)
	{
		return;
	}

	LPOBJ lpObj = &gObj[lpMsg->index];

	const bool playing = (gObjIsConnectedGP(lpObj->Index) != 0);

	bool equipped = false;

	for (int n = 0; n < lpMsg->count; n++)
	{
		const SDHP_PET_INFO_ENTRY& entry = lpMsg->entry[n];

		CItem* lpItem = 0;

		int container = PET_INFO_INVENTORY;

		if (entry.container == PET_CONTAINER_INVENTORY && entry.slot < INVENTORY_SIZE)
		{
			lpItem = &lpObj->Inventory[entry.slot];

			container = PET_INFO_INVENTORY;
		}
		else if (entry.container == PET_CONTAINER_WAREHOUSE && entry.slot < WAREHOUSE_SIZE && lpObj->Warehouse != 0)
		{
			lpItem = &lpObj->Warehouse[entry.slot];

			container = PET_INFO_WAREHOUSE;
		}
		else if (entry.container == PET_CONTAINER_CHAOS_BOX && entry.slot < CHAOS_BOX_SIZE && lpObj->ChaosBox != 0)
		{
			lpItem = &lpObj->ChaosBox[entry.slot];

			container = PET_INFO_CHAOS_BOX;
		}

		// El ítem pudo moverse mientras viajaba el pedido: se vuelve a pedir
		// desde donde esté (SecondProc).
		if (lpItem == 0 || this->IsPet(lpItem) == 0 || lpItem->m_Serial != entry.serial || lpItem->m_PetLoaded == PET_LOAD_DONE)
		{
			continue;
		}

		lpItem->m_PetLevel = (BYTE)((entry.level < 1) ? 1 : ((entry.level > PET_MAX_LEVEL) ? PET_MAX_LEVEL : entry.level));

		lpItem->m_PetExp = entry.exp;

		lpItem->m_PetLoaded = PET_LOAD_DONE;

		// Lo que pide y lo que vale dependen del nivel.
		lpItem->Convert(lpItem->m_Index, lpItem->m_SkillOption, lpItem->m_LuckOption, lpItem->m_AddOption, lpItem->m_ExceOption);

		if (playing)
		{
			this->GCInfoSend(lpObj->Index, container, entry.slot, lpItem);
		}

		if (entry.container == PET_CONTAINER_INVENTORY && entry.slot < INVENTORY_WEAR_SIZE)
		{
			equipped = true;
		}
	}

	if (equipped && playing)
	{
		gObjectManager.CharacterCalcAttribute(lpObj->Index);
	}
}

void CDarkLordPet::SaveItems(CItem* lpItems, int count)
{
	if (lpItems == 0)
	{
		return;
	}

	SDHP_PET_SAVE pMsg;

	memset(&pMsg, 0, sizeof(pMsg));

	const int headSize = (int)(sizeof(pMsg) - sizeof(pMsg.entry));

	auto flush = [&]()
	{
		if (pMsg.count == 0)
		{
			return;
		}

		const int size = headSize + ((int)pMsg.count * (int)sizeof(SDHP_PET_SAVE_ENTRY));

		pMsg.header.set(PET_PROTOCOL_HEAD, PET_PROTOCOL_SAVE, (BYTE)size);

		gDataServerConnection.DataSend((BYTE*)&pMsg, size);

		pMsg.count = 0;
	};

	for (int n = 0; n < count; n++)
	{
		CItem* lpItem = &lpItems[n];

		if (this->IsPet(lpItem) == 0 || lpItem->m_PetLoaded != PET_LOAD_DONE || PetSerialIsValid(lpItem->m_Serial) == 0)
		{
			continue;
		}

		SDHP_PET_SAVE_ENTRY& entry = pMsg.entry[pMsg.count++];

		entry.serial = lpItem->m_Serial;

		entry.level = lpItem->m_PetLevel;

		entry.exp = lpItem->m_PetExp;

		if (pMsg.count >= PET_SAVE_MAX_ENTRIES)
		{
			flush();
		}
	}

	flush();
}

void CDarkLordPet::SaveInventory(LPOBJ lpObj)
{
	this->SaveItems(lpObj->Inventory, INVENTORY_SIZE);

	// Lo que está en la caja de mezclas no va en el inventario.
	this->SaveItems(lpObj->ChaosBox, CHAOS_BOX_SIZE);
}

void CDarkLordPet::SaveWarehouse(LPOBJ lpObj)
{
	this->SaveItems(lpObj->Warehouse, WAREHOUSE_SIZE);
}

void CDarkLordPet::SaveItem(CItem* lpItem)
{
	this->SaveItems(lpItem, 1);
}

void CDarkLordPet::OnCreated(CItem* lpItem)
{
	if (this->IsPet(lpItem) == 0)
	{
		return;
	}

	lpItem->m_PetLevel = 1;

	lpItem->m_PetExp = 0;

	lpItem->m_PetLoaded = PET_LOAD_DONE;

	lpItem->Convert(lpItem->m_Index, lpItem->m_SkillOption, lpItem->m_LuckOption, lpItem->m_AddOption, lpItem->m_ExceOption);

	// Si el contador de seriales dio la vuelta, pisa la fila de la mascota
	// vieja que tenía este serial.
	this->SaveItem(lpItem);
}

//**********************************************//
//************** Experiencia *******************//
//**********************************************//

void CDarkLordPet::AddExperience(LPOBJ lpObj, DWORD experience)
{
	if (lpObj->Type != OBJECT_USER || lpObj->Class != CLASS_DL || experience == 0)
	{
		return;
	}

	CItem* lpRaven = &lpObj->Inventory[RAVEN_SLOT];

	CItem* lpHorse = &lpObj->Inventory[HORSE_SLOT];

	const bool raven = (this->IsRaven(lpRaven) != 0);

	const bool horse = (this->IsHorse(lpHorse) != 0);

	if (raven == 0 && horse == 0)
	{
		return;
	}

	// Webzen: 20 % de la experiencia del dueño con una mascota puesta; con las
	// dos, 10 % cada una.
	const int percent = ((raven && horse) ? 10 : 20);

	unsigned __int64 value = (((unsigned __int64)experience) * percent) / 100;

	value = (value * gServerInfo.m_DarkLordPetExpRate) / 100;

	value = ((value > 0x7FFFFFFF) ? 0x7FFFFFFF : value);

	if (value == 0)
	{
		return;
	}

	if (raven)
	{
		this->AddItemExperience(lpObj, RAVEN_SLOT, (DWORD)value);
	}

	if (horse)
	{
		this->AddItemExperience(lpObj, HORSE_SLOT, (DWORD)value);
	}
}

void CDarkLordPet::AddItemExperience(LPOBJ lpObj, int slot, DWORD experience)
{
	CItem* lpItem = &lpObj->Inventory[slot];

	// Sin vida no aprende; y sin sus datos cargados se pisarían al llegar.
	if (lpItem->m_Durability < 1 || lpItem->m_PetLoaded != PET_LOAD_DONE || lpItem->m_PetLevel >= PET_MAX_LEVEL)
	{
		return;
	}

	const BYTE oldLevel = lpItem->m_PetLevel;

	const DWORD oldExp = lpItem->m_PetExp;

	unsigned __int64 exp = ((unsigned __int64)oldExp) + experience;

	int level = oldLevel;

	while (level < PET_MAX_LEVEL && exp >= this->GetLevelExperience(level + 1))
	{
		level++;
	}

	if (level >= PET_MAX_LEVEL)
	{
		exp = this->GetLevelExperience(PET_MAX_LEVEL);
	}

	lpItem->m_PetExp = (DWORD)exp;

	if (level == oldLevel)
	{
		return;
	}

	lpItem->m_PetLevel = (BYTE)level;

	lpItem->Convert(lpItem->m_Index, lpItem->m_SkillOption, lpItem->m_LuckOption, lpItem->m_AddOption, lpItem->m_ExceOption);

	// Con el nivel nuevo la mascota pide más: si el dueño no llega, no sube
	// (Webzen: se deshace y se le avisa).
	const bool allowed = ((slot == HORSE_SLOT) ? (lpObj->Level >= lpItem->m_RequireLevel) : (lpObj->Leadership >= lpItem->m_RequireLeadership));

	if (allowed == 0)
	{
		lpItem->m_PetLevel = oldLevel;

		lpItem->m_PetExp = oldExp;

		lpItem->Convert(lpItem->m_Index, lpItem->m_SkillOption, lpItem->m_LuckOption, lpItem->m_AddOption, lpItem->m_ExceOption);

		if ((GetTickCount() - lpObj->PetWarnTime) > PET_WARN_INTERVAL || lpObj->PetWarnTime == 0)
		{
			lpObj->PetWarnTime = GetTickCount();

			gNotice.GCNoticeSend(lpObj->Index, 1, gMessage.GetTextMessage(((slot == HORSE_SLOT) ? MSG_PET_HORSE_NO_COMMAND : MSG_PET_RAVEN_NO_COMMAND), lpObj->Lang));
		}

		return;
	}

	this->OnLevelChanged(lpObj, slot, true);
}

void CDarkLordPet::LoseExperience(LPOBJ lpObj, int slot)
{
	CItem* lpItem = &lpObj->Inventory[slot];

	if (lpItem->m_PetLoaded != PET_LOAD_DONE)
	{
		return;
	}

	const int level = lpItem->m_PetLevel;

	// Webzen: pierde el 10 % del tramo de su nivel; puede bajar un nivel.
	const DWORD span = this->GetLevelExperience(level + 1) - this->GetLevelExperience(level);

	const DWORD loss = span / 10;

	if (lpItem->m_PetExp < loss)
	{
		lpItem->m_PetLevel = 1;

		lpItem->m_PetExp = 0;
	}
	else
	{
		lpItem->m_PetExp -= loss;

		if (level > 1 && lpItem->m_PetExp < this->GetLevelExperience(level))
		{
			lpItem->m_PetLevel = (BYTE)(level - 1);
		}
	}

	if (lpItem->m_PetLevel != level)
	{
		lpItem->Convert(lpItem->m_Index, lpItem->m_SkillOption, lpItem->m_LuckOption, lpItem->m_AddOption, lpItem->m_ExceOption);

		this->OnLevelChanged(lpObj, slot, false);
	}
	else
	{
		this->SaveItem(lpItem);
	}
}

void CDarkLordPet::OnLevelChanged(LPOBJ lpObj, int slot, bool up)
{
	CItem* lpItem = &lpObj->Inventory[slot];

	LogAdd(LOG_BLACK, "[DarkLordPet][%s][%s] %s %s: nivel %d, exp %u (serial %08X)", lpObj->Account, lpObj->Name, ((slot == HORSE_SLOT) ? "Dark Horse" : "Dark Raven"), ((up) ? "sube" : "baja"), lpItem->m_PetLevel, lpItem->m_PetExp, lpItem->m_Serial);

	this->SaveItem(lpItem);

	this->GCInfoSend(lpObj->Index, ((up) ? PET_INFO_LEVEL_UP : PET_INFO_LEVEL_DOWN), slot, lpItem);

	// Defensa del caballo, daño del cuervo y los requisitos del ítem.
	gObjectManager.CharacterCalcAttribute(lpObj->Index);
}

//**********************************************//
//***************** Cliente ********************//
//**********************************************//

CItem* CDarkLordPet::GetInfoItem(LPOBJ lpObj, int container, int position)
{
	switch (container)
	{
		case PET_INFO_INVENTORY:
		{
			return ((position < INVENTORY_SIZE) ? &lpObj->Inventory[position] : 0);
		}

		case PET_INFO_WAREHOUSE:
		{
			return ((position < WAREHOUSE_SIZE && lpObj->Warehouse != 0) ? &lpObj->Warehouse[position] : 0);
		}

		case PET_INFO_TRADE:
		{
			return ((position < TRADE_SIZE && lpObj->Trade != 0) ? &lpObj->Trade[position] : 0);
		}

		case PET_INFO_TRADE_TARGET:
		{
			if (position >= TRADE_SIZE || lpObj->Interface.use == 0 || lpObj->Interface.type != INTERFACE_TRADE)
			{
				return 0;
			}

			const int target = lpObj->TargetNumber;

			if (OBJECT_RANGE(target) == 0 || gObjIsConnectedGP(target) == 0 || gObj[target].TargetNumber != lpObj->Index || gObj[target].Trade == 0)
			{
				return 0;
			}

			return &gObj[target].Trade[position];
		}

		case PET_INFO_CHAOS_BOX:
		{
			return ((position < CHAOS_BOX_SIZE && lpObj->ChaosBox != 0) ? &lpObj->ChaosBox[position] : 0);
		}

		case PET_INFO_PERSONAL_SHOP:
		{
			const int dealer = lpObj->PShopDealerIndex;

			if (position >= INVENTORY_SIZE || OBJECT_RANGE(dealer) == 0 || gObjIsConnectedGP(dealer) == 0 || gObj[dealer].PShopOpen == 0)
			{
				return 0;
			}

			return &gObj[dealer].Inventory[position];
		}
	}

	return 0;
}

void CDarkLordPet::GCInfoSend(int aIndex, int container, int position, CItem* lpItem)
{
	PMSG_PET_INFO_SEND pMsg;

	pMsg.header.set(0xA9, sizeof(pMsg));

	pMsg.type = ((this->IsHorse(lpItem) != 0) ? PET_TYPE_HORSE : PET_TYPE_RAVEN);

	pMsg.container = (BYTE)container;

	pMsg.position = (BYTE)position;

	pMsg.level = lpItem->m_PetLevel;

	pMsg.reserved = 0;

	pMsg.exp = lpItem->m_PetExp;

	DataSend(aIndex, (BYTE*)&pMsg, pMsg.header.size);
}

void CDarkLordPet::CGInfoRecv(PMSG_PET_INFO_RECV* lpMsg, int aIndex)
{
	if (gObjIsConnectedGP(aIndex) == 0)
	{
		return;
	}

	LPOBJ lpObj = &gObj[aIndex];

	CItem* lpItem = this->GetInfoItem(lpObj, lpMsg->container, lpMsg->position);

	// Mientras no llegaron del DataServer no hay qué contestar: cuando
	// lleguen se le mandan solos (DGInfoRecv).
	if (lpItem == 0 || this->IsPet(lpItem) == 0 || lpItem->m_PetLoaded != PET_LOAD_DONE)
	{
		return;
	}

	this->GCInfoSend(aIndex, lpMsg->container, lpMsg->position, lpItem);
}

void CDarkLordPet::GCCommandSend(LPOBJ lpObj)
{
	PMSG_PET_COMMAND pMsg;

	pMsg.header.set(0xA7, sizeof(pMsg));

	pMsg.type = PET_TYPE_RAVEN;

	pMsg.command = lpObj->PetCommand;

	const int target = ((lpObj->PetCommand == PET_COMMAND_TARGET && OBJECT_RANGE(lpObj->PetTarget) != 0) ? lpObj->PetTarget : 0xFFFF);

	pMsg.target[0] = SET_NUMBERHB(target);

	pMsg.target[1] = SET_NUMBERLB(target);

	DataSend(lpObj->Index, (BYTE*)&pMsg, pMsg.header.size);
}

void CDarkLordPet::CGCommandRecv(PMSG_PET_COMMAND* lpMsg, int aIndex)
{
	if (gObjIsConnectedGP(aIndex) == 0)
	{
		return;
	}

	LPOBJ lpObj = &gObj[aIndex];

	if (lpMsg->type != PET_TYPE_RAVEN || this->GetRaven(lpObj) == 0)
	{
		return;
	}

	int command = ((lpMsg->command < PET_COMMAND_COUNT) ? lpMsg->command : PET_COMMAND_DEFAULT);

	int target = MAKE_NUMBERW(lpMsg->target[0], lpMsg->target[1]);

	if (command == PET_COMMAND_TARGET)
	{
		// El objetivo tiene que ser algo que el dueño esté viendo.
		if (this->CheckRavenTarget(lpObj, target, MAX_VIEWPORT) == 0 || target == aIndex)
		{
			command = PET_COMMAND_DEFAULT;
		}
	}

	lpObj->PetCommand = (BYTE)command;

	lpObj->PetTarget = ((command == PET_COMMAND_TARGET) ? target : -1);

	this->GCCommandSend(lpObj);
}

void CDarkLordPet::ResetCommand(LPOBJ lpObj)
{
	if (lpObj->Type != OBJECT_USER || (lpObj->PetCommand == PET_COMMAND_DEFAULT && lpObj->PetTarget == -1))
	{
		return;
	}

	lpObj->PetCommand = PET_COMMAND_DEFAULT;

	lpObj->PetTarget = -1;

	if (gObjIsConnectedGP(lpObj->Index) != 0)
	{
		this->GCCommandSend(lpObj);
	}
}

//**********************************************//
//***************** Cuervo *********************//
//**********************************************//

bool CDarkLordPet::CheckRavenTarget(LPOBJ lpObj, int index, int distance)
{
	if (OBJECT_RANGE(index) == 0 || gObjIsConnected(index) == 0)
	{
		return 0;
	}

	LPOBJ lpTarget = &gObj[index];

	if (lpTarget->Type == OBJECT_NPC || lpTarget->Live == 0 || lpTarget->State != OBJECT_PLAYING || lpTarget->Teleport != 0)
	{
		return 0;
	}

	if (lpTarget->Map != lpObj->Map || gObjCalcDistance(lpObj, lpTarget) >= distance)
	{
		return 0;
	}

	return 1;
}

void CDarkLordPet::GCAttackSend(LPOBJ lpObj, int target, bool area)
{
	PMSG_PET_ATTACK_SEND pMsg;

	pMsg.header.set(0xA8, sizeof(pMsg));

	pMsg.type = PET_TYPE_RAVEN;

	pMsg.area = ((area) ? 1 : 0);

	pMsg.owner[0] = SET_NUMBERHB(lpObj->Index);

	pMsg.owner[1] = SET_NUMBERLB(lpObj->Index);

	pMsg.target[0] = SET_NUMBERHB(target);

	pMsg.target[1] = SET_NUMBERLB(target);

	DataSend(lpObj->Index, (BYTE*)&pMsg, pMsg.header.size);

	MsgSendV2(lpObj, (BYTE*)&pMsg, pMsg.header.size);
}

void CDarkLordPet::RavenAttack(LPOBJ lpObj, int target, bool area, int flags)
{
	this->GCAttackSend(lpObj, target, area);

	gObjAddAttackProcMsgSendDelay(lpObj, 51, target, RAVEN_HIT_DELAY, flags, 0);

	if (area == 0)
	{
		return;
	}

	// Ataque de área: además del objetivo, hasta 4 de los que estén cerca de él.
	int extra = 0;

	for (int n = 0; n < MAX_VIEWPORT && extra < RAVEN_AREA_EXTRA; n++)
	{
		if (lpObj->VpPlayer2[n].state == VIEWPORT_NONE)
		{
			continue;
		}

		const int index = lpObj->VpPlayer2[n].index;

		if (index == target || gSkillManager.CheckSkillTarget(lpObj, index, -1, lpObj->VpPlayer2[n].type) == 0)
		{
			continue;
		}

		if (gObj[index].Map != gObj[target].Map || gObjCalcDistance(&gObj[target], &gObj[index]) >= RAVEN_AREA_DISTANCE)
		{
			continue;
		}

		gObjAddAttackProcMsgSendDelay(lpObj, 51, index, RAVEN_HIT_DELAY, flags, 0);

		extra++;
	}
}

void CDarkLordPet::MainProc(LPOBJ lpObj)
{
	if (lpObj->Type != OBJECT_USER || lpObj->PetCommand == PET_COMMAND_DEFAULT)
	{
		return;
	}

	if (lpObj->Live == 0 || lpObj->State != OBJECT_PLAYING || lpObj->Teleport != 0)
	{
		return;
	}

	CItem* lpRaven = this->GetRaven(lpObj);

	if (lpRaven == 0)
	{
		return;
	}

	// El objetivo indicado murió o se fue: el cuervo vuelve con el dueño.
	if (lpObj->PetCommand == PET_COMMAND_TARGET && this->CheckRavenTarget(lpObj, lpObj->PetTarget, MAX_VIEWPORT) == 0)
	{
		this->ResetCommand(lpObj);

		return;
	}

	// Con el dueño en zona segura no ataca.
	if (gMap[lpObj->Map].CheckAttr(lpObj->X, lpObj->Y, 1) != 0)
	{
		return;
	}

	// Webzen: velocidad = 20 + nivel * 4 / 5 + liderazgo / 50; actúa cada
	// 1500 - velocidad * 10 ms.
	const int speed = 20 + ((lpRaven->m_PetLevel * 4) / 5) + (lpObj->Leadership / 50);

	int interval = 1500 - (speed * 10);

	interval = ((interval < 300) ? 300 : interval);

	const DWORD now = GetTickCount();

	if ((now - lpObj->PetActionTime) < (DWORD)interval)
	{
		return;
	}

	switch (lpObj->PetCommand)
	{
		case PET_COMMAND_RANDOM:
		{
			int candidate[MAX_VIEWPORT];

			int count = 0;

			for (int n = 0; n < MAX_VIEWPORT; n++)
			{
				if (lpObj->VpPlayer2[n].state == VIEWPORT_NONE || lpObj->VpPlayer2[n].type != OBJECT_MONSTER)
				{
					continue;
				}

				const int index = lpObj->VpPlayer2[n].index;

				if (gSkillManager.CheckSkillTarget(lpObj, index, -1, OBJECT_MONSTER) == 0 || this->CheckRavenTarget(lpObj, index, RAVEN_RANDOM_DISTANCE) == 0)
				{
					continue;
				}

				candidate[count++] = index;
			}

			if (count == 0)
			{
				return;
			}

			const int target = candidate[GetLargeRand() % count];

			// 30 %: embestida que pega el máximo; 70 %: ataque de área.
			if ((GetLargeRand() % 100) < 30)
			{
				this->RavenAttack(lpObj, target, false, PET_HIT_CRITICAL);
			}
			else
			{
				this->RavenAttack(lpObj, target, true, PET_HIT_REDUCED);
			}

			break;
		}

		case PET_COMMAND_OWNER:
		{
			if (lpObj->PetTarget < 0)
			{
				return;
			}

			if (this->CheckRavenTarget(lpObj, lpObj->PetTarget, RAVEN_TARGET_DISTANCE) == 0)
			{
				// Muerto o fuera de alcance: espera al próximo golpe del dueño.
				if (this->CheckRavenTarget(lpObj, lpObj->PetTarget, MAX_VIEWPORT) == 0)
				{
					lpObj->PetTarget = -1;
				}

				return;
			}

			this->RavenAttack(lpObj, lpObj->PetTarget, true, PET_HIT_REDUCED);

			break;
		}

		case PET_COMMAND_TARGET:
		{
			if (this->CheckRavenTarget(lpObj, lpObj->PetTarget, RAVEN_TARGET_DISTANCE) == 0)
			{
				return;
			}

			this->RavenAttack(lpObj, lpObj->PetTarget, false, (((GetLargeRand() % 100) < 30) ? PET_HIT_CRITICAL : 0));

			break;
		}

		default:
		{
			return;
		}
	}

	lpObj->PetActionTime = now;
}

void CDarkLordPet::OnOwnerAttack(LPOBJ lpObj, LPOBJ lpTarget)
{
	if (lpObj->Type == OBJECT_USER && lpObj->PetCommand == PET_COMMAND_OWNER)
	{
		lpObj->PetTarget = lpTarget->Index;
	}
}

void CDarkLordPet::RavenHit(LPOBJ lpObj, LPOBJ lpTarget, int flags)
{
	if (lpObj->Live == 0 || this->GetRaven(lpObj) == 0)
	{
		return;
	}

	gAttack.PetAttack(lpObj, lpTarget, flags);
}

bool CDarkLordPet::GetRavenDamage(LPOBJ lpObj, LPOBJ lpTarget, int flags, int defense, int* damage, WORD* effect)
{
	(*damage) = 0;

	CItem* lpRaven = this->GetRaven(lpObj);

	if (lpRaven == 0)
	{
		return 0;
	}

	const int level = lpRaven->m_PetLevel;

	const int leadership = lpObj->Leadership;

	// Webzen (CDarkSpirit::Set).
	const int DamageMin = 180 + (level * 15) + (leadership / 8);

	const int DamageMax = 200 + (level * 15) + (leadership / 4);

	const int SuccessRate = 1000 + level + (level / 15);

	// Acierto: si el objetivo bloquea más de lo que acierta el cuervo, sólo
	// pega el 5 % de las veces y con el 30 % del daño.
	int block = lpTarget->DefenseSuccessRate;

	block = ((block < 0) ? 0 : block);

	bool weak = false;

	if (SuccessRate < block)
	{
		if ((GetLargeRand() % 100) >= 5)
		{
			return 0;
		}

		weak = true;
	}
	else if ((int)(GetLargeRand() % SuccessRate) < block)
	{
		return 0;
	}

	int value = (((flags & PET_HIT_CRITICAL) != 0) ? DamageMax : (DamageMin + (int)(GetLargeRand() % (DamageMax - DamageMin + 1))));

	// Cetro en la mano derecha: suma la mitad de su poder de mascota, en %,
	// menos lo que le quite el desgaste.
	CItem* lpRight = &lpObj->Inventory[0];

	if (lpRight->IsItem() != 0 && lpRight->m_IsValidItem != 0 && lpRight->m_MagicDamageRate > 0 && GET_ITEM_SECTION(lpRight->GetKind()) == 2)
	{
		const int percent = (int)((lpRight->m_MagicDamageRate / 2) * lpRight->m_CurrentDurabilityState);

		value += (value * percent) / 100;
	}

	if (lpTarget->Type == OBJECT_USER)
	{
		value = (value * 60) / 100;
	}

	value -= defense;

	if ((flags & PET_HIT_CRITICAL) == 0 && (flags & PET_HIT_REDUCED) != 0)
	{
		value = (value * 2) / 3;
	}

	if (weak)
	{
		value = (value * 30) / 100;
	}

	if ((flags & PET_HIT_CRITICAL) != 0)
	{
		(*effect) = DAMAGE_TYPE_CRITICAL;
	}

	(*damage) = ((value < 0) ? 0 : value);

	return 1;
}

void CDarkLordPet::RavenWear(LPOBJ lpObj, int damage)
{
	CItem* lpItem = &lpObj->Inventory[RAVEN_SLOT];

	if (this->IsRaven(lpItem) == 0 || lpItem->m_Durability < 1)
	{
		return;
	}

	int wear = lpItem->m_DurabilitySmall + ((damage * 2) / 100);

	if (wear < RAVEN_WEAR_LIMIT)
	{
		lpItem->m_DurabilitySmall = (WORD)wear;

		return;
	}

	lpItem->m_DurabilitySmall = 0;

	lpItem->m_Durability -= 1;

	if (lpItem->m_Durability < 1)
	{
		lpItem->m_Durability = 0;

		gItemManager.GCItemDurSend(lpObj->Index, RAVEN_SLOT, 0, 0);

		this->LoseExperience(lpObj, RAVEN_SLOT);

		this->ResetCommand(lpObj);

		gObjectManager.CharacterCalcAttribute(lpObj->Index);

		return;
	}

	gItemManager.GCItemDurSend(lpObj->Index, RAVEN_SLOT, (BYTE)lpItem->m_Durability, 0);
}

//**********************************************//
//***************** Caballo ********************//
//**********************************************//

void CDarkLordPet::HorseAbsorb(LPOBJ lpObj, int* damage)
{
	CItem* lpHorse = this->GetHorse(lpObj);

	if (lpHorse == 0)
	{
		return;
	}

	// Webzen: cada golpe absorbido le cuesta 1 de vida al dueño.
	if (lpObj->Life > 1)
	{
		lpObj->Life -= 1;

		GCLifeSend(lpObj->Index, 0xFF, (int)lpObj->Life);
	}

	// Absorbe (nivel + 30) / 2 por ciento: de 15 % (nivel 1) a 40 % (nivel 50).
	(*damage) = ((*damage) * (100 - ((lpHorse->m_PetLevel + 30) / 2))) / 100;
}

bool CDarkLordPet::HorseWear(LPOBJ lpObj, int damage)
{
	CItem* lpItem = &lpObj->Inventory[HORSE_SLOT];

	if (this->IsHorse(lpItem) == 0)
	{
		return 0;
	}

	if (lpItem->m_Durability < 1)
	{
		return 1;
	}

	int wear = lpItem->m_DurabilitySmall + ((damage * 2) / 100) + 1;

	if (wear <= HORSE_WEAR_LIMIT)
	{
		lpItem->m_DurabilitySmall = (WORD)wear;

		return 1;
	}

	lpItem->m_DurabilitySmall = 0;

	lpItem->m_Durability -= 1;

	if (lpItem->m_Durability < 1)
	{
		// No se borra: queda puesto, sin efecto, hasta que lo reparen.
		lpItem->m_Durability = 0;

		gItemManager.GCItemDurSend(lpObj->Index, HORSE_SLOT, 0, 0);

		this->LoseExperience(lpObj, HORSE_SLOT);

		gObjectManager.CharacterCalcAttribute(lpObj->Index);

		return 1;
	}

	gItemManager.GCItemDurSend(lpObj->Index, HORSE_SLOT, (BYTE)lpItem->m_Durability, 0);

	return 1;
}

int CDarkLordPet::GetHorseDefense(LPOBJ lpObj)
{
	CItem* lpHorse = this->GetHorse(lpObj);

	if (lpHorse == 0)
	{
		return 0;
	}

	return ((lpObj->Dexterity + lpObj->AddDexterity) / 20) + 5 + (lpHorse->m_PetLevel * 2);
}

int CDarkLordPet::GetHorseSkillDamage(LPOBJ lpObj)
{
	CItem* lpHorse = this->GetHorse(lpObj);

	return ((lpHorse == 0) ? 0 : (lpHorse->m_PetLevel * 10));
}

//**********************************************//
//*************** Entrenador *******************//
//**********************************************//

bool CDarkLordPet::IsTrainerOpen(LPOBJ lpObj)
{
	if (lpObj->Interface.use == 0 || lpObj->Interface.type != INTERFACE_CHAOS_BOX)
	{
		return 0;
	}

	const int npc = lpObj->InterfaceNpc;

	if (OBJECT_RANGE(npc) == 0 || gObj[npc].Type != OBJECT_NPC || gObj[npc].Class != PET_TRAINER_NPC)
	{
		return 0;
	}

	return gNpcTalk.CheckInterfaceNpc(lpObj, 0x34) != 0;
}

int CDarkLordPet::GetRepairMoney(CItem* lpItem)
{
	if (this->IsPet(lpItem) == 0 || lpItem->m_Durability >= lpItem->m_BaseDurability || lpItem->m_BaseDurability <= 0)
	{
		return 0;
	}

	// Webzen: 3 * raíz(precio) * raíz cuarta(precio) * (1 - vida / 255) + 1,
	// con el precio de compra de la mascota (tope 400.000.000); el doble si
	// se quedó sin vida.
	double price = (double)lpItem->m_BuyMoney;

	price = ((price > 400000000.0) ? 400000000.0 : price);

	double root = sqrt(price);

	double value = (3.0 * root * sqrt(root) * (1.0 - ((double)lpItem->m_Durability / (double)lpItem->m_BaseDurability))) + 1.0;

	if (lpItem->m_Durability < 1)
	{
		value *= 2.0;
	}

	int money = (int)value;

	money = ((money >= 100) ? ((money / 10) * 10) : money);

	money = ((money >= 1000) ? ((money / 100) * 100) : money);

	return money;
}

bool CDarkLordPet::Repair(LPOBJ lpObj, CItem* lpItem, int slot, DWORD* money)
{
	if (this->IsPet(lpItem) == 0 || lpItem->m_Durability >= lpItem->m_BaseDurability)
	{
		return 0;
	}

	const int cost = this->GetRepairMoney(lpItem);

	if (lpObj->Money < (DWORD)cost)
	{
		gNotice.GCNoticeSend(lpObj->Index, 1, gMessage.GetTextMessage(112, lpObj->Lang));

		return 0;
	}

	lpObj->Money -= cost;

	lpItem->m_Durability = lpItem->m_BaseDurability;

	lpItem->m_DurabilitySmall = 0;

	lpItem->Convert(lpItem->m_Index, lpItem->m_SkillOption, lpItem->m_LuckOption, lpItem->m_AddOption, lpItem->m_ExceOption);

	gItemManager.GCItemDurSend(lpObj->Index, slot, (BYTE)lpItem->m_Durability, 0);

	(*money) = lpObj->Money;

	if (lpObj->Money == 0)
	{
		GCMoneySend(lpObj->Index, lpObj->Money);
	}

	return 1;
}

//**********************************************//
//****************** Drops *********************//
//**********************************************//

bool CDarkLordPet::MonsterDrop(LPOBJ lpMonster, LPOBJ lpTarget)
{
	if (gServerInfo.m_DarkLordItemDrop == 0 || lpTarget->Type != OBJECT_USER)
	{
		return 0;
	}

	// Webzen: excluyentes y en este orden.  Las chances son sobre 1.000.000.
	struct Drop { int rate; int level; int item; int itemLevel; };

	const Drop drops[3] =
	{
		{ gServerInfo.m_CrestOfMonarchDropRate, gServerInfo.m_CrestOfMonarchMonsterLevel, GET_ITEM(13, 14), 1 },
		{ gServerInfo.m_DarkHorseSpiritDropRate, gServerInfo.m_DarkHorseSpiritMonsterLevel, GET_ITEM(13, 31), 0 },
		{ gServerInfo.m_DarkRavenSpiritDropRate, gServerInfo.m_DarkRavenSpiritMonsterLevel, GET_ITEM(13, 31), 1 },
	};

	for (const Drop& drop : drops)
	{
		if (drop.rate <= 0 || lpMonster->Level < drop.level)
		{
			continue;
		}

		if ((int)(GetLargeRand() % 1000000) >= drop.rate)
		{
			continue;
		}

		GDCreateItemSend(lpTarget->Index, lpMonster->Map, (BYTE)lpMonster->X, (BYTE)lpMonster->Y, drop.item, (BYTE)drop.itemLevel, 0, 0, 0, 0, lpTarget->Index, 0);

		return 1;
	}

	return 0;
}

#endif
