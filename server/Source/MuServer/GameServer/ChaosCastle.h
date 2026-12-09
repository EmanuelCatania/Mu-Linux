#pragma once

// Chaos Castle (0.98).  Seis castillos en los mapas 18..23 (comparten
// Terrain19.att); todos contra todos, el piso se derrumba por anillos y gana el
// de más puntaje cuando no quedan monstruos.  Esqueleto de BloodCastle.cpp y
// reglas de SSeMU 2.1.7 (sin sus errores: ver ChaosCastle.cpp).
//
// Contrato con el cliente (doc-port/chaos-castle-0.98-plan.md):
//   C->S C1:91      {EventType=4, ItemLevel}            consulta de la entrada
//   S->C C1:91      PMSG_CHAOS_CASTLE_REMAIN_TIME_SEND  minutos = MAKEWORD(L, H)
//   C->S C1:AF:01   {level, slot}                       entrar
//   S->C C1:AF:01   {result}                            0 ok, 1 item/party/guild/tienda,
//                                                       2 cerrado, 5 lleno, 7 zen, 8 PK
//   C->S C1:AF:02   {x, y}                              el cliente quieto 10 s en un hueco
//   S->C C1:9B      PMSG_BLOOD_CASTLE_STATE_SEND        5 arranca, 6 tick, 7 fin, 8/9/10 anillos
//   S->C C1:92      {type}                              10..13 cuentas regresivas
//   S->C C1:93      PMSG_CHAOS_CASTLE_SCORE_SEND        flag 0xFE

#include "BloodCastle.h"
#include "Map.h"
#include "ProtocolDefines.h"
#include "User.h"

#if MU_VERSION >= MU_VERSION_098

#define MAX_CC_LEVEL 6
#define MAX_CC_USER 70
#define MAX_CC_MONSTER 100
#define MAX_CC_HOLLOW_ZONE 4
#define MAX_CC_CENTER_HOLLOW_ZONE 2

#define GET_CC_LEVEL(x) (((x) < MAP_CHAOS_CASTLE1) ? -1 : ((x) > MAP_CHAOS_CASTLE6) ? -1 : ((x) - MAP_CHAOS_CASTLE1))

#define CC_LEVEL_RANGE(x) (((x) < 0) ? 0 : ((x) >= MAX_CC_LEVEL) ? 0 : 1)

// Tipo de evento del C1:91 para Chaos Castle (1 = Devil Square, 2 = Blood Castle).
#define CC_EVENT_REMAIN_TIME_TYPE 4

enum eChaosCastleState
{
	CC_STATE_BLANK = 0,
	CC_STATE_EMPTY = 1,
	CC_STATE_STAND = 2,
	CC_STATE_START = 3,
	CC_STATE_CLEAN = 4,
};

enum eChaosCastleEnterResult
{
	CC_ENTER_OK = 0,
	CC_ENTER_DENIED = 1,      // item, party, guild war, tienda, transformación, montura
	CC_ENTER_CLOSED = 2,
	CC_ENTER_FULL = 5,
	CC_ENTER_NO_MONEY = 7,
	CC_ENTER_PK = 8,
};

// Estados del C1:9B que manda el Chaos Castle (los de Blood Castle son 0..4).
enum eChaosCastleClientState
{
	CC_CLIENT_STATE_START = 5,
	CC_CLIENT_STATE_TICK = 6,
	CC_CLIENT_STATE_END = 7,
	CC_CLIENT_STATE_STAGE1 = 8,
	CC_CLIENT_STATE_STAGE2 = 9,
	CC_CLIENT_STATE_STAGE3 = 10,
};

//**********************************************//
//************ Client -> GameServer ************//
//**********************************************//

#pragma pack(push, 1)

struct PMSG_CHAOS_CASTLE_ENTER_RECV
{
	PSBMSG_HEAD header; // C1:AF:01
	BYTE level;
	BYTE slot;
};

struct PMSG_CHAOS_CASTLE_POSITION_RECV
{
	PSBMSG_HEAD header; // C1:AF:02
	BYTE x;
	BYTE y;
};

//**********************************************//
//************ GameServer -> Client ************//
//**********************************************//

struct PMSG_CHAOS_CASTLE_ENTER_SEND
{
	PSBMSG_HEAD header; // C1:AF:01
	BYTE result;
};

// Respuesta del C1:91 con EventType = 4.  Los minutos van partidos en dos
// bytes (MAKEWORD(RemainTimeL, RemainTimeH)); con la entrada abierta
// RemainTime = 0 y EnteredUser = los inscriptos.
struct PMSG_CHAOS_CASTLE_REMAIN_TIME_SEND
{
	PBMSG_HEAD header; // C1:91
	BYTE EventType;
	BYTE RemainTimeH;
	BYTE EnteredUser;
	BYTE RemainTimeL;
};

// Mismo registro que PMSG_BLOOD_CASTLE_SCORE_SEND (el cliente usa una sola
// tabla) con flag = 0xFE: Score = monstruos muertos, RewardMoney = jugadores
// muertos.
struct PMSG_CHAOS_CASTLE_SCORE_SEND
{
	PBMSG_HEAD header; // C1:93
	BYTE type;
	BYTE flag;
	char name[CHARACTER_NAME_SIZE];
	DWORD MonsterKillCount;
	DWORD RewardExperience;
	DWORD UserKillCount;
};

#pragma pack(pop)

static_assert(sizeof(PMSG_CHAOS_CASTLE_ENTER_RECV) == 6, "C1:AF:01 (cliente) mide 6 bytes");
static_assert(sizeof(PMSG_CHAOS_CASTLE_POSITION_RECV) == 6, "C1:AF:02 mide 6 bytes");
static_assert(sizeof(PMSG_CHAOS_CASTLE_ENTER_SEND) == 5, "C1:AF:01 (server) mide 5 bytes");
static_assert(sizeof(PMSG_CHAOS_CASTLE_REMAIN_TIME_SEND) == 7, "C1:91 tipo 4 mide 7 bytes");
static_assert(sizeof(PMSG_CHAOS_CASTLE_SCORE_SEND) == sizeof(PMSG_BLOOD_CASTLE_SCORE_SEND), "el C1:93 de Chaos Castle mide lo mismo que el de Blood Castle");

//**********************************************//
//**********************************************//
//**********************************************//

struct CHAOS_CASTLE_START_TIME
{
	int Year;
	int Month;
	int Day;
	int DayOfWeek;
	int Hour;
	int Minute;
	int Second;
};

struct CHAOS_CASTLE_DELAY_SCORE
{
	DWORD Delay;
	int Index;
	PMSG_CHAOS_CASTLE_SCORE_SEND Score;
};

struct CHAOS_CASTLE_USER
{
	int Index;
	int Score;
	int UserKillCount;
	int MonsterKillCount;
	int RewardExperience;
};

struct CHAOS_CASTLE_LEVEL
{
	int Level;
	int State;
	int Map;
	int RemainTime;
	int TargetTime;
	DWORD TickCount;
	int EnterEnabled;
	int MinutesLeft;
	int TimeCount;
	int Stage;
	int MaxMonster;
	int WinnerIndex;
	int StartUserCount; // jugadores al arrancar: con 1 solo el premio son sólo joyas
	CHAOS_CASTLE_USER User[MAX_CC_USER];
	int MonsterIndex[MAX_CC_MONSTER];
	std::vector<CHAOS_CASTLE_DELAY_SCORE> DelayScore;
};

class CChaosCastle
{
public:

	CChaosCastle();

	~CChaosCastle();

	void Init();

	void Load(const char* path);

	void MainProc();

	int GetState(int level);

	int GetCurrentRemainTime(int level);

	int GetRemainTime(int level);

	int GetEnterEnabled(int level);

	int GetEnteredUserCount(int level);

	int GetUserAbleLevel(LPOBJ lpObj);

	bool IsEventMonster(LPOBJ lpObj);

	void UserDieProc(LPOBJ lpObj, LPOBJ lpTarget);

	void MonsterDieProc(LPOBJ lpObj, LPOBJ lpTarget);

	void CGChaosCastleEnterRecv(PMSG_CHAOS_CASTLE_ENTER_RECV* lpMsg, int aIndex);

	void CGChaosCastlePositionRecv(PMSG_CHAOS_CASTLE_POSITION_RECV* lpMsg, int aIndex);

	void GCChaosCastleRemainTimeSend(int aIndex);

	bool StartCC();

private:

	void ProcState_EMPTY(CHAOS_CASTLE_LEVEL* lpLevel);

	void ProcState_STAND(CHAOS_CASTLE_LEVEL* lpLevel);

	void ProcState_START(CHAOS_CASTLE_LEVEL* lpLevel);

	void ProcState_CLEAN(CHAOS_CASTLE_LEVEL* lpLevel);

	void SetState(CHAOS_CASTLE_LEVEL* lpLevel, int state);

	void SetState_BLANK(CHAOS_CASTLE_LEVEL* lpLevel);

	void SetState_EMPTY(CHAOS_CASTLE_LEVEL* lpLevel);

	void SetState_STAND(CHAOS_CASTLE_LEVEL* lpLevel);

	void SetState_START(CHAOS_CASTLE_LEVEL* lpLevel);

	void SetState_CLEAN(CHAOS_CASTLE_LEVEL* lpLevel);

	void CheckStage(CHAOS_CASTLE_LEVEL* lpLevel);

	void CheckSync(CHAOS_CASTLE_LEVEL* lpLevel);

	void SendTimeCount(CHAOS_CASTLE_LEVEL* lpLevel, int type, bool everyone);

	bool AddUser(CHAOS_CASTLE_LEVEL* lpLevel, int aIndex);

	bool DelUser(CHAOS_CASTLE_LEVEL* lpLevel, int aIndex);

	CHAOS_CASTLE_USER* GetUser(CHAOS_CASTLE_LEVEL* lpLevel, int aIndex);

	void CleanUser(CHAOS_CASTLE_LEVEL* lpLevel);

	void ClearUser(CHAOS_CASTLE_LEVEL* lpLevel);

	void CheckUser(CHAOS_CASTLE_LEVEL* lpLevel);

	int GetUserCount(CHAOS_CASTLE_LEVEL* lpLevel);

	int GetUserWinner(CHAOS_CASTLE_LEVEL* lpLevel);

	void GiveUserRewardMoney(CHAOS_CASTLE_LEVEL* lpLevel);

	void GiveUserRewardExperience(CHAOS_CASTLE_LEVEL* lpLevel, int aIndex);

	void GiveUserRewardItem(CHAOS_CASTLE_LEVEL* lpLevel, int aIndex);

	bool AddMonster(CHAOS_CASTLE_LEVEL* lpLevel, int aIndex);

	bool DelMonster(CHAOS_CASTLE_LEVEL* lpLevel, int aIndex);

	int* GetMonster(CHAOS_CASTLE_LEVEL* lpLevel, int aIndex);

	void CleanMonster(CHAOS_CASTLE_LEVEL* lpLevel);

	void ClearMonster(CHAOS_CASTLE_LEVEL* lpLevel);

	int GetMonsterCount(CHAOS_CASTLE_LEVEL* lpLevel);

	void StageSpawn(CHAOS_CASTLE_LEVEL* lpLevel, int Stage);

	void SetMonster(CHAOS_CASTLE_LEVEL* lpLevel, int MonsterClass);

	void SetSafeZone(CHAOS_CASTLE_LEVEL* lpLevel);

	void DelSafeZone(CHAOS_CASTLE_LEVEL* lpLevel);

	void SetHollowZone(CHAOS_CASTLE_LEVEL* lpLevel, int stage);

	void DelHollowZone(CHAOS_CASTLE_LEVEL* lpLevel, int stage);

	void SetCenterHollowZone(CHAOS_CASTLE_LEVEL* lpLevel);

	void DelCenterHollowZone(CHAOS_CASTLE_LEVEL* lpLevel);

	void CheckUserPosition(CHAOS_CASTLE_LEVEL* lpLevel);

	void CheckMonsterPosition(CHAOS_CASTLE_LEVEL* lpLevel);

	void CheckItemPosition(CHAOS_CASTLE_LEVEL* lpLevel);

	void KillUserInHollow(CHAOS_CASTLE_LEVEL* lpLevel, int aIndex);

	void SearchUserAndBlow(CHAOS_CASTLE_LEVEL* lpLevel, int x, int y);

	void BlowUserFromPoint(CHAOS_CASTLE_LEVEL* lpLevel, int aIndex, int x, int y);

	void SetUserPosition(int aIndex, int x, int y);

	bool GetFreePosition(CHAOS_CASTLE_LEVEL* lpLevel, int* ox, int* oy);

	void CheckDelayScore(CHAOS_CASTLE_LEVEL* lpLevel);

	void FillScore(CHAOS_CASTLE_USER* lpUser, int type, PMSG_CHAOS_CASTLE_SCORE_SEND* lpMsg);

	void NoticeSendToAll(CHAOS_CASTLE_LEVEL* lpLevel, int type, int message, ...);

	void DataSendToAll(CHAOS_CASTLE_LEVEL* lpLevel, BYTE* lpMsg, int size);

	void GCChaosCastleScoreSend(CHAOS_CASTLE_LEVEL* lpLevel, int aIndex, int type);

	void GCChaosCastleDelayScoreSend(CHAOS_CASTLE_LEVEL* lpLevel, int aIndex, int type);

	void GCChaosCastleStateSend(CHAOS_CASTLE_LEVEL* lpLevel, int state);

	void GCChaosCastleSimpleStateSend(CHAOS_CASTLE_LEVEL* lpLevel, int state, int aIndex);

	void GCEnterResultSend(int aIndex, int result);

private:

	CHAOS_CASTLE_LEVEL m_ChaosCastleLevel[MAX_CC_LEVEL];

	int m_WarningTime;

	int m_NotifyTime;

	int m_EventTime;

	int m_CloseTime;

	std::vector<CHAOS_CASTLE_START_TIME> m_ChaosCastleStartTime;

	int m_ChaosCastleExperienceTable[MAX_CC_LEVEL][2];

	int m_ChaosCastleRequiredLevel[MAX_CC_LEVEL][4];

	int m_ChaosCastleEnterMoney[MAX_CC_LEVEL];
	int m_ChaosCastleReward[MAX_CC_LEVEL][4]; // Bless, Soul, Life, Box of Kundun (0 = ninguna)
};

extern CChaosCastle gChaosCastle;

// Interior del castillo: zona segura hasta que arranca.
static const BYTE gChaosCastleSafeZone[4] = { 23, 75, 44, 108 };

// Anillos que se derrumban (índice = etapa 1..3; la fila 0 no se usa).
static const BYTE gChaosCastleHollowZone[4][MAX_CC_HOLLOW_ZONE][4] = {
	{ { 23, 75, 44, 76 }, { 43, 77, 44, 108 }, { 23, 107, 42, 108 }, { 23, 77, 24, 106 } },
	{ { 23, 75, 44, 76 }, { 43, 77, 44, 108 }, { 23, 107, 42, 108 }, { 23, 77, 24, 106 } },
	{ { 25, 77, 42, 78 }, { 41, 79, 42, 106 }, { 25, 105, 40, 106 }, { 25, 79, 26, 104 } },
	{ { 27, 79, 40, 80 }, { 39, 81, 40, 104 }, { 27, 103, 38, 104 }, { 27, 81, 28, 102 } },
};

// Dos pozos del centro que se abren al cerrarse la entrada.
static const BYTE gChaosCastleCenterHollowZone[MAX_CC_CENTER_HOLLOW_ZONE][4] = { { 32, 84, 35, 87 }, { 32, 96, 35, 99 } };

#endif
