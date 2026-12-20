#pragma once

// Laberinto del Minotauro (0.97.57): evento propio en Exile.
//
// Exile es un laberinto. Durante el evento hay que llegar desde la entrada
// hasta Teseo, al final del mapa, antes de que se acabe el tiempo. No se caza:
// lo cazan a uno. Los minotauros no se pueden matar:
//
//   chaser   persigue; si te golpea muere él y te deja congelado y lento
//   killer   patrulla una ruta; si ve a alguien lo persigue, y su golpe mata
//            o saca un porcentaje fijo de la vida
//
// Se entra hablando con Dédalo en Lorencia (sin requisito de nivel, para que
// puedan jugar personajes bajos) y Teseo da el premio directo al inventario o,
// si no entra, al baúl. Mientras dura, en Exile no anda /move ni el teleport
// del mago, y el cliente esconde el minimapa (paquete 0x0B, evento 4).
//
// Todo se configura en Data/Events/Minotaur/Minotaur.toml.

#include "User.h"

#include <map>
#include <set>
#include <string>
#include <vector>

#define MINOTAUR_EVENT_INDEX 4 // evento del paquete 0x0B

#define MINOTAUR_HIT_MEMORY 60000 // ms que se recuerda un golpe de `damage`

enum eMinotaurState
{
	MINOTAUR_STATE_BLANK = 0,
	MINOTAUR_STATE_EMPTY = 1,
	MINOTAUR_STATE_START = 2,
};

enum eMinotaurRole
{
	MINOTAUR_ROLE_NONE = 0,
	MINOTAUR_ROLE_CHASER = 1,
	MINOTAUR_ROLE_KILLER = 2,
};

// [C1][07][0B][state][event = 4][time:2]. El 0x0B de siempre lleva 5 bytes;
// este trae además los segundos que quedan.
#pragma pack(push, 1)
struct PMSG_MINOTAUR_STATE_SEND
{
	PBMSG_HEAD header;
	BYTE state;
	BYTE event;
	WORD time;
};
#pragma pack(pop)

struct MINOTAUR_SCHEDULE
{
	int Hour;
	int Minute;
	int Second;
};

struct MINOTAUR_MONSTER
{
	int Class;
	int Role;
	int Regen;      // segundos hasta que vuelve (sólo el chaser muere)
	int Freeze;     // segundos inmóvil (chaser)
	int Slow;       // segundos lento (chaser)
	int Damage;     // killer: % de la vida máxima por golpe (0 = mata)
	int Detect;     // killer: tiles a los que ve a un jugador (con línea de vista)
	int Lose;       // killer: tiles a los que lo deja de perseguir
	int Speed;      // ms por tile (0 = el MoveSpeed de Monster.txt)
	int Reach;      // tiles a los que golpea (0 = el AttackRange de Monster.txt)
};

// Ruta de patrulla de Minotaur.toml: el monstruo aparece en el primer punto y
// la recorre ida y vuelta.
struct MINOTAUR_PATROL
{
	int Class;
	std::vector<std::pair<int, int>> Route;
};

// Estado de un monstruo que patrulla.
struct MINOTAUR_AI
{
	int Patrol;     // índice en m_Patrols (-1 = sin ruta, da vueltas en su lugar)
	int Point;      // punto de la ruta hacia el que camina
	int Step;       // +1 o -1: sentido en que recorre la ruta
	int Target;     // jugador al que persigue (-1 = ninguno)
};

struct MINOTAUR_HITS
{
	int Count;      // golpes de `damage` recibidos
	DWORD Tick;     // cuándo fue el último
	int LifeLeft;   // vida con la que lo dejó el último
};

struct MINOTAUR_REWARD_ITEM
{
	int Index;      // GET_ITEM(section, index)
	int Level;
	int Count;
};

class CMinotaurEvent
{
public:

	CMinotaurEvent();

	void Load(const char* path);

	void MainProc();

	bool IsActive() const { return this->m_State == MINOTAUR_STATE_START; }

	// Usuario dentro del laberinto con el evento en curso.
	bool IsInEvent(LPOBJ lpObj) const;

	// Monstruo del evento (no recibe daño).
	bool IsEventMonster(LPOBJ lpObj) const;

	// Golpe de un minotauro: ajusta el daño (killer: mortal, chaser: ninguno)
	// y aplica lo que corresponda. Devuelve true si era un monstruo del evento.
	bool MonsterHit(LPOBJ lpMonster, LPOBJ lpTarget, int* damage);

	// Después del golpe: el chaser muere.
	void AfterMonsterHit(LPOBJ lpMonster, LPOBJ lpTarget);

	// IA de los que patrullan (gObjMonsterBaseAct). true si se encargó.
	bool MonsterAct(LPOBJ lpObj);

	bool NpcTalk(LPOBJ lpNpc, LPOBJ lpObj);

	// Reaparición dentro del laberinto (en la entrada).
	bool GetRespawnLocation(LPOBJ lpObj, int* map, int* x, int* y, int* dir);

	// true = el jugador muere sin perder experiencia ni zen.
	bool UserDieProc(LPOBJ lpObj);

	// /move y teleport: true si están bloqueados (ya avisó al jugador).
	bool CheckMoveBlocked(LPOBJ lpObj);

	bool CheckTeleportBlocked(LPOBJ lpObj);

	// Baúl cargado en silencio para el premio (Warehouse.cpp).
	bool IsLoadingWarehouse(LPOBJ lpObj) const;

	void OnWarehouseLoaded(LPOBJ lpObj);

	// Item creado por el DataServer para el baúl (DSProtocol.cpp, map 0xEA).
	void OnWarehouseItemCreated(LPOBJ lpObj, CItem& item);

	int GetState() const { return this->m_State; }

	int GetRemainTime() const { return this->m_RemainTime; }

	const char* GetName() const { return "Minotaur Exile"; }

	void StartNow();

	void StopNow();

private:

	void SetState(int state);

	void ProcEmpty();

	void ProcStart();

	void CheckSync();

	void SpawnMonsters();

	void ClearMonsters();

	bool NearStart(int x, int y) const;

	bool ValidTarget(LPOBJ lpMonster, int index, int range) const;

	int SearchTarget(LPOBJ lpMonster, int range) const;

	bool FindStep(int map, int sx, int sy, int tx, int ty, int maxSteps, bool stopBefore, int* x, int* y) const;

	void SendStateToMap(BYTE state);

	void SendState(int aIndex, BYTE state);

	void NoticeToAll(int message, int value);

	void EndEvent();

	void EnterLabyrinth(LPOBJ lpObj);

	void GiveReward(LPOBJ lpNpc, LPOBJ lpObj);

	bool InventoryFits(LPOBJ lpObj) const;

	bool WarehouseFits(LPOBJ lpObj) const;

	void CreateRewardItems(LPOBJ lpObj, BYTE target);

	void GiveLevels(LPOBJ lpObj);

	void FinishReward(LPOBJ lpObj, LPOBJ lpNpc, int message);

	std::string Key(LPOBJ lpObj) const;

	const MINOTAUR_MONSTER* GetMonsterInfo(int Class) const;

	void Say(LPOBJ lpNpc, LPOBJ lpObj, int message, int value = 0);

	// Configuración
	bool m_Enabled;
	int m_Map;
	int m_Duration;      // minutos
	int m_Warning;       // avisos los últimos N minutos antes de empezar
	int m_StartX;
	int m_StartY;
	int m_StartDir;
	int m_StartSafe;
	int m_ExitGate;
	int m_EntryNpc;
	int m_GoalNpc;
	int m_MinLevel;
	int m_RewardLevels;
	std::vector<MINOTAUR_SCHEDULE> m_Schedule;
	std::vector<MINOTAUR_MONSTER> m_Monsters;
	std::vector<MINOTAUR_PATROL> m_Patrols;
	std::vector<MINOTAUR_REWARD_ITEM> m_RewardItems;

	// Estado
	int m_State;
	int m_RemainTime;
	int m_TargetTime;
	int m_MinutesLeft;
	DWORD m_TickCount;
	std::vector<int> m_MonsterIndex;
	std::map<int, MINOTAUR_AI> m_Ai;
	std::map<int, MINOTAUR_HITS> m_Hits; // jugador -> golpes recibidos, último
	std::set<std::string> m_Winners;

	// Premios en el baúl: quién espera el baúl y cuántos items faltan crear.
	std::set<int> m_WarehouseLoading;
	int m_WarehousePending[MAX_OBJECT];
};

extern CMinotaurEvent gMinotaurEvent;
