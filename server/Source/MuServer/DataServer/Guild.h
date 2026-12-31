#pragma once

#include "ProtocolDefines.h"

//**********************************************//
//********** GameServer -> DataServer **********//
//**********************************************//

struct SDHP_GUILD_CREATE_RECV
{
	PSBMSG_HEAD header; // C1:07:00
	WORD index;
	char GuildName[GUILD_NAME_BUFFER];
	char Name[CHARACTER_NAME_BUFFER];
	BYTE Mark[32];
};

struct SDHP_GUILD_DELETE_RECV
{
	PSBMSG_HEAD header; // C1:07:01
	WORD index;
	char GuildName[GUILD_NAME_BUFFER];
	char Name[CHARACTER_NAME_BUFFER];
};

struct SDHP_GUILD_MEMBER_DISCONNECT_RECV
{
	PSBMSG_HEAD header; // C1:07:02
	char GuildName[GUILD_NAME_BUFFER];
	char Name[CHARACTER_NAME_BUFFER];
};

struct SDHP_GUILD_MEMBER_JOIN_RECV
{
	PSBMSG_HEAD header; // C1:07:03
	WORD index;
	char GuildName[GUILD_NAME_BUFFER];
	char Name[CHARACTER_NAME_BUFFER];
};

struct SDHP_GUILD_MEMBER_DELETE_RECV
{
	PSBMSG_HEAD header; // C1:07:04
	WORD index;
	char GuildName[GUILD_NAME_BUFFER];
	char Name[CHARACTER_NAME_BUFFER];
};

struct SDHP_GUILD_MEMBER_GET_INFO_RECV
{
	PSBMSG_HEAD header; // C1:07:05
	char Name[CHARACTER_NAME_BUFFER];
};

struct SDHP_GUILD_SCORE_UPDATE_RECV
{
	PSBMSG_HEAD header; // C1:07:06
	char GuildName[GUILD_NAME_BUFFER];
	DWORD score;
};

struct SDHP_GUILD_GLOBAL_CHAT_RECV
{
	PSWMSG_HEAD header; // C2:07:07
	char GuildName[GUILD_NAME_BUFFER];
	char Name[CHARACTER_NAME_BUFFER];
	char message[CHAT_MESSAGE_SIZE];
};

struct SDHP_GUILD_GLOBAL_NOTICE_RECV
{
	PSBMSG_HEAD header; // C1:07:08
	char GuildName[GUILD_NAME_BUFFER];
	char message[CHAT_MESSAGE_SIZE];
};

//**********************************************//
//********** DataServer -> GameServer **********//
//**********************************************//

struct SDHP_GUILD_CREATE_SEND
{
	PSBMSG_HEAD header; // C1:07:00
	BYTE result;
	BYTE flag;
	WORD index;
	DWORD GuildNumber;
	char GuildName[GUILD_NAME_BUFFER];
	char Name[CHARACTER_NAME_BUFFER];
	BYTE Mark[32];
};

struct SDHP_GUILD_DELETE_SEND
{
	PSBMSG_HEAD header; // C1:07:01
	BYTE result;
	BYTE flag;
	WORD index;
	char GuildName[GUILD_NAME_BUFFER];
	char Name[CHARACTER_NAME_BUFFER];
};

struct SDHP_GUILD_MEMBER_DISCONNECT_SEND
{
	PSBMSG_HEAD header; // C1:07:02
	char GuildName[GUILD_NAME_BUFFER];
	char Name[CHARACTER_NAME_BUFFER];
};

struct SDHP_GUILD_MEMBER_JOIN_SEND
{
	PSBMSG_HEAD header; // C1:07:03
	BYTE result;
	BYTE flag;
	WORD index;
	char GuildName[GUILD_NAME_BUFFER];
	char Name[CHARACTER_NAME_BUFFER];
	WORD server;
};

struct SDHP_GUILD_MEMBER_DELETE_SEND
{
	PSBMSG_HEAD header; // C1:07:04
	BYTE result;
	BYTE flag;
	WORD index;
	char GuildName[GUILD_NAME_BUFFER];
	char Name[CHARACTER_NAME_BUFFER];
};

struct SDHP_GUILD_MEMBER_INFO_SEND
{
	PSBMSG_HEAD header; // C1:07:05
	char GuildName[GUILD_NAME_BUFFER];
	char Name[CHARACTER_NAME_BUFFER];
	BYTE status;
	WORD server;
};

struct SDHP_GUILD_SCORE_UPDATE_SEND
{
	PSBMSG_HEAD header; // C1:07:06
	char GuildName[GUILD_NAME_BUFFER];
	DWORD score;
};

struct SDHP_GUILD_GLOBAL_CHAT_SEND
{
	PSWMSG_HEAD header; // C2:07:07
	char GuildName[GUILD_NAME_BUFFER];
	char Name[CHARACTER_NAME_BUFFER];
	char message[CHAT_MESSAGE_SIZE];
};

struct SDHP_GUILD_GLOBAL_NOTICE_SEND
{
	PSBMSG_HEAD header; // C1:07:08
	char GuildName[GUILD_NAME_BUFFER];
	char message[CHAT_MESSAGE_SIZE];
};

struct SDHP_GUILD_INFO_SEND
{
	PSWMSG_HEAD header; // C2:07:09
	DWORD GuildNumber;
	char GuildName[GUILD_NAME_BUFFER];
	char GuildMaster[CHARACTER_NAME_BUFFER];
	BYTE Mark[32];
	char Notice[CHAT_MESSAGE_SIZE];
	DWORD score;
#if MU_VERSION >= MU_VERSION_099
	DWORD Union; // número del guild cabeza de la alianza (0 = sin alianza)
	DWORD Rival; // número del guild hostil de la alianza (el de la cabeza)
	char UnionName[GUILD_NAME_BUFFER];
	char RivalName[GUILD_NAME_BUFFER];
	BYTE unionCount; // nombres de los guilds de la alianza (GUILD_NAME_BUFFER cada uno), detrás de los miembros
#endif
	BYTE count;
};

#if MU_VERSION >= MU_VERSION_099

// 0.99: cargos, alianza y guild hostil.  Las tres structs viajan igual en los
// dos sentidos (el pedido deja result en 0).

struct SDHP_GUILD_STATUS_SET
{
	PSBMSG_HEAD header; // C1:07:0A
	BYTE result;
	BYTE type;
	BYTE status;
	WORD index;
	char GuildName[GUILD_NAME_BUFFER];
	char Name[CHARACTER_NAME_BUFFER];
};

struct SDHP_GUILD_RELATION_SET
{
	PSBMSG_HEAD header; // C1:07:0B
	BYTE result;
	BYTE relation; // 1 alianza, 2 hostil
	BYTE request; // 1 formar, 2 romper, 3 expulsar de la alianza
	BYTE maxCount; // tope de guilds por alianza (clave del GameServer)
	WORD index;
	WORD targetIndex;
	DWORD GuildA; // el que pide (el que entra, sale o expulsa)
	DWORD GuildB; // el otro (la cabeza, el hostil o el expulsado)
};

struct SDHP_GUILD_UNION_LIST
{
	PSWMSG_HEAD header; // C2:07:0C
	WORD index;
	BYTE count;
	DWORD Guild;
};

struct SDHP_GUILD_UNION_LIST_INFO
{
	BYTE members;
	BYTE Mark[32];
	char Name[GUILD_NAME_BUFFER];
};

struct SDHP_GUILD_UNION_KICK
{
	PSBMSG_HEAD header; // C1:07:0D (la respuesta vuelve como 07:0B con request 3)
	BYTE maxCount;
	WORD index;
	DWORD Guild; // la cabeza que expulsa
	char Name[GUILD_NAME_BUFFER]; // el guild expulsado
};

#endif

struct SDHP_GUILD_MEMBER_INFO
{
	char Name[CHARACTER_NAME_BUFFER];
	BYTE status;
	WORD server;
};

//**********************************************//
//**********************************************//
//**********************************************//

class CGuild
{
public:

	CGuild();

	~CGuild();

	void GDGuildCreateRecv(SDHP_GUILD_CREATE_RECV* lpMsg, int aIndex);

	void DGGuildInfoSend(DWORD GuildNumber);

	void DGGuildMemberInfoSend(char* GuildName, char* Name, BYTE status, WORD server);

	void GDGuildDeleteRecv(SDHP_GUILD_DELETE_RECV* lpMsg, int aIndex);

	void GDGuildMemberDisconnectRecv(SDHP_GUILD_MEMBER_DISCONNECT_RECV* lpMsg);

	void GDGuildMemberJoinRecv(SDHP_GUILD_MEMBER_JOIN_RECV* lpMsg, int aIndex);

	void GDGuildMemberDeleteRecv(SDHP_GUILD_MEMBER_DELETE_RECV* lpMsg, int aIndex);

	void GDGuildMemberGetInfoRecv(SDHP_GUILD_MEMBER_GET_INFO_RECV* lpMsg, int aIndex);

	void GDGuildScoreUpdateRecv(SDHP_GUILD_SCORE_UPDATE_RECV* lpMsg);

	void GDGuildGlobalChatRecv(SDHP_GUILD_GLOBAL_CHAT_RECV* lpMsg);

	void GDGuildGlobalNoticeRecv(SDHP_GUILD_GLOBAL_NOTICE_RECV* lpMsg);

#if MU_VERSION >= MU_VERSION_099

	void GDGuildStatusSetRecv(SDHP_GUILD_STATUS_SET* lpMsg, int aIndex);

	void GDGuildRelationSetRecv(SDHP_GUILD_RELATION_SET* lpMsg, int aIndex);

	void GDGuildUnionListRecv(SDHP_GUILD_UNION_LIST* lpMsg, int aIndex);

	void GDGuildUnionKickRecv(SDHP_GUILD_UNION_KICK* lpMsg, int aIndex);

	void DGGuildRelationClear(char* GuildName);

#endif
};

extern CGuild gGuild;