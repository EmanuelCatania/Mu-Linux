#include "stdafx.h"
#include "SkillManager.h"
#include "DarkLordSkill.h"
#include "GameMath.h"
#include "Attack.h"
#include "EffectManager.h"
#include "Fruit.h"
#include "Guild.h"
#include "ItemManager.h"
#include "Log.h"
#include "Map.h"
#include "ReadScript.h"
#include "Message.h"
#include "Monster.h"
#include "Move.h"
#include "Notice.h"
#include "ObjectManager.h"
#include "Party.h"
#include "Quest.h"
#include "ServerInfo.h"
#include "PacketTrace.h"
#include "SkillHitBox.h"
#include "Util.h"
#include "Viewport.h"

CSkillManager gSkillManager;

CSkillManager::CSkillManager()
{
	this->m_SkillInfo.clear();
}

CSkillManager::~CSkillManager()
{

}

void CSkillManager::Load(const char* path)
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

	this->m_SkillInfo.clear();

	try
	{
		eTokenResult token;

		while (true)
		{
			token = lpReadScript->GetToken();

			if (token == TOKEN_END || token == TOKEN_END_SECTION)
			{
				break;
			}

			SKILL_INFO info;

			info.Index = lpReadScript->GetNumber();

			strcpy_s(info.Name, lpReadScript->GetAsString());

			info.Damage = lpReadScript->GetAsNumber();

			info.Mana = lpReadScript->GetAsNumber();

			info.BP = lpReadScript->GetAsNumber();

			info.Range = lpReadScript->GetAsNumber();

			info.Radio = lpReadScript->GetAsNumber();

			info.Delay = lpReadScript->GetAsNumber();

			info.Type = lpReadScript->GetAsNumber();

			info.Effect = lpReadScript->GetAsNumber();

			info.RequireLevel = lpReadScript->GetAsNumber();

			info.RequireEnergy = lpReadScript->GetAsNumber();

			char rest[128];

			ReadClassColumns(lpReadScript, info.RequireClass, rest, sizeof(rest));

			// 0.99: liderazgo que pide el skill.
			info.RequireLeadership = 0;

			CReadScript::TakeNamedColumn(rest, "ReqLead", &info.RequireLeadership);

			this->m_SkillInfo.insert(std::pair<int, SKILL_INFO>(info.Index, info));
		}
	}
	catch (...)
	{
		ErrorMessageBox(lpReadScript->GetError());
	}

	delete lpReadScript;
}

bool CSkillManager::GetInfo(int index, SKILL_INFO* lpInfo)
{
	std::map<int, SKILL_INFO>::iterator it = this->m_SkillInfo.find(index);

	if (it == this->m_SkillInfo.end())
	{
		return false;
	}
	else
	{
		(*lpInfo) = it->second;

		return true;
	}
}

int CSkillManager::GetSkillDamage(int index)
{
	std::map<int, SKILL_INFO>::iterator it = this->m_SkillInfo.find(index);

	if (it == this->m_SkillInfo.end())
	{
		return -1;
	}
	else
	{
		return it->second.Damage;
	}
}

int CSkillManager::GetSkillMana(int index)
{
	std::map<int, SKILL_INFO>::iterator it = this->m_SkillInfo.find(index);

	if (it == this->m_SkillInfo.end())
	{
		return -1;
	}
	else
	{
		return it->second.Mana;
	}
}

int CSkillManager::GetSkillBP(int index)
{
	std::map<int, SKILL_INFO>::iterator it = this->m_SkillInfo.find(index);

	if (it == this->m_SkillInfo.end())
	{
		return -1;
	}
	else
	{
		return it->second.BP;
	}
}

int CSkillManager::GetSkillType(int index)
{
	std::map<int, SKILL_INFO>::iterator it = this->m_SkillInfo.find(index);

	if (it == this->m_SkillInfo.end())
	{
		return -1;
	}
	else
	{
		return it->second.Type;
	}
}

int CSkillManager::GetSkillEffect(int index)
{
	std::map<int, SKILL_INFO>::iterator it = this->m_SkillInfo.find(index);

	if (it == this->m_SkillInfo.end())
	{
		return -1;
	}
	else
	{
		return it->second.Effect;
	}
}

// Primer skill que produce el efecto (para el ícono de la barra de buffs).
int CSkillManager::GetEffectSkill(int effect)
{
	for (std::map<int, SKILL_INFO>::iterator it = this->m_SkillInfo.begin(); it != this->m_SkillInfo.end(); it++)
	{
		if (it->second.Effect == effect)
		{
			return it->first;
		}
	}

	return 0;
}

int CSkillManager::GetSkillAngle(int x, int y, int tx, int ty)
{
	float dx = (float)(x - tx);

	float dy = (float)(y - ty);

	float rad = atan2(dy, dx);

	int angle = (int)(((rad * 180) / 3.141592741012573) + 90);

	return ((angle < 0) ? (angle + 360) : angle);
}

int CSkillManager::GetSkillFrustrum(int* SkillFrustrumX, int* SkillFrustrumY, BYTE angle, int x, int y, float sx, float sy)
{
	vec3_t p[4];

	Vector(-sx, sy, 0.0f, p[0]);

	Vector(sx, sy, 0.0f, p[1]);

	Vector(1, 0.0f, 0.0f, p[2]);

	Vector(-1, 0.0f, 0.0f, p[3]);

	vec3_t Angle;

	Vector(0.0f, 0.0f, (vec_t)((angle * 360) / 255), Angle);

	float Matrix[3][4];

	AngleMatrix(Angle, Matrix);

	vec3_t vFrustrum[4];

	for (int n = 0; n < 4; n++)
	{
		VectorRotate(p[n], Matrix, vFrustrum[n]);

		SkillFrustrumX[n] = (int)vFrustrum[n][0] + x;

		SkillFrustrumY[n] = (int)vFrustrum[n][1] + y;
	}

	return 1;
}

int CSkillManager::GetSkillNumber(int index, int level)
{
	index = gItemManager.GetBehavior(index); // 0.97.20: un pergamino agregado enseña el skill del que imita

	if (index >= GET_ITEM(15, 0) && index <= GET_ITEM(15, 15))
	{
		return (GET_ITEM_SUB(index) + 1);
	}

#if MU_VERSION >= MU_VERSION_098
	// 0.97.12: pergaminos de Decay, Ice Storm y Nova.
	if (index >= GET_ITEM(15, 16) && index <= GET_ITEM(15, 18))
	{
		return (SKILL_DECAY + GET_ITEM_SUB(index) - 16);
	}
#endif

	switch (index)
	{
		case GET_ITEM(12, 7):
		{
			return SKILL_TWISTING_SLASH;
		}

		case GET_ITEM(12, 8):
		{
			return SKILL_HEAL;
		}

		case GET_ITEM(12, 9):
		{
			return SKILL_GREATER_DEFENSE;
		}

		case GET_ITEM(12, 10):
		{
			return SKILL_GREATER_DAMAGE;
		}

		case GET_ITEM(12, 11):
		{
			return CSkillManager::SummonSkillFromOrbLevel(level);
		}

		case GET_ITEM(12, 12):
		{
			return SKILL_RAGEFUL_BLOW;
		}

		case GET_ITEM(12, 13):
		{
			return SKILL_IMPALE;
		}

		case GET_ITEM(12, 14):
		{
			return SKILL_GREATER_LIFE;
		}

		case GET_ITEM(12, 16):
		{
			return SKILL_FIRE_SLASH;
		}

		case GET_ITEM(12, 17):
		{
			return SKILL_PENETRATION;
		}

		case GET_ITEM(12, 18):
		{
			return SKILL_ICE_ARROW;
		}

		case GET_ITEM(12, 19):
		{
			return SKILL_DEATH_STAB;
		}

#if MU_VERSION >= MU_VERSION_099
		// Pergaminos del Dark Lord.
		case GET_ITEM(12, 21):
		{
			return SKILL_FIRE_BURST;
		}

		case GET_ITEM(12, 22):
		{
			return SKILL_SUMMON_PARTY;
		}

		case GET_ITEM(12, 23):
		{
			return SKILL_CRITICAL_DAMAGE;
		}

		case GET_ITEM(12, 24):
		{
			return SKILL_ELECTRIC_SPIKE;
		}
#endif
	}

	return -1;
}

bool CSkillManager::CheckSkillMana(LPOBJ lpObj, int index)
{
	SKILL_INFO SkillInfo;

	if (!this->GetInfo(index, &SkillInfo))
	{
		return false;
	}

	if (lpObj->Mana < ((SkillInfo.Mana * lpObj->MPConsumptionRate) / 100))
	{
		return false;
	}
	else
	{
		return true;
	}
}

bool CSkillManager::CheckSkillBP(LPOBJ lpObj, int index)
{
	SKILL_INFO SkillInfo;

	if (!this->GetInfo(index, &SkillInfo))
	{
		return false;
	}

	if (lpObj->BP < ((SkillInfo.BP * lpObj->BPConsumptionRate) / 100))
	{
		return false;
	}
	else
	{
		return true;
	}
}

bool CSkillManager::CheckSkillRange(int index, int x, int y, int tx, int ty)
{
	SKILL_INFO SkillInfo;

	if (!this->GetInfo(index, &SkillInfo))
	{
		return false;
	}

	if (SkillInfo.Range == 0)
	{
		return false;
	}

	if ((int)sqrt(pow((float)(x - tx), 2) + pow((float)(y - ty), 2)) <= SkillInfo.Range)
	{
		return true;
	}
	else
	{
		return false;
	}
}

int CSkillManager::GetSkillRadio(int index)
{
	SKILL_INFO SkillInfo;

	return this->GetInfo(index, &SkillInfo) ? SkillInfo.Radio : -1;
}

bool CSkillManager::CheckSkillRadio(int index, int x, int y, int tx, int ty)
{
	SKILL_INFO SkillInfo;

	if (!this->GetInfo(index, &SkillInfo))
	{
		return false;
	}

	if (SkillInfo.Radio == 0)
	{
		return false;
	}

	if ((int)sqrt(pow((float)(x - tx), 2) + pow((float)(y - ty), 2)) <= SkillInfo.Radio)
	{
		return true;
	}
	else
	{
		return false;
	}
}

bool CSkillManager::CheckSkillFrustrum(int* SkillFrustrumX, int* SkillFrustrumY, int x, int y)
{
	for (int n = 0, i = 3; n < 4; i = n, n++)
	{
		if ((((SkillFrustrumX[n] - x) * (SkillFrustrumY[i] - y)) - ((SkillFrustrumX[i] - x) * (SkillFrustrumY[n] - y))) < 0)
		{
			return false;
		}
	}

	return true;
}

bool CSkillManager::CheckSkillDelay(LPOBJ lpObj, int index)
{
	SKILL_INFO SkillInfo;

	if (!this->GetInfo(index, &SkillInfo))
	{
		return false;
	}

	if ((GetTickCount() - lpObj->SkillDelay[index]) < ((DWORD)SkillInfo.Delay))
	{
		return false;
	}

	lpObj->SkillDelay[index] = GetTickCount();

	return true;
}

bool CSkillManager::CheckSkillTarget(LPOBJ lpObj, int aIndex, int bIndex, int type)
{
	if (OBJECT_RANGE(aIndex) == 0)
	{
		return false;
	}

	if (type == OBJECT_NPC)
	{
		return false;
	}

	if (gObj[aIndex].Live == 0 || gObj[aIndex].State != OBJECT_PLAYING || gObj[aIndex].Teleport != 0)
	{
		return false;
	}

	if (lpObj->Type == OBJECT_MONSTER && type == OBJECT_USER)
	{
		return true;
	}

	if (aIndex == bIndex)
	{
		return true;
	}

	int SummonIndex = aIndex;

	if (type == OBJECT_MONSTER)
	{
		if ((gObj[aIndex].Class >= 100 && gObj[aIndex].Class <= 110)) // Trap
		{
			return false;
		}

		if (OBJECT_RANGE(gObj[aIndex].SummonIndex) == false)
		{
			return true;
		}
		else
		{
			SummonIndex = gObj[aIndex].SummonIndex;
		}
	}

	if (gGuild.GuildWarStateCheck(lpObj, &gObj[SummonIndex]) != false)
	{
		return true;
	}

	return false;
}

bool CSkillManager::CheckSkillRequireLevel(LPOBJ lpObj, int index)
{
	SKILL_INFO SkillInfo;

	if (!this->GetInfo(index, &SkillInfo))
	{
		return false;
	}

	if (lpObj->Level >= SkillInfo.RequireLevel)
	{
		return true;
	}
	else
	{
		return false;
	}
}

bool CSkillManager::CheckSkillRequireEnergy(LPOBJ lpObj, int index)
{
	SKILL_INFO SkillInfo;

	if (!this->GetInfo(index, &SkillInfo))
	{
		return false;
	}

	if ((lpObj->Energy + lpObj->AddEnergy) >= SkillInfo.RequireEnergy)
	{
		return true;
	}
	else
	{
		return false;
	}
}

bool CSkillManager::CheckSkillRequireLeadership(LPOBJ lpObj, int index)
{
	SKILL_INFO SkillInfo;

	if (!this->GetInfo(index, &SkillInfo))
	{
		return false;
	}

	return (lpObj->Leadership >= SkillInfo.RequireLeadership);
}

bool CSkillManager::CheckSkillRequireClass(LPOBJ lpObj, int index)
{
	SKILL_INFO SkillInfo;

	if (!this->GetInfo(index, &SkillInfo))
	{
		return false;
	}

	if (CHECK_RANGE(lpObj->Class, MAX_CLASS) == 0)
	{
		return false;
	}

	if (SkillInfo.RequireClass[lpObj->Class] == 0)
	{
		return false;
	}

	if ((lpObj->ChangeUp + 1) >= SkillInfo.RequireClass[lpObj->Class])
	{
		return true;
	}
	else
	{
		return false;
	}
}

bool CSkillManager::CheckSkillRequireWeapon(LPOBJ lpObj, int index)
{
	if (index != SKILL_DEFENSE && index != SKILL_FALLING_SLASH && index != SKILL_LUNGE && index != SKILL_UPPERCUT && index != SKILL_CYCLONE && index != SKILL_SLASH && index != SKILL_TRIPLE_SHOT && index != SKILL_FIRE_BREATH && index != SKILL_POWER_SLASH
#if MU_VERSION >= MU_VERSION_099
		&& index != SKILL_EARTHSHAKE // lo da el Dark Horse
#endif
		)
	{
		return true;
	}

	for (int n = 0; n < INVENTORY_WEAR_SIZE; n++)
	{
		if (lpObj->Inventory[n].IsItem() != 0)
		{
			if (lpObj->Inventory[n].m_SkillOption != 0)
			{
				if (lpObj->Inventory[n].GetItemSkill() == index)
				{
					return true;
				}
			}
		}
	}

	return false;
}

int CSkillManager::AddSkillWeapon(LPOBJ lpObj, int index, int level)
{
#if MU_VERSION >= MU_VERSION_099
	// Force Wave no es un skill de la lista: es el Force del Dark Lord cuando
	// lleva un cetro con skill (DarkLordSkill.cpp).  Ni Webzen ni el cliente
	// lo muestran como skill propio.
	if (index == SKILL_FORCE_WAVE)
	{
		return 0;
	}
#endif

	int slot = 0;

	if ((slot = this->AddSkill(lpObj, index, level)) >= 0)
	{
		this->GCSkillAddSend(lpObj->Index, slot, index, (BYTE)level);
		
		return 1;
	}
	else
	{
		return 0;
	}
}

int CSkillManager::DelSkillWeapon(LPOBJ lpObj, int index, int level)
{
#if MU_VERSION >= MU_VERSION_099
	if (index == SKILL_FORCE_WAVE)
	{
		return 0;
	}
#endif

	int slot = 0, count = 0;

	for (int n = 0; n < INVENTORY_WEAR_SIZE; n++)
	{
		if (lpObj->Inventory[n].IsItem() != 0)
		{
			if (lpObj->Inventory[n].m_SkillOption != 0)
			{
				if (lpObj->Inventory[n].GetItemSkill() == index)
				{
					count++;
				}
			}
		}
	}

	if (count == 1 && (slot = this->DelSkill(lpObj, index)) >= 0)
	{
		this->GCSkillDelSend(lpObj->Index, slot, index, (BYTE)level);
		
		return 1;
	}
	else
	{
		return 0;
	}
}

int CSkillManager::AddSkill(LPOBJ lpObj, int index, int level)
{
	if (lpObj->Type == OBJECT_USER && (!this->CheckSkillRequireLevel(lpObj, index) || !this->CheckSkillRequireEnergy(lpObj, index) || !this->CheckSkillRequireLeadership(lpObj, index) || !this->CheckSkillRequireClass(lpObj, index)))
	{
		return -1;
	}

	if (this->GetSkill(lpObj, index) != 0)
	{
		return -1;
	}

	for (int n = 0; n < MAX_SKILL_LIST; n++)
	{
		if (lpObj->Skill[n].IsSkill() == 0)
		{
			return ((lpObj->Skill[n].Set(index, level) == 0) ? -1 : n);
		}
	}

	return -1;
}

int CSkillManager::DelSkill(LPOBJ lpObj, int index)
{
	for (int n = 0; n < MAX_SKILL_LIST; n++)
	{
		if (lpObj->Skill[n].IsSkill() != 0)
		{
			if (lpObj->Skill[n].m_index == index)
			{
				lpObj->Skill[n].Clear();

				return n;
			}
		}
	}

	return -1;
}

CSkill* CSkillManager::GetSkill(LPOBJ lpObj, int index)
{
#if MU_VERSION >= MU_VERSION_098
	index = ((index == SKILL_NOVA_START) ? SKILL_NOVA : index);
#endif

	for (int n = 0; n < MAX_SKILL_LIST; n++)
	{
		if (lpObj->Skill[n].IsSkill() != 0)
		{
			if (lpObj->Skill[n].m_index == index || lpObj->Skill[n].m_skill == index)
			{
				return &lpObj->Skill[n];
			}
		}
	}

	return 0;
}

bool CSkillManager::ConvertSkillByte(CSkill* lpSkill, BYTE* lpMsg)
{
	BYTE index = (((lpMsg[0] == 0xFF && lpMsg[2] == 0x00) ? 0xFF : lpMsg[2]), lpMsg[0]);

	if (index == 0xFF)
	{
		return 0;
	}

	lpSkill->m_level = lpMsg[1];

	lpSkill->m_skill = index;

	lpSkill->m_index = index;

	return 1;
}

void CSkillManager::SkillByteConvert(BYTE* lpMsg, CSkill* lpSkill)
{
	lpMsg[0] = lpSkill->m_skill;

	lpMsg[1] = lpSkill->m_level << 3;

	lpMsg[2] = 0;
}

void CSkillManager::UseAttackSkill(int aIndex, int bIndex, CSkill* lpSkill)
{
	LPOBJ lpObj = &gObj[aIndex];

	if (lpObj->Type == OBJECT_USER && !this->CheckSkillRequireWeapon(lpObj, lpSkill->m_skill))
	{
		return;
	}

	if (lpObj->Type == OBJECT_USER && lpSkill->m_skill == SKILL_TWISTING_SLASH && lpObj->Inventory[0].IsItem() == 0)
	{
		return;
	}

#if MU_VERSION >= MU_VERSION_098
	// Cualquier skill durante la carga suelta Nova (5.2: UseAttackSkill).
	// Soltarla no cuesta nada: el maná y el AG se cobraron al empezar.
	if (lpObj->SkillNovaState != 0 && (lpSkill->m_skill == SKILL_NOVA || this->GetSkill(lpObj, SKILL_NOVA) != 0))
	{
		this->RunningSkill(aIndex, bIndex, this->GetSkill(lpObj, SKILL_NOVA), (BYTE)lpObj->X, (BYTE)lpObj->Y, 0);

		return;
	}

	if (lpSkill->m_skill == SKILL_NOVA)
	{
		return;
	}
#endif

	if (lpObj->Type != OBJECT_USER || (this->CheckSkillMana(lpObj, lpSkill->m_index) && this->CheckSkillBP(lpObj, lpSkill->m_index)))
	{
#if MU_VERSION >= MU_VERSION_098
		lpObj->ComboActive = this->CheckCombo(lpObj, lpSkill->m_skill);
		if (lpObj->ComboActive) this->GCSkillAttackSend(lpObj, SKILL_COMBO, aIndex, 1);
		const bool ran = this->RunningSkill(aIndex, bIndex, lpSkill, (BYTE)lpObj->X, (BYTE)lpObj->Y, 0);
		lpObj->ComboActive = false;
		if (ran && lpObj->Type == OBJECT_USER)
#else
		if (this->RunningSkill(aIndex, bIndex, lpSkill, (BYTE)lpObj->X, (BYTE)lpObj->Y, 0) && lpObj->Type == OBJECT_USER)
#endif
		{
			lpObj->Mana -= ((this->GetSkillMana(lpSkill->m_index) * lpObj->MPConsumptionRate) / 100);

			lpObj->BP -= ((this->GetSkillBP(lpSkill->m_index) * lpObj->BPConsumptionRate) / 100);

			GCManaSend(aIndex, 0xFF, (int)lpObj->Mana, lpObj->BP);
		}
	}
}

void CSkillManager::UseDurationSkillAttack(int aIndex, int bIndex, CSkill* lpSkill, BYTE x, BYTE y, BYTE dir, BYTE angle)
{
	LPOBJ lpObj = &gObj[aIndex];

	if (lpObj->Type == OBJECT_USER && !this->CheckSkillRequireWeapon(lpObj, lpSkill->m_skill))
	{
		return;
	}

	if (lpObj->Type == OBJECT_USER && lpSkill->m_skill == SKILL_TWISTING_SLASH && lpObj->Inventory[0].IsItem() == 0)
	{
		return;
	}

#if MU_VERSION >= MU_VERSION_098
	if (lpObj->SkillNovaState != 0 && this->GetSkill(lpObj, SKILL_NOVA) != 0)
	{
		this->RunningSkill(aIndex, 0, this->GetSkill(lpObj, SKILL_NOVA), x, y, 0);

		return;
	}
#endif

	this->GCDurationSkillAttackSend(lpObj, lpSkill->m_index, x, y, dir);

	if (lpObj->Type != OBJECT_USER || (this->CheckSkillMana(lpObj, lpSkill->m_index) && this->CheckSkillBP(lpObj, lpSkill->m_index)))
	{
#if MU_VERSION >= MU_VERSION_098
		lpObj->ComboActive = this->CheckCombo(lpObj, lpSkill->m_skill);
		if (lpObj->ComboActive) this->GCSkillAttackSend(lpObj, SKILL_COMBO, aIndex, 1);
		const bool ran = this->RunningSkill(aIndex, bIndex, lpSkill, x, y, angle);
		lpObj->ComboActive = false;
		if (ran && lpObj->Type == OBJECT_USER)
#else
		if (this->RunningSkill(aIndex, bIndex, lpSkill, x, y, angle) && lpObj->Type == OBJECT_USER)
#endif
		{
			lpObj->Mana -= ((this->GetSkillMana(lpSkill->m_index) * lpObj->MPConsumptionRate) / 100);

			lpObj->BP -= ((this->GetSkillBP(lpSkill->m_index) * lpObj->BPConsumptionRate) / 100);

			GCManaSend(aIndex, 0xFF, (int)lpObj->Mana, lpObj->BP);
		}
	}
}

bool CSkillManager::RunningSkill(int aIndex, int bIndex, CSkill* lpSkill, BYTE x, BYTE y, BYTE angle)
{
	LPOBJ lpObj = &gObj[aIndex];

	lpObj->ShieldDamageReductionTime = 0;

	switch (lpSkill->m_skill)
	{
		case SKILL_FLAME:
		{
			return this->MultiSkillAttack(aIndex, bIndex, lpSkill);
		}

		case SKILL_TWISTER:
		{
			return this->MultiSkillAttack(aIndex, bIndex, lpSkill);
		}

		case SKILL_EVIL_SPIRIT:
		{
			return this->MultiSkillAttack(aIndex, bIndex, lpSkill);
		}

		case SKILL_HELL_FIRE:
		{
			return this->MultiSkillAttack(aIndex, bIndex, lpSkill);
		}

		case SKILL_AQUA_BEAM:
		{
			return this->MultiSkillAttack(aIndex, bIndex, lpSkill);
		}

		case SKILL_BLAST:
		{
			return this->MultiSkillAttack(aIndex, bIndex, lpSkill);
		}

		case SKILL_INFERNO:
		{
			return this->MultiSkillAttack(aIndex, bIndex, lpSkill);
		}

		case SKILL_MANA_SHIELD:
		{
			return this->SkillManaShield(aIndex, bIndex, lpSkill);
		}

		case SKILL_DEFENSE:
		{
			return this->SkillDefense(aIndex, bIndex, lpSkill);
		}

		case SKILL_TRIPLE_SHOT:
		{
			return this->SkillTripleShot(aIndex, bIndex, lpSkill, angle);
		}

		case SKILL_HEAL:
		{
			return this->SkillHeal(aIndex, bIndex, lpSkill);
		}

		case SKILL_GREATER_DEFENSE:
		{
			return this->SkillGreaterDefense(aIndex, bIndex, lpSkill);
		}

		case SKILL_GREATER_DAMAGE:
		{
			return this->SkillGreaterDamage(aIndex, bIndex, lpSkill);
		}

		case SKILL_SUMMON1:
		{
			return this->SkillSummon(aIndex, bIndex, lpSkill);
		}

#if MU_VERSION >= MU_VERSION_098
		case SKILL_INFINITY_ARROW:
		{
			return this->SkillInfinityArrow(aIndex, bIndex, lpSkill);
		}

		case SKILL_DECAY:
		{
			return this->SkillDecay(aIndex, bIndex, lpSkill, x, y);
		}

		case SKILL_ICE_STORM:
		{
			return this->SkillIceStorm(aIndex, bIndex, lpSkill, x, y);
		}

		case SKILL_NOVA:
		{
			return this->SkillNova(aIndex, bIndex, lpSkill);
		}
#endif

		case SKILL_SUMMON2:
		{
			return this->SkillSummon(aIndex, bIndex, lpSkill);
		}

		case SKILL_SUMMON3:
		{
			return this->SkillSummon(aIndex, bIndex, lpSkill);
		}

		case SKILL_SUMMON4:
		{
			return this->SkillSummon(aIndex, bIndex, lpSkill);
		}

		case SKILL_SUMMON5:
		{
			return this->SkillSummon(aIndex, bIndex, lpSkill);
		}

		case SKILL_SUMMON6:
		{
			return this->SkillSummon(aIndex, bIndex, lpSkill);
		}

		case SKILL_SUMMON7:
		{
			return this->SkillSummon(aIndex, bIndex, lpSkill);
		}

		case SKILL_SUMMON8:
		{
			return this->SkillSummon(aIndex, bIndex, lpSkill);
		}

		case SKILL_SUMMON9:
		{
			return this->SkillSummon(aIndex, bIndex, lpSkill);
		}

		case SKILL_SUMMON10:
		{
			return this->SkillSummon(aIndex, bIndex, lpSkill);
		}

		case SKILL_SUMMON11:
		{
			return this->SkillSummon(aIndex, bIndex, lpSkill);
		}

		case SKILL_TWISTING_SLASH:
		{
			return this->SkillTwistingSlash(aIndex, bIndex, lpSkill);
		}

		case SKILL_RAGEFUL_BLOW:
		{
			return this->SkillRagefulBlow(aIndex, bIndex, lpSkill);
		}

		case SKILL_DEATH_STAB:
		{
			return this->SkillDeathStab(aIndex, bIndex, lpSkill);
		}

		case SKILL_IMPALE:
		{
			return this->MultiSkillAttack(aIndex, bIndex, lpSkill);
		}

		case SKILL_GREATER_LIFE:
		{
			return this->SkillGreaterLife(aIndex, bIndex, lpSkill);
		}

		case SKILL_MONSTER_AREA_ATTACK:
		{
			return this->SkillMonsterAreaAttack(aIndex, bIndex, lpSkill);
		}

		case SKILL_PENETRATION:
		{
			return this->MultiSkillAttack(aIndex, bIndex, lpSkill);
		}

		case SKILL_FIRE_SLASH:
		{
			return this->MultiSkillAttack(aIndex, bIndex, lpSkill);
			return this->SkillFireSlash(aIndex, bIndex, lpSkill);
		}

		case SKILL_POWER_SLASH:
		{
			return this->SkillPowerSlash(aIndex, bIndex, lpSkill, angle);
		}

#if MU_VERSION >= MU_VERSION_099
		case SKILL_FORCE:
		case SKILL_FORCE_WAVE:
		{
			return gDarkLordSkill.Force(aIndex, bIndex, lpSkill);
		}

		case SKILL_FIRE_BURST:
		{
			return gDarkLordSkill.FireBurst(aIndex, bIndex, lpSkill);
		}

		case SKILL_EARTHSHAKE:
		{
			return gDarkLordSkill.Earthshake(aIndex, bIndex, lpSkill);
		}

		case SKILL_SUMMON_PARTY:
		{
			return gDarkLordSkill.SummonParty(aIndex, lpSkill);
		}

		case SKILL_CRITICAL_DAMAGE:
		{
			return gDarkLordSkill.CriticalDamage(aIndex, lpSkill);
		}

		case SKILL_ELECTRIC_SPIKE:
		{
			return gDarkLordSkill.ElectricSpike(aIndex, bIndex, lpSkill, angle);
		}
#endif

		default:
		{
			return this->BasicSkillAttack(aIndex, bIndex, lpSkill);
		}
	}

	return false;
}

bool CSkillManager::BasicSkillAttack(int aIndex, int bIndex, CSkill* lpSkill)
{
	LPOBJ lpObj = &gObj[aIndex];

	if (OBJECT_RANGE(bIndex) == 0)
	{
		return true;
	}

	if (lpObj->Type == OBJECT_USER && !this->CheckSkillRange(lpSkill->m_index, lpObj->X, lpObj->Y, gObj[bIndex].X, gObj[bIndex].Y))
	{
		return false;
	}

	gAttack.Attack(lpObj, &gObj[bIndex], lpSkill, true, 0, 0);

	return true;
}

bool CSkillManager::MultiSkillAttack(int aIndex, int bIndex, CSkill* lpSkill)
{
	LPOBJ lpObj = &gObj[aIndex];

	if (lpObj->Type == OBJECT_USER)
	{
		// MultiSkillCount es el cupo de reportes de impacto (0x1D) que quedan
		// para este skill.  Cada casteo suma MULTI_SKILL_HITS_PER_CAST, hasta
		// MULTI_SKILL_HITS_MAX.  Antes se reiniciaba en 5 con cada 0x1E, pero
		// los proyectiles de un casteo (los espíritus de Evil Spirit, el rayo
		// de Aqua Beam) siguen pegando después del siguiente: sus impactos se
		// cobraban del cupo del último casteo y desde el sexto se descartaban,
		// casteando seguido y, sobre todo, al dejar de castear.
		if (lpObj->MultiSkillIndex == lpSkill->m_index)
		{
			int budget = lpObj->MultiSkillCount + MULTI_SKILL_HITS_PER_CAST;

			lpObj->MultiSkillCount = (budget > MULTI_SKILL_HITS_MAX) ? MULTI_SKILL_HITS_MAX : budget;
		}
		else
		{
			lpObj->MultiSkillCount = MULTI_SKILL_HITS_PER_CAST;
		}

		lpObj->MultiSkillIndex = lpSkill->m_index;

		lpObj->MultiSkillTime = GetTickCount();

		switch (lpSkill->m_skill)
		{
			case SKILL_FLAME:
			{
				this->BasicSkillAttack(aIndex, bIndex, lpSkill);

				break;
			}

			case SKILL_BLAST:
			{
				this->BasicSkillAttack(aIndex, bIndex, lpSkill);

				break;
			}

			case SKILL_IMPALE:
			{
				this->BasicSkillAttack(aIndex, bIndex, lpSkill);

				break;
			}

			case SKILL_FIRE_SLASH:
			{
				this->BasicSkillAttack(aIndex, bIndex, lpSkill);

				break;
			}
		}
	}
	else
	{
		switch (lpSkill->m_skill)
		{
			case SKILL_EVIL_SPIRIT:
			{
				this->SkillEvilSpirit(aIndex, bIndex, lpSkill);

				break;
			}
		}
	}

	return true;
}

bool CSkillManager::SkillChangeUse(int aIndex)
{
	LPOBJ lpObj = &gObj[aIndex];

	if (lpObj->Type != OBJECT_USER)
	{
		return false;
	}

	int change = -1;

	for (int n = 0; n < 2; n++)
	{
		CItem* Ring = &lpObj->Inventory[10 + n];

		if (Ring->IsItem() == 0 || Ring->m_Durability == 0 || change != -1)
		{
			continue;
		}

		if (Ring->GetKind() == GET_ITEM(13, 10)) // Transformation Ring
		{
			change = Ring->m_Level;
		}
	}

	switch (change)
	{
		case 0:
		{
			change = gServerInfo.m_TransformationRing1;

			break;
		}

		case 1:
		{
			change = gServerInfo.m_TransformationRing2;

			break;
		}

		case 2:
		{
			change = gServerInfo.m_TransformationRing3;

			break;
		}

		case 3:
		{
			change = gServerInfo.m_TransformationRing4;

			break;
		}

		case 4:
		{
			change = gServerInfo.m_TransformationRing5;

			break;
		}

		case 5:
		{
			change = gServerInfo.m_TransformationRing6;

			break;
		}
	}

	if (lpObj->Change == change)
	{
		return false;
	}
	else
	{
		lpObj->Change = change;

		return true;
	}
}

bool CSkillManager::SkillEvilSpirit(int aIndex, int bIndex, CSkill* lpSkill)
{
	LPOBJ lpObj = &gObj[aIndex];

	for (int n = 0; n < MAX_VIEWPORT; n++)
	{
		if (lpObj->VpPlayer2[n].state == VIEWPORT_NONE)
		{
			continue;
		}

		int index = lpObj->VpPlayer2[n].index;

		if (!this->CheckSkillTarget(lpObj, index, bIndex, lpObj->VpPlayer2[n].type))
		{
			continue;
		}

		if (!this->CheckSkillRadio(lpSkill->m_index, lpObj->X, lpObj->Y, gObj[index].X, gObj[index].Y))
		{
			continue;
		}

		gAttack.Attack(lpObj, &gObj[index], lpSkill, false, 0, 0);
	}

	return true;
}

bool CSkillManager::SkillManaShield(int aIndex, int bIndex, CSkill* lpSkill)
{
	LPOBJ lpTarget = &gObj[bIndex];

	// Chaos Castle: los buffs sólo sobre uno mismo (no hay party adentro).
	if (CC_MAP_RANGE(gObj[aIndex].Map) != 0 && aIndex != bIndex)
	{
		return false;
	}

	if (lpTarget->Type != OBJECT_USER && OBJECT_RANGE(lpTarget->SummonIndex) == false)
	{
		return false;
	}

	LPOBJ lpObj = &gObj[aIndex];

	if (lpObj->PartyNumber != lpTarget->PartyNumber)
	{
		return false;
	}

	if (!this->CheckSkillRange(lpSkill->m_index, lpObj->X, lpObj->Y, lpTarget->X, lpTarget->Y))
	{
		return false;
	}

	int value1 = gServerInfo.m_ManaShieldConstA + ((lpObj->Dexterity + lpObj->AddDexterity) / gServerInfo.m_ManaShieldConstB) + ((lpObj->Energy + lpObj->AddEnergy) / gServerInfo.m_ManaShieldConstC);

	value1 = ((value1 > gServerInfo.m_ManaShieldMaxRate) ? gServerInfo.m_ManaShieldMaxRate : value1);

	value1 = (value1 * ((lpTarget->Type == OBJECT_USER) ? gServerInfo.m_ManaShieldRate[lpTarget->Class] : 100)) / 100;

	int value2 = 0;

	int count = gServerInfo.m_ManaShieldTime;

	gEffectManager.AddEffect(lpTarget, 0, this->GetSkillEffect(lpSkill->m_index), count, value1, value2, 0, 0, aIndex);

	this->GCSkillAttackSend(lpObj, lpSkill->m_index, bIndex, 1);

	return true;
}

bool CSkillManager::SkillDefense(int aIndex, int bIndex, CSkill* lpSkill)
{
	LPOBJ lpObj = &gObj[aIndex];

	if (lpObj->Inventory[1].IsItem() != 0)
	{
		if (lpObj->Inventory[1].GetKind() >= GET_ITEM(6, 0) && lpObj->Inventory[1].GetKind() < GET_ITEM(7, 0))
		{
			if (lpObj->Inventory[1].m_SkillOption != 0)
			{
				lpObj->ShieldDamageReductionTime = GetTickCount();

				GCActionSend(lpObj, SKILL_DEFENSE, lpObj->Index, bIndex);

				return true;
			}
		}
	}

	return false;
}

bool CSkillManager::SkillTripleShot(int aIndex, int bIndex, CSkill* lpSkill, BYTE angle)
{
	LPOBJ lpObj = &gObj[aIndex];

	SKILL_INFO SkillInfo;

	if (!this->GetInfo(lpSkill->m_index, &SkillInfo))
	{
		return false;
	}

	int SkillFrustrumX[4], SkillFrustrumY[4];

	this->GetSkillFrustrum(SkillFrustrumX, SkillFrustrumY, angle, lpObj->X, lpObj->Y, (float)SkillInfo.Radio, (float)SkillInfo.Range);

	for (int n = 0; n < MAX_VIEWPORT; n++)
	{
		if (lpObj->VpPlayer2[n].state == VIEWPORT_NONE)
		{
			continue;
		}

		int index = lpObj->VpPlayer2[n].index;

		if (!this->CheckSkillTarget(lpObj, index, bIndex, lpObj->VpPlayer2[n].type))
		{
			continue;
		}

		if (!this->CheckSkillRange(lpSkill->m_index, lpObj->X, lpObj->Y, gObj[index].X, gObj[index].Y))
		{
			continue;
		}

		if (!this->CheckSkillFrustrum(SkillFrustrumX, SkillFrustrumY, gObj[index].X, gObj[index].Y))
		{
			continue;
		}

		gAttack.Attack(lpObj, &gObj[index], lpSkill, false, 0, 0);
	}

	return true;
}

bool CSkillManager::SkillHeal(int aIndex, int bIndex, CSkill* lpSkill)
{
	LPOBJ lpTarget = &gObj[bIndex];

	if (CC_MAP_RANGE(gObj[aIndex].Map) != 0 && aIndex != bIndex)
	{
		return false;
	}

	if (lpTarget->Type != OBJECT_USER && OBJECT_RANGE(lpTarget->SummonIndex) == false)
	{
		return false;
	}

	LPOBJ lpObj = &gObj[aIndex];

	if (!this->CheckSkillRange(lpSkill->m_index, lpObj->X, lpObj->Y, lpTarget->X, lpTarget->Y))
	{
		return false;
	}

	int value = gServerInfo.m_HealConstA + ((lpObj->Energy + lpObj->AddEnergy) / gServerInfo.m_HealConstB);

	if ((lpTarget->Life + value) > (lpTarget->MaxLife + lpTarget->AddLife))
	{
		lpTarget->Life = lpTarget->MaxLife + lpTarget->AddLife;
	}
	else
	{
		lpTarget->Life += value;
	}

	if (lpTarget->Type == OBJECT_USER)
	{
		GCLifeSend(bIndex, 0xFF, (int)lpTarget->Life);
	}

	if (lpTarget->Type == OBJECT_MONSTER && OBJECT_RANGE(lpTarget->SummonIndex) != false)
	{
		GCSummonLifeSend(lpTarget->SummonIndex, (int)lpTarget->Life, (int)lpTarget->MaxLife);
	}

	this->GCSkillAttackSend(lpObj, lpSkill->m_index, bIndex, 1);

	return true;
}

bool CSkillManager::SkillGreaterDefense(int aIndex, int bIndex, CSkill* lpSkill)
{
	LPOBJ lpTarget = &gObj[bIndex];

	if (CC_MAP_RANGE(gObj[aIndex].Map) != 0 && aIndex != bIndex)
	{
		return false;
	}

	if (lpTarget->Type != OBJECT_USER && OBJECT_RANGE(lpTarget->SummonIndex) == false)
	{
		return false;
	}

	LPOBJ lpObj = &gObj[aIndex];

	if (!this->CheckSkillRange(lpSkill->m_index, lpObj->X, lpObj->Y, lpTarget->X, lpTarget->Y))
	{
		return false;
	}

	int value = gServerInfo.m_GreaterDefenseConstA + ((lpObj->Energy + lpObj->AddEnergy) / gServerInfo.m_GreaterDefenseConstB);

	value = (value * ((lpTarget->Type == OBJECT_USER) ? gServerInfo.m_GreaterDefenseRate[lpTarget->Class] : 100)) / 100;

	int count = gServerInfo.m_GreaterDefenseTime;

	gEffectManager.AddEffect(lpTarget, 0, this->GetSkillEffect(lpSkill->m_index), count, (value * 2), 0, 0, 0, aIndex);

	this->GCSkillAttackSend(lpObj, lpSkill->m_index, bIndex, 1);

	return true;
}

bool CSkillManager::SkillGreaterDamage(int aIndex, int bIndex, CSkill* lpSkill)
{
	LPOBJ lpTarget = &gObj[bIndex];

	if (CC_MAP_RANGE(gObj[aIndex].Map) != 0 && aIndex != bIndex)
	{
		return false;
	}

	if (lpTarget->Type != OBJECT_USER && OBJECT_RANGE(lpTarget->SummonIndex) == false)
	{
		return false;
	}

	LPOBJ lpObj = &gObj[aIndex];

	if (!this->CheckSkillRange(lpSkill->m_index, lpObj->X, lpObj->Y, lpTarget->X, lpTarget->Y))
	{
		return false;
	}

	int value = gServerInfo.m_GreaterDamageConstA + ((lpObj->Energy + lpObj->AddEnergy) / gServerInfo.m_GreaterDamageConstB);

	value = (value * ((lpTarget->Type == OBJECT_USER) ? gServerInfo.m_GreaterDamageRate[lpTarget->Class] : 100)) / 100;

	int count = gServerInfo.m_GreaterDamageTime;

	gEffectManager.AddEffect(lpTarget, 0, this->GetSkillEffect(lpSkill->m_index), count, value, 0, 0, 0, aIndex);

	this->GCSkillAttackSend(lpObj, lpSkill->m_index, bIndex, 1);

	return true;
}

bool CSkillManager::SkillSummon(int aIndex, int bIndex, CSkill* lpSkill)
{
	LPOBJ lpObj = &gObj[aIndex];

	if (lpObj->Map == MAP_ICARUS || CC_MAP_RANGE(lpObj->Map) != 0)
	{
		return false;
	}

	// Mu-Linux: el monstruo sale de una tabla (orbe +0..+10 = skills 30..40).
	const int monsters[] = {
		gServerInfo.m_SummonMonster1, gServerInfo.m_SummonMonster2, gServerInfo.m_SummonMonster3,
		gServerInfo.m_SummonMonster4, gServerInfo.m_SummonMonster5, gServerInfo.m_SummonMonster6,
		gServerInfo.m_SummonMonster7, gServerInfo.m_SummonMonster8, gServerInfo.m_SummonMonster9,
		gServerInfo.m_SummonMonster10, gServerInfo.m_SummonMonster11,
	};

	const int slot = CSkillManager::SummonSlotFromSkill(lpSkill->m_index);

	if (slot < 0 || slot >= (int)(sizeof(monsters) / sizeof(monsters[0])) || monsters[slot] <= 0)
	{
		return false;
	}

	int monster = monsters[slot];

	if (OBJECT_RANGE(lpObj->SummonIndex) != 0)
	{
		gObjSummonKill(aIndex);

		GCSummonLifeSend(aIndex, 0, 1);

		return false;
	}

	int index = gObjAddSummon();

	if (OBJECT_RANGE(index) == 0)
	{
		return false;
	}

	lpObj->SummonIndex = index;

	LPOBJ lpSummon = &gObj[index];

	lpSummon->X = lpObj->X - 1;

	lpSummon->Y = lpObj->Y + 1;

	lpSummon->MTX = lpSummon->X;

	lpSummon->MTY = lpSummon->Y;

	lpSummon->Dir = 2;

	lpSummon->Map = lpObj->Map;

	gObjSetMonster(index, monster);

	lpSummon->SummonIndex = aIndex;

	lpSummon->Attribute = 100;

	lpSummon->TargetNumber = -1;

	lpSummon->ActionState.Attack = 0;

	lpSummon->ActionState.Emotion = 0;

	lpSummon->ActionState.EmotionCount = 0;

	lpSummon->PathCount = 0;

	lpSummon->MoveRange = 15;

	// Mu-Linux: la invocación escala con la elfa.  En el original quedaba con
	// los stats planos de Monster.txt y a nivel alto no servía.
	// Rate = SummonConstA + Energy / SummonConstB + Level / SummonConstC
	//      + Reset * SummonResetRate (%), con tope SummonMaxRate.  El término de
	// resets compensa que el nivel vuelve a 1 al resetear.  Sube vida, daño, defensas y tasas de ataque y
	// defensa en ese porcentaje.
	int rate = gServerInfo.m_SummonConstA;

	if (gServerInfo.m_SummonConstB > 0)
	{
		rate += (lpObj->Energy + lpObj->AddEnergy) / gServerInfo.m_SummonConstB;
	}

	if (gServerInfo.m_SummonConstC > 0)
	{
		rate += lpObj->Level / gServerInfo.m_SummonConstC;
	}

	if (gServerInfo.m_SummonResetRate > 0 && lpObj->Reset > 0)
	{
		rate += lpObj->Reset * gServerInfo.m_SummonResetRate;
	}

	rate = ((rate > gServerInfo.m_SummonMaxRate) ? gServerInfo.m_SummonMaxRate : rate);

	if (rate > 0)
	{
		lpSummon->MaxLife += (lpSummon->MaxLife * rate) / 100;

		lpSummon->Life = lpSummon->MaxLife;

		lpSummon->ScriptMaxLife += (lpSummon->ScriptMaxLife * rate) / 100;

		lpSummon->PhysiDamageMin += (lpSummon->PhysiDamageMin * rate) / 100;

		lpSummon->PhysiDamageMax += (lpSummon->PhysiDamageMax * rate) / 100;

		lpSummon->Defense += (lpSummon->Defense * rate) / 100;

		lpSummon->MagicDefense += (lpSummon->MagicDefense * rate) / 100;

		lpSummon->AttackSuccessRate += (lpSummon->AttackSuccessRate * rate) / 100;

		lpSummon->DefenseSuccessRate += (lpSummon->DefenseSuccessRate * rate) / 100;
	}

	GCSummonLifeSend(lpSummon->SummonIndex, (int)lpSummon->Life, (int)lpSummon->MaxLife);

	return true;
}

bool CSkillManager::SkillTwistingSlash(int aIndex, int bIndex, CSkill* lpSkill)
{
	LPOBJ lpObj = &gObj[aIndex];

	for (int n = 0; n < MAX_VIEWPORT; n++)
	{
		if (lpObj->VpPlayer2[n].state == VIEWPORT_NONE)
		{
			continue;
		}

		int index = lpObj->VpPlayer2[n].index;

		if (!this->CheckSkillTarget(lpObj, index, bIndex, lpObj->VpPlayer2[n].type))
		{
			continue;
		}

		if (!this->CheckSkillRadio(lpSkill->m_index, lpObj->X, lpObj->Y, gObj[index].X, gObj[index].Y))
		{
			continue;
		}

		gAttack.Attack(lpObj, &gObj[index], lpSkill, false, 0, 0);
	}

	return true;
}

bool CSkillManager::SkillRagefulBlow(int aIndex, int bIndex, CSkill* lpSkill)
{
	LPOBJ lpObj = &gObj[aIndex];

	for (int n = 0; n < MAX_VIEWPORT; n++)
	{
		if (lpObj->VpPlayer2[n].state == VIEWPORT_NONE)
		{
			continue;
		}

		int index = lpObj->VpPlayer2[n].index;

		if (!this->CheckSkillTarget(lpObj, index, bIndex, lpObj->VpPlayer2[n].type))
		{
			continue;
		}

		if (!this->CheckSkillRadio(lpSkill->m_index, lpObj->X, lpObj->Y, gObj[index].X, gObj[index].Y))
		{
			continue;
		}

#if MU_VERSION >= MU_VERSION_098
		gObjAddAttackProcMsgSendDelay(lpObj, 50, index, 500, lpSkill->m_index, lpObj->ComboActive ? 1 : 0);
#else
		gObjAddAttackProcMsgSendDelay(lpObj, 50, index, 500, lpSkill->m_index, 0);
#endif
	}

	return true;
}

bool CSkillManager::SkillDeathStab(int aIndex, int bIndex, CSkill* lpSkill)
{
	LPOBJ lpObj = &gObj[aIndex];

	if (OBJECT_RANGE(bIndex) == 0)
	{
		return false;
	}

	LPOBJ lpTarget = &gObj[bIndex];

	if (!this->CheckSkillRange(lpSkill->m_index, lpObj->X, lpObj->Y, lpTarget->X, lpTarget->Y))
	{
		return false;
	}

	this->GCSkillAttackSend(lpObj, lpSkill->m_index, bIndex, 1);

	gAttack.Attack(lpObj, lpTarget, lpSkill, false, 0, 0);

	int angle = this->GetSkillAngle(lpObj->X, lpObj->Y, lpTarget->X, lpTarget->Y);

	int SkillFrustrumX[4], SkillFrustrumY[4];

	this->GetSkillFrustrum(SkillFrustrumX, SkillFrustrumY, angle, lpObj->X, lpObj->Y, 1.5f, 3.0f);

	for (int n = 0; n < MAX_VIEWPORT; n++)
	{
		if (lpObj->VpPlayer2[n].state == VIEWPORT_NONE)
		{
			continue;
		}

		if (lpObj->VpPlayer2[n].index == bIndex)
		{
			continue;
		}

		int index = lpObj->VpPlayer2[n].index;

		if (!this->CheckSkillTarget(lpObj, index, bIndex, lpObj->VpPlayer2[n].type))
		{
			continue;
		}

		if (!this->CheckSkillRadio(lpSkill->m_index, lpTarget->X, lpTarget->Y, gObj[index].X, gObj[index].Y))
		{
			continue;
		}

		if (!this->CheckSkillFrustrum(SkillFrustrumX, SkillFrustrumY, gObj[index].X, gObj[index].Y))
		{
			continue;
		}

		gAttack.Attack(lpObj, &gObj[index], lpSkill, false, 0, 0);
	}

	return true;
}

bool CSkillManager::SkillGreaterLife(int aIndex, int bIndex, CSkill* lpSkill)
{
	LPOBJ lpObj = &gObj[aIndex];

	if (lpObj->Type != OBJECT_USER)
	{
		return false;
	}

	int value1 = gServerInfo.m_GreaterLifeConstA + ((lpObj->Vitality + lpObj->AddVitality) / gServerInfo.m_GreaterLifeConstB) + ((lpObj->Energy + lpObj->AddEnergy) / gServerInfo.m_GreaterLifeConstC);

	value1 = ((value1 > gServerInfo.m_GreaterLifeMaxRate) ? gServerInfo.m_GreaterLifeMaxRate : value1);

	int value2 = 0;

	int value3 = 0;

	int count = gServerInfo.m_GreaterLifeTime;

	if (OBJECT_RANGE(lpObj->PartyNumber) == 0)
	{
		value1 = (value1 * ((lpObj->Type == OBJECT_USER) ? gServerInfo.m_GreaterLifeRate[lpObj->Class] : 100)) / 100;

		gEffectManager.AddEffect(lpObj, 0, this->GetSkillEffect(lpSkill->m_index), count, value1, value2, value3, 0, aIndex);

		this->GCSkillAttackSend(lpObj, lpSkill->m_index, aIndex, 1);
	}
	else
	{
		PARTY_INFO* lpParty = &gParty.m_PartyInfo[lpObj->PartyNumber];

		for (int n = 0; n < MAX_PARTY_USER; n++)
		{
			int index = lpParty->Index[n];

			if (OBJECT_RANGE(index) == 0)
			{
				continue;
			}

			if (!this->CheckSkillRadio(lpSkill->m_index, lpObj->X, lpObj->Y, gObj[index].X, gObj[index].Y))
			{
				continue;
			}

			value1 = (value1 * ((gObj[index].Type == OBJECT_USER) ? gServerInfo.m_GreaterLifeRate[gObj[index].Class] : 100)) / 100;

			gEffectManager.AddEffect(&gObj[index], 0, this->GetSkillEffect(lpSkill->m_index), count, value1, value2, value3, 0, aIndex);

			this->GCSkillAttackSend(lpObj, lpSkill->m_index, index, 1);
		}
	}

	return true;
}

bool CSkillManager::SkillMonsterAreaAttack(int aIndex, int bIndex, CSkill* lpSkill)
{
	LPOBJ lpObj = &gObj[aIndex];

	int count = 0;

	for (int n = 0; n < MAX_VIEWPORT; n++)
	{
		if (lpObj->VpPlayer2[n].state == VIEWPORT_NONE)
		{
			continue;
		}

		int index = lpObj->VpPlayer2[n].index;

		if (!this->CheckSkillTarget(lpObj, index, bIndex, lpObj->VpPlayer2[n].type))
		{
			continue;
		}

		if (!this->CheckSkillRadio(lpSkill->m_index, lpObj->X, lpObj->Y, gObj[index].X, gObj[index].Y))
		{
			continue;
		}

		gAttack.Attack(lpObj, &gObj[index], lpSkill, false, 0, 0);

		if (CHECK_SKILL_ATTACK_EXTENDED_COUNT(count) == 0)
		{
			break;
		}
	}

	return true;
}

bool CSkillManager::SkillFireSlash(int aIndex, int bIndex, CSkill* lpSkill)
{
	LPOBJ lpObj = &gObj[aIndex];

	for (int n = 0; n < MAX_VIEWPORT; n++)
	{
		if (lpObj->VpPlayer2[n].state == VIEWPORT_NONE)
		{
			continue;
		}

		int index = lpObj->VpPlayer2[n].index;

		if (!this->CheckSkillTarget(lpObj, index, bIndex, lpObj->VpPlayer2[n].type))
		{
			continue;
		}

		if (!this->CheckSkillRange(lpSkill->m_index, lpObj->X, lpObj->Y, gObj[index].X, gObj[index].Y))
		{
			continue;
		}

		if (!this->CheckSkillRadio(lpSkill->m_index, lpObj->X, lpObj->Y, gObj[index].X, gObj[index].Y))
		{
			continue;
		}

		gAttack.Attack(lpObj, &gObj[index], lpSkill, true, 0, 0);
	}

	return true;
}

bool CSkillManager::SkillPowerSlash(int aIndex, int bIndex, CSkill* lpSkill, BYTE angle)
{
	LPOBJ lpObj = &gObj[aIndex];

	SKILL_INFO SkillInfo;

	if (!this->GetInfo(lpSkill->m_index, &SkillInfo))
	{
		return false;
	}

	int SkillFrustrumX[4], SkillFrustrumY[4];

	this->GetSkillFrustrum(SkillFrustrumX, SkillFrustrumY, angle, lpObj->X, lpObj->Y, (float)SkillInfo.Radio, (float)SkillInfo.Range);

	for (int n = 0; n < MAX_VIEWPORT; n++)
	{
		if (lpObj->VpPlayer2[n].state == VIEWPORT_NONE)
		{
			continue;
		}

		int index = lpObj->VpPlayer2[n].index;

		if (!this->CheckSkillTarget(lpObj, index, bIndex, lpObj->VpPlayer2[n].type))
		{
			continue;
		}

		if (!this->CheckSkillRange(lpSkill->m_index, lpObj->X, lpObj->Y, gObj[index].X, gObj[index].Y))
		{
			continue;
		}

		if (!this->CheckSkillFrustrum(SkillFrustrumX, SkillFrustrumY, gObj[index].X, gObj[index].Y))
		{
			continue;
		}

		gAttack.Attack(lpObj, &gObj[index], lpSkill, false, 0, 0);
	}

	return true;
}

void CSkillManager::ApplyFireSlashEffect(LPOBJ lpObj, LPOBJ lpTarget, int skill, int damage)
{
	int value = gServerInfo.m_FireSlashConstA + ((lpObj->Strength + lpObj->AddStrength) / gServerInfo.m_FireSlashConstB);

	value = ((value > gServerInfo.m_FireSlashMaxRate) ? gServerInfo.m_FireSlashMaxRate : value);

	int count = gServerInfo.m_FireSlashTime;

	gEffectManager.AddEffect(lpTarget, 0, this->GetSkillEffect(skill), count, value, 0, 0, 0);
}

void CSkillManager::CGMultiSkillAttackRecv(PMSG_MULTI_SKILL_ATTACK_RECV* lpMsg, int aIndex, bool type)
{
	LPOBJ lpObj = &gObj[aIndex];

	if (gObjIsConnectedGS(aIndex) == 0)
	{
		return;
	}

	if (lpObj->Live == 0 || lpObj->Teleport != 0)
	{
		TRACE_REJECT(aIndex, 0x1D, -1, "skill %d: muerto o teletransportándose (Live=%d Teleport=%d)", lpMsg->skill, lpObj->Live, lpObj->Teleport);
		GCRejectSend(aIndex, 0x1D, REJECT_SKILL_STATE);
		return;
	}

	if (gMap[lpObj->Map].CheckAttr(lpObj->X, lpObj->Y, 1) != 0)
	{
		TRACE_REJECT(aIndex, 0x1D, -1, "skill %d: en zona segura (%d,%d)", lpMsg->skill, lpObj->X, lpObj->Y);
		GCRejectSend(aIndex, 0x1D, REJECT_SKILL_SAFE_ZONE);
		return;
	}

	int skill = lpMsg->skill;

	CSkill* lpSkill = 0;

	if (lpObj->Type == OBJECT_USER)
	{
		lpSkill = this->GetSkill(lpObj, skill);

		if (lpSkill == 0)
		{
			TRACE_REJECT(aIndex, 0x1D, -1, "skill %d: el personaje no lo tiene", skill);
			GCRejectSend(aIndex, 0x1D, REJECT_SKILL_NOT_LEARNED);
			return;
		}

		if (!this->CheckSkillDelay(lpObj, lpSkill->m_index))
		{
			TRACE_REJECT(aIndex, 0x1D, -1, "skill %d: delay del skill sin cumplir", skill);
			GCRejectSend(aIndex, 0x1D, REJECT_SKILL_DELAY);
			return;
		}

		if (!this->CheckSkillRequireClass(lpObj, lpSkill->m_index))
		{
			TRACE_REJECT(aIndex, 0x1D, -1, "skill %d: la clase no puede usarlo", skill);
			GCRejectSend(aIndex, 0x1D, REJECT_SKILL_CLASS);
			return;
		}
	}
	else
	{
		lpSkill = &lpObj->Skill[skill];

		if (lpSkill->IsSkill() == 0)
		{
			return;
		}
	}

	if (lpSkill->m_skill != SKILL_FLAME && lpSkill->m_skill != SKILL_TWISTER && lpSkill->m_skill != SKILL_EVIL_SPIRIT && lpSkill->m_skill != SKILL_HELL_FIRE && lpSkill->m_skill != SKILL_AQUA_BEAM && lpSkill->m_skill != SKILL_BLAST && lpSkill->m_skill != SKILL_INFERNO && lpSkill->m_skill != SKILL_TRIPLE_SHOT && lpSkill->m_skill != SKILL_TWISTING_SLASH && lpSkill->m_skill != SKILL_RAGEFUL_BLOW && lpSkill->m_skill != SKILL_DEATH_STAB && lpSkill->m_skill != SKILL_IMPALE && lpSkill->m_skill != SKILL_MONSTER_AREA_ATTACK && lpSkill->m_skill != SKILL_PENETRATION && lpSkill->m_skill != SKILL_FIRE_SLASH)
	{
		TRACE_REJECT(aIndex, 0x1D, -1, "skill %d: no es un skill de área", lpSkill->m_skill);
		return;
	}

	// Estos skills resuelven sus blancos dentro del 0x1E (SkillTripleShot con
	// el cono del ángulo, SkillTwistingSlash / SkillRagefulBlow /
	// SkillDeathStab con el radio) y no pasan por MultiSkillAttack, así que
	// nunca anotan MultiSkillIndex: el 0x1D que manda el cliente para ellos
	// sobra y siempre se descartó.  Llega por el impacto del efecto: en Triple
	// Shot, CreateArrows (0x474BD0) crea las flechas con Skill = 1,
	// CreateEffect (0x460DC0 L313) lo copia a `o->Kind`, y con Kind != 0 el
	// chequeo de colisión (sub_466440) reporta el blanco con un 0x1D.  Puede
	// llegar incluso antes que el 0x1E (medido con Twisting Slash).  Se ignora
	// sin avisarle al cliente, que si no muestra un rechazo por cada impacto.
	if (lpObj->Type == OBJECT_USER && SkillResolvesTargetsInDurationAttack(lpSkill->m_skill))
	{
		TRACE_NOTE(aIndex, 0x1D, -1, "skill %d: 0x1D del impacto, los blancos se resuelven en el 0x1E", lpSkill->m_skill);
		return;
	}

	if (lpObj->Type == OBJECT_USER && (lpObj->MultiSkillIndex == 0 || lpObj->MultiSkillIndex != lpSkill->m_index || lpObj->MultiSkillCount == 0 || (GetTickCount() - lpObj->MultiSkillTime) > MULTI_SKILL_HIT_WINDOW))
	{
		TRACE_REJECT(aIndex, 0x1D, -1, "skill %d: sin 0x1E previo, sin cupo o fuera de ventana (MultiSkillIndex=%d esperado=%d cupo=%d hace=%lu ms)", lpSkill->m_skill, lpObj->MultiSkillIndex, lpSkill->m_index, lpObj->MultiSkillCount, (unsigned long)(GetTickCount() - lpObj->MultiSkillTime));
		GCRejectSend(aIndex, 0x1D, REJECT_SKILL_SEQUENCE);
		return;
	}

	if (lpObj->Type == OBJECT_USER)
	{
		lpObj->MultiSkillCount--;
	}

	if (lpObj->Type == OBJECT_USER && lpSkill->m_skill == SKILL_TRIPLE_SHOT)
	{
		if (lpObj->Inventory[0].IsItem() == 0 || lpObj->Inventory[1].IsItem() == 0)
		{
			TRACE_REJECT(aIndex, 0x1D, -1, "Triple Shot: faltan arco o flechas");
			GCRejectSend(aIndex, 0x1D, REJECT_SKILL_NO_ARROWS);
			return;
		}

		if (lpObj->Inventory[0].GetKind() < GET_ITEM(4, 0) || lpObj->Inventory[0].GetKind() >= GET_ITEM(5, 0))
		{
			return;
		}

		if (lpObj->Inventory[1].GetKind() < GET_ITEM(4, 0) || lpObj->Inventory[1].GetKind() >= GET_ITEM(5, 0))
		{
			return;
		}
	}

	// Sin tope de 5 blancos por paquete: el cliente manda todos los que alcanzó
	// el skill. Sólo se acota a lo que realmente trae el paquete, y se descartan
	// los repetidos para que un blanco no reciba dos golpes del mismo paquete.
	int MaxCount = (lpMsg->header.size > sizeof(PMSG_MULTI_SKILL_ATTACK_RECV)) ? ((lpMsg->header.size - sizeof(PMSG_MULTI_SKILL_ATTACK_RECV)) / sizeof(PMSG_MULTI_SKILL_ATTACK)) : 0;

	lpMsg->count = ((lpMsg->count > MaxCount) ? MaxCount : lpMsg->count);

	// El ataque de área de los monstruos (type != 0) conserva su tope de 5
	// jugadores: quitarlo cambiaría el balance del lado de los monstruos.
	if (type != 0 && lpMsg->count > 5)
	{
		lpMsg->count = 5;
	}

	for (int n = 0; n < lpMsg->count; n++)
	{
		PMSG_MULTI_SKILL_ATTACK* lpInfo = (PMSG_MULTI_SKILL_ATTACK*)(((BYTE*)lpMsg) + sizeof(PMSG_MULTI_SKILL_ATTACK_RECV) + (sizeof(PMSG_MULTI_SKILL_ATTACK) * n));

		int bIndex = MAKE_NUMBERW(lpInfo->index[0], lpInfo->index[1]);

		if (OBJECT_RANGE(bIndex) == 0)
		{
			TRACE_REJECT(aIndex, 0x1D, -1, "skill %d: blanco %d fuera de rango de índices", lpSkill->m_skill, bIndex);
			continue;
		}

		bool repeated = false;

		for (int i = 0; i < n && !repeated; i++)
		{
			PMSG_MULTI_SKILL_ATTACK* lpPrev = (PMSG_MULTI_SKILL_ATTACK*)(((BYTE*)lpMsg) + sizeof(PMSG_MULTI_SKILL_ATTACK_RECV) + (sizeof(PMSG_MULTI_SKILL_ATTACK) * i));

			repeated = (MAKE_NUMBERW(lpPrev->index[0], lpPrev->index[1]) == bIndex);
		}

		if (repeated)
		{
			TRACE_REJECT(aIndex, 0x1D, -1, "skill %d: blanco %d repetido en el paquete", lpSkill->m_skill, bIndex);
			continue;
		}

		LPOBJ lpTarget = &gObj[bIndex];

		if (lpObj->Type == OBJECT_USER && !this->CheckSkillRadio(lpSkill->m_index, lpObj->X, lpObj->Y, lpTarget->X, lpTarget->Y))
		{
			TRACE_REJECT(aIndex, 0x1D, -1, "skill %d: blanco %d fuera de radio (yo %d,%d / blanco %d,%d / radio %d)", lpSkill->m_skill, bIndex, lpObj->X, lpObj->Y, lpTarget->X, lpTarget->Y, this->GetSkillRadio(lpSkill->m_index));
			continue;
		}

		// Fase 5: el blanco tiene que estar en el mismo mapa y sin una pared en
		// medio. El cliente ya lo filtra antes de mandarlo (Attack hace CheckWall,
		// 0x4830B0), pero la lista del 0x1D la arma el cliente y el server la
		// tomaba tal cual: se podía pegar a través de paredes.
		if (lpObj->Type == OBJECT_USER && gServerInfo.m_SkillLineCheck != 0 && (lpTarget->Map != lpObj->Map || gMap[lpObj->Map].CheckWall(lpObj->X, lpObj->Y, lpTarget->X, lpTarget->Y) == FALSE))
		{
			const char* mode = (gServerInfo.m_SkillLineCheck == 2) ? "" : " [observado]";

			gLog.Output(LOG_HACK, "[%s][%s] Skill %d: blanco %d tapado por una pared (yo %d,%d / blanco %d,%d)%s", lpObj->Account, lpObj->Name, lpSkill->m_skill, bIndex, lpObj->X, lpObj->Y, lpTarget->X, lpTarget->Y, mode);

			TRACE_REJECT(aIndex, 0x1D, -1, "skill %d: blanco %d sin linea de vision (yo %d,%d / blanco %d,%d)%s", lpSkill->m_skill, bIndex, lpObj->X, lpObj->Y, lpTarget->X, lpTarget->Y, mode);

			if (gServerInfo.m_SkillLineCheck == 2)
			{
				continue;
			}
		}

		if (type != 0 || lpSkill->m_skill == SKILL_FIRE_SLASH)
		{
			gAttack.Attack(lpObj, lpTarget, lpSkill, true, 0, 0);
		}
		else
		{
			gAttack.Attack(lpObj, lpTarget, lpSkill, false, 0, 0);
		}
	}
}

int CSkillManager::SummonSkillFromOrbLevel(int level)
{
	// +0..+6 = 30..36 (vanilla); +7..+10 = SKILL_SUMMON8..11 (Mu-Linux).
	return (level < 7) ? (SKILL_SUMMON1 + level) : (SKILL_SUMMON8 + level - 7);
}

int CSkillManager::SummonSlotFromSkill(int skill)
{
	if (skill >= SKILL_SUMMON1 && skill <= SKILL_SUMMON7)
	{
		return skill - SKILL_SUMMON1;
	}

	if (skill >= SKILL_SUMMON8 && skill <= SKILL_SUMMON11)
	{
		return 7 + skill - SKILL_SUMMON8;
	}

	return -1;
}

int CSkillManager::LegacySkillIndex(int Class, int skill)
{
#if MU_VERSION >= MU_VERSION_098
	// La 0.97 guardaba el orbe +7..+10 como 37..40, que ahora son Decay, Ice
	// Storm y Nova.  Sólo la elfa invoca y ella no puede aprender esos skills,
	// así que un 37..40 en una elfa es siempre una invocación vieja.
	if (Class == CLASS_FE && skill >= 37 && skill <= 40)
	{
		return SKILL_SUMMON8 + skill - 37;
	}
#else
	(void)Class;
#endif

	return skill;
}

#if MU_VERSION >= MU_VERSION_098
// Decay e Ice Storm (5.2 SkillDecay/SkillIceStorm): pegan a todo lo que esté
// a radio del punto apuntado, hasta 10 objetivos.  El efecto (veneno o
// lentitud) lo aplica CAttack::ApplySkillEffect.
static bool SkillAreaAtPoint(CSkillManager* self, int aIndex, int bIndex, CSkill* lpSkill, BYTE x, BYTE y)
{
	LPOBJ lpObj = &gObj[aIndex];

	if (!self->CheckSkillRange(lpSkill->m_index, lpObj->X, lpObj->Y, x, y))
	{
		return false;
	}

	int count = 0;

	for (int n = 0; n < MAX_VIEWPORT; n++)
	{
		if (lpObj->VpPlayer2[n].state == VIEWPORT_NONE)
		{
			continue;
		}

		int index = lpObj->VpPlayer2[n].index;

		if (!self->CheckSkillTarget(lpObj, index, bIndex, lpObj->VpPlayer2[n].type))
		{
			continue;
		}

		if (!self->CheckSkillRadio(lpSkill->m_index, x, y, gObj[index].X, gObj[index].Y))
		{
			continue;
		}

		gAttack.Attack(lpObj, &gObj[index], lpSkill, false, 0, 0);

		if (++count >= 10)
		{
			break;
		}
	}

	return true;
}

// Infinity Arrow (5.2 CSkillManager::SkillInfinityArrow): buff propio de la
// elfa.  Mientras dura, DecreaseArrow no gasta flechas ni saetas.
bool CSkillManager::SkillInfinityArrow(int aIndex, int bIndex, CSkill* lpSkill)
{
	LPOBJ lpObj = &gObj[aIndex];

	if (lpObj->Type != OBJECT_USER || aIndex != bIndex)
	{
		return false;
	}

	int count = gServerInfo.m_InfinityArrowTime;

	gEffectManager.AddEffect(lpObj, 0, this->GetSkillEffect(lpSkill->m_index), count, 0, 0, 0, 0, aIndex);

	this->GCSkillAttackSend(lpObj, lpSkill->m_index, aIndex, 1);

	return true;
}

bool CSkillManager::SkillDecay(int aIndex, int bIndex, CSkill* lpSkill, BYTE x, BYTE y)
{
	return SkillAreaAtPoint(this, aIndex, bIndex, lpSkill, x, y);
}

bool CSkillManager::SkillIceStorm(int aIndex, int bIndex, CSkill* lpSkill, BYTE x, BYTE y)
{
	return SkillAreaAtPoint(this, aIndex, bIndex, lpSkill, x, y);
}

// Nova: C3:19 con 58 empieza la carga (cobra maná y AG), cada 500 ms se avisa
// el nivel con C1:BA y C3:19 con 40 la suelta.  Al nivel 12 se suelta sola.
bool CSkillManager::SkillNovaStart(int aIndex, CSkill* lpSkill)
{
	LPOBJ lpObj = &gObj[aIndex];

	if (lpObj->SkillNovaState != 0)
	{
		return false;
	}

	if (!this->CheckSkillMana(lpObj, lpSkill->m_index) || !this->CheckSkillBP(lpObj, lpSkill->m_index))
	{
		return false;
	}

	lpObj->Mana -= ((this->GetSkillMana(lpSkill->m_index) * lpObj->MPConsumptionRate) / 100);

	lpObj->BP -= ((this->GetSkillBP(lpSkill->m_index) * lpObj->BPConsumptionRate) / 100);

	GCManaSend(aIndex, 0xFF, (int)lpObj->Mana, lpObj->BP);

	lpObj->SkillNovaState = 1;

	lpObj->SkillNovaCount = 0;

	lpObj->SkillNovaTime = GetTickCount();

	this->GCSkillAttackSend(lpObj, SKILL_NOVA_START, aIndex, 1);

	return true;
}

// 0.98: combo del Dark Knight con la quest de la Dark Stone hecha (5.2 y
// SSeMU CComboSkill::CheckCombo).  Un skill básico (19..23) abre la cadena;
// dos de los de quest (41..43) distintos dentro de 3 segundos la cierran.
bool CSkillManager::CheckCombo(LPOBJ lpObj, int skill)
{
	if (lpObj->Type != OBJECT_USER || lpObj->Class != CLASS_DK || gQuest.CheckQuestListState(lpObj, 3, QUEST_FINISH) == 0)
	{
		return false;
	}

	const int type = (skill >= SKILL_FALLING_SLASH && skill <= SKILL_SLASH) ? 0 : ((skill >= SKILL_TWISTING_SLASH && skill <= SKILL_DEATH_STAB) ? 1 : -1);

	const auto reset = [lpObj]()
	{
		lpObj->ComboTime = 0;
		lpObj->ComboSkill[0] = 0xFFFF;
		lpObj->ComboSkill[1] = 0xFFFF;
		lpObj->ComboIndex = -1;
	};

	if (type == -1)
	{
		reset();
		return false;
	}

	if (type == 0)
	{
		lpObj->ComboTime = GetTickCount() + 3000;
		lpObj->ComboSkill[0] = (WORD)skill;
		lpObj->ComboIndex = 0;
		return false;
	}

	if ((int)(GetTickCount() - lpObj->ComboTime) > 0 || lpObj->ComboSkill[0] == 0xFFFF)
	{
		reset();
		return false;
	}

	if (lpObj->ComboIndex == 0)
	{
		lpObj->ComboTime = GetTickCount() + 3000;
		lpObj->ComboSkill[1] = (WORD)skill;
		lpObj->ComboIndex = 1;
		return false;
	}

	const bool combo = (lpObj->ComboIndex == 1 && lpObj->ComboSkill[1] != skill);
	reset();
	return combo;
}

bool CSkillManager::SkillNova(int aIndex, int bIndex, CSkill* lpSkill)
{
	LPOBJ lpObj = &gObj[aIndex];

	if (lpObj->SkillNovaState == 0)
	{
		return false;
	}

	lpObj->SkillNovaState = 0;

	lpObj->SkillNovaTime = 0;

	int count = 0;

	for (int n = 0; n < MAX_VIEWPORT; n++)
	{
		if (lpObj->VpPlayer2[n].state == VIEWPORT_NONE)
		{
			continue;
		}

		int index = lpObj->VpPlayer2[n].index;

		if (!this->CheckSkillTarget(lpObj, index, bIndex, lpObj->VpPlayer2[n].type))
		{
			continue;
		}

		if (!this->CheckSkillRadio(lpSkill->m_index, lpObj->X, lpObj->Y, gObj[index].X, gObj[index].Y))
		{
			continue;
		}

		gObjAddAttackProcMsgSendDelay(lpObj, 50, index, 600, lpSkill->m_index, 0);

		if (++count >= 20)
		{
			break;
		}
	}

	this->GCSkillAttackSend(lpObj, SKILL_NOVA, aIndex, 1);

	return true;
}

void CSkillManager::SkillNovaCheckTime(LPOBJ lpObj)
{
	if (lpObj->Type != OBJECT_USER || lpObj->SkillNovaState == 0)
	{
		return;
	}

	if ((GetTickCount() - lpObj->SkillNovaTime) < 500)
	{
		return;
	}

	lpObj->SkillNovaTime = GetTickCount();

	if ((++lpObj->SkillNovaCount) >= 12)
	{
		CSkill* lpSkill = this->GetSkill(lpObj, SKILL_NOVA);

		if (lpSkill != 0)
		{
			this->RunningSkill(lpObj->Index, 0, lpSkill, (BYTE)lpObj->X, (BYTE)lpObj->Y, 0);
		}
		else
		{
			lpObj->SkillNovaState = 0;
		}

		return;
	}

	PMSG_SKILL_NOVA_SEND pMsg;

	pMsg.header.set(0xBA, sizeof(pMsg));

	pMsg.index[0] = SET_NUMBERHB(lpObj->Index);

	pMsg.index[1] = SET_NUMBERLB(lpObj->Index);

	pMsg.type = SKILL_NOVA;

	pMsg.count = lpObj->SkillNovaCount;

	DataSend(lpObj->Index, (BYTE*)&pMsg, pMsg.header.size);

	MsgSendV2(lpObj, (BYTE*)&pMsg, pMsg.header.size);
}
#endif

void CSkillManager::CGSkillAttackRecv(PMSG_SKILL_ATTACK_RECV* lpMsg, int aIndex)
{
	if (gObjIsConnectedGS(aIndex) == 0)
	{
		return;
	}

	LPOBJ lpObj = &gObj[aIndex];

	if (lpObj->Live == 0 || lpObj->Teleport != 0)
	{
		return;
	}

	int bIndex = MAKE_NUMBERW(lpMsg->index[0], lpMsg->index[1]);

	if (OBJECT_RANGE(bIndex) == 0)
	{
		return;
	}

	LPOBJ lpTarget = &gObj[bIndex];

	if (gObjIsConnectedGS(bIndex) == 0)
	{
		return;
	}

	if (lpTarget->Live == 0)
	{
		return;
	}

	if (BC_MAP_RANGE(lpObj->Map) != 0 || DS_MAP_RANGE(lpObj->Map) != 0 || CC_MAP_RANGE(lpObj->Map) != 0)
	{
		//Enable buff skills in event maps
	}
	else if (gMap[lpObj->Map].CheckAttr(lpObj->X, lpObj->Y, 1) != 0 || gMap[lpTarget->Map].CheckAttr(lpTarget->X, lpTarget->Y, 1) != 0)
	{
		return;
	}

	int skill = lpMsg->skill;

	CSkill* lpSkill = 0;

	if (lpObj->Type == OBJECT_USER)
	{
		lpSkill = this->GetSkill(lpObj, skill);

		if (lpSkill == 0)
		{
			return;
		}

		if (!this->CheckSkillDelay(lpObj, lpSkill->m_index))
		{
			return;
		}

		if (!this->CheckSkillRequireClass(lpObj, lpSkill->m_index))
		{
			return;
		}
	}
	else
	{
		lpSkill = &lpObj->Skill[skill];

		if (lpSkill->IsSkill() == 0)
		{
			return;
		}
	}

#if MU_VERSION >= MU_VERSION_098
	if (skill == SKILL_NOVA_START && lpObj->Type == OBJECT_USER)
	{
		this->SkillNovaStart(aIndex, lpSkill);

		return;
	}
#endif

	// No se toca el cupo de impactos del skill de área anterior: sus proyectiles
	// siguen en el aire y lo acota la ventana MULTI_SKILL_HIT_WINDOW.
	this->UseAttackSkill(aIndex, bIndex, lpSkill);
}

void CSkillManager::CGDurationSkillAttackRecv(PMSG_DURATION_SKILL_ATTACK_RECV* lpMsg, int aIndex)
{
	LPOBJ lpObj = &gObj[aIndex];

	if (gObjIsConnectedGS(aIndex) == 0)
	{
		return;
	}

	if (lpObj->Live == 0 || lpObj->Teleport != 0)
	{
		return;
	}

	if (gMap[lpObj->Map].CheckAttr(lpObj->X, lpObj->Y, 1) != 0)
	{
		return;
	}

	int skill = lpMsg->skill;

	CSkill* lpSkill = 0;

	if (lpObj->Type == OBJECT_USER)
	{
		lpSkill = this->GetSkill(lpObj, skill);

		if (lpSkill == 0)
		{
			TRACE_REJECT(aIndex, 0x1E, -1, "skill %d: el personaje no lo tiene", skill);
			GCRejectSend(aIndex, 0x1E, REJECT_SKILL_NOT_LEARNED);
			return;
		}

		if (!this->CheckSkillDelay(lpObj, lpSkill->m_index))
		{
			TRACE_REJECT(aIndex, 0x1E, -1, "skill %d: delay del skill sin cumplir", skill);
			GCRejectSend(aIndex, 0x1E, REJECT_SKILL_DELAY);
			return;
		}

		if (!this->CheckSkillRequireClass(lpObj, lpSkill->m_index))
		{
			return;
		}
	}
	else
	{
		lpSkill = &lpObj->Skill[skill];

		if (lpSkill->IsSkill() == 0)
		{
			return;
		}
	}

	// Mismo skill de área que el casteo anterior: el cupo de impactos se
	// conserva y MultiSkillAttack le suma el de este casteo.  Otro skill
	// arranca de cero, como antes.
	if (lpObj->MultiSkillIndex != lpSkill->m_index)
	{
		lpObj->MultiSkillIndex = 0;

		lpObj->MultiSkillCount = 0;
	}

	short bIndex = MAKE_NUMBERW(lpMsg->index[0], lpMsg->index[1]);

	this->UseDurationSkillAttack(lpObj->Index, bIndex, lpSkill, lpMsg->x, lpMsg->y, lpMsg->dir, lpMsg->angle);
}

void CSkillManager::CGSkillCancelRecv(PMSG_SKILL_CANCEL_RECV* lpMsg, int aIndex)
{
	LPOBJ lpObj = &gObj[aIndex];

	if (gObjIsConnectedGP(aIndex) == 0)
	{
		return;
	}

	gEffectManager.DelEffect(lpObj, this->GetSkillEffect(lpMsg->skill));
}

void CSkillManager::CGSkillTeleportAllyRecv(PMSG_SKILL_TELEPORT_ALLY_RECV* lpMsg, int aIndex)
{
	LPOBJ lpObj = &gObj[aIndex];

	if (gObjIsConnectedGP(aIndex) == 0)
	{
		return;
	}

	if (OBJECT_RANGE(lpMsg->index) == false)
	{
		return;
	}

	if (gObj[lpMsg->index].Connected != OBJECT_ONLINE || gObj[lpMsg->index].CloseCount > 0)
	{
		lpMsg->index = aIndex;
	}

	LPOBJ lpTarget = &gObj[lpMsg->index];

	if (OBJECT_RANGE(lpObj->PartyNumber) == false || OBJECT_RANGE(lpTarget->PartyNumber) == false)
	{
		return;
	}

	if (lpObj->PartyNumber != lpTarget->PartyNumber)
	{
		return;
	}

	if (lpObj->Map != lpTarget->Map)
	{
		return;
	}

	if (gObjCheckTeleportArea(lpMsg->index, lpMsg->x, lpMsg->y) == 0)
	{
		return;
	}

	CSkill* lpSkill = gSkillManager.GetSkill(lpObj, SKILL_TELEPORT_ALLY);

	if (lpSkill != 0)
	{
		if (!gSkillManager.CheckSkillMana(lpObj, lpSkill->m_index) || !gSkillManager.CheckSkillBP(lpObj, lpSkill->m_index))
		{
			return;
		}

		gSkillManager.GCSkillAttackSend(lpObj, lpSkill->m_index, lpMsg->index, 1);

		gObjTeleportMagicUse(lpMsg->index, lpMsg->x, lpMsg->y);

		lpObj->Mana -= (gSkillManager.GetSkillMana(lpSkill->m_index) * lpObj->MPConsumptionRate) / 100;

		lpObj->BP -= (gSkillManager.GetSkillBP(lpSkill->m_index) * lpObj->BPConsumptionRate) / 100;

		GCManaSend(lpObj->Index, 0xFF, (int)lpObj->Mana, lpObj->BP);
	}
}

void CSkillManager::GCSkillAttackSend(LPOBJ lpObj, int skill, int aIndex, BYTE type)
{
	PMSG_SKILL_ATTACK_SEND pMsg;

	pMsg.header.setE(0x19, sizeof(pMsg));

	pMsg.skill = skill;

	pMsg.index[0] = SET_NUMBERHB(lpObj->Index);

	pMsg.index[1] = SET_NUMBERLB(lpObj->Index);

	pMsg.target[0] = SET_NUMBERHB(aIndex) | (type * 0x80);

	pMsg.target[1] = SET_NUMBERLB(aIndex);

	if (lpObj->Type == OBJECT_USER)
	{
		DataSend(lpObj->Index, (BYTE*)&pMsg, pMsg.header.size);
	}

	MsgSendV2(lpObj, (BYTE*)&pMsg, pMsg.header.size);
}

void CSkillManager::GCSkillCancelSend(LPOBJ lpObj, int skill)
{
	PMSG_SKILL_CANCEL_SEND pMsg;

	pMsg.header.set(0x1B, sizeof(pMsg));

	pMsg.skill = skill;

	pMsg.index[0] = SET_NUMBERHB(lpObj->Index);

	pMsg.index[1] = SET_NUMBERLB(lpObj->Index);

	if (lpObj->Type == OBJECT_USER)
	{
		DataSend(lpObj->Index, (BYTE*)&pMsg, pMsg.header.size);
	}

	MsgSendV2(lpObj, (BYTE*)&pMsg, pMsg.header.size);
}

void CSkillManager::GCDurationSkillAttackSend(LPOBJ lpObj, int skill, BYTE x, BYTE y, BYTE dir)
{
	PMSG_DURATION_SKILL_ATTACK_SEND pMsg;

	pMsg.header.setE(0x1E, sizeof(pMsg));

	pMsg.skill = skill;

	pMsg.index[0] = SET_NUMBERHB(lpObj->Index);

	pMsg.index[1] = SET_NUMBERLB(lpObj->Index);

	pMsg.x = x;

	pMsg.y = y;

	pMsg.dir = dir;

	if (lpObj->Type == OBJECT_USER)
	{
		DataSend(lpObj->Index, (BYTE*)&pMsg, pMsg.header.size);
	}

	MsgSendV2(lpObj, (BYTE*)&pMsg, pMsg.header.size);
}

void CSkillManager::GCSkillAddSend(int aIndex, BYTE slot, int skill, BYTE level)
{
	BYTE send[256];

	PMSG_SKILL_LIST_SEND pMsg;

	pMsg.header.set(0xF3, 0x11, 0);

	int size = sizeof(pMsg);

	pMsg.count = 0xFE;

	PMSG_SKILL_LIST info;

	info.slot = slot;

	info.skill = skill;

	info.level = (level << 3) | ((skill) & 7);

	memcpy(&send[size], &info, sizeof(info));

	size += sizeof(info);

	pMsg.header.size = size;

	memcpy(send, &pMsg, sizeof(pMsg));

	DataSend(aIndex, send, size);
}

void CSkillManager::GCSkillDelSend(int aIndex, BYTE slot, int skill, BYTE level)
{
	BYTE send[256];

	PMSG_SKILL_LIST_SEND pMsg;

	pMsg.header.set(0xF3, 0x11, 0);

	int size = sizeof(pMsg);

	pMsg.count = 0xFF;

	PMSG_SKILL_LIST info;

	info.slot = slot;

	info.skill = skill;

	info.level = (level << 3) | ((skill) & 7);

	memcpy(&send[size], &info, sizeof(info));

	size += sizeof(info);

	pMsg.header.size = size;

	memcpy(send, &pMsg, sizeof(pMsg));

	DataSend(aIndex, send, size);
}

void CSkillManager::GCSkillListSend(LPOBJ lpObj)
{
	BYTE send[1024];

	PMSG_SKILL_LIST_SEND pMsg;

	pMsg.header.set(0xF3, 0x11, 0);

	int size = sizeof(pMsg);

	pMsg.count = 0;

	PMSG_SKILL_LIST info;

	for (int n = 0; n < MAX_SKILL_LIST; n++)
	{
		if (lpObj->Skill[n].IsSkill() == 0)
		{
			continue;
		}

		info.slot = n;

		info.skill = (BYTE)lpObj->Skill[n].m_index;

		info.level = (lpObj->Skill[n].m_level << 3) | ((lpObj->Skill[n].m_index) & 7);

		memcpy(&send[size], &info, sizeof(info));

		size += sizeof(info);

		pMsg.count++;
	}

	pMsg.header.size = size;

	memcpy(send, &pMsg, sizeof(pMsg));

	DataSend(lpObj->Index, send, size);
}
