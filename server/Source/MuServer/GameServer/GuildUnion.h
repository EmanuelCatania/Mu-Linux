#pragma once

// 0.99: cargos de guild, alianza y guild hostil.
//
// La alianza se identifica por el número de su guild cabeza y lleva el nombre
// de ese guild.  El hostil es uno solo, mutuo, y vale para toda la alianza: lo
// declara la cabeza (o un guild suelto).  El estado de cada guild llega del
// DataServer dentro de su info (07:09); acá se valida lo que se puede con los
// guilds cargados y el DataServer decide.

#include "Guild.h"
#include "User.h"

#if MU_VERSION >= MU_VERSION_099

enum eGuildRelation
{
	GUILD_RELATION_NONE = 0,
	GUILD_RELATION_UNION = 1,
	GUILD_RELATION_RIVAL = 2,
	GUILD_RELATION_UNION_HEAD = 4, // bit: el guild del que se mira encabeza una alianza
};

enum eGuildRelationResult
{
	GUILD_RELATION_RESULT_FAIL = 0x00,
	GUILD_RELATION_RESULT_OK = 0x01,
	GUILD_RELATION_RESULT_NO_GUILD = 0x10,
	GUILD_RELATION_RESULT_NO_AUTHORITY = 0x11,
	GUILD_RELATION_RESULT_NO_SLOT = 0x12,
	GUILD_RELATION_RESULT_WRONG_STATUS = 0x13,
	GUILD_RELATION_RESULT_IS_UNION = 0x15,
	GUILD_RELATION_RESULT_IS_RIVAL = 0x16,
	GUILD_RELATION_RESULT_UNION_EXISTS = 0x17,
	GUILD_RELATION_RESULT_RIVAL_EXISTS = 0x18,
	GUILD_RELATION_RESULT_NO_UNION = 0x19,
	GUILD_RELATION_RESULT_NO_RIVAL = 0x1A,
	GUILD_RELATION_RESULT_NOT_UNION_MASTER = 0x1B,
	GUILD_RELATION_RESULT_NOT_RIVAL = 0x1C,
	GUILD_RELATION_RESULT_MIN_MEMBERS = 0x1D,
	GUILD_RELATION_RESULT_UNION_FULL = 0x1E,
	GUILD_RELATION_RESULT_REFUSED = 0x20,
	GUILD_RELATION_RESULT_BUSY = 0x21, // el otro maestro tiene otro pedido abierto
};

//**********************************************//
//************ Client <-> GameServer ***********//
//**********************************************//

struct PMSG_GUILD_ASSIGN_STATUS_RECV
{
	PBMSG_HEAD header; // C1:E1
	BYTE type; // 1 nombrar, 2 cambiar, 3 quitar
	BYTE status;
	char name[CHARACTER_NAME_SIZE];
};

struct PMSG_GUILD_ASSIGN_STATUS_SEND
{
	PBMSG_HEAD header; // C1:E1
	BYTE type;
	BYTE result;
	char name[CHARACTER_NAME_SIZE];
};

struct PMSG_GUILD_RELATION
{
	PBMSG_HEAD header; // C1:E5 (igual en los dos sentidos)
	BYTE relation; // 1 alianza, 2 hostil
	BYTE request; // 1 formar, 2 romper
	BYTE index[2];
};

struct PMSG_GUILD_RELATION_RESULT
{
	PBMSG_HEAD header; // C1:E6 (igual en los dos sentidos)
	BYTE relation;
	BYTE request;
	BYTE result;
	BYTE index[2];
};

struct PMSG_GUILD_UNION_LIST_SEND
{
	PWMSG_HEAD header; // C2:E9
	BYTE count;
	BYTE result;
	BYTE maxCount;
	BYTE minUser;
};

struct PMSG_GUILD_UNION_LIST
{
	BYTE members;
	BYTE Mark[32];
	char name[GUILD_NAME_SIZE];
};

struct PMSG_GUILD_UNION_KICK_RECV
{
	PSBMSG_HEAD header; // C1:EB:01
	char name[GUILD_NAME_SIZE];
};

struct PMSG_GUILD_UNION_KICK_SEND
{
	PSBMSG_HEAD header; // C1:EB:01
	BYTE result;
	BYTE request;
	BYTE relation;
};

static_assert(sizeof(PMSG_GUILD_ASSIGN_STATUS_RECV) == 5 + CHARACTER_NAME_SIZE, "PMSG_GUILD_ASSIGN_STATUS_RECV");
static_assert(sizeof(PMSG_GUILD_RELATION) == 7 && sizeof(PMSG_GUILD_RELATION_RESULT) == 8, "PMSG_GUILD_RELATION");
static_assert(sizeof(PMSG_GUILD_UNION_LIST_SEND) == 8 && sizeof(PMSG_GUILD_UNION_LIST) == 33 + GUILD_NAME_SIZE, "PMSG_GUILD_UNION_LIST");

class CGuildUnion
{
public:
	// Relación con la que `viewer` ve a `target` (eGuildRelation, con el bit de cabeza).
	int Relation(GUILD_INFO* viewer, GUILD_INFO* target);
	bool SameUnion(GUILD_INFO* a, GUILD_INFO* b);
	bool IsRival(LPOBJ lpObj, LPOBJ lpTarget);
	int MemberCount(GUILD_INFO* lpGuild);

	// Info que llega del DataServer: devuelve si cambió algo que se ve.
	bool ApplyInfo(GUILD_INFO* lpGuild, SDHP_GUILD_INFO_RECV* lpMsg);
	void SyncGuild(GUILD_INFO* lpGuild);

	// Viewport.
	void SendMember(int aIndex, LPOBJ lpTarget);
	void NotifyViewers(LPOBJ lpObj);
	void RefreshUser(int aIndex);
	void RefreshGuild(GUILD_INFO* lpGuild);

	// Cargos.
	void CGAssignStatusRecv(PMSG_GUILD_ASSIGN_STATUS_RECV* lpMsg, int aIndex);
	void DGStatusSetRecv(SDHP_GUILD_STATUS_SET* lpMsg);
	void GCAssignStatusSend(int aIndex, int type, int result, const char* name);

	// Alianza y hostilidad.
	void CGRelationRecv(PMSG_GUILD_RELATION* lpMsg, int aIndex);
	void CGRelationResultRecv(PMSG_GUILD_RELATION_RESULT* lpMsg, int aIndex);
	void DGRelationSetRecv(SDHP_GUILD_RELATION_SET* lpMsg);
	void GCRelationResultSend(int aIndex, int relation, int request, int result, int target);
	void GDRelationSend(int aIndex, int target, int relation, int request, DWORD guildA, DWORD guildB);
	void CGUnionListRecv(int aIndex);
	void DGUnionListRecv(SDHP_GUILD_UNION_LIST* lpMsg);
	void CGUnionKickRecv(PMSG_GUILD_UNION_KICK_RECV* lpMsg, int aIndex);
	void UnionChatSend(LPOBJ lpObj, BYTE* lpMsg, int size);

private:
	struct PENDING
	{
		int requester;
		char name[CHARACTER_NAME_BUFFER];
		BYTE relation;
		BYTE request;
		DWORD tick;
	};

	std::map<int, PENDING> m_Pending; // por índice del maestro al que se le pidió
};

extern CGuildUnion gGuildUnion;

#endif
