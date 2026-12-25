#include "stdafx.h"
#include "MapItem.h"
#include "BloodCastle.h"
#include "ServerInfo.h"

CMapItem::CMapItem()
{

}

CMapItem::~CMapItem()
{

}

void CMapItem::Init()
{
	this->m_State = OBJECT_EMPTY;

	// El slot se reusa: sin esto un drop heredaría el color del item anterior.
	this->m_Glow = ITEM_GLOW_NONE;

	// Y la opcion de set (0.99): un drop comun no puede salir ancient.
	this->m_SetOption = 0;

#if MU_VERSION >= MU_VERSION_099
	// Lo mismo con la mascota: la que cae al piso se guardó antes por serial
	// y se vuelve a pedir al levantarla (DarkLordPet.h).
	this->m_PetLevel = 1;

	this->m_PetExp = 0;

	this->m_PetLoaded = 0;
#endif
}

void CMapItem::CreateItem(int index, int level, int x, int y, float dur, BYTE SkillOption, BYTE LuckOption, BYTE AddOption, BYTE ExceOption, DWORD serial, BYTE SetOption)
{
	this->Init();

	this->m_Level = level;

	this->m_Durability = dur;

	this->m_SetOption = SetOption;

	this->Convert(index, SkillOption, LuckOption, AddOption, ExceOption);

	this->m_X = x;

	this->m_Y = y;

	this->m_Live = 1;

	this->m_Give = 0;

	this->m_State = OBJECT_CREATE;

	this->m_Time = GetTickCount() + (gServerInfo.m_ItemDropTime * 1000);

	this->m_LootTime = GetTickCount() + (gServerInfo.m_ItemDropTime * 500);

	this->m_Serial = serial;
}

void CMapItem::DropCreateItem(int index, int level, int x, int y, float dur, BYTE SkillOption, BYTE LuckOption, BYTE AddOption, BYTE ExceOption, DWORD serial, BYTE SetOption)
{
	this->Init();

	this->m_Level = level;

	this->m_Durability = dur;

	this->m_SetOption = SetOption;

	this->Convert(index, SkillOption, LuckOption, AddOption, ExceOption);

	this->m_X = x;

	this->m_Y = y;

	this->m_Live = 1;

	this->m_Give = 0;

	this->m_State = OBJECT_CREATE;

	this->m_Time = GetTickCount() + (gServerInfo.m_ItemDropTime * 1000);

	this->m_LootTime = GetTickCount() + (gServerInfo.m_ItemDropTime * 500);

	this->m_Serial = serial;
}