#include "stdafx.h"
#include "MonsterMove.h"

#if MU_VERSION >= MU_VERSION_098

#include "Monster.h"
#include "RandomManager.h"
#include "ReadScript.h"
#include "User.h"
#include "Util.h"

CMonsterMove gMonsterMove;

// Formato (una línea por lugar posible; "end" cierra):
//   Monster  Map  X  Y  Dir  Segundos
void CMonsterMove::Load(const char* path)
{
	CReadScript* lpReadScript = new CReadScript;

	if (lpReadScript == NULL)
	{
		ErrorMessageBox(READ_SCRIPT_ALLOC_ERROR, path);
		return;
	}

	if (!lpReadScript->Load(path))
	{
		ErrorMessageBox(READ_SCRIPT_FILE_ERROR, path);
		delete lpReadScript;
		return;
	}

	this->Clear();
	this->m_Info.clear();

	try
	{
		while (true)
		{
			eTokenResult token = lpReadScript->GetToken();

			if (token == TOKEN_END || token == TOKEN_END_SECTION)
			{
				break;
			}

			MONSTER_MOVE_SPAWN spawn;
			spawn.Index = lpReadScript->GetNumber();
			spawn.Map = lpReadScript->GetAsNumber();
			spawn.X = lpReadScript->GetAsNumber();
			spawn.Y = lpReadScript->GetAsNumber();
			spawn.Dir = lpReadScript->GetAsNumber();
			spawn.Time = lpReadScript->GetAsNumber();

			MONSTER_MOVE_INFO& info = this->m_Info[spawn.Index];

			if (info.Spawns.empty())
			{
				info.MonsterIndex = -1;
				info.NextMove = 0;
			}

			info.Spawns.push_back(spawn);
		}
	}
	catch (...)
	{
		ErrorMessageBox(lpReadScript->GetError());
	}

	delete lpReadScript;
}

void CMonsterMove::Clear()
{
	for (auto& it : this->m_Info)
	{
		if (OBJECT_RANGE(it.second.MonsterIndex) != 0 && gObj[it.second.MonsterIndex].Class == it.first)
		{
			gObjDel(it.second.MonsterIndex);
		}

		it.second.MonsterIndex = -1;
		it.second.NextMove = 0;
	}
}

void CMonsterMove::Spawn(MONSTER_MOVE_INFO& info)
{
	// El slot pudo pasar a otro objeto: sólo se borra si sigue siendo este monstruo.
	if (OBJECT_RANGE(info.MonsterIndex) != 0 && gObj[info.MonsterIndex].Class == info.Spawns[0].Index)
	{
		gObjDel(info.MonsterIndex);
	}

	info.MonsterIndex = -1;

	CRandomManager RandomManager;

	for (int n = 0; n < (int)info.Spawns.size(); n++)
	{
		RandomManager.AddElement(n, 1);
	}

	int choice = 0;

	if (RandomManager.GetRandomElement(&choice) == 0)
	{
		return;
	}

	const MONSTER_MOVE_SPAWN& spawn = info.Spawns[choice];

	// Si no se puede crear se reintenta en un minuto.
	info.NextMove = GetTickCount() + 60000;

	int index = gObjAddMonster(spawn.Map);

	if (OBJECT_RANGE(index) == 0)
	{
		return;
	}

	LPOBJ lpObj = &gObj[index];

	lpObj->PosNum = -1;
	lpObj->X = spawn.X;
	lpObj->Y = spawn.Y;
	lpObj->TX = spawn.X;
	lpObj->TY = spawn.Y;
	lpObj->OldX = spawn.X;
	lpObj->OldY = spawn.Y;
	lpObj->StartX = (BYTE)spawn.X;
	lpObj->StartY = (BYTE)spawn.Y;
	lpObj->Dir = (BYTE)spawn.Dir;
	lpObj->Map = spawn.Map;

	if (gObjSetMonster(index, spawn.Index) == 0)
	{
		gObjDel(index);
		return;
	}

	info.MonsterIndex = index;
	info.NextMove = GetTickCount() + (DWORD)spawn.Time * 1000;

	LogAdd(LOG_BLACK, "[MonsterMove] %d aparece en el mapa %d (%d, %d)", spawn.Index, spawn.Map, spawn.X, spawn.Y);
}

void CMonsterMove::MainProc()
{
	if ((GetTickCount() - this->m_TickCount) < 1000)
	{
		return;
	}

	this->m_TickCount = GetTickCount();

	for (auto& it : this->m_Info)
	{
		MONSTER_MOVE_INFO& info = it.second;

		if (info.Spawns.empty())
		{
			continue;
		}

		if (info.NextMove == 0 || (int)(GetTickCount() - info.NextMove) >= 0)
		{
			this->Spawn(info);
		}
	}
}

#endif
