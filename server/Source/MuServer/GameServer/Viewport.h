#pragma once

#include "ItemManager.h"
#include "ProtocolDefines.h"

enum eViewportState
{
	VIEWPORT_NONE = 0,
	VIEWPORT_SEND = 1,
	VIEWPORT_WAIT = 2,
	VIEWPORT_DESTROY = 3,
};

//**********************************************//
//************ GameServer -> Client ************//
//**********************************************//

struct PMSG_VIEWPORT_DESTROY_SEND
{
	PBMSG_HEAD header; // C1:14
	BYTE count;
};

struct PMSG_VIEWPORT_DESTROY_ITEM_SEND
{
	PWMSG_HEAD header; // C2:21
	BYTE count;
};

struct PMSG_VIEWPORT_DESTROY
{
	BYTE index[2];
};

struct PMSG_VIEWPORT_SEND
{
	PWMSG_HEAD header; // C2:[12:13:1F:20:45:65:68]
	BYTE count;
};

struct PMSG_VIEWPORT_PLAYER
{
	BYTE index[2];
	BYTE x;
	BYTE y;
	BYTE CharSet[11];
	WORD ViewSkillState;
	char name[CHARACTER_NAME_SIZE];
	BYTE tx;
	BYTE ty;
	BYTE DirAndPkLevel;
	// Fase 5 (A5, protocolo 3): velocidad de ataque y de magia del jugador, para
	// que los demás clientes animen sus ataques a la velocidad real.
	WORD PhysiSpeed;
	WORD MagicSpeed;
	// CharSet expandido (Fase 5, C2, protocolo 7): índice de los items >= 512
	// equipados en los slots 0..8; 0xFFFF = vanilla o vacío.  Antes F3:EB.
	WORD ExtItem[9];
	// Signo sobre la cabeza (protocolo 13): nivel de GameMaster.txt, 0 = jugador,
	// 1 = GM, 2 = administrador.
	BYTE GmLevel;
	BYTE GmReserved;
};

// Llena ExtItem[9] con el equipo agregado (>= 512) de los slots 0..8.
void gObjFillExtItems(LPOBJ lpObj, WORD* item);

// `type` es la fila de Monster.txt, en 16 bits (little-endian).  Antes era un
// byte seguido de uno de relleno: la entrada mide lo mismo y el byte bajo quedó
// en su lugar.
struct PMSG_VIEWPORT_MONSTER
{
	BYTE index[2];
	WORD type;
	WORD ViewSkillState;
	BYTE x;
	BYTE y;
	BYTE tx;
	BYTE ty;
	BYTE DirAndPkLevel;
	// Fase 5 (C2, protocolo 6): % de vida, para la barra del cliente.  Ocupa el
	// byte de relleno que ya tenía la entrada: sigue midiendo 12.
	BYTE rateHP;
};

struct PMSG_VIEWPORT_SUMMON
{
	BYTE index[2];
	WORD type;          // fila de Monster.txt, en 16 bits (como en PMSG_VIEWPORT_MONSTER)
	WORD ViewSkillState;
	BYTE x;
	BYTE y;
	BYTE tx;
	BYTE ty;
	BYTE DirAndPkLevel;
	char name[CHARACTER_NAME_SIZE];
};

struct PMSG_VIEWPORT_ITEM
{
	BYTE index[2];
	BYTE x;
	BYTE y;
	BYTE ItemInfo[MAX_ITEM_INFO + 1];
};

struct PMSG_VIEWPORT_CHANGE
{
	BYTE index[2];
	BYTE x;
	BYTE y;
	WORD skin;          // fila de Monster.txt del disfraz, en 16 bits (antes un byte y uno de relleno)
	WORD ViewSkillState;
	char name[CHARACTER_NAME_SIZE];
	BYTE tx;
	BYTE ty;
	BYTE DirAndPkLevel;
	BYTE CharSet[11];
};

static_assert(sizeof(PMSG_VIEWPORT_MONSTER) == 12 && offsetof(PMSG_VIEWPORT_MONSTER, type) == 2, "PMSG_VIEWPORT_MONSTER");
static_assert(offsetof(PMSG_VIEWPORT_SUMMON, type) == 2 && offsetof(PMSG_VIEWPORT_SUMMON, ViewSkillState) == 4, "PMSG_VIEWPORT_SUMMON");
static_assert(offsetof(PMSG_VIEWPORT_CHANGE, skin) == 4 && offsetof(PMSG_VIEWPORT_CHANGE, ViewSkillState) == 6, "PMSG_VIEWPORT_CHANGE");

// C1:66 del protocolo original: el cliente pide el nombre y la marca de un
// gremio que no conoce.
struct PMSG_VIEWPORT_GUILD_INFO_RECV
{
	PBMSG_HEAD header; // C1:66
	BYTE unk;
	DWORD GuildNumber;
};

static_assert(sizeof(PMSG_VIEWPORT_GUILD_INFO_RECV) == 8, "PMSG_VIEWPORT_GUILD_INFO_RECV");

#if MU_VERSION >= MU_VERSION_099

// 0.99: los gremios a la vista van como en las versiones de Webzen con alianzas.
// El viewport lleva sólo el número de gremio; el nombre y la marca los pide el
// cliente una vez por gremio (C1:66).  DESVIACION: los nombres son de
// GUILD_NAME_SIZE y las entradas van sin relleno.
#pragma pack(push, 1)
struct PMSG_VIEWPORT_GUILD // C2:65, por cada jugador con gremio
{
	DWORD number;
	BYTE status; // cargo del jugador en su gremio
	BYTE type; // Guild.G_Type (sin uso)
	BYTE relationship; // eGuildRelation, según quién recibe el paquete
	BYTE index[2];
};

// El C2:65 deja al gremio sin alianza y este paquete, que sale siempre detrás,
// se la pone a los que la tienen: así el nombre no queda viejo en el cliente.
struct PMSG_VIEWPORT_UNION // C2:67, por cada jugador cuyo gremio está en una alianza
{
	BYTE index[2];
	DWORD number;
	BYTE relationship;
	char UnionName[GUILD_NAME_SIZE]; // el nombre del gremio cabeza
};

// DESVIACION: la etiqueta muestra los nombres de todos los gremios de la
// alianza.  Va detrás del C2:67, uno por alianza a la vista.
struct PMSG_VIEWPORT_UNION_GUILDS // C2:68
{
	PWMSG_HEAD header;
	char UnionName[GUILD_NAME_SIZE]; // el nombre del gremio cabeza
	BYTE count; // detrás, los nombres (GUILD_NAME_SIZE cada uno), la cabeza primera
};

struct PMSG_GUILD_VIEWPORT_SEND // C1:66, respuesta al pedido
{
	PBMSG_HEAD header;
	BYTE unk;
	DWORD GuildNumber;
	BYTE type;
	char UnionName[GUILD_NAME_SIZE]; // vacío si no hay alianza
	char GuildName[GUILD_NAME_SIZE];
	BYTE Mark[32];
};
#pragma pack(pop)

static_assert(sizeof(PMSG_VIEWPORT_GUILD) == 9, "PMSG_VIEWPORT_GUILD");
static_assert(sizeof(PMSG_VIEWPORT_UNION) == 7 + GUILD_NAME_SIZE, "PMSG_VIEWPORT_UNION");
static_assert(sizeof(PMSG_VIEWPORT_UNION_GUILDS) == 5 + GUILD_NAME_SIZE, "PMSG_VIEWPORT_UNION_GUILDS");
static_assert(sizeof(PMSG_GUILD_VIEWPORT_SEND) == 41 + (GUILD_NAME_SIZE * 2), "PMSG_GUILD_VIEWPORT_SEND");

#else

struct PMSG_VIEWPORT_GUILD_INFO
{
	BYTE index[2];
	char GuildName[GUILD_NAME_SIZE];
	BYTE Mark[32];
};

struct PMSG_VIEWPORT_GUILD_MEMBER
{
	BYTE userIndex[2];
	BYTE guildIndex[2];
};

#endif

//**********************************************//
//**********************************************//
//**********************************************//

class CViewport
{
public:

	CViewport();

	~CViewport();

	bool CheckViewportObjectPosition(int aIndex, int map, int x, int y, int view);

	bool CheckViewportObject1(int aIndex, int bIndex, int type);

	bool CheckViewportObject2(int aIndex, int bIndex, int type);

	bool CheckViewportObjectItem(int aIndex, int bIndex, int type);

	bool AddViewportObject1(int aIndex, int bIndex, int type);

	bool AddViewportObject2(int aIndex, int bIndex, int type);

	bool AddViewportObjectItem(int aIndex, int bIndex, int type);

	void DestroyViewportPlayer1(int aIndex);

	void DestroyViewportPlayer2(int aIndex);

	void DestroyViewportMonster1(int aIndex);

	void DestroyViewportMonster2(int aIndex);

	void DestroyViewportItem(int aIndex);

	void CreateViewportPlayer(int aIndex);

	void CreateViewportMonster(int aIndex);

	void CreateViewportItem(int aIndex);

	void GCViewportDestroySend(int aIndex);

	void GCViewportDestroyItemSend(int aIndex);

	void GCViewportPlayerSend(int aIndex);

	void GCViewportMonsterSend(int aIndex);

	void GCViewportSummonSend(int aIndex);

	void GCViewportItemSend(int aIndex);

	void GCViewportChangeSend(int aIndex);

	void CGViewportGuildInfoRecv(PMSG_VIEWPORT_GUILD_INFO_RECV* lpMsg, int aIndex); // From Client 0x66

#if MU_VERSION >= MU_VERSION_099

	void GCViewportGuildSend(int aIndex); // C2:65 y C2:67, los que entran a la vista

	void GCViewportGuildSend(int aIndex, LPOBJ lpTarget); // lo mismo, un solo jugador

	void GCViewportGuildRefresh(int aIndex); // lo mismo, todos los que ya tiene a la vista

#else

	void GuildInfoFill(PMSG_VIEWPORT_GUILD_INFO* lpInfo, GUILD_INFO* lpGuild);

	void GuildMemberFill(PMSG_VIEWPORT_GUILD_MEMBER* lpInfo, LPOBJ lpTarget);

	void GCViewportGuildInfoSend(int aIndex);

	void GCViewportGuildMemberSend(int aIndex);

#endif

	void GCViewportSimpleDestroySend(LPOBJ lpObj);

	void GCViewportSimplePlayerSend(LPOBJ lpObj);

	void GCViewportSimpleMonsterSend(LPOBJ lpObj);

	void GCViewportSimpleSummonSend(LPOBJ lpObj);

	void GCViewportSimpleChangeSend(LPOBJ lpObj);

#if MU_VERSION < MU_VERSION_099

	void GCViewportSimpleGuildInfoSend(LPOBJ lpObj);

	void GCViewportSimpleGuildMemberSend(LPOBJ lpObj);

#endif
};

extern CViewport gViewport;