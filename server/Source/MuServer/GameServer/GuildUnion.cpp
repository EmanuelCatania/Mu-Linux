#include "stdafx.h"
#include "GuildUnion.h"
#include "GameMain.h"
#include "GuildManager.h"
#include "Message.h"
#include "Notice.h"
#include "ServerInfo.h"
#include "Util.h"
#include "Viewport.h"

#if MU_VERSION >= MU_VERSION_099

CGuildUnion gGuildUnion;

// Un pedido sin contestar deja de valer a los 30 segundos (Webzen no lo vencía
// nunca y los dos maestros quedaban trabados).
static const DWORD kRequestTimeout = 30000;

static int UnionKey(GUILD_INFO* lpGuild)
{
	return ((lpGuild->Union != 0) ? lpGuild->Union : lpGuild->Number);
}

int CGuildUnion::Relation(GUILD_INFO* viewer, GUILD_INFO* target)
{
	if (target == 0)
	{
		return GUILD_RELATION_NONE;
	}

	int relation = GUILD_RELATION_NONE;

	if (viewer != 0)
	{
		if (UnionKey(viewer) == UnionKey(target))
		{
			// El propio guild cuenta como aliado sólo si hay alianza.
			relation = ((target->Union != 0) ? GUILD_RELATION_UNION : GUILD_RELATION_NONE);
		}
		else if (viewer->Rival != 0 && viewer->Rival == UnionKey(target))
		{
			relation = GUILD_RELATION_RIVAL;
		}
	}

	if (target->Union != 0 && target->Union == target->Number)
	{
		relation |= GUILD_RELATION_UNION_HEAD;
	}

	return relation;
}

bool CGuildUnion::SameUnion(GUILD_INFO* a, GUILD_INFO* b)
{
	return (a != 0 && b != 0 && a->Union != 0 && a->Union == b->Union);
}

bool CGuildUnion::IsRival(LPOBJ lpObj, LPOBJ lpTarget)
{
	if (lpObj->Type != OBJECT_USER || lpTarget->Type != OBJECT_USER || lpObj->Guild == 0 || lpTarget->Guild == 0)
	{
		return false;
	}

	return ((this->Relation(lpObj->Guild, lpTarget->Guild) & 3) == GUILD_RELATION_RIVAL);
}

int CGuildUnion::MemberCount(GUILD_INFO* lpGuild)
{
	int count = 0;

	for (int n = 0; n < MAX_GUILD_MEMBER; n++)
	{
		if (lpGuild->Members[n].Use != false)
		{
			count++;
		}
	}

	return count;
}

bool CGuildUnion::ApplyInfo(GUILD_INFO* lpGuild, SDHP_GUILD_INFO_RECV* lpMsg)
{
	bool changed = false;

	char UnionName[GUILD_NAME_BUFFER];

	char RivalName[GUILD_NAME_BUFFER];

	TextField::Copy(UnionName, lpMsg->UnionName);

	TextField::Copy(RivalName, lpMsg->RivalName);

	UnionName[sizeof(UnionName) - 1] = 0;

	RivalName[sizeof(RivalName) - 1] = 0;

	if (lpGuild->Union != (int)lpMsg->Union)
	{
		if (lpMsg->Union != 0)
		{
			gGuild.NoticeSendToAll(lpGuild, 1, 252, UnionName);
		}
		else
		{
			gGuild.NoticeSendToAll(lpGuild, 1, 253);
		}

		changed = true;
	}

	if (lpGuild->Rival != (int)lpMsg->Rival)
	{
		if (lpMsg->Rival != 0)
		{
			gGuild.NoticeSendToAll(lpGuild, 1, 254, RivalName);
		}
		else
		{
			gGuild.NoticeSendToAll(lpGuild, 1, 255, lpGuild->RivalName);
		}

		changed = true;
	}

	if (strcmp(lpGuild->UnionName, UnionName) != 0 || strcmp(lpGuild->RivalName, RivalName) != 0)
	{
		changed = true;
	}

	lpGuild->Union = lpMsg->Union;

	lpGuild->Rival = lpMsg->Rival;

	strcpy_s(lpGuild->UnionName, UnionName);

	strcpy_s(lpGuild->RivalName, RivalName);

	// Cargos de los miembros que ya estaban en la lista.
	for (int n = 0; n < lpMsg->count; n++)
	{
		SDHP_GUILD_MEMBER_INFO* lpInfo = (SDHP_GUILD_MEMBER_INFO*)(((BYTE*)lpMsg) + sizeof(SDHP_GUILD_INFO_RECV) + (sizeof(SDHP_GUILD_MEMBER_INFO) * n));

		for (int i = 0; i < MAX_GUILD_MEMBER; i++)
		{
			if (lpGuild->Members[i].Use != false && TextName::Equals(lpGuild->Members[i].Name, lpInfo->Name))
			{
				if (lpGuild->Members[i].GuildStatus != lpInfo->status)
				{
					lpGuild->Members[i].GuildStatus = lpInfo->status;

					changed = true;
				}

				break;
			}
		}
	}

	return changed;
}

void CGuildUnion::SyncGuild(GUILD_INFO* lpGuild)
{
	// El cargo de los conectados sale de la lista del guild.
	for (int n = 0; n < MAX_GUILD_MEMBER; n++)
	{
		if (lpGuild->Members[n].Use != false && lpGuild->Members[n].Index >= 0)
		{
			if (gObjIsNameValid(lpGuild->Members[n].Index, lpGuild->Members[n].Name) != 0)
			{
				gObj[lpGuild->Members[n].Index].GuildStatus = lpGuild->Members[n].GuildStatus;
			}
		}
	}

	this->RefreshGuild(lpGuild);
}

void CGuildUnion::SendMember(int aIndex, LPOBJ lpTarget)
{
	if (lpTarget->Guild == 0 || gObjIsConnectedGP(aIndex) == 0)
	{
		return;
	}

	BYTE send[256];

	PMSG_VIEWPORT_SEND pMsg;

	PMSG_VIEWPORT_GUILD_INFO info;

	gViewport.GuildInfoFill(&info, lpTarget->Guild);

	pMsg.header.set(0x5A, sizeof(pMsg) + sizeof(info));

	pMsg.count = 1;

	memcpy(send, &pMsg, sizeof(pMsg));

	memcpy(&send[sizeof(pMsg)], &info, sizeof(info));

	DataSend(aIndex, send, sizeof(pMsg) + sizeof(info));

	PMSG_VIEWPORT_GUILD_MEMBER member;

	gViewport.GuildMemberFill(&member, &gObj[aIndex], lpTarget);

	pMsg.header.set(0x5B, sizeof(pMsg) + sizeof(member));

	memcpy(send, &pMsg, sizeof(pMsg));

	memcpy(&send[sizeof(pMsg)], &member, sizeof(member));

	DataSend(aIndex, send, sizeof(pMsg) + sizeof(member));
}

void CGuildUnion::NotifyViewers(LPOBJ lpObj)
{
	// La relación depende de quién mira: va un paquete por espectador.
	if (lpObj->Guild == 0)
	{
		return;
	}

	this->SendMember(lpObj->Index, lpObj);

	for (int n = 0; n < MAX_VIEWPORT; n++)
	{
		if (lpObj->VpPlayer2[n].state != VIEWPORT_NONE && lpObj->VpPlayer2[n].type == OBJECT_USER)
		{
			this->SendMember(lpObj->VpPlayer2[n].index, lpObj);
		}
	}
}

void CGuildUnion::RefreshUser(int aIndex)
{
	if (gObjIsConnectedGP(aIndex) == 0)
	{
		return;
	}

	this->SendMember(aIndex, &gObj[aIndex]);

	gViewport.GCViewportGuildInfoSend(aIndex);

	gViewport.GCViewportGuildMemberSend(aIndex);
}

void CGuildUnion::RefreshGuild(GUILD_INFO* lpGuild)
{
	// Cada guild tocado manda su propia info, así que alcanza con repintar a
	// sus miembros y a los que tienen a alguno de ellos a la vista.
	for (int aIndex = OBJECT_START_USER; aIndex < MAX_OBJECT; aIndex++)
	{
		if (gObjIsConnectedGP(aIndex) == 0)
		{
			continue;
		}

		LPOBJ lpObj = &gObj[aIndex];

		bool refresh = (lpObj->Guild == lpGuild);

		for (int n = 0; n < MAX_VIEWPORT && refresh == false; n++)
		{
			if (lpObj->VpPlayer[n].state == VIEWPORT_SEND && lpObj->VpPlayer[n].type == OBJECT_USER && OBJECT_RANGE(lpObj->VpPlayer[n].index) != false)
			{
				refresh = (gObj[lpObj->VpPlayer[n].index].Guild == lpGuild);
			}
		}

		if (refresh != false)
		{
			this->RefreshUser(aIndex);
		}
	}
}

// --------------------------------------------------------------------------
// Cargos
// --------------------------------------------------------------------------

void CGuildUnion::GCAssignStatusSend(int aIndex, int type, int result, const char* name)
{
	PMSG_GUILD_ASSIGN_STATUS_SEND pMsg;

	pMsg.header.set(0xE1, sizeof(pMsg));

	pMsg.type = type;

	pMsg.result = result;

	TextField::CopyString(pMsg.name, name);

	DataSend(aIndex, (BYTE*)&pMsg, pMsg.header.size);
}

void CGuildUnion::CGAssignStatusRecv(PMSG_GUILD_ASSIGN_STATUS_RECV* lpMsg, int aIndex)
{
	if (gObjIsConnectedGP(aIndex) == 0)
	{
		return;
	}

	LPOBJ lpObj = &gObj[aIndex];

	char name[CHARACTER_NAME_BUFFER] = { 0 };

	TextField::Copy(name, lpMsg->name);

	if (lpMsg->type < 1 || lpMsg->type > 3)
	{
		return;
	}

	if (lpObj->Guild == 0)
	{
		this->GCAssignStatusSend(aIndex, lpMsg->type, GUILD_RELATION_RESULT_NO_GUILD, name);
		return;
	}

	GUILD_INFO* lpGuild = lpObj->Guild;

	int status = ((lpMsg->type == 3) ? GUILD_STATUS_MEMBER : lpMsg->status);

	// Sólo el maestro nombra, a un miembro de su guild que no sea él mismo.
	if (lpObj->GuildStatus != GUILD_STATUS_MASTER || TextName::Equals(name, lpObj->Name) || TextName::Equals(name, lpGuild->Members[0].Name))
	{
		this->GCAssignStatusSend(aIndex, lpMsg->type, GUILD_RELATION_RESULT_NO_AUTHORITY, name);
		return;
	}

	if (status != GUILD_STATUS_MEMBER && status != GUILD_STATUS_BATTLE_MASTER && status != GUILD_STATUS_SUB_MASTER)
	{
		this->GCAssignStatusSend(aIndex, lpMsg->type, GUILD_RELATION_RESULT_WRONG_STATUS, name);
		return;
	}

	int member = -1, subMasters = 0, battleMasters = 0;

	for (int n = 1; n < MAX_GUILD_MEMBER; n++)
	{
		if (lpGuild->Members[n].Use == false)
		{
			continue;
		}

		if (TextName::Equals(lpGuild->Members[n].Name, name))
		{
			member = n;
			continue;
		}

		subMasters += ((lpGuild->Members[n].GuildStatus == GUILD_STATUS_SUB_MASTER) ? 1 : 0);

		battleMasters += ((lpGuild->Members[n].GuildStatus == GUILD_STATUS_BATTLE_MASTER) ? 1 : 0);
	}

	if (member < 0)
	{
		this->GCAssignStatusSend(aIndex, lpMsg->type, GUILD_RELATION_RESULT_NO_AUTHORITY, name);
		return;
	}

	// Un sub-maestro; maestros de batalla, nivel del maestro / 200 + 1.
	if ((status == GUILD_STATUS_SUB_MASTER && subMasters >= 1) || (status == GUILD_STATUS_BATTLE_MASTER && battleMasters >= ((lpObj->Level / 200) + 1)))
	{
		this->GCAssignStatusSend(aIndex, lpMsg->type, GUILD_RELATION_RESULT_NO_SLOT, name);
		return;
	}

	SDHP_GUILD_STATUS_SET pMsg;

	pMsg.header.set(0x07, 0x0A, sizeof(pMsg));

	pMsg.result = 0;

	pMsg.type = lpMsg->type;

	pMsg.status = status;

	pMsg.index = aIndex;

	TextField::Copy(pMsg.GuildName, lpGuild->Name);

	TextField::Copy(pMsg.Name, name);

	gDataServerConnection.DataSend((BYTE*)&pMsg, pMsg.header.size);
}

void CGuildUnion::DGStatusSetRecv(SDHP_GUILD_STATUS_SET* lpMsg)
{
	char name[CHARACTER_NAME_BUFFER];

	char guild[GUILD_NAME_BUFFER];

	TextField::Copy(name, lpMsg->Name);

	TextField::Copy(guild, lpMsg->GuildName);

	name[sizeof(name) - 1] = 0;

	guild[sizeof(guild) - 1] = 0;

	if (gObjIsConnectedGP(lpMsg->index) != 0 && gObj[lpMsg->index].Guild != 0 && TextName::Equals(gObj[lpMsg->index].Guild->Name, guild))
	{
		this->GCAssignStatusSend(lpMsg->index, lpMsg->type, ((lpMsg->result == 1) ? GUILD_RELATION_RESULT_OK : GUILD_RELATION_RESULT_FAIL), name);
	}

	if (lpMsg->result == 1)
	{
		// El cargo nuevo ya llegó con la info del guild (07:09); falta el aviso.
		int message = ((lpMsg->status == GUILD_STATUS_SUB_MASTER) ? 257 : ((lpMsg->status == GUILD_STATUS_BATTLE_MASTER) ? 258 : 259));

		gGuild.NoticeSendToAll(gGuildManager.SearchGuild(guild), 1, message, name);
	}
}

// --------------------------------------------------------------------------
// Alianza y hostilidad
// --------------------------------------------------------------------------

void CGuildUnion::GCRelationResultSend(int aIndex, int relation, int request, int result, int target)
{
	PMSG_GUILD_RELATION_RESULT pMsg;

	pMsg.header.set(0xE6, sizeof(pMsg));

	pMsg.relation = relation;

	pMsg.request = request;

	pMsg.result = result;

	pMsg.index[0] = SET_NUMBERHB(target);

	pMsg.index[1] = SET_NUMBERLB(target);

	DataSend(aIndex, (BYTE*)&pMsg, pMsg.header.size);
}

void CGuildUnion::GDRelationSend(int aIndex, int target, int relation, int request, DWORD guildA, DWORD guildB)
{
	SDHP_GUILD_RELATION_SET pMsg;

	pMsg.header.set(0x07, 0x0B, sizeof(pMsg));

	pMsg.result = 0;

	pMsg.relation = relation;

	pMsg.request = request;

	pMsg.maxCount = ((gServerInfo.m_GuildAllianceMaxCount < 2) ? 2 : ((gServerInfo.m_GuildAllianceMaxCount > 255) ? 255 : gServerInfo.m_GuildAllianceMaxCount));

	pMsg.index = aIndex;

	pMsg.targetIndex = ((target < 0) ? 0xFFFF : target);

	pMsg.GuildA = guildA;

	pMsg.GuildB = guildB;

	gDataServerConnection.DataSend((BYTE*)&pMsg, pMsg.header.size);
}

void CGuildUnion::CGRelationRecv(PMSG_GUILD_RELATION* lpMsg, int aIndex)
{
	if (gObjIsConnectedGP(aIndex) == 0)
	{
		return;
	}

	LPOBJ lpObj = &gObj[aIndex];

	const int relation = lpMsg->relation, request = lpMsg->request;

	if ((relation != GUILD_RELATION_UNION && relation != GUILD_RELATION_RIVAL) || (request != 1 && request != 2))
	{
		return;
	}

	if (gServerInfo.m_GuildAllianceSwitch == 0)
	{
		this->GCRelationResultSend(aIndex, relation, request, GUILD_RELATION_RESULT_FAIL, aIndex);
		return;
	}

	if (lpObj->Guild == 0)
	{
		this->GCRelationResultSend(aIndex, relation, request, GUILD_RELATION_RESULT_NO_GUILD, aIndex);
		return;
	}

	if (lpObj->GuildStatus != GUILD_STATUS_MASTER)
	{
		this->GCRelationResultSend(aIndex, relation, request, GUILD_RELATION_RESULT_NO_AUTHORITY, aIndex);
		return;
	}

	GUILD_INFO* lpGuild = lpObj->Guild;

	if (relation == GUILD_RELATION_UNION && request == 2)
	{
		// Salir de la alianza no le pide nada a nadie.
		if (lpGuild->Union == 0)
		{
			this->GCRelationResultSend(aIndex, relation, request, GUILD_RELATION_RESULT_NO_UNION, aIndex);
			return;
		}

		if (lpGuild->Union == lpGuild->Number)
		{
			this->GCRelationResultSend(aIndex, relation, request, GUILD_RELATION_RESULT_NOT_UNION_MASTER, aIndex);
			return;
		}

		this->GDRelationSend(aIndex, -1, relation, request, lpGuild->Number, lpGuild->Union);
		return;
	}

	const int target = MAKE_NUMBERW(lpMsg->index[0], lpMsg->index[1]);

	if (target == aIndex || gObjIsConnectedGP(target) == 0 || gObj[target].Type != OBJECT_USER || gObj[target].Guild == 0 || gObj[target].Guild == lpGuild)
	{
		this->GCRelationResultSend(aIndex, relation, request, GUILD_RELATION_RESULT_FAIL, aIndex);
		return;
	}

	LPOBJ lpTarget = &gObj[target];

	GUILD_INFO* lpOther = lpTarget->Guild;

	if (lpTarget->GuildStatus != GUILD_STATUS_MASTER)
	{
		this->GCRelationResultSend(aIndex, relation, request, GUILD_RELATION_RESULT_NO_AUTHORITY, target);
		return;
	}

	int result = GUILD_RELATION_RESULT_OK;

	if (relation == GUILD_RELATION_UNION)
	{
		// El que pide entra; el otro es (o pasa a ser) la cabeza.
		if (lpGuild->Union != 0)
		{
			result = GUILD_RELATION_RESULT_UNION_EXISTS;
		}
		else if (lpGuild->Rival != 0)
		{
			result = ((lpGuild->Rival == UnionKey(lpOther)) ? GUILD_RELATION_RESULT_IS_RIVAL : GUILD_RELATION_RESULT_RIVAL_EXISTS);
		}
		else if (lpOther->Union != 0 && lpOther->Union != lpOther->Number)
		{
			result = GUILD_RELATION_RESULT_NOT_UNION_MASTER;
		}
		else if (this->MemberCount(lpOther) < gServerInfo.m_GuildAllianceMinUser)
		{
			result = GUILD_RELATION_RESULT_MIN_MEMBERS;
		}
	}
	else
	{
		// La hostilidad la maneja la cabeza de cada alianza.
		if ((lpGuild->Union != 0 && lpGuild->Union != lpGuild->Number) || (lpOther->Union != 0 && lpOther->Union != lpOther->Number))
		{
			result = GUILD_RELATION_RESULT_NOT_UNION_MASTER;
		}
		else if (request == 1 && (lpGuild->Rival != 0 || lpOther->Rival != 0))
		{
			result = ((lpGuild->Rival == lpOther->Number) ? GUILD_RELATION_RESULT_IS_RIVAL : GUILD_RELATION_RESULT_RIVAL_EXISTS);
		}
		else if (request == 2 && lpGuild->Rival == 0)
		{
			result = GUILD_RELATION_RESULT_NO_RIVAL;
		}
		else if (request == 2 && lpGuild->Rival != lpOther->Number)
		{
			result = GUILD_RELATION_RESULT_NOT_RIVAL;
		}
	}

	if (result != GUILD_RELATION_RESULT_OK)
	{
		this->GCRelationResultSend(aIndex, relation, request, result, target);
		return;
	}

	std::map<int, PENDING>::iterator it = this->m_Pending.find(target);

	if (it != this->m_Pending.end() && it->second.requester != aIndex && (GetTickCount() - it->second.tick) < kRequestTimeout)
	{
		this->GCRelationResultSend(aIndex, relation, request, GUILD_RELATION_RESULT_BUSY, target);
		return;
	}

	PENDING pending;

	pending.requester = aIndex;

	strcpy_s(pending.name, lpObj->Name);

	pending.relation = relation;

	pending.request = request;

	pending.tick = GetTickCount();

	this->m_Pending[target] = pending;

	PMSG_GUILD_RELATION pMsg;

	pMsg.header.set(0xE5, sizeof(pMsg));

	pMsg.relation = relation;

	pMsg.request = request;

	pMsg.index[0] = SET_NUMBERHB(aIndex);

	pMsg.index[1] = SET_NUMBERLB(aIndex);

	DataSend(target, (BYTE*)&pMsg, pMsg.header.size);
}

void CGuildUnion::CGRelationResultRecv(PMSG_GUILD_RELATION_RESULT* lpMsg, int aIndex)
{
	if (gObjIsConnectedGP(aIndex) == 0)
	{
		return;
	}

	std::map<int, PENDING>::iterator it = this->m_Pending.find(aIndex);

	if (it == this->m_Pending.end())
	{
		return;
	}

	const PENDING pending = it->second;

	this->m_Pending.erase(it);

	// El que pidió tiene que seguir siendo el mismo personaje.
	if (gObjIsConnectedGP(pending.requester) == 0 || gObjIsNameValid(pending.requester, (char*)pending.name) == 0)
	{
		return;
	}

	if ((GetTickCount() - pending.tick) >= kRequestTimeout)
	{
		this->GCRelationResultSend(pending.requester, pending.relation, pending.request, GUILD_RELATION_RESULT_REFUSED, aIndex);
		this->GCRelationResultSend(aIndex, pending.relation, pending.request, GUILD_RELATION_RESULT_FAIL, pending.requester);
		return;
	}

	if (lpMsg->result == 0)
	{
		this->GCRelationResultSend(pending.requester, pending.relation, pending.request, GUILD_RELATION_RESULT_REFUSED, aIndex);
		return;
	}

	LPOBJ lpObj = &gObj[pending.requester];

	LPOBJ lpTarget = &gObj[aIndex];

	if (lpObj->Guild == 0 || lpTarget->Guild == 0 || lpObj->Guild == lpTarget->Guild || lpObj->GuildStatus != GUILD_STATUS_MASTER || lpTarget->GuildStatus != GUILD_STATUS_MASTER)
	{
		this->GCRelationResultSend(pending.requester, pending.relation, pending.request, GUILD_RELATION_RESULT_NO_AUTHORITY, aIndex);
		return;
	}

	this->GDRelationSend(pending.requester, aIndex, pending.relation, pending.request, lpObj->Guild->Number, lpTarget->Guild->Number);
}

void CGuildUnion::DGRelationSetRecv(SDHP_GUILD_RELATION_SET* lpMsg)
{
	const int result = ((lpMsg->result == 0) ? GUILD_RELATION_RESULT_FAIL : lpMsg->result);

	if (lpMsg->request == 3)
	{
		// Expulsión de la alianza: el cliente la recibe como "salida".
		if (gObjIsConnectedGP(lpMsg->index) != 0)
		{
			PMSG_GUILD_UNION_KICK_SEND pMsg;

			pMsg.header.set(0xEB, 0x01, sizeof(pMsg));

			pMsg.result = result;

			pMsg.request = 2;

			pMsg.relation = GUILD_RELATION_UNION;

			DataSend(lpMsg->index, (BYTE*)&pMsg, pMsg.header.size);
		}

		return;
	}

	const int target = ((lpMsg->targetIndex == 0xFFFF) ? lpMsg->index : lpMsg->targetIndex);

	if (gObjIsConnectedGP(lpMsg->index) != 0)
	{
		this->GCRelationResultSend(lpMsg->index, lpMsg->relation, lpMsg->request, result, target);
	}

	if (result == GUILD_RELATION_RESULT_OK && lpMsg->targetIndex != 0xFFFF && gObjIsConnectedGP(lpMsg->targetIndex) != 0)
	{
		this->GCRelationResultSend(lpMsg->targetIndex, lpMsg->relation, lpMsg->request, result, lpMsg->index);
	}
}

void CGuildUnion::CGUnionListRecv(int aIndex)
{
	if (gObjIsConnectedGP(aIndex) == 0)
	{
		return;
	}

	LPOBJ lpObj = &gObj[aIndex];

	if (lpObj->Guild == 0 || lpObj->Guild->Union == 0)
	{
		PMSG_GUILD_UNION_LIST_SEND pMsg;

		pMsg.header.set(0xE9, sizeof(pMsg));

		pMsg.count = 0;

		pMsg.result = 0;

		pMsg.maxCount = gServerInfo.m_GuildAllianceMaxCount;

		pMsg.minUser = gServerInfo.m_GuildAllianceMinUser;

		DataSend(aIndex, (BYTE*)&pMsg, sizeof(pMsg));

		return;
	}

	SDHP_GUILD_UNION_LIST pMsg;

	pMsg.header.set(0x07, 0x0C, sizeof(pMsg));

	pMsg.index = aIndex;

	pMsg.count = 0;

	pMsg.Guild = lpObj->Guild->Number;

	gDataServerConnection.DataSend((BYTE*)&pMsg, sizeof(pMsg));
}

void CGuildUnion::DGUnionListRecv(SDHP_GUILD_UNION_LIST* lpMsg)
{
	if (gObjIsConnectedGP(lpMsg->index) == 0 || gObj[lpMsg->index].Guild == 0 || gObj[lpMsg->index].Guild->Number != (int)lpMsg->Guild)
	{
		return;
	}

	BYTE send[8192];

	PMSG_GUILD_UNION_LIST_SEND pMsg;

	int size = sizeof(pMsg);

	pMsg.count = 0;

	pMsg.result = 1;

	pMsg.maxCount = gServerInfo.m_GuildAllianceMaxCount;

	pMsg.minUser = gServerInfo.m_GuildAllianceMinUser;

	for (int n = 0; n < lpMsg->count; n++)
	{
		SDHP_GUILD_UNION_LIST_INFO* lpInfo = (SDHP_GUILD_UNION_LIST_INFO*)(((BYTE*)lpMsg) + sizeof(SDHP_GUILD_UNION_LIST) + (sizeof(SDHP_GUILD_UNION_LIST_INFO) * n));

		if (size + sizeof(PMSG_GUILD_UNION_LIST) > sizeof(send))
		{
			break;
		}

		PMSG_GUILD_UNION_LIST info;

		info.members = lpInfo->members;

		memcpy(info.Mark, lpInfo->Mark, sizeof(info.Mark));

		TextField::Copy(info.name, lpInfo->Name);

		memcpy(&send[size], &info, sizeof(info));

		size += sizeof(info);

		pMsg.count++;
	}

	pMsg.header.set(0xE9, size);

	memcpy(send, &pMsg, sizeof(pMsg));

	DataSend(lpMsg->index, send, size);
}

void CGuildUnion::CGUnionKickRecv(PMSG_GUILD_UNION_KICK_RECV* lpMsg, int aIndex)
{
	if (gObjIsConnectedGP(aIndex) == 0)
	{
		return;
	}

	LPOBJ lpObj = &gObj[aIndex];

	if (lpObj->Guild == 0)
	{
		return;
	}

	GUILD_INFO* lpGuild = lpObj->Guild;

	char name[GUILD_NAME_BUFFER] = { 0 };

	TextField::Copy(name, lpMsg->name);

	int result = GUILD_RELATION_RESULT_OK;

	if (lpGuild->Union == 0)
	{
		result = GUILD_RELATION_RESULT_NO_UNION;
	}
	else if (lpObj->GuildStatus != GUILD_STATUS_MASTER || lpGuild->Union != lpGuild->Number || TextName::Equals(name, lpGuild->Name))
	{
		result = GUILD_RELATION_RESULT_NO_AUTHORITY;
	}

	if (result != GUILD_RELATION_RESULT_OK)
	{
		this->GCRelationResultSend(aIndex, GUILD_RELATION_UNION, 2, result, aIndex);
		return;
	}

	// El guild expulsado puede no estar cargado acá: el número lo resuelve el
	// DataServer por el nombre.
	SDHP_GUILD_UNION_KICK pMsg;

	pMsg.header.set(0x07, 0x0D, sizeof(pMsg));

	pMsg.index = aIndex;

	pMsg.maxCount = 0;

	pMsg.Guild = lpGuild->Number;

	TextField::Copy(pMsg.Name, name);

	gDataServerConnection.DataSend((BYTE*)&pMsg, sizeof(pMsg));
}

void CGuildUnion::UnionChatSend(LPOBJ lpObj, BYTE* lpMsg, int size)
{
	// Chat de alianza ("@@"): a los conectados de todos sus guilds, en este
	// GameServer.
	if (lpObj->Guild == 0 || lpObj->Guild->Union == 0)
	{
		return;
	}

	for (int aIndex = OBJECT_START_USER; aIndex < MAX_OBJECT; aIndex++)
	{
		if (gObjIsConnectedGP(aIndex) != 0 && this->SameUnion(lpObj->Guild, gObj[aIndex].Guild) != false)
		{
			DataSend(aIndex, lpMsg, size);
		}
	}
}

#endif
