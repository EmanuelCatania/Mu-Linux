#pragma once

// 0.98: monstruos que cambian de lugar cada tanto (Monster/MonsterMove.txt).
// Lo usa Marlon (229), el NPC de las quests de héroe, que en la 0.97.12 de
// Webzen aparece por un rato en Lorencia, Devias, Noria o Atlans y después se
// muda.  Referencia: SSeMU 2.1.7 (CMonsterMove).

// MU_VERSION llega por stdafx.h.

#if MU_VERSION >= MU_VERSION_098

#include <map>
#include <vector>

struct MONSTER_MOVE_SPAWN
{
	int Index;
	int Map;
	int X;
	int Y;
	int Dir;
	int Time;	// segundos que se queda
};

struct MONSTER_MOVE_INFO
{
	int MonsterIndex;	// objeto vivo, o -1
	DWORD NextMove;	// GetTickCount en que se muda
	std::vector<MONSTER_MOVE_SPAWN> Spawns;
};

class CMonsterMove
{
public:
	void Load(const char* path);
	void MainProc();
	void Clear();
private:
	void Spawn(MONSTER_MOVE_INFO& info);
	std::map<int, MONSTER_MOVE_INFO> m_Info;
	DWORD m_TickCount = 0;
};

extern CMonsterMove gMonsterMove;

#endif
