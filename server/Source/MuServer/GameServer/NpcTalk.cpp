#include "stdafx.h"
#include "NpcTalk.h"
#include "MinotaurEvent.h"
#include "AccountSecurity.h"
#include "BloodCastle.h"
#include "ChaosBox.h"
#include "CustomNpcMove.h"
#include "DevilSquare.h"
#include "DSProtocol.h"
#include "EffectManager.h"
#include "GameMain.h"
#include "GoldenArcher.h"
#include "ItemBagManager.h"
#include "Log.h"
#include "Map.h"
#include "Message.h"
#include "Notice.h"
#include "PacketTrace.h"
#include "Quest.h"
#include "ServerInfo.h"
#include "ShopManager.h"
#include "Trade.h"
#include "Util.h"
#include "Warehouse.h"
#include "EquipRescue.h"

CNpcTalk gNpcTalk;

CNpcTalk::CNpcTalk()
{

}

CNpcTalk::~CNpcTalk()
{

}

bool CNpcTalk::NpcTalk(LPOBJ lpNpc, LPOBJ lpObj)
{
	if (lpObj->Interface.use != 0 || gObjPShopOpen(lpObj))
	{
		return 1;
	}

	if (gQuest.NpcTalk(lpNpc, lpObj) != 0)
	{
		return 1;
	}

	if (gCustomNpcMove.GetNpcMove(lpObj, lpNpc->Class, lpNpc->Map, lpNpc->X, lpNpc->Y) != 0)
	{
		return 1;
	}

	if (gMinotaurEvent.NpcTalk(lpNpc, lpObj) != 0)
	{
		return 1;
	}

	switch (lpNpc->Class)
	{
		case 228:
		{
			this->NpcElfSoldier(lpNpc, lpObj);

			break;
		}

		case 232:
		{
			this->NpcAngelKing(lpNpc, lpObj);

			break;
		}

		case 233:
		{
			this->NpcAngelMessenger(lpNpc, lpObj);

			break;
		}

		case 234:
		{
			this->NpcServerTransfer(lpNpc, lpObj);

			break;
		}

		case 236:
		{
			this->NpcGoldenArcher(lpNpc, lpObj);

			break;
		}

		case 237:
		{
			this->NpcCharon(lpNpc, lpObj);

			break;
		}

		case 238:
		{
			if (this->ChaosMixLevelDenied(lpObj))
			{
				break;
			}

			this->NpcChaosGoblin(lpNpc, lpObj);

			break;
		}

		case 240:
		{
			this->NpcWarehouse(lpNpc, lpObj);

			break;
		}

		case 241:
		{
			this->NpcGuildMaster(lpNpc, lpObj);

			break;
		}

		case 247:
		case 249:
		{
			this->NpcGuard(lpNpc, lpObj);

			break;
		}

		default:
		{
			// Un NPC de mezclas de Data/ChaosMix/Npcs.toml.
			const ChaosStationDef* station = gChaosBox.FindStation(lpNpc->Class);

			if (station == nullptr)
			{
				return 0;
			}

			if (this->ChaosMixLevelDenied(lpObj))
			{
				break;
			}

			gChaosBox.GCChaosStationSend(lpObj->Index, *station);

			gChaosBox.GCChaosGuideSend(lpObj->Index, station->Npc);

			this->NpcChaosGoblin(lpNpc, lpObj);

			break;
		}
	}

	return 1;
}

void CNpcTalk::NpcAngelKing(LPOBJ lpNpc, LPOBJ lpObj)
{
	gBloodCastle.NpcAngelKing(lpNpc, lpObj);
}

void CNpcTalk::NpcAngelMessenger(LPOBJ lpNpc, LPOBJ lpObj)
{
	gBloodCastle.NpcAngelMessenger(lpNpc, lpObj);
}

void CNpcTalk::NpcServerTransfer(LPOBJ lpNpc, LPOBJ lpObj)
{
	if (lpObj->Guild != 0)
	{
		GCServerCommandSend(lpObj->Index, 6, 0, 0);

		return;
	}

	lpObj->Interface.use = 1;
	lpObj->Interface.type = INTERFACE_TRANSFER;
	lpObj->Interface.state = 0;

	PMSG_NPC_TALK_SEND pMsg;

	pMsg.header.setE(0x30, sizeof(pMsg));

	pMsg.result = 5;

	DataSend(lpObj->Index, (BYTE*)&pMsg, pMsg.header.size);
}

void CNpcTalk::NpcGoldenArcher(LPOBJ lpNpc, LPOBJ lpObj)
{
	gGoldenArcher.NpcGoldenArcher(lpNpc->Index, lpObj->Index);
}

void CNpcTalk::NpcCharon(LPOBJ lpNpc, LPOBJ lpObj)
{
	gDevilSquare.NpcCharon(lpNpc, lpObj);
}

// Webzen 0.98.10 (0x004E275B): con nivel menor a 10 el cliente no abre el
// Chaos Goblin y avisa "sólo desde nivel %d se pueden hacer mezclas".  Acá lo
// decide el server, con el nivel de ChaosMixMinLevel (0 = sin mínimo).
bool CNpcTalk::ChaosMixLevelDenied(LPOBJ lpObj)
{
	if (gServerInfo.m_ChaosMixMinLevel <= 0 || lpObj->Level >= gServerInfo.m_ChaosMixMinLevel)
	{
		return false;
	}

	gNotice.GCNoticeSend(lpObj->Index, 1, gMessage.GetTextMessage(127, lpObj->Lang), gServerInfo.m_ChaosMixMinLevel);

	return true;
}

void CNpcTalk::NpcChaosGoblin(LPOBJ lpNpc, LPOBJ lpObj)
{
	lpObj->Interface.use = 1;
	lpObj->Interface.type = INTERFACE_CHAOS_BOX;
	lpObj->Interface.state = 0;

	PMSG_NPC_TALK_SEND pMsg;

	pMsg.header.setE(0x30, sizeof(pMsg));

	pMsg.result = 3;

	DataSend(lpObj->Index, (BYTE*)&pMsg, pMsg.header.size);

	lpObj->IsChaosMixCompleted = 0;

	gObjInventoryTransaction(lpObj->Index);
}

void CNpcTalk::NpcWarehouse(LPOBJ lpNpc, LPOBJ lpObj)
{
	// El baúl pide la secundaria antes de abrirse.
	if (gAccountSecurity.Allow(lpObj) == false)
	{
		return;
	}

#if MU_VERSION >= MU_VERSION_099
	// EquipRescue está recorriendo los baúles de la cuenta (dura un instante,
	// justo después de entrar).
	if (gEquipRescue.IsBusy(lpObj->Index))
	{
		return;
	}
#endif

	lpObj->Interface.use = 1;
	lpObj->Interface.type = INTERFACE_WAREHOUSE;
	lpObj->Interface.state = 0;

	gWarehouse.GDWarehouseItemSend(lpObj->Index, lpObj->Account);
}

void CNpcTalk::NpcGuildMaster(LPOBJ lpNpc, LPOBJ lpObj)
{
	if (lpObj->GuildNumber > 0)
	{
		GCChatTargetSend(lpObj, lpNpc->Index, gMessage.GetTextMessage(33, lpObj->Lang));

		return;
	}

	if (lpObj->Level < gServerInfo.m_GuildCreateMinLevel)
	{
		gNotice.GCNoticeSend(lpObj->Index, 1, gMessage.GetTextMessage(34, lpObj->Lang), gServerInfo.m_GuildCreateMinLevel);

		return;
	}

	if (lpObj->Reset < gServerInfo.m_GuildCreateMinReset)
	{
		gNotice.GCNoticeSend(lpObj->Index, 1, gMessage.GetTextMessage(35, lpObj->Lang), gServerInfo.m_GuildCreateMinReset);

		return;
	}

	GCGuildMasterQuestionSend(lpObj->Index);
}

void CNpcTalk::NpcGuard(LPOBJ lpNpc, LPOBJ lpObj)
{
	GCChatTargetSend(lpObj, lpNpc->Index, gMessage.GetTextMessage(27, lpObj->Lang));
}

void CNpcTalk::NpcElfSoldier(LPOBJ lpNpc, LPOBJ lpObj)
{
	if (lpNpc == 0 || lpObj == 0 || lpNpc == lpObj || lpNpc->Type != OBJECT_NPC || lpNpc->Class != 228 || lpObj->Type != OBJECT_USER)
	{
		return;
	}

	if (gServerInfo.m_ElfBufferEnable == 0)
	{
		GCChatTargetSend(lpObj, lpNpc->Index, gMessage.GetTextMessage(147, lpObj->Lang));

		return;
	}

	if (lpObj->Live == 0)
	{
		return;
	}

	int accountLevel = lpObj->AccountLevel;

	if (accountLevel < 0 || accountLevel >= MAX_ACCOUNT_LEVEL)
	{
		accountLevel = 0;
	}

	const int maxLevel = gServerInfo.m_ElfBufferMaxLevel[accountLevel];

	const int maxReset = gServerInfo.m_ElfBufferMaxReset[accountLevel];

	if (lpObj->Level > maxLevel)
	{
		char text[128] = { 0 };

		wsprintf(text, gMessage.GetTextMessage(145, lpObj->Lang), maxLevel);

		GCChatTargetSend(lpObj, lpNpc->Index, text);

		return;
	}

	if (maxReset >= 0 && lpObj->Reset > maxReset)
	{
		char text[128] = { 0 };

		wsprintf(text, gMessage.GetTextMessage(148, lpObj->Lang), maxReset);

		GCChatTargetSend(lpObj, lpNpc->Index, text);

		return;
	}

	if (gServerInfo.m_ElfBufferRefreshCooldown > 0)
	{
		CEffect* lpEffect = gEffectManager.GetEffect(lpObj, EFFECT_ELF_SOLDIER);

		if (lpEffect != 0)
		{
			int refreshAt = gServerInfo.m_ElfBufferDuration - gServerInfo.m_ElfBufferRefreshCooldown;

			if (refreshAt < 0)
			{
				refreshAt = 0;
			}

			if (lpEffect->m_count > (DWORD)refreshAt)
			{
				GCChatTargetSend(lpObj, lpNpc->Index, gMessage.GetTextMessage(146, lpObj->Lang));

				return;
			}
		}
	}

	int damage = gServerInfo.m_ElfBufferDamageConstA;

	if (gServerInfo.m_ElfBufferDamageConstB > 0)
	{
		damage += lpObj->Level / gServerInfo.m_ElfBufferDamageConstB;
	}

	int defense = gServerInfo.m_ElfBufferDefenseConstA;

	if (gServerInfo.m_ElfBufferDefenseConstB > 0)
	{
		defense += lpObj->Level / gServerInfo.m_ElfBufferDefenseConstB;
	}

	if (gEffectManager.AddEffect(lpObj, 0, EFFECT_ELF_SOLDIER, gServerInfo.m_ElfBufferDuration, (WORD)damage, (WORD)defense, 0, 0) == false)
	{
		GCChatTargetSend(lpObj, lpNpc->Index, gMessage.GetTextMessage(147, lpObj->Lang));

		return;
	}

	GCChatTargetSend(lpObj, lpNpc->Index, gMessage.GetTextMessage(144, lpObj->Lang));
}

void CNpcTalk::CGNpcTalkRecv(PMSG_NPC_TALK_RECV* lpMsg, int aIndex)
{
	LPOBJ lpObj = &gObj[aIndex];

	if (gObjIsConnectedGP(aIndex) == 0)
	{
		return;
	}

	if (lpObj->Interface.use != 0 || gObjPShopOpen(lpObj))
	{
		return;
	}

	if (lpObj->Live == 0)
	{
		return;
	}

	int bIndex = MAKE_NUMBERW(lpMsg->index[0], lpMsg->index[1]);

	if (OBJECT_RANGE(bIndex) == 0)
	{
		return;
	}

	LPOBJ lpNpc = &gObj[bIndex];

	if (lpNpc->Type != OBJECT_NPC || lpObj->Map != lpNpc->Map)
	{
		return;
	}

	if (lpObj->X < (lpNpc->X - 5) || lpObj->X >(lpNpc->X + 5) || lpObj->Y < (lpNpc->Y - 5) || lpObj->Y >(lpNpc->Y + 5))
	{
		return;
	}

	lpObj->InterfaceNpc = bIndex;

	if (this->NpcTalk(lpNpc, lpObj) != 0)
	{
		return;
	}

	if (gShopManager.GetShopNumber(lpNpc->Class) == -1)
	{
		return;
	}

	if (SHOP_RANGE(lpNpc->ShopNumber) != 0 && (gServerInfo.m_PKLimitFree == 0 && lpObj->PKLevel >= PKLVL_OUTLAW))
	{
		GCChatTargetSend(lpObj, lpNpc->Index, gMessage.GetTextMessage(25, lpObj->Lang));

		return;
	}

	if (gShopManager.GetItemCountByIndex(lpNpc->ShopNumber) == 0)
	{
		GCChatTargetSend(lpObj, lpNpc->Index, gMessage.GetTextMessage(26, lpObj->Lang));

		return;
	}

	lpObj->Interface.use = 1;
	lpObj->Interface.type = INTERFACE_SHOP;
	lpObj->Interface.state = 0;

	PMSG_NPC_TALK_SEND pMsg;

	pMsg.header.setE(0x30, sizeof(pMsg));

	pMsg.result = 0;

	DataSend(aIndex, (BYTE*)&pMsg, pMsg.header.size);

	lpObj->TargetShopNumber = lpNpc->ShopNumber;

	gShopManager.GCShopItemListSendByIndex(lpNpc->ShopNumber, aIndex);
}

void CNpcTalk::CGNpcTalkCloseRecv(int aIndex)
{
	LPOBJ lpObj = &gObj[aIndex];

	if (gObjIsConnectedGP(aIndex) == 0)
	{
		return;
	}

	if (lpObj->Interface.use == 0 || lpObj->Interface.type == INTERFACE_NONE)
	{
		return;
	}

	switch (lpObj->Interface.type)
	{
		case INTERFACE_TRADE:
		{
			gTrade.CGTradeCancelButtonRecv(aIndex);

			break;
		}

		case INTERFACE_SHOP:
		{
			lpObj->TargetShopNumber = -1;

			break;
		}

		case INTERFACE_WAREHOUSE:
		{
			gWarehouse.CGWarehouseClose(aIndex);

			break;
		}
	}

	lpObj->Interface.use = 0;
	lpObj->Interface.type = INTERFACE_NONE;
	lpObj->Interface.state = 0;

	lpObj->InterfaceNpc = -1;
}

bool CNpcTalk::CheckInterfaceNpc(LPOBJ lpObj, int head)
{
	const int range = 8;

	int index = lpObj->InterfaceNpc;

	if (OBJECT_RANGE(index) == 0 || gObj[index].Type != OBJECT_NPC)
	{
		TRACE_REJECT(lpObj->Index, head, -1, "interfaz %d abierta sin NPC registrado (%d)", lpObj->Interface.type, index);

		GCRejectSend(lpObj->Index, (BYTE)head, REJECT_NPC_MISSING);

		return false;
	}

	LPOBJ lpNpc = &gObj[index];

	if (lpNpc->Map != lpObj->Map || abs(lpObj->X - lpNpc->X) > range || abs(lpObj->Y - lpNpc->Y) > range)
	{
		TRACE_REJECT(lpObj->Index, head, -1, "NPC %d lejos: yo %d,%d mapa %d / NPC %d,%d mapa %d (máximo %d)", index, lpObj->X, lpObj->Y, lpObj->Map, lpNpc->X, lpNpc->Y, lpNpc->Map, range);

		GCRejectSend(lpObj->Index, (BYTE)head, REJECT_NPC_RANGE);

		return false;
	}

	return true;
}

bool CNpcTalk::IsRepairNpc(int index)
{
	if (OBJECT_RANGE(index) == 0 || gObj[index].Type != OBJECT_NPC)
	{
		return false;
	}

	// 243 Craftsman, 246 Weapon Merchant, 251 Blacksmith: el 0.97k (Action, case
	// de hablar con un NPC) sólo habilita el botón de reparar con estos tres.
	int Class = gObj[index].Class;

	return Class == 243 || Class == 246 || Class == 251;
}
