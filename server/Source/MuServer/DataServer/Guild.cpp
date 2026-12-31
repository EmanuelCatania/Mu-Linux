#include "stdafx.h"
#include "Guild.h"
#include "GuildManager.h"
#include "ServerManager.h"
#include "SocketManager.h"
#include "Util.h"

CGuild gGuild;

CGuild::CGuild()
{

}

CGuild::~CGuild()
{

}

void CGuild::GDGuildCreateRecv(SDHP_GUILD_CREATE_RECV* lpMsg, int aIndex)
{
	SDHP_GUILD_CREATE_SEND pMsg;

	pMsg.header.set(0x07, 0x00, sizeof(pMsg));

	pMsg.result = 0;

	pMsg.flag = 1;

	pMsg.index = lpMsg->index;

	pMsg.GuildNumber = 0;

	TextField::Copy(pMsg.GuildName, lpMsg->GuildName);

	TextField::Copy(pMsg.Name, lpMsg->Name);

	memcpy(pMsg.Mark, lpMsg->Mark, sizeof(pMsg.Mark));

	if ((pMsg.result = gGuildManager.AddGuild(aIndex, lpMsg->GuildName, lpMsg->Name, lpMsg->Mark)) != 1)
	{
		gSocketManager.DataSend(aIndex, (BYTE*)&pMsg, sizeof(pMsg));

		return;
	}

	GUILD_INFO* lpGuildInfo = gGuildManager.GetGuildInfo(lpMsg->GuildName);

	GUILD_MEMBER_INFO* lpGuildMemberInfo = gGuildManager.GetGuildMemberInfo(lpMsg->Name);

	if (lpGuildInfo != 0 && lpGuildMemberInfo != 0)
	{
		pMsg.GuildNumber = lpGuildInfo->dwNumber;

		for (int n = 0; n < MAX_SERVER; n++)
		{
			if (gServerManager[n].CheckState() != false)
			{
				pMsg.flag = ((n == aIndex) ? 1 : 0);

				gSocketManager.DataSend(n, (BYTE*)&pMsg, sizeof(pMsg));
			}
		}

		gGuildManager.ConnectMember(lpMsg->Name, GetServerCodeByName(lpMsg->Name));

		this->DGGuildInfoSend(lpGuildInfo->dwNumber);

		this->DGGuildMemberInfoSend(lpMsg->GuildName, lpMsg->Name, lpGuildMemberInfo->btStatus, lpGuildMemberInfo->btServer);
	}
}

void CGuild::DGGuildMemberInfoSend(char* GuildName, char* Name, BYTE status, WORD server)
{
	SDHP_GUILD_MEMBER_INFO_SEND pMsg;

	pMsg.header.set(0x07, 0x05, sizeof(pMsg));

	TextField::CopyString(pMsg.GuildName, GuildName);

	TextField::CopyString(pMsg.Name, Name);

	pMsg.status = status;

	pMsg.server = server;

	for (int n = 0; n < MAX_SERVER; n++)
	{
		if (gServerManager[n].CheckState() != false)
		{
			gSocketManager.DataSend(n, (BYTE*)&pMsg, sizeof(pMsg));
		}
	}
}

void CGuild::DGGuildInfoSend(DWORD GuildNumber)
{
	GUILD_INFO* lpGuildInfo = gGuildManager.GetGuildInfo(GuildNumber);

	if (lpGuildInfo == 0)
	{
		return;
	}

	// 40 miembros de 44 bytes más la cabecera pasan de 2048; detrás van los
	// nombres de la alianza (0.99).
	BYTE send[8192];

	SDHP_GUILD_INFO_SEND pMsg;

	pMsg.header.set(0x07, 0x09, 0);

	int size = sizeof(pMsg);

	pMsg.GuildNumber = lpGuildInfo->dwNumber;

	TextField::Copy(pMsg.GuildName, lpGuildInfo->szName);

	TextField::Copy(pMsg.GuildMaster, lpGuildInfo->szMaster);

	memcpy(pMsg.Mark, lpGuildInfo->arMark, sizeof(pMsg.Mark));

	TextField::Copy(pMsg.Notice, lpGuildInfo->szNotice);

	pMsg.score = lpGuildInfo->dwScore;

#if MU_VERSION >= MU_VERSION_099

	pMsg.Union = lpGuildInfo->dwUnion;

	pMsg.Rival = gGuildManager.EffectiveRival(lpGuildInfo);

	memset(pMsg.UnionName, 0, sizeof(pMsg.UnionName));

	memset(pMsg.RivalName, 0, sizeof(pMsg.RivalName));

	GUILD_INFO* lpUnionHead = ((pMsg.Union != 0) ? gGuildManager.GetGuildInfo(pMsg.Union) : 0);

	GUILD_INFO* lpRival = ((pMsg.Rival != 0) ? gGuildManager.GetGuildInfo(pMsg.Rival) : 0);

	if (lpUnionHead != 0)
	{
		TextField::Copy(pMsg.UnionName, lpUnionHead->szName);
	}

	if (lpRival != 0)
	{
		TextField::Copy(pMsg.RivalName, lpRival->szName);
	}

#endif

	pMsg.count = 0;

	SDHP_GUILD_MEMBER_INFO info;

	for (int n = 0; n < MAX_GUILD_MEMBER; n++)
	{
		GUILD_MEMBER_INFO* lpGuildMemberInfo = &lpGuildInfo->arGuildMember[n];

		if (lpGuildMemberInfo->IsEmpty() == false)
		{
			TextField::Copy(info.Name, lpGuildMemberInfo->szGuildMember);

			info.status = lpGuildMemberInfo->btStatus;

			info.server = lpGuildMemberInfo->btServer;

			memcpy(&send[size], &info, sizeof(info));

			size += sizeof(info);

			pMsg.count++;
		}
	}

#if MU_VERSION >= MU_VERSION_099

	pMsg.unionCount = 0;

	// La cabeza va primera.
	for (int pass = 0; pass < 2 && pMsg.Union != 0; pass++)
	{
		std::vector<GUILD_INFO*>& list = gGuildManager.GetList();

		for (std::vector<GUILD_INFO*>::iterator it = list.begin(); it != list.end(); it++)
		{
			if ((*it)->dwNumber == 0 || (*it)->dwUnion != pMsg.Union || ((*it)->dwNumber == pMsg.Union) != (pass == 0))
			{
				continue;
			}

			char name[GUILD_NAME_BUFFER];

			if (size + sizeof(name) > sizeof(send) || pMsg.unionCount == 255)
			{
				break;
			}

			TextField::Copy(name, (*it)->szName);

			memcpy(&send[size], name, sizeof(name));

			size += sizeof(name);

			pMsg.unionCount++;
		}
	}

#endif

	pMsg.header.size[0] = SET_NUMBERHB(size);

	pMsg.header.size[1] = SET_NUMBERLB(size);

	memcpy(send, &pMsg, sizeof(pMsg));

	for (int n = 0; n < MAX_SERVER; n++)
	{
		if (gServerManager[n].CheckState() != false)
		{
			gSocketManager.DataSend(n, send, size);
		}
	}
}

void CGuild::GDGuildDeleteRecv(SDHP_GUILD_DELETE_RECV* lpMsg, int aIndex)
{
	SDHP_GUILD_DELETE_SEND pMsg;

	pMsg.header.set(0x07, 0x01, sizeof(pMsg));

	pMsg.result = 0;

	pMsg.flag = 1;

	pMsg.index = lpMsg->index;

	TextField::Copy(pMsg.GuildName, lpMsg->GuildName);

	TextField::Copy(pMsg.Name, lpMsg->Name);

#if MU_VERSION >= MU_VERSION_099

	this->DGGuildRelationClear(lpMsg->GuildName);

#endif

	if ((pMsg.result = gGuildManager.DelGuild(aIndex, lpMsg->GuildName)) != 1)
	{
		gSocketManager.DataSend(aIndex, (BYTE*)&pMsg, sizeof(pMsg));

		return;
	}

	for (int n = 0; n < MAX_SERVER; n++)
	{
		if (gServerManager[n].CheckState() != false)
		{
			pMsg.flag = ((n == aIndex) ? 1 : 0);

			gSocketManager.DataSend(n, (BYTE*)&pMsg, sizeof(pMsg));
		}
	}
}

void CGuild::GDGuildMemberDisconnectRecv(SDHP_GUILD_MEMBER_DISCONNECT_RECV* lpMsg)
{
	SDHP_GUILD_MEMBER_DISCONNECT_SEND pMsg;

	pMsg.header.set(0x07, 0x02, sizeof(pMsg));

	TextField::Copy(pMsg.GuildName, lpMsg->GuildName);

	TextField::Copy(pMsg.Name, lpMsg->Name);

	gGuildManager.DisconnectMember(lpMsg->Name);

	for (int n = 0; n < MAX_SERVER; n++)
	{
		if (gServerManager[n].CheckState() != false)
		{
			gSocketManager.DataSend(n, (BYTE*)&pMsg, sizeof(pMsg));
		}
	}
}

void CGuild::GDGuildMemberJoinRecv(SDHP_GUILD_MEMBER_JOIN_RECV* lpMsg, int aIndex)
{
	SDHP_GUILD_MEMBER_JOIN_SEND pMsg;

	pMsg.header.set(0x07, 0x03, sizeof(pMsg));

	pMsg.result = 0;

	pMsg.flag = 1;

	pMsg.index = lpMsg->index;

	TextField::Copy(pMsg.GuildName, lpMsg->GuildName);

	TextField::Copy(pMsg.Name, lpMsg->Name);

	pMsg.server = GetServerCodeByName(lpMsg->Name);

	if ((pMsg.result = gGuildManager.AddGuildMember(aIndex, lpMsg->GuildName, lpMsg->Name, 0, pMsg.server)) != 1)
	{
		gSocketManager.DataSend(aIndex, (BYTE*)&pMsg, sizeof(pMsg));

		return;
	}

	for (int n = 0; n < MAX_SERVER; n++)
	{
		if (gServerManager[n].CheckState() != false)
		{
			pMsg.flag = ((n == aIndex) ? 1 : 0);

			gSocketManager.DataSend(n, (BYTE*)&pMsg, sizeof(pMsg));
		}
	}
}

void CGuild::GDGuildMemberDeleteRecv(SDHP_GUILD_MEMBER_DELETE_RECV* lpMsg, int aIndex)
{
	SDHP_GUILD_MEMBER_DELETE_SEND pMsg;

	pMsg.header.set(0x07, 0x04, sizeof(pMsg));

	pMsg.result = 0;

	pMsg.flag = 1;

	pMsg.index = lpMsg->index;

	TextField::Copy(pMsg.GuildName, lpMsg->GuildName);

	TextField::Copy(pMsg.Name, lpMsg->Name);

	// El nombre lo eligió el cliente: sólo se expulsa a un miembro del guild que
	// pide la expulsión. DelGuildMember busca en todos los guilds, así que sin esto
	// un master podía sacar a cualquiera de cualquier guild. 3 = no es miembro.
	GUILD_INFO* lpMemberGuild = gGuildManager.GetMemberGuildInfo(lpMsg->Name);

	if (lpMemberGuild == 0 || TextName::Equals(lpMemberGuild->szName, lpMsg->GuildName) == false)
	{
		pMsg.result = 3;

		gSocketManager.DataSend(aIndex, (BYTE*)&pMsg, sizeof(pMsg));

		return;
	}

	if ((pMsg.result = gGuildManager.DelGuildMember(aIndex, lpMsg->Name)) != 1)
	{
		gSocketManager.DataSend(aIndex, (BYTE*)&pMsg, sizeof(pMsg));

		return;
	}

	for (int n = 0; n < MAX_SERVER; n++)
	{
		if (gServerManager[n].CheckState() != false)
		{
			pMsg.flag = ((n == aIndex) ? 1 : 0);

			gSocketManager.DataSend(n, (BYTE*)&pMsg, sizeof(pMsg));
		}
	}
}

void CGuild::GDGuildMemberGetInfoRecv(SDHP_GUILD_MEMBER_GET_INFO_RECV* lpMsg, int aIndex)
{
	GUILD_INFO* lpGuildInfo = gGuildManager.GetMemberGuildInfo(lpMsg->Name);

	GUILD_MEMBER_INFO* lpGuildMemberInfo = gGuildManager.GetGuildMemberInfo(lpMsg->Name);

	if (lpGuildInfo == 0 || lpGuildMemberInfo == 0)
	{
		return;
	}

	gGuildManager.ConnectMember(lpMsg->Name, GetServerCodeByName(lpMsg->Name));

	this->DGGuildInfoSend(lpGuildInfo->dwNumber);

	this->DGGuildMemberInfoSend(lpGuildInfo->szName, lpMsg->Name, lpGuildMemberInfo->btStatus, lpGuildMemberInfo->btServer);
}

void CGuild::GDGuildScoreUpdateRecv(SDHP_GUILD_SCORE_UPDATE_RECV* lpMsg)
{
	if (gGuildManager.SetGuildScore(lpMsg->GuildName, lpMsg->score) != 0)
	{
		SDHP_GUILD_SCORE_UPDATE_SEND pMsg;

		pMsg.header.set(0x07, 0x06, sizeof(pMsg));

		TextField::Copy(pMsg.GuildName, lpMsg->GuildName);

		pMsg.score = lpMsg->score;

		for (int n = 0; n < MAX_SERVER; n++)
		{
			if (gServerManager[n].CheckState() != false)
			{
				gSocketManager.DataSend(n, (BYTE*)&pMsg, sizeof(pMsg));
			}
		}
	}
}

void CGuild::GDGuildGlobalChatRecv(SDHP_GUILD_GLOBAL_CHAT_RECV* lpMsg)
{
	SDHP_GUILD_GLOBAL_CHAT_SEND pMsg;

	pMsg.header.set(0x07, 0x07, sizeof(pMsg));

	TextField::Copy(pMsg.GuildName, lpMsg->GuildName);

	TextField::Copy(pMsg.Name, lpMsg->Name);

	memcpy(pMsg.message, lpMsg->message, sizeof(pMsg.message));

	for (int n = 0; n < MAX_SERVER; n++)
	{
		if (gServerManager[n].CheckState() != false)
		{
			gSocketManager.DataSend(n, (BYTE*)&pMsg, sizeof(pMsg));
		}
	}
}

void CGuild::GDGuildGlobalNoticeRecv(SDHP_GUILD_GLOBAL_NOTICE_RECV* lpMsg)
{
	if (gGuildManager.SetGuildNotice(lpMsg->GuildName, lpMsg->message) != 0)
	{
		SDHP_GUILD_GLOBAL_NOTICE_SEND pMsg;

		pMsg.header.set(0x07, 0x08, sizeof(pMsg));

		TextField::Copy(pMsg.GuildName, lpMsg->GuildName);

		memcpy(pMsg.message, lpMsg->message, sizeof(pMsg.message));

		for (int n = 0; n < MAX_SERVER; n++)
		{
			if (gServerManager[n].CheckState() != false)
			{
				gSocketManager.DataSend(n, (BYTE*)&pMsg, sizeof(pMsg));
			}
		}
	}
}


#if MU_VERSION >= MU_VERSION_099

void CGuild::GDGuildStatusSetRecv(SDHP_GUILD_STATUS_SET* lpMsg, int aIndex)
{
	SDHP_GUILD_STATUS_SET pMsg = *lpMsg;

	pMsg.header.set(0x07, 0x0A, sizeof(pMsg));

	pMsg.GuildName[sizeof(pMsg.GuildName) - 1] = 0;

	pMsg.Name[sizeof(pMsg.Name) - 1] = 0;

	pMsg.result = gGuildManager.SetMemberStatus(pMsg.GuildName, pMsg.Name, pMsg.status);

	if (pMsg.result == 1)
	{
		GUILD_INFO* lpGuildInfo = gGuildManager.GetGuildInfo(pMsg.GuildName);

		if (lpGuildInfo != 0)
		{
			this->DGGuildInfoSend(lpGuildInfo->dwNumber);
		}
	}

	gSocketManager.DataSend(aIndex, (BYTE*)&pMsg, sizeof(pMsg));
}

void CGuild::GDGuildRelationSetRecv(SDHP_GUILD_RELATION_SET* lpMsg, int aIndex)
{
	SDHP_GUILD_RELATION_SET pMsg = *lpMsg;

	pMsg.header.set(0x07, 0x0B, sizeof(pMsg));

	std::vector<DWORD> affected;

	pMsg.result = gGuildManager.SetRelation(pMsg.relation, pMsg.request, pMsg.GuildA, pMsg.GuildB, pMsg.maxCount, &affected);

	// Primero el estado nuevo de cada guild tocado y después el resultado: el
	// GameServer avisa a los maestros con la relación ya aplicada.
	for (size_t n = 0; n < affected.size(); n++)
	{
		this->DGGuildInfoSend(affected[n]);
	}

	gSocketManager.DataSend(aIndex, (BYTE*)&pMsg, sizeof(pMsg));
}

void CGuild::GDGuildUnionListRecv(SDHP_GUILD_UNION_LIST* lpMsg, int aIndex)
{
	BYTE send[8192];

	SDHP_GUILD_UNION_LIST pMsg;

	pMsg.header.set(0x07, 0x0C, 0);

	int size = sizeof(pMsg);

	pMsg.index = lpMsg->index;

	pMsg.Guild = lpMsg->Guild;

	pMsg.count = 0;

	GUILD_INFO* lpGuildInfo = ((lpMsg->Guild != 0) ? gGuildManager.GetGuildInfo(lpMsg->Guild) : 0);

	if (lpGuildInfo != 0 && lpGuildInfo->dwUnion != 0)
	{
		// La cabeza va primera.
		for (int pass = 0; pass < 2; pass++)
		{
			std::vector<GUILD_INFO*>& list = gGuildManager.GetList();

			for (std::vector<GUILD_INFO*>::iterator it = list.begin(); it != list.end(); it++)
			{
				if ((*it)->dwNumber == 0 || (*it)->dwUnion != lpGuildInfo->dwUnion)
				{
					continue;
				}

				if (((*it)->dwNumber == lpGuildInfo->dwUnion) != (pass == 0))
				{
					continue;
				}

				if (size + sizeof(SDHP_GUILD_UNION_LIST_INFO) > sizeof(send))
				{
					break;
				}

				SDHP_GUILD_UNION_LIST_INFO info;

				info.members = (*it)->GetMemberCount();

				memcpy(info.Mark, (*it)->arMark, sizeof(info.Mark));

				TextField::Copy(info.Name, (*it)->szName);

				memcpy(&send[size], &info, sizeof(info));

				size += sizeof(info);

				pMsg.count++;
			}
		}
	}

	pMsg.header.size[0] = SET_NUMBERHB(size);

	pMsg.header.size[1] = SET_NUMBERLB(size);

	memcpy(send, &pMsg, sizeof(pMsg));

	gSocketManager.DataSend(aIndex, send, size);
}

void CGuild::GDGuildUnionKickRecv(SDHP_GUILD_UNION_KICK* lpMsg, int aIndex)
{
	// Expulsar de la alianza: el expulsado llega por nombre (puede no estar
	// cargado en el GameServer) y se resuelve como una relación con request 3.
	lpMsg->Name[sizeof(lpMsg->Name) - 1] = 0;

	GUILD_INFO* lpGuildInfo = gGuildManager.GetGuildInfo(lpMsg->Name);

	SDHP_GUILD_RELATION_SET pMsg;

	pMsg.header.set(0x07, 0x0B, sizeof(pMsg));

	pMsg.result = 0x19;

	pMsg.relation = 1;

	pMsg.request = 3;

	pMsg.maxCount = lpMsg->maxCount;

	pMsg.index = lpMsg->index;

	pMsg.targetIndex = 0xFFFF;

	pMsg.GuildA = lpMsg->Guild;

	pMsg.GuildB = ((lpGuildInfo != 0) ? lpGuildInfo->dwNumber : 0);

	if (pMsg.GuildB != 0)
	{
		this->GDGuildRelationSetRecv(&pMsg, aIndex);

		return;
	}

	gSocketManager.DataSend(aIndex, (BYTE*)&pMsg, sizeof(pMsg));
}

void CGuild::DGGuildRelationClear(char* GuildName)
{
	// Antes de borrar un guild: suelta al hostil y a la alianza, y avisa a los
	// GameServers el estado nuevo de los otros guilds.
	GUILD_INFO* lpGuildInfo = gGuildManager.GetGuildInfo(GuildName);

	if (lpGuildInfo == 0 || (lpGuildInfo->dwUnion == 0 && lpGuildInfo->dwRival == 0))
	{
		return;
	}

	std::vector<DWORD> affected;

	gGuildManager.ClearRelations(lpGuildInfo, &affected);

	gGuildManager.SaveRelations(lpGuildInfo);

	for (size_t n = 0; n < affected.size(); n++)
	{
		this->DGGuildInfoSend(affected[n]);
	}
}

#endif
