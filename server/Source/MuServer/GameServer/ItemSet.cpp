#include "stdafx.h"
#include "ItemSet.h"

#if MU_VERSION >= MU_VERSION_099

#include "DSProtocol.h"
#include "Item.h"
#include "ItemManager.h"
#include "Log.h"
#include "Util.h"

#include <set>
#include <string>

CItemSet gItemSet;

CItemSet::CItemSet()
{
}

void CItemSet::Load(const char* dataDir)
{
	ItemSetData data;

	std::string error;

	if (!ItemSets_Load(dataDir, data, error))
	{
		// Como las recetas: en una recarga quedan los sets de antes.
		LogAdd(LOG_RED, "[ItemSet] Sets.toml no se cargó%s: %s", this->m_Data.Sets.empty() ? "" : " (quedan los sets de antes)", error.c_str());

		return;
	}

	std::map<int, ItemEntry> items;

	for (size_t n = 0; n < data.Sets.size(); n++)
	{
		ItemSetDef& def = data.Sets[n];

		for (auto it = def.Pieces.begin(); it != def.Pieces.end();)
		{
			ITEM_INFO info;

			const int index = GET_ITEM(it->Section, it->Index);

			if (gItemManager.GetInfo(index, &info) == 0)
			{
				LogAdd(LOG_RED, "[ItemSet] %s: el ítem %d,%d del set %d no está en Item.txt; se saca del set", def.Source.c_str(), it->Section, it->Index, def.Id);

				it = def.Pieces.erase(it);

				continue;
			}

			ItemEntry entry;

			entry.Set = (int)n;

			entry.Stat = it->Stat;

			items[index] = entry;

			it++;
		}
	}

	this->m_Data = data;

	this->m_Items = items;

	LogAdd(LOG_BLUE, "[ItemSet] %d sets ancient con %d ítems", (int)this->m_Data.Sets.size(), (int)this->m_Items.size());
}

int CItemSet::GetSetId(int index) const
{
	const auto it = this->m_Items.find(index);

	return (it == this->m_Items.end()) ? 0 : this->m_Data.Sets[it->second.Set].Id;
}

int CItemSet::GetStat(int index) const
{
	const auto it = this->m_Items.find(index);

	return (it == this->m_Items.end()) ? ITEM_SET_STAT_NONE : it->second.Stat;
}

BYTE CItemSet::CheckOption(BYTE setOption)
{
	// Bits 0-1: cuál de los dos sets del ítem (1 o 2; acá un ítem es de un
	// solo set y los dos valen lo mismo).  Bits 2-3: el bono, 1 = +5, 2 = +10.
	const int set = setOption & 3;

	const int bonus = (setOption >> 2) & 3;

	if ((set != 1 && set != 2) || (bonus != 1 && bonus != 2))
	{
		return 0;
	}

	return (BYTE)(setOption & 15);
}

bool CItemSet::IsSetItem(int index, BYTE setOption) const
{
	return CheckOption(setOption) != 0 && this->m_Items.count(index) != 0;
}

BYTE CItemSet::MakeOption(int index) const
{
	if (this->m_Items.count(index) == 0)
	{
		return 0;
	}

	const int bonus = ((GetLargeRand() % 100) < this->m_Data.Bonus10Rate) ? 2 : 1;

	return (BYTE)(1 | (bonus << 2));
}

bool CItemSet::MakeRandomItem(int aIndex, int map, int x, int y)
{
	if (this->m_Items.empty() || OBJECT_RANGE(aIndex) == 0)
	{
		return false;
	}

	auto it = this->m_Items.begin();

	std::advance(it, GetLargeRand() % this->m_Items.size());

	const int index = it->first;

	const BYTE luck = ((GetLargeRand() % 100) < this->m_Data.LuckRate) ? 1 : 0;

	// Opción +12, +8 o +4: tres tramos seguidos de una tirada sobre 10000.
	const int roll = GetLargeRand() % 10000;

	BYTE add = 0;

	if (roll < this->m_Data.OptionRate[2])
	{
		add = 3;
	}
	else if (roll < (this->m_Data.OptionRate[2] + this->m_Data.OptionRate[1]))
	{
		add = 2;
	}
	else if (roll < (this->m_Data.OptionRate[2] + this->m_Data.OptionRate[1] + this->m_Data.OptionRate[0]))
	{
		add = 1;
	}

	const BYTE setOption = this->MakeOption(index);

	GDCreateItemSend(aIndex, (BYTE)map, (BYTE)x, (BYTE)y, index, 0, 0, (this->m_Data.Skill ? 1 : 0), luck, add, aIndex, 0, setOption);

	LogAdd(LOG_EVENT, "[ItemSet] Ancient para %s: ítem %d,%d (suerte %d, opción %d, set %d)", gObj[aIndex].Name, GET_ITEM_SECTION(index), GET_ITEM_SUB(index), luck, add, setOption);

	return true;
}

int CItemSet::GetMonsterRate(int monsterClass) const
{
	for (const ItemSetMonsterDrop& drop : this->m_Data.Monsters)
	{
		if (drop.Class == monsterClass)
		{
			return drop.Rate;
		}
	}

	return 0;
}

int CItemSet::GetChaosCastleRate(int level) const
{
	return (level >= 0 && level < ITEM_SET_CHAOS_CASTLES) ? this->m_Data.ChaosCastleRate[level] : 0;
}

int CItemSet::GetItemStatBonus(const CItem* lpItem) const
{
	if (lpItem->m_SetOption == 0 || lpItem->m_Durability == 0)
	{
		return 0;
	}

	// Un ítem gastado da menos, como con el resto de sus valores.
	return (int)((((lpItem->m_SetOption >> 2) & 3) * 5) * lpItem->m_CurrentDurabilityState);
}

void CItemSet::CountPieces(LPOBJ lpObj, std::map<int, int>& count) const
{
	// Dos piezas iguales (dos anillos, dos armas) cuentan una sola vez.
	std::set<int> seen;

	for (int n = 0; n < INVENTORY_WEAR_SIZE; n++)
	{
		const CItem* lpItem = &lpObj->Inventory[n];

		if (lpItem->m_Index < 0 || lpItem->m_Index >= MAX_ITEM || lpItem->m_IsValidItem == 0 || lpItem->m_SetOption == 0)
		{
			continue;
		}

		const auto it = this->m_Items.find(lpItem->m_Index);

		if (it == this->m_Items.end() || seen.insert(lpItem->m_Index).second == false)
		{
			continue;
		}

		count[it->second.Set]++;
	}
}

void CItemSet::ApplyOption(LPOBJ lpObj, const ItemSetOption& option, bool stats) const
{
	const int value = option.Value;

	if (stats != (option.Option <= ITEM_SET_OPTION_VITALITY))
	{
		return;
	}

	switch (option.Option)
	{
		case ITEM_SET_OPTION_STRENGTH:
		{
			lpObj->AddStrength += value;

			break;
		}

		case ITEM_SET_OPTION_AGILITY:
		{
			lpObj->AddDexterity += value;

			break;
		}

		case ITEM_SET_OPTION_ENERGY:
		{
			lpObj->AddEnergy += value;

			break;
		}

		case ITEM_SET_OPTION_VITALITY:
		{
			lpObj->AddVitality += value;

			break;
		}

		case ITEM_SET_OPTION_MIN_DAMAGE:
		{
			lpObj->PhysiDamageMinRight += value;

			lpObj->PhysiDamageMinLeft += value;

			break;
		}

		case ITEM_SET_OPTION_MAX_DAMAGE:
		{
			lpObj->PhysiDamageMaxRight += value;

			lpObj->PhysiDamageMaxLeft += value;

			break;
		}

		case ITEM_SET_OPTION_MAGIC_DAMAGE_PCT:
		{
			lpObj->MagicDamageMin += (lpObj->MagicDamageMin * value) / 100;

			lpObj->MagicDamageMax += (lpObj->MagicDamageMax * value) / 100;

			break;
		}

		case ITEM_SET_OPTION_ATTACK_RATE_PCT:
		{
			lpObj->AttackSuccessRate += (lpObj->AttackSuccessRate * value) / 100;

			break;
		}

		case ITEM_SET_OPTION_DEFENSE:
		{
			lpObj->Defense += value;

			break;
		}

		case ITEM_SET_OPTION_MAX_LIFE:
		{
			lpObj->AddLife += value;

			break;
		}

		case ITEM_SET_OPTION_MAX_MANA:
		{
			lpObj->AddMana += value;

			break;
		}

		case ITEM_SET_OPTION_MAX_AG:
		{
			lpObj->AddBP += value;

			break;
		}

		case ITEM_SET_OPTION_AG_RECOVERY:
		{
			lpObj->BPRecovery += value;

			break;
		}

		case ITEM_SET_OPTION_CRITICAL_RATE:
		{
			lpObj->CriticalDamageRate += value;

			break;
		}

		case ITEM_SET_OPTION_CRITICAL_DAMAGE:
		{
			lpObj->CriticalDamage += value;

			break;
		}

		case ITEM_SET_OPTION_EXCELLENT_RATE:
		{
			lpObj->ExcellentDamageRate += value;

			break;
		}

		case ITEM_SET_OPTION_EXCELLENT_DAMAGE:
		{
			lpObj->ExcellentDamage += value;

			break;
		}

		case ITEM_SET_OPTION_SKILL_DAMAGE:
		{
			lpObj->SkillDamageBonus += value;

			break;
		}

		case ITEM_SET_OPTION_DOUBLE_DAMAGE_RATE:
		{
			lpObj->DoubleDamageRate += value;

			break;
		}

		case ITEM_SET_OPTION_IGNORE_DEFENSE_RATE:
		{
			lpObj->IgnoreDefenseRate += value;

			break;
		}

		case ITEM_SET_OPTION_SHIELD_DEFENSE_PCT:
		{
			const CItem* lpShield = &lpObj->Inventory[1];

			if (lpShield->m_Index >= GET_ITEM(6, 0) && lpShield->m_Index < MAX_ITEM && lpShield->m_IsValidItem != 0 && GET_ITEM_SECTION(lpShield->m_Index) == 6)
			{
				lpObj->Defense += (lpObj->Defense * value) / 100;
			}

			break;
		}
	}
}

void CItemSet::ApplySets(LPOBJ lpObj, bool stats) const
{
	std::map<int, int> count;

	this->CountPieces(lpObj, count);

	for (const auto& [set, pieces] : count)
	{
		if (pieces < 2)
		{
			continue;
		}

		const ItemSetDef& def = this->m_Data.Sets[set];

		// Con N piezas valen los escalones de 2 a N.
		for (int tier = 0; tier < (pieces - 1) && tier < (int)def.Tiers.size(); tier++)
		{
			for (const ItemSetOption& option : def.Tiers[tier])
			{
				this->ApplyOption(lpObj, option, stats);
			}
		}

		if (pieces >= (int)def.Pieces.size())
		{
			for (const ItemSetOption& option : def.Full)
			{
				this->ApplyOption(lpObj, option, stats);
			}
		}
	}
}

void CItemSet::CalcStat(LPOBJ lpObj)
{
	lpObj->AddStrength = 0;

	lpObj->AddDexterity = 0;

	lpObj->AddVitality = 0;

	lpObj->AddEnergy = 0;

	if (this->m_Items.empty())
	{
		return;
	}

	// El bono propio de cada pieza: no depende de cuántas haya.
	for (int n = 0; n < INVENTORY_WEAR_SIZE; n++)
	{
		const CItem* lpItem = &lpObj->Inventory[n];

		if (lpItem->m_Index < 0 || lpItem->m_Index >= MAX_ITEM || lpItem->m_IsValidItem == 0 || lpItem->m_SetOption == 0)
		{
			continue;
		}

		const int bonus = this->GetItemStatBonus(lpItem);

		switch (this->GetStat(lpItem->m_Index))
		{
			case ITEM_SET_STAT_STRENGTH:
			{
				lpObj->AddStrength += bonus;

				break;
			}

			case ITEM_SET_STAT_AGILITY:
			{
				lpObj->AddDexterity += bonus;

				break;
			}

			case ITEM_SET_STAT_ENERGY:
			{
				lpObj->AddEnergy += bonus;

				break;
			}

			case ITEM_SET_STAT_VITALITY:
			{
				lpObj->AddVitality += bonus;

				break;
			}
		}
	}

	this->ApplySets(lpObj, true);
}

void CItemSet::CalcOption(LPOBJ lpObj)
{
	if (this->m_Items.empty())
	{
		return;
	}

	this->ApplySets(lpObj, false);
}

#endif
