#include "stdafx.h"
#include "ChaosBox.h"
#include "BloodCastle.h"
#include "CustomWing.h"
#include "DevilSquare.h"
#include "DSProtocol.h"
#include "ItemOption.h"
#include "ItemOptionRate.h"
#include "Log.h"
#include "RandomManager.h"
#include "ServerInfo.h"
#include "Shop.h"
#include "NpcTalk.h"
#include "Util.h"

CChaosBox gChaosBox;

CChaosBox::CChaosBox()
{

}

CChaosBox::~CChaosBox()
{

}

void CChaosBox::ChaosBoxInit(LPOBJ lpObj)
{
	for (int n = 0; n < CHAOS_BOX_SIZE; n++)
	{
		lpObj->ChaosBox[n].Clear();

		lpObj->ChaosBoxMap[n] = 0xFF;
	}
}

void CChaosBox::ChaosBoxItemDown(LPOBJ lpObj, int slot)
{
	for (int n = 0; n < CHAOS_BOX_SIZE; n++)
	{
		if (n != slot)
		{
			lpObj->ChaosBox[n].Clear();

			lpObj->ChaosBoxMap[n] = 0xFF;

			continue;
		}

		CItem* lpItem = &lpObj->ChaosBox[n];

		lpItem->m_Level = 0;

		float dur = (float)gItemManager.GetItemDurability(lpItem->m_Index, lpItem->m_Level, lpItem->IsExcItem(), lpItem->m_SetOption);

		lpItem->m_Durability = dur * (lpItem->m_Durability / lpItem->m_BaseDurability);

		lpItem->Convert(lpItem->m_Index, lpItem->m_SkillOption, lpItem->m_LuckOption, lpItem->m_AddOption, lpItem->m_ExceOption);
	}
}

void CChaosBox::ChaosBoxItemKeep(LPOBJ lpObj, int slot)
{
	for (int n = 0; n < CHAOS_BOX_SIZE; n++)
	{
		if (n != slot)
		{
			lpObj->ChaosBox[n].Clear();

			lpObj->ChaosBoxMap[n] = 0xFF;

			continue;
		}
	}
}

void CChaosBox::GCChaosBoxSend(LPOBJ lpObj)
{
	if (lpObj->Interface.type != INTERFACE_CHAOS_BOX || lpObj->Interface.state == 1)
	{
		return;
	}

	BYTE send[2048];

	PMSG_SHOP_ITEM_LIST_SEND pMsg;

	pMsg.header.set(0x31, 0);

	int size = sizeof(pMsg);

	pMsg.type = 3;

	pMsg.count = 0;

	PMSG_SHOP_ITEM_LIST info;

	for (int n = 0; n < CHAOS_BOX_SIZE; n++)
	{
		if (lpObj->ChaosBox[n].IsItem() == false)
		{
			continue;
		}

		info.slot = n;

		gItemManager.ItemByteConvert(info.ItemInfo, lpObj->ChaosBox[n]);

		memcpy(&send[size], &info, sizeof(info));

		size += sizeof(info);

		pMsg.count++;
	}

	pMsg.header.size[0] = SET_NUMBERHB(size);

	pMsg.header.size[1] = SET_NUMBERLB(size);

	memcpy(send, &pMsg, sizeof(pMsg));

	DataSend(lpObj->Index, send, size);
}

void CChaosBox::CGChaosMixCloseRecv(int aIndex)
{
	LPOBJ lpObj = &gObj[aIndex];

	if (gObjIsConnectedGP(aIndex) == false)
	{
		return;
	}

	if (lpObj->Interface.use == 0 || lpObj->Interface.type != INTERFACE_CHAOS_BOX)
	{
		return;
	}

	lpObj->Interface.use = 0;
	lpObj->Interface.type = INTERFACE_NONE;
	lpObj->Interface.state = 0;

	this->ChaosBoxInit(lpObj);

	gObjInventoryCommit(aIndex);

	lpObj->ChaosLock = false;

	lpObj->IsChaosMixCompleted = false;

	PBMSG_HEAD pMsg;

	pMsg.set(0x87, sizeof(pMsg));

	DataSend(aIndex, (BYTE*)&pMsg, pMsg.size);
}

void CChaosBox::CGChaosMixRecv(PMSG_CHAOS_MIX_RECV* lpMsg, int aIndex)
{
	LPOBJ lpObj = &gObj[aIndex];

	if (gObjIsConnectedGP(aIndex) == false)
	{
		return;
	}

	// Sólo con la ventana del chaos box abierta (se abre hablando con el NPC).
	// Sin esto se mezclaba desde cualquier lado, también durante un trade.
	if (lpObj->Interface.use == 0 || lpObj->Interface.type != INTERFACE_CHAOS_BOX)
	{
		return;
	}

	if (gNpcTalk.CheckInterfaceNpc(lpObj, 0x86) == 0)
	{
		return;
	}

	if (lpObj->ChaosLock != false)
	{
		return;
	}

	lpObj->ChaosLock = true;

	lpObj->ChaosMoney = 0;

	lpObj->ChaosSuccessRate = 0;

	lpObj->IsChaosMixCompleted = true;

	// La receta la decide el server por el contenido del chaos box; el tipo
	// que manda el cliente queda sólo para el log.
	const int type = this->GetChaosMixType(lpObj);

	if (type != lpMsg->type)
	{
		gLog.Output(LOG_CHAOS_MIX, "[ChaosMix][%s][%s] - El cliente pidió la receta %d y el chaos box es la %d", lpObj->Account, lpObj->Name, lpMsg->type, type);
	}

	// Las mezclas no avisan cuando sus reglas rechazan el chaos box: sin esto
	// quedaba puesto el ChaosLock y el cliente esperando la respuesta.
	DWORD rate = 0;

	DWORD money = 0;

	if (type <= 0 || this->GetChaosMixRateAndMoney(aIndex, type, rate, money) == false)
	{
		this->GCChaosMixSend(lpObj->Index, 0, 0);

		return;
	}

	switch (type)
	{
		case CHAOS_MIX_CHAOS_ITEM:
		{
			this->ChaosItemMix(lpObj);

			break;
		}

		case CHAOS_MIX_DEVIL_SQUARE:
		{
			this->DevilSquareMix(lpObj);

			break;
		}

		case CHAOS_MIX_PLUS_ITEM_LEVEL1:
		{
			this->PlusItemLevelMix(lpObj, 0);

			break;
		}

		case CHAOS_MIX_PLUS_ITEM_LEVEL2:
		{
			this->PlusItemLevelMix(lpObj, 1);

			break;
		}

#if MU_VERSION >= MU_VERSION_099
		case CHAOS_MIX_PLUS_ITEM_LEVEL3:
		{
			this->PlusItemLevelMix(lpObj, 2);

			break;
		}

		case CHAOS_MIX_PLUS_ITEM_LEVEL4:
		{
			this->PlusItemLevelMix(lpObj, 3);

			break;
		}
#endif

		case CHAOS_MIX_DINORANT:
		{
			this->DinorantMix(lpObj);

			break;
		}

		case CHAOS_MIX_FRUIT:
		{
			this->FruitMix(lpObj);

			break;
		}

		case CHAOS_MIX_WING2:
		{
			this->Wing2Mix(lpObj);

			break;
		}

		case CHAOS_MIX_BLOOD_CASTLE:
		{
			this->BloodCastleMix(lpObj);

			break;
		}

		case CHAOS_MIX_WING1:
		{
			this->Wing1Mix(lpObj);

			break;
		}

		default:
		{
			const ChaosRecipeDef* recipe = this->FindRecipe(type);

			if (recipe != nullptr && recipe->Kind == CHAOS_RECIPE_ADD_SKILL)
			{
				this->SkillMix(lpObj, *recipe);
			}
			else if (recipe != nullptr && (recipe->Kind == CHAOS_RECIPE_DYE || recipe->Kind == CHAOS_RECIPE_UNDYE))
			{
				this->GlowMix(lpObj, *recipe);
			}
			else if (recipe != nullptr)
			{
				this->RecipeMix(lpObj, *recipe);
			}
			else
			{
				this->GCChaosMixSend(lpObj->Index, 0, 0);
			}

			break;
		}
	}
}

void CChaosBox::GCChaosMixSend(int aIndex, BYTE result, CItem* lpItem)
{
	PMSG_CHAOS_MIX_SEND pMsg;

	pMsg.header.set(0x86, sizeof(pMsg));

	pMsg.result = result;

	if (lpItem == 0)
	{
		memset(pMsg.ItemInfo, 0xFF, sizeof(pMsg.ItemInfo));
	}
	else
	{
		gItemManager.ItemByteConvert(pMsg.ItemInfo, (*lpItem));
	}

	DataSend(aIndex, (BYTE*)&pMsg, pMsg.header.size);

	gObj[aIndex].ChaosLock = false;
}

void CChaosBox::CGChaosMixRateRecv(PMSG_CHAOS_MIX_RATE_RECV* lpMsg, int aIndex)
{
	(void)lpMsg;   // el tipo que pide el cliente ya no decide nada

	PMSG_CHAOS_MIX_RATE_SEND pMsg;

	pMsg.header.set(0x88, sizeof(pMsg));

	pMsg.rate = 0;

	pMsg.money = 0;

	// El tipo que manda el cliente es el que reconoció él; el server responde
	// con el suyo y el porcentaje de esa receta.
	pMsg.type = this->GetChaosMixType(&gObj[aIndex]);

	if (pMsg.type > 0)
	{
		this->GetChaosMixRateAndMoney(aIndex, pMsg.type, pMsg.rate, pMsg.money);
	}

	const ChaosRecipeDef* recipe = this->FindRecipe(pMsg.type);

	if (recipe == nullptr)
	{
		DataSend(aIndex, (BYTE*)&pMsg, pMsg.header.size);

		return;
	}

	// Una receta agregada: el nombre, la ayuda y el tamaño del resultado, que
	// el cliente no tiene.
	PMSG_CHAOS_MIX_RECIPE_SEND pRecipe;

	memset(&pRecipe, 0, sizeof(pRecipe));

	pRecipe.header.set(0x88, sizeof(pRecipe));

	pRecipe.rate = pMsg.rate;

	pRecipe.money = pMsg.money;

	pRecipe.type = pMsg.type;

	ITEM_INFO info;

	// add_skill, dye y undye devuelven el mismo item: su tamaño es el del resultado.
	int targetSlot = -1;

	const int resultIndex = (recipe->Kind != CHAOS_RECIPE_CREATE)
		? ((this->MatchRecipe(&gObj[aIndex], &targetSlot) == recipe && CHAOS_BOX_RANGE(targetSlot)) ? gObj[aIndex].ChaosBox[targetSlot].m_Index : -1)
		: GET_ITEM(recipe->ResultSection, recipe->ResultIndex);

	if (resultIndex >= 0 && gItemManager.GetInfo(resultIndex, &info))
	{
		pRecipe.width = (BYTE)info.Width;

		pRecipe.height = (BYTE)info.Height;
	}

	const int lang = (gObj[aIndex].Lang >= 0 && gObj[aIndex].Lang < CHAOS_RECIPE_LANGUAGES) ? gObj[aIndex].Lang : 0;

	strcpy_s(pRecipe.name, recipe->Name[lang].c_str());

	for (size_t n = 0; n < recipe->Help[lang].size() && n < CHAOS_RECIPE_HELP_LINES; n++)
	{
		strcpy_s(pRecipe.help[n], recipe->Help[lang][n].c_str());

		pRecipe.lines++;
	}

	DataSend(aIndex, (BYTE*)&pRecipe, pRecipe.header.size);
}

void CChaosBox::LoadRecipes(const char* dataDir)
{
	ChaosMixData mixes;

	std::string error;

	if (!ChaosRecipes_Load(dataDir, mixes, error))
	{
		// Como las gates: en una recarga quedan las recetas de antes.
		LogAdd(LOG_RED, "[ChaosMix] Recipes.toml / Npcs.toml no se cargaron%s: %s", this->m_Recipes.empty() ? "" : " (quedan las mezclas de antes)", error.c_str());

		return;
	}

	std::vector<ChaosRecipeDef>& recipes = mixes.Recipes;

	// Sin Item.txt cargado (al arrancar, antes de ReadItemInfo) no hay contra
	// qué revisar los items: se revisan en la carga siguiente.
	const bool checkItems = !gItemManager.GetInfoMap().empty();

	for (auto it = recipes.begin(); it != recipes.end() && checkItems;)
	{
		ITEM_INFO info;

		bool ok = it->Kind != CHAOS_RECIPE_CREATE || gItemManager.GetInfo(GET_ITEM(it->ResultSection, it->ResultIndex), &info);

		for (const ChaosRecipeIngredient& ing : it->Ingredients)
		{
			ok = ok && gItemManager.GetInfo(GET_ITEM(ing.Section, ing.Index), &info);
		}

		if (!ok)
		{
			LogAdd(LOG_RED, "[ChaosMix] %s: la receta %d usa un item que no está en Item.txt; no se carga", it->Source.c_str(), it->Id);

			it = recipes.erase(it);
		}
		else
		{
			++it;
		}
	}

	this->m_Recipes = recipes;

	this->m_Stations = mixes.Stations;

	if (checkItems)
	{
		LogAdd(LOG_BLUE, "[ChaosMix] %d recetas agregadas y %d NPC de mezclas", (int)this->m_Recipes.size(), (int)this->m_Stations.size());
	}
}

int CChaosBox::GetMixNpc(LPOBJ lpObj) const
{
	// Sin NPC registrado se trata como el Chaos Goblin, como antes de Npcs.toml;
	// CGChaosMixRecv igual exige el NPC (CheckInterfaceNpc).
	const int index = lpObj->InterfaceNpc;

	if (OBJECT_RANGE(index) == 0 || gObj[index].Type != OBJECT_NPC)
	{
		return CHAOS_MIX_GOBLIN_NPC;
	}

	return gObj[index].Class;
}

const ChaosStationDef* CChaosBox::FindStation(int npc) const
{
	for (const ChaosStationDef& station : this->m_Stations)
	{
		if (station.Npc == npc)
		{
			return &station;
		}
	}

	return nullptr;
}

void CChaosBox::GCChaosStationSend(int aIndex, const ChaosStationDef& station)
{
	PMSG_CHAOS_STATION_SEND pMsg;

	memset(&pMsg, 0, sizeof(pMsg));

	pMsg.header.set(0xF3, 0xE5, sizeof(pMsg));

	pMsg.npc = (WORD)station.Npc;

	const int lang = (gObj[aIndex].Lang >= 0 && gObj[aIndex].Lang < CHAOS_RECIPE_LANGUAGES) ? gObj[aIndex].Lang : 0;

	strcpy_s(pMsg.name, station.Name[lang].c_str());

	for (size_t n = 0; n < station.Menu.size() && n < CHAOS_STATION_MENU_ITEMS; n++)
	{
		const ChaosStationMenuItem& item = station.Menu[n];

		PMSG_CHAOS_STATION_ITEM& out = pMsg.item[n];

		out.enabled = item.Enabled ? 1 : 0;

		strcpy_s(out.name, item.Name[lang].c_str());

		for (size_t line = 0; line < item.Help[lang].size() && line < CHAOS_STATION_MENU_HELP; line++)
		{
			strcpy_s(out.help[line], item.Help[lang][line].c_str());

			out.lines++;
		}

		pMsg.count++;
	}

	DataSend(aIndex, (BYTE*)&pMsg, sizeof(pMsg));
}

void CChaosBox::GCChaosGuideSend(int aIndex, int npc)
{
	BYTE send[sizeof(PMSG_CHAOS_GUIDE_SEND) + CHAOS_GUIDE_MAX_RECIPES * sizeof(PMSG_CHAOS_GUIDE_RECIPE)];

	PMSG_CHAOS_GUIDE_SEND pMsg;

	pMsg.count = 0;

	int size = sizeof(pMsg);

	const int lang = (gObj[aIndex].Lang >= 0 && gObj[aIndex].Lang < CHAOS_RECIPE_LANGUAGES) ? gObj[aIndex].Lang : 0;

	for (const ChaosRecipeDef& recipe : this->m_Recipes)
	{
		if (recipe.Npc != npc || pMsg.count >= CHAOS_GUIDE_MAX_RECIPES)
		{
			continue;
		}

		PMSG_CHAOS_GUIDE_RECIPE info;

		memset(&info, 0, sizeof(info));

		info.kind = (BYTE)recipe.Kind;

		info.glow = (BYTE)recipe.Glow;

		info.resultSection = (BYTE)recipe.ResultSection;

		info.resultIndex[0] = SET_NUMBERLB(recipe.ResultIndex);

		info.resultIndex[1] = SET_NUMBERHB(recipe.ResultIndex);

		info.resultLevel = (BYTE)recipe.ResultLevel;

		info.rate = (BYTE)recipe.Rate;

		info.menu = (BYTE)recipe.Menu;

		strcpy_s(info.name, recipe.Name[lang].c_str());

		for (const ChaosRecipeIngredient& ing : recipe.Ingredients)
		{
			if (info.ingredients >= CHAOS_RECIPE_MAX_INGREDIENTS)
			{
				break;
			}

			PMSG_CHAOS_GUIDE_INGREDIENT& out = info.ingredient[info.ingredients++];

			out.section = (BYTE)ing.Section;

			out.index[0] = SET_NUMBERLB(ing.Index);

			out.index[1] = SET_NUMBERHB(ing.Index);

			out.count = (BYTE)ing.Count;

			out.minLevel = (BYTE)ing.MinLevel;

			out.maxLevel = (BYTE)ing.MaxLevel;
		}

		memcpy(&send[size], &info, sizeof(info));

		size += sizeof(info);

		pMsg.count++;
	}

	if (pMsg.count == 0)
	{
		return;
	}

	pMsg.header.set(0xF3, 0xDC, size);

	memcpy(send, &pMsg, sizeof(pMsg));

	DataSend(aIndex, send, size);
}

// add_skill: un arma o escudo que admite skill y todavía no lo tiene.  Se
// prueba igual que el resto del server: con el skill puesto, ¿GetItemSkill da
// uno?  Así también valen los items agregados de Item.txt.
static bool CanAddSkill(const CItem& item)
{
	const int section = GET_ITEM_SECTION(item.GetKind());

	if (section < 0 || section > 6 || item.m_SkillOption != 0)
	{
		return false;
	}

	CItem test = item;

	test.m_SkillOption = 1;

	return test.GetItemSkill() != 0;
}

// El item que modifica una receta add_skill, dye o undye.
static bool CanBeMixTarget(const ChaosRecipeDef& recipe, const CItem& item)
{
	switch (recipe.Kind)
	{
	case CHAOS_RECIPE_ADD_SKILL:
		return CanAddSkill(item);
	case CHAOS_RECIPE_DYE:
		return ItemGlow_Supports(item.m_Index) && item.m_Glow != recipe.Glow;
	case CHAOS_RECIPE_UNDYE:
		return ItemGlow_Supports(item.m_Index) && item.m_Glow != ITEM_GLOW_NONE;
	default:
		return false;
	}
}

bool CChaosBox::GetRecipeRate(LPOBJ lpObj, const ChaosRecipeDef& recipe, DWORD& rate, int& targetSlot) const
{
	int total = recipe.Rate;

	if (recipe.Kind == CHAOS_RECIPE_ADD_SKILL)
	{
		if (CHAOS_BOX_RANGE(targetSlot) == 0)
		{
			return false;
		}

		const CItem& item = lpObj->ChaosBox[targetSlot];

		total += item.m_Level * recipe.RatePerLevel;

		if (item.m_LuckOption != 0)
		{
			total += recipe.RateLuck;
		}
	}

	rate = (DWORD)((total > 100) ? 100 : total);

	return true;
}

void CChaosBox::SkillMix(LPOBJ lpObj, const ChaosRecipeDef& recipe)
{
	int targetSlot = -1;

	DWORD rate = 0;

	if (this->MatchRecipe(lpObj, &targetSlot) != &recipe || this->GetRecipeRate(lpObj, recipe, rate, targetSlot) == false)
	{
		this->GCChaosMixSend(lpObj->Index, 0, 0);

		return;
	}

	lpObj->ChaosSuccessRate = rate;

	lpObj->ChaosMoney = recipe.Money;

	if (lpObj->Money < ((DWORD)lpObj->ChaosMoney))
	{
		this->GCChaosMixSend(lpObj->Index, 2, 0);

		return;
	}

	lpObj->Money -= lpObj->ChaosMoney;

	GCMoneySend(lpObj->Index, lpObj->Money);

	CItem item = lpObj->ChaosBox[targetSlot];

	const int oldLevel = item.m_Level;

	if ((GetLargeRand() % 100) < lpObj->ChaosSuccessRate)
	{
		item.Convert(item.m_Index, 1, item.m_LuckOption, item.m_AddOption, item.m_ExceOption);

		this->ChaosBoxInit(lpObj);

		gItemManager.ChaosBoxAddItem(lpObj->Index, item, 0);

		this->GCChaosMixSend(lpObj->Index, 1, &item);

		gLog.Output(LOG_CHAOS_MIX, "[SkillMix][Success][%s][%s] - (Recipe: %d, Item: %d, Level: %d, ChaosSuccessRate: %d, ChaosMoney: %d)", lpObj->Account, lpObj->Name, recipe.Id, item.m_Index, oldLevel, lpObj->ChaosSuccessRate, lpObj->ChaosMoney);

		return;
	}

	// Falla: se pierden los ingredientes y el arma vuelve con un nivel menos,
	// o en +0 con la mitad de la durabilidad.
	if (item.m_Level > 0)
	{
		const float ratio = (item.m_BaseDurability > 0) ? (item.m_Durability / item.m_BaseDurability) : 1.0f;

		item.m_Level--;

		item.Convert(item.m_Index, item.m_SkillOption, item.m_LuckOption, item.m_AddOption, item.m_ExceOption);

		item.m_Durability = (float)(int)(item.m_BaseDurability * ratio);
	}
	else
	{
		item.m_Durability = (float)((int)item.m_Durability / 2);
	}

	this->ChaosBoxInit(lpObj);

	gItemManager.ChaosBoxAddItem(lpObj->Index, item, 0);

	this->GCChaosBoxSend(lpObj);

	this->GCChaosMixSend(lpObj->Index, 0, 0);

	gLog.Output(LOG_CHAOS_MIX, "[SkillMix][Failure][%s][%s] - (Recipe: %d, Item: %d, Level: %d -> %d, Durability: %d, ChaosSuccessRate: %d, ChaosMoney: %d)", lpObj->Account, lpObj->Name, recipe.Id, item.m_Index, oldLevel, item.m_Level, (int)item.m_Durability, lpObj->ChaosSuccessRate, lpObj->ChaosMoney);
}

// dye y undye: siempre salen.  Se consume el cristal (dye) y el item vuelve con
// el color nuevo, o con el suyo (undye).
void CChaosBox::GlowMix(LPOBJ lpObj, const ChaosRecipeDef& recipe)
{
	int targetSlot = -1;

	if (this->MatchRecipe(lpObj, &targetSlot) != &recipe || CHAOS_BOX_RANGE(targetSlot) == 0)
	{
		this->GCChaosMixSend(lpObj->Index, 0, 0);

		return;
	}

	lpObj->ChaosSuccessRate = 100;

	lpObj->ChaosMoney = recipe.Money;

	if (lpObj->Money < ((DWORD)lpObj->ChaosMoney))
	{
		this->GCChaosMixSend(lpObj->Index, 2, 0);

		return;
	}

	lpObj->Money -= lpObj->ChaosMoney;

	GCMoneySend(lpObj->Index, lpObj->Money);

	CItem item = lpObj->ChaosBox[targetSlot];

	const int oldGlow = item.m_Glow;

	item.m_Glow = (recipe.Kind == CHAOS_RECIPE_DYE) ? (BYTE)recipe.Glow : (BYTE)ITEM_GLOW_NONE;

	this->ChaosBoxInit(lpObj);

	gItemManager.ChaosBoxAddItem(lpObj->Index, item, 0);

	this->GCChaosMixSend(lpObj->Index, 1, &item);

	gLog.Output(LOG_CHAOS_MIX, "[GlowMix][Success][%s][%s] - (Recipe: %d, Item: %d, Level: %d, Glow: %d -> %d, ChaosMoney: %d)", lpObj->Account, lpObj->Name, recipe.Id, item.m_Index, item.m_Level, oldGlow, item.m_Glow, lpObj->ChaosMoney);
}

const ChaosRecipeDef* CChaosBox::FindRecipe(int id) const
{
	for (const ChaosRecipeDef& recipe : this->m_Recipes)
	{
		if (recipe.Id == id)
		{
			return &recipe;
		}
	}

	return nullptr;
}

// La primera receta cuyos ingredientes son exactamente los items del chaos
// box: cada item cuenta para el primer ingrediente de la lista que le sirve.
const ChaosRecipeDef* CChaosBox::MatchRecipe(LPOBJ lpObj, int* targetSlot) const
{
	const int npc = this->GetMixNpc(lpObj);

	for (const ChaosRecipeDef& recipe : this->m_Recipes)
	{
		if (recipe.Npc != npc)
		{
			continue;
		}

		const bool addSkill = recipe.Kind == CHAOS_RECIPE_ADD_SKILL;

		// dye y undye también llevan un item a modificar.
		const bool needsTarget = recipe.Kind != CHAOS_RECIPE_CREATE;

		std::vector<int> missing;

		for (const ChaosRecipeIngredient& ing : recipe.Ingredients)
		{
			missing.push_back(ing.Count);
		}

		int target = -1;

		bool ok = true;

		for (int n = 0; n < CHAOS_BOX_SIZE && ok; n++)
		{
			CItem& item = lpObj->ChaosBox[n];

			if (item.IsItem() == false)
			{
				continue;
			}

			ok = false;

			for (size_t i = 0; i < recipe.Ingredients.size(); i++)
			{
				const ChaosRecipeIngredient& ing = recipe.Ingredients[i];

				if (missing[i] > 0 && item.m_Index == GET_ITEM(ing.Section, ing.Index) && item.m_Level >= ing.MinLevel && item.m_Level <= ing.MaxLevel)
				{
					missing[i]--;

					ok = true;

					break;
				}
			}

			// add_skill: además de los ingredientes, un solo arma o escudo.
			// dye: un solo item con brillo que no tenga ya ese color.
			// undye: un solo item teñido.
			if (!ok && needsTarget && target == -1 && CanBeMixTarget(recipe, item))
			{
				target = n;

				ok = true;
			}
		}

		for (int count : missing)
		{
			ok = ok && count == 0;
		}

		if (ok && needsTarget && target == -1)
		{
			ok = false;
		}

		if (ok)
		{
			if (targetSlot != nullptr)
			{
				*targetSlot = target;
			}

			return &recipe;
		}
	}

	return nullptr;
}

void CChaosBox::RecipeMix(LPOBJ lpObj, const ChaosRecipeDef& recipe)
{
	lpObj->ChaosSuccessRate = recipe.Rate;

	lpObj->ChaosMoney = recipe.Money;

	if (lpObj->Money < ((DWORD)lpObj->ChaosMoney))
	{
		this->GCChaosMixSend(lpObj->Index, 2, 0);

		return;
	}

	lpObj->Money -= lpObj->ChaosMoney;

	GCMoneySend(lpObj->Index, lpObj->Money);

	if ((GetLargeRand() % 100) < lpObj->ChaosSuccessRate)
	{
		// La DataServer crea el item y lo pone en el chaos box (DGCreateItemRecv
		// con mapa 0xFF), que manda el resultado al cliente.
		GDCreateItemSend(lpObj->Index, 0xFF, 0, 0, GET_ITEM(recipe.ResultSection, recipe.ResultIndex), (BYTE)recipe.ResultLevel, 0, 0, 0, 0, -1, 0);

		gLog.Output(LOG_CHAOS_MIX, "[RecipeMix][Success][%s][%s] - (Recipe: %d, ChaosSuccessRate: %d, ChaosMoney: %d)", lpObj->Account, lpObj->Name, recipe.Id, lpObj->ChaosSuccessRate, lpObj->ChaosMoney);
	}
	else
	{
		this->ChaosBoxInit(lpObj);

		this->GCChaosBoxSend(lpObj);

		this->GCChaosMixSend(lpObj->Index, 0, 0);

		gLog.Output(LOG_CHAOS_MIX, "[RecipeMix][Failure][%s][%s] - (Recipe: %d, ChaosSuccessRate: %d, ChaosMoney: %d)", lpObj->Account, lpObj->Name, recipe.Id, lpObj->ChaosSuccessRate, lpObj->ChaosMoney);
	}
}

// Reconoce la receta por lo que hay en el chaos box, con las reglas del
// cliente 0.97k (CheckMixRecipe, 0x004E40F0).  Devuelve el CHAOS_MIX_* de la
// receta, 0 si no hay ninguna, o -CHAOS_MIX_DEVIL_SQUARE / -CHAOS_MIX_BLOOD_CASTLE
// si están los dos ingredientes pero de distinto nivel.  Las Get*MixRates
// después validan la receta con sus propias reglas.
int CChaosBox::GetChaosMixType(LPOBJ lpObj)
{
	// Un NPC de Npcs.toml sólo ofrece sus recetas: ni las del 0.97k ni las del
	// Chaos Goblin.
	if (this->GetMixNpc(lpObj) != CHAOS_MIX_GOBLIN_NPC)
	{
		const ChaosRecipeDef* recipe = this->MatchRecipe(lpObj);

		return (recipe != nullptr) ? recipe->Id : 0;
	}

	int total = 0, chaos = 0, optionItems = 0, plainItems = 0, excellentItems = 0, chaosWeapons = 0;

	int level9 = 0, level10 = 0, bless = 0, soul = 0, creation = 0, uniria = 0, feather = 0, wing1 = 0;

	int level11 = 0, level12 = 0; // 0.99: los ítems para +12 y +13

	int eye = 0, key = 0, scroll = 0, bone = 0;

	int eyeLevel = 0, keyLevel = 0, scrollLevel = 0, boneLevel = 0;

	for (int n = 0; n < CHAOS_BOX_SIZE; n++)
	{
		CItem& item = lpObj->ChaosBox[n];

		if (item.IsItem() == false)
		{
			continue;
		}

		total++;

		const int kind = item.GetKind();

		const int level = item.m_Level;

		// Armas, armaduras y alas.
		if (kind <= GET_ITEM(12, 6))
		{
			if (level == 9)
			{
				level9++;
			}
			else if (level == 10)
			{
				level10++;
			}
			else if (level == 11)
			{
				level11++;
			}
			else if (level == 12)
			{
				level12++;
			}
		}

		switch (kind)
		{
			case GET_ITEM(12, 0):
			case GET_ITEM(12, 1):
			case GET_ITEM(12, 2):
				wing1++;
				break;

			case GET_ITEM(12, 15):
				chaos++;
				break;

			case GET_ITEM(13, 2): // Uniria; sólo cuenta con la vida llena
				if (item.m_Durability == 255.0f)
				{
					uniria++;
				}
				break;

			case GET_ITEM(13, 14):
				feather++;
				break;

			case GET_ITEM(13, 16):
				scrollLevel = level;
				scroll++;
				break;

			case GET_ITEM(13, 17):
				boneLevel = level;
				bone++;
				break;

			case GET_ITEM(14, 13):
				bless++;
				break;

			case GET_ITEM(14, 14):
				soul++;
				break;

			case GET_ITEM(14, 17):
				eyeLevel = level;
				eye++;
				break;

			case GET_ITEM(14, 18):
				keyLevel = level;
				key++;
				break;

			case GET_ITEM(14, 22):
				creation++;
				break;

			default:
			{
				// La opción adicional (+4/+8/+12 de daño, magia o defensa).
				bool hasOption = false;

				for (int i = 0; i < item.m_OptionsQuant && i < MAX_SPECIAL_OPTION; i++)
				{
					if (item.m_SpecialIndex[i] >= ITEM_OPTION_ADD_PHYSI_DAMAGE && item.m_SpecialIndex[i] <= ITEM_OPTION_ADD_DEFENSE)
					{
						hasOption = true;
					}
				}

				if (hasOption)
				{
					optionItems++;

					if (kind == GET_ITEM(2, 6) || kind == GET_ITEM(4, 6) || kind == GET_ITEM(5, 7)) // armas de Chaos
					{
						chaosWeapons++;
					}
				}
				else
				{
					plainItems++;
				}

				if ((item.m_ExceOption & 0x3F) != 0 && level >= 4)
				{
					excellentItems++;
				}

				break;
			}
		}
	}

	if (total == 3 && chaos == 1)
	{
		if (eye == 1 && key == 1)
		{
			return (eyeLevel == keyLevel) ? CHAOS_MIX_DEVIL_SQUARE : -CHAOS_MIX_DEVIL_SQUARE;
		}

		if (scroll == 1 && bone == 1)
		{
			return (scrollLevel == boneLevel) ? CHAOS_MIX_BLOOD_CASTLE : -CHAOS_MIX_BLOOD_CASTLE;
		}
	}

	if (chaos == 1 && feather == 1 && wing1 == 1 && total == excellentItems + 3)
	{
		return CHAOS_MIX_WING2;
	}

	if (total == 4 && chaos == 1 && level9 == 1 && bless == 1 && soul == 1)
	{
		return CHAOS_MIX_PLUS_ITEM_LEVEL1;
	}

	if (total == 6 && chaos == 1 && level10 == 1 && bless == 2 && soul == 2)
	{
		return CHAOS_MIX_PLUS_ITEM_LEVEL2;
	}

#if MU_VERSION >= MU_VERSION_099
	// 0.99: +12 (tres Bless y tres Soul) y +13 (cuatro y cuatro), como Webzen.
	// Con la tasa en 0 la mezcla está apagada y no se reconoce.
	if (total == 8 && chaos == 1 && level11 == 1 && bless == 3 && soul == 3 && gServerInfo.m_PlusItemLevelMixRate3[lpObj->AccountLevel] > 0)
	{
		return CHAOS_MIX_PLUS_ITEM_LEVEL3;
	}

	if (total == 10 && chaos == 1 && level12 == 1 && bless == 4 && soul == 4 && gServerInfo.m_PlusItemLevelMixRate4[lpObj->AccountLevel] > 0)
	{
		return CHAOS_MIX_PLUS_ITEM_LEVEL4;
	}
#endif

	if (total == 11 && uniria == 10 && chaos == 1)
	{
		return CHAOS_MIX_DINORANT;
	}

	if (total == 2 && creation == 1 && chaos == 1)
	{
		return CHAOS_MIX_FRUIT;
	}

	if (chaos > 0 && optionItems > 0 && eye == 0 && key == 0 && uniria == 0 && plainItems == 0 && creation == 0 && feather == 0 && wing1 == 0 && scroll == 0 && bone == 0)
	{
		return (chaosWeapons > 0) ? CHAOS_MIX_WING1 : CHAOS_MIX_CHAOS_ITEM;
	}

	// Ninguna del 0.97k: las agregadas de Recipes.toml.
	const ChaosRecipeDef* recipe = this->MatchRecipe(lpObj);

	return (recipe != nullptr) ? recipe->Id : 0;
}

bool CChaosBox::GetChaosMixRateAndMoney(int aIndex, int type, DWORD& rate, DWORD& money)
{
	switch (type)
	{
		case CHAOS_MIX_CHAOS_ITEM:
		{
			this->GetChaosItemMixRates(aIndex, rate, money);

			break;
		}

		case CHAOS_MIX_DEVIL_SQUARE:
		{
			int EyeLevel = 0;

			this->GetDevilSquareMixRates(aIndex, rate, money, EyeLevel);

			break;
		}

		case CHAOS_MIX_PLUS_ITEM_LEVEL1:
		{
			int ItemSlot = 0;

			this->GetPlusItemLevelMixRates(aIndex, rate, money, 0, ItemSlot);

			break;
		}

		case CHAOS_MIX_PLUS_ITEM_LEVEL2:
		{
			int ItemSlot = 0;

			this->GetPlusItemLevelMixRates(aIndex, rate, money, 1, ItemSlot);

			break;
		}

#if MU_VERSION >= MU_VERSION_099
		case CHAOS_MIX_PLUS_ITEM_LEVEL3:
		{
			int ItemSlot = 0;

			this->GetPlusItemLevelMixRates(aIndex, rate, money, 2, ItemSlot);

			break;
		}

		case CHAOS_MIX_PLUS_ITEM_LEVEL4:
		{
			int ItemSlot = 0;

			this->GetPlusItemLevelMixRates(aIndex, rate, money, 3, ItemSlot);

			break;
		}
#endif

		case CHAOS_MIX_DINORANT:
		{
			this->GetDinorantMixRates(aIndex, rate, money);

			break;
		}

		case CHAOS_MIX_FRUIT:
		{
			this->GetFruitMixRates(aIndex, rate, money);

			break;
		}

		case CHAOS_MIX_WING1:
		{
			this->GetWing1MixRates(aIndex, rate, money);

			break;
		}

		case CHAOS_MIX_BLOOD_CASTLE:
		{
			int ScrollLevel = 0;

			this->GetBloodCastleMixRates(aIndex, rate, money, ScrollLevel);

			break;
		}

		case CHAOS_MIX_WING2:
		{
			this->GetWing2MixRates(aIndex, rate, money);

			break;
		}

		default:
		{
			// Una receta agregada, si el chaos box todavía es esa receta.
			const ChaosRecipeDef* recipe = this->FindRecipe(type);

			int targetSlot = -1;

			if (recipe == nullptr || this->MatchRecipe(&gObj[aIndex], &targetSlot) != recipe)
			{
				return false;
			}

			this->GetRecipeRate(&gObj[aIndex], *recipe, rate, targetSlot);

			money = recipe->Money;

			break;
		}
	}

	return true;
}

void CChaosBox::ChaosItemMix(LPOBJ lpObj)
{
	DWORD rate = 0;

	DWORD money = 0;

	if (this->GetChaosItemMixRates(lpObj->Index, rate, money) == false)
	{
		return;
	}

	lpObj->ChaosSuccessRate = rate;

	lpObj->ChaosMoney = money;

	if (lpObj->Money < ((DWORD)lpObj->ChaosMoney))
	{
		this->GCChaosMixSend(lpObj->Index, 2, 0);

		return;
	}

	lpObj->Money -= lpObj->ChaosMoney;

	GCMoneySend(lpObj->Index, lpObj->Money);

	if ((GetLargeRand() % 100) < lpObj->ChaosSuccessRate)
	{
		WORD ItemIndex = 0;

		BYTE ItemLevel = 0;

		BYTE ItemOption1 = 0;

		BYTE ItemOption2 = 0;

		BYTE ItemOption3 = 0;

		CRandomManager RandomManager;

		RandomManager.AddElement(GET_ITEM(2, 6), 1);

		RandomManager.AddElement(GET_ITEM(4, 6), 1);

		RandomManager.AddElement(GET_ITEM(5, 7), 1);

		RandomManager.GetRandomElement(&ItemIndex);

		gItemOptionRate.GetItemLevelOption(2, &ItemLevel);

		gItemOptionRate.GetItemSkillOption(2, &ItemOption1);

		gItemOptionRate.GetItemLuckOption(2, &ItemOption2);

		gItemOptionRate.GetItemAddOption(2, &ItemOption3);

		GDCreateItemSend(lpObj->Index, 0xFF, 0, 0, ItemIndex, ItemLevel, 0, ItemOption1, ItemOption2, ItemOption3, -1, 0);

		gLog.Output(LOG_CHAOS_MIX, "[ChaosItemMix][Success][%s][%s] - (ChaosSuccessRate: %d, ChaosMoney: %d)", lpObj->Account, lpObj->Name, lpObj->ChaosSuccessRate, lpObj->ChaosMoney);
	}
	else
	{
		this->ChaosBoxInit(lpObj);

		this->GCChaosBoxSend(lpObj);

		this->GCChaosMixSend(lpObj->Index, 0, 0);

		gLog.Output(LOG_CHAOS_MIX, "[ChaosItemMix][Failure][%s][%s] - (ChaosSuccessRate: %d, ChaosMoney: %d)", lpObj->Account, lpObj->Name, lpObj->ChaosSuccessRate, lpObj->ChaosMoney);
	}
}

bool CChaosBox::GetChaosItemMixRates(int aIndex, DWORD& rate, DWORD& money)
{
	LPOBJ lpObj = &gObj[aIndex];

	int MixMoney = 0;

	bool IsChaos = false;

	int JewelCount = 0;

	int JewelMoney = 0;

	bool IsItem = false;

	int ItemCount = 0;

	int ItemMoney = 0;

	for (int n = 0; n < CHAOS_BOX_SIZE; n++)
	{
		if (lpObj->ChaosBox[n].IsItem() == false)
		{
			continue;
		}

		if (lpObj->ChaosBox[n].GetKind() == GET_ITEM(12, 15))
		{
			lpObj->ChaosBox[n].OldValue();

			if (!IsChaos)
			{
				MixMoney += lpObj->ChaosBox[n].m_OldBuyMoney;

				IsChaos = true;
			}
			else
			{
				JewelCount++;

				JewelMoney += lpObj->ChaosBox[n].m_OldBuyMoney;
			}
		}
		else if (lpObj->ChaosBox[n].GetKind() == GET_ITEM(14, 13) || lpObj->ChaosBox[n].GetKind() == GET_ITEM(14, 14))
		{
			lpObj->ChaosBox[n].OldValue();

			JewelCount++;

			JewelMoney += lpObj->ChaosBox[n].m_OldBuyMoney;
		}
		else if (lpObj->ChaosBox[n].m_Level >= 4 && lpObj->ChaosBox[n].m_AddOption >= 1)
		{
			if (!IsItem)
			{
				MixMoney += lpObj->ChaosBox[n].m_BuyMoney;

				IsItem = true;
			}
			else
			{
				ItemCount++;

				ItemMoney += lpObj->ChaosBox[n].m_BuyMoney;
			}
		}
	}

	if (!IsChaos || !IsItem)
	{
		return false;
	}

	if (gServerInfo.m_ChaosItemMixRate[lpObj->AccountLevel] == -1)
	{
		rate = (MixMoney / 20000);
	}
	else
	{
		rate = gServerInfo.m_ChaosItemMixRate[lpObj->AccountLevel];
	}

	if (gServerInfo.m_ChaosItemMixAddItemRate[lpObj->AccountLevel] == -1)
	{
		rate += (ItemMoney / 20000);
	}
	else
	{
		rate += (ItemCount * gServerInfo.m_ChaosItemMixAddItemRate[lpObj->AccountLevel]);
	}

	if (gServerInfo.m_ChaosItemMixAddJewelRate[lpObj->AccountLevel] == -1)
	{
		rate += (JewelMoney / 20000);
	}
	else
	{
		rate += (JewelCount * gServerInfo.m_ChaosItemMixAddJewelRate[lpObj->AccountLevel]);
	}

	rate = ((rate > 100) ? 100 : rate);

	if (gServerInfo.m_ChaosItemMixCost[lpObj->AccountLevel] == -1)
	{
		money = rate * 10000;
	}
	else
	{
		money = gServerInfo.m_ChaosItemMixCost[lpObj->AccountLevel];
	}

	return true;
}

void CChaosBox::DevilSquareMix(LPOBJ lpObj)
{
	DWORD rate = 0;

	DWORD money = 0;

	int Level = 0;

	if (this->GetDevilSquareMixRates(lpObj->Index, rate, money, Level) == false)
	{
		return;
	}

	lpObj->ChaosSuccessRate = rate;

	lpObj->ChaosMoney = money;

	if (lpObj->Money < ((DWORD)lpObj->ChaosMoney))
	{
		this->GCChaosMixSend(lpObj->Index, 2, 0);

		return;
	}

	lpObj->Money -= lpObj->ChaosMoney;

	GCMoneySend(lpObj->Index, lpObj->Money);

	if ((GetLargeRand() % 100) < lpObj->ChaosSuccessRate)
	{
		GDCreateItemSend(lpObj->Index, 0xFF, 0, 0, GET_ITEM(14, 19), Level, 1, 0, 0, 0, -1, 0);

		gLog.Output(LOG_CHAOS_MIX, "[DevilSquareMix][Success][%s][%s] - (ChaosSuccessRate: %d, ChaosMoney: %d)", lpObj->Account, lpObj->Name, lpObj->ChaosSuccessRate, lpObj->ChaosMoney);
	}
	else
	{
		this->ChaosBoxInit(lpObj);

		this->GCChaosBoxSend(lpObj);

		this->GCChaosMixSend(lpObj->Index, 0, 0);

		gLog.Output(LOG_CHAOS_MIX, "[DevilSquareMix][Failure][%s][%s] - (ChaosSuccessRate: %d, ChaosMoney: %d)", lpObj->Account, lpObj->Name, lpObj->ChaosSuccessRate, lpObj->ChaosMoney);
	}
}

bool CChaosBox::GetDevilSquareMixRates(int aIndex, DWORD& rate, DWORD& money, int& EyeLevel)
{
	LPOBJ lpObj = &gObj[aIndex];

	int ChaosCount = 0;

	int EyeCount = 0;

	int KeyCount = 0;

	int KeyLevel = 0;

	for (int n = 0; n < CHAOS_BOX_SIZE; n++)
	{
		if (lpObj->ChaosBox[n].IsItem() == false)
		{
			continue;
		}

		if (lpObj->ChaosBox[n].GetKind() == GET_ITEM(12, 15))
		{
			ChaosCount++;
		}
		else if (lpObj->ChaosBox[n].GetKind() == GET_ITEM(14, 17))
		{
			EyeCount++;

			EyeLevel = lpObj->ChaosBox[n].m_Level;
		}
		else if (lpObj->ChaosBox[n].GetKind() == GET_ITEM(14, 18))
		{
			KeyCount++;

			KeyLevel = lpObj->ChaosBox[n].m_Level;
		}
	}

	if (ChaosCount != 1 || EyeCount != 1 || KeyCount != 1 || EyeLevel != KeyLevel)
	{
		return false;
	}

	if (EyeLevel > MAX_DS_LEVEL || KeyLevel > MAX_DS_LEVEL)
	{
		this->GCChaosMixSend(lpObj->Index, 8, 0);

		return false;
	}

	switch (EyeLevel)
	{
		case 1:
		{
			rate = gServerInfo.m_DevilSquareMixRate1[lpObj->AccountLevel];

			money = gServerInfo.m_DevilSquareMixCost1[lpObj->AccountLevel];

			break;
		}

		case 2:
		{
			rate = gServerInfo.m_DevilSquareMixRate2[lpObj->AccountLevel];

			money = gServerInfo.m_DevilSquareMixCost2[lpObj->AccountLevel];

			break;
		}

		case 3:
		{
			rate = gServerInfo.m_DevilSquareMixRate3[lpObj->AccountLevel];

			money = gServerInfo.m_DevilSquareMixCost3[lpObj->AccountLevel];

			break;
		}

		case 4:
		{
			rate = gServerInfo.m_DevilSquareMixRate4[lpObj->AccountLevel];

			money = gServerInfo.m_DevilSquareMixCost4[lpObj->AccountLevel];

			break;
		}
	}

	rate = ((rate > 100) ? 100 : rate);

	return true;
}

void CChaosBox::PlusItemLevelMix(LPOBJ lpObj, int type)
{
	DWORD rate = 0;

	DWORD money = 0;

	int ItemSlot = 0;

	if (this->GetPlusItemLevelMixRates(lpObj->Index, rate, money, type, ItemSlot) == false)
	{
		return;
	}

	lpObj->ChaosSuccessRate = rate;

	lpObj->ChaosMoney = money;

	if (lpObj->Money < ((DWORD)lpObj->ChaosMoney))
	{
		this->GCChaosMixSend(lpObj->Index, 2, 0);

		return;
	}

	lpObj->Money -= lpObj->ChaosMoney;

	GCMoneySend(lpObj->Index, lpObj->Money);

	if ((GetLargeRand() % 100) < lpObj->ChaosSuccessRate)
	{
		CItem item = lpObj->ChaosBox[ItemSlot];

		item.m_Level++;

		item.m_Durability = (float)gItemManager.GetItemDurability(item.m_Index, item.m_Level, item.IsExcItem(), item.m_SetOption);

		item.m_Durability = (item.m_Durability * lpObj->ChaosBox[ItemSlot].m_Durability) / item.m_BaseDurability;

		this->ChaosBoxInit(lpObj);

		gItemManager.ChaosBoxAddItem(lpObj->Index, item, 0);

		this->GCChaosMixSend(lpObj->Index, 1, &item);

		gLog.Output(LOG_CHAOS_MIX, "[PlusItemLevelMix][Success][%s][%s] - (Type: %d, ChaosSuccessRate: %d, ChaosMoney: %d)", lpObj->Account, lpObj->Name, type, lpObj->ChaosSuccessRate, lpObj->ChaosMoney);
	}
	else
	{
		this->ChaosBoxInit(lpObj);

		this->GCChaosBoxSend(lpObj);

		this->GCChaosMixSend(lpObj->Index, 0, 0);

		gLog.Output(LOG_CHAOS_MIX, "[PlusItemLevelMix][Failure][%s][%s] - (Type: %d, ChaosSuccessRate: %d, ChaosMoney: %d)", lpObj->Account, lpObj->Name, type, lpObj->ChaosSuccessRate, lpObj->ChaosMoney);
	}
}

bool CChaosBox::GetPlusItemLevelMixRates(int aIndex, DWORD& rate, DWORD& money, int type, int& ItemSlot)
{
	LPOBJ lpObj = &gObj[aIndex];

	int ChaosCount = 0;

	int BlessCount = 0;

	int SoulCount = 0;

	int ItemCount = 0;

	for (int n = 0; n < CHAOS_BOX_SIZE; n++)
	{
		if (lpObj->ChaosBox[n].IsItem() == false)
		{
			continue;
		}

		if (lpObj->ChaosBox[n].GetKind() == GET_ITEM(12, 15))
		{
			ChaosCount++;
		}
		else if (lpObj->ChaosBox[n].GetKind() == GET_ITEM(14, 13))
		{
			BlessCount++;
		}
		else if (lpObj->ChaosBox[n].GetKind() == GET_ITEM(14, 14))
		{
			SoulCount++;
		}
		else if (lpObj->ChaosBox[n].m_Level == (9 + type))
		{
			ItemCount++;

			ItemSlot = n;
		}
	}

	if (ChaosCount != 1 || SoulCount != (type + 1) || BlessCount != (type + 1) || ItemCount != 1)
	{
		return false;
	}

	switch (type)
	{
		case 0:
		{
			rate = gServerInfo.m_PlusItemLevelMixRate1[lpObj->AccountLevel];

			money = gServerInfo.m_PlusItemLevelMixCost1[lpObj->AccountLevel];

			break;
		}

		case 1:
		{
			rate = gServerInfo.m_PlusItemLevelMixRate2[lpObj->AccountLevel];

			money = gServerInfo.m_PlusItemLevelMixCost2[lpObj->AccountLevel];

			break;
		}

#if MU_VERSION >= MU_VERSION_099
		case 2:
		{
			rate = gServerInfo.m_PlusItemLevelMixRate3[lpObj->AccountLevel];

			money = gServerInfo.m_PlusItemLevelMixCost3[lpObj->AccountLevel];

			break;
		}

		case 3:
		{
			rate = gServerInfo.m_PlusItemLevelMixRate4[lpObj->AccountLevel];

			money = gServerInfo.m_PlusItemLevelMixCost4[lpObj->AccountLevel];

			break;
		}
#endif

		default:
		{
			return false;
		}
	}

#if MU_VERSION >= MU_VERSION_099
	// +12 y +13 con la tasa en 0: apagadas.
	if (type >= 2 && rate == 0)
	{
		return false;
	}
#endif

	if (lpObj->ChaosBox[ItemSlot].m_LuckOption != 0)
	{
		rate += gServerInfo.m_PlusItemLevelAddLuckRate[lpObj->AccountLevel];
	}

	rate = ((rate > 100) ? 100 : rate);

	return true;
}

void CChaosBox::DinorantMix(LPOBJ lpObj)
{
	DWORD rate = 0;

	DWORD money = 0;

	if (this->GetDinorantMixRates(lpObj->Index, rate, money) == false)
	{
		return;
	}

	lpObj->ChaosSuccessRate = rate;

	lpObj->ChaosMoney = money;

	if (lpObj->Money < ((DWORD)lpObj->ChaosMoney))
	{
		this->GCChaosMixSend(lpObj->Index, 2, 0);

		return;
	}

	lpObj->Money -= lpObj->ChaosMoney;

	GCMoneySend(lpObj->Index, lpObj->Money);

	if ((GetLargeRand() % 100) < lpObj->ChaosSuccessRate)
	{
		WORD ItemIndex = GET_ITEM(13, 3);

		BYTE ItemExceOption = 0;

		gItemOptionRate.GetItemExceOption(3, &ItemExceOption);

		gItemOptionRate.MakeExceOption(ItemIndex, ItemExceOption, &ItemExceOption);

		GDCreateItemSend(lpObj->Index, 0xFF, 0, 0, ItemIndex, 0, 255, 0, 0, 0, -1, ItemExceOption);

		gLog.Output(LOG_CHAOS_MIX, "[DinorantMix][Success][%s][%s] - (ChaosSuccessRate: %d, ChaosMoney: %d)", lpObj->Account, lpObj->Name, lpObj->ChaosSuccessRate, lpObj->ChaosMoney);
	}
	else
	{
		this->ChaosBoxInit(lpObj);

		this->GCChaosBoxSend(lpObj);

		this->GCChaosMixSend(lpObj->Index, 0, 0);

		gLog.Output(LOG_CHAOS_MIX, "[DinorantMix][Failure][%s][%s] - (ChaosSuccessRate: %d, ChaosMoney: %d)", lpObj->Account, lpObj->Name, lpObj->ChaosSuccessRate, lpObj->ChaosMoney);
	}
}

bool CChaosBox::GetDinorantMixRates(int aIndex, DWORD& rate, DWORD& money)
{
	LPOBJ lpObj = &gObj[aIndex];

	int ChaosCount = 0;

	int UniriaCount = 0;

	for (int n = 0; n < CHAOS_BOX_SIZE; n++)
	{
		if (lpObj->ChaosBox[n].IsItem() == false)
		{
			continue;
		}

		if (lpObj->ChaosBox[n].GetKind() == GET_ITEM(12, 15))
		{
			ChaosCount++;
		}
		else if (lpObj->ChaosBox[n].GetKind() == GET_ITEM(13, 2) && lpObj->ChaosBox[n].m_Durability == 255)
		{
			UniriaCount++;
		}
	}

	if (ChaosCount != 1 || UniriaCount != 10)
	{
		return false;
	}

	rate = gServerInfo.m_DinorantMixRate[lpObj->AccountLevel];

	rate = ((rate > 100) ? 100 : rate);

	money = gServerInfo.m_DinorantMixCost[lpObj->AccountLevel];

	return true;
}

void CChaosBox::FruitMix(LPOBJ lpObj)
{
	DWORD rate = 0;

	DWORD money = 0;

	if (this->GetFruitMixRates(lpObj->Index, rate, money) == false)
	{
		return;
	}

	lpObj->ChaosSuccessRate = rate;

	lpObj->ChaosMoney = money;

	if (lpObj->Money < ((DWORD)lpObj->ChaosMoney))
	{
		this->GCChaosMixSend(lpObj->Index, 2, 0);

		return;
	}

	lpObj->Money -= lpObj->ChaosMoney;

	GCMoneySend(lpObj->Index, lpObj->Money);

	if ((GetLargeRand() % 100) < lpObj->ChaosSuccessRate)
	{
		BYTE ItemLevel = GetLargeRand() % 4;

		GDCreateItemSend(lpObj->Index, 0xFF, 0, 0, GET_ITEM(13, 15), ItemLevel, 0, 0, 0, 0, -1, 0);

		gLog.Output(LOG_CHAOS_MIX, "[FruitMix][Success][%s][%s] - (ChaosSuccessRate: %d, ChaosMoney: %d)", lpObj->Account, lpObj->Name, lpObj->ChaosSuccessRate, lpObj->ChaosMoney);
	}
	else
	{
		this->ChaosBoxInit(lpObj);

		this->GCChaosBoxSend(lpObj);

		this->GCChaosMixSend(lpObj->Index, 0, 0);

		gLog.Output(LOG_CHAOS_MIX, "[FruitMix][Failure][%s][%s] - (ChaosSuccessRate: %d, ChaosMoney: %d)", lpObj->Account, lpObj->Name, lpObj->ChaosSuccessRate, lpObj->ChaosMoney);
	}
}

bool CChaosBox::GetFruitMixRates(int aIndex, DWORD& rate, DWORD& money)
{
	LPOBJ lpObj = &gObj[aIndex];

	int ChaosCount = 0;

	int CreationCount = 0;

	for (int n = 0; n < CHAOS_BOX_SIZE; n++)
	{
		if (lpObj->ChaosBox[n].IsItem() == false)
		{
			continue;
		}

		if (lpObj->ChaosBox[n].GetKind() == GET_ITEM(12, 15))
		{
			ChaosCount++;
		}
		else if (lpObj->ChaosBox[n].GetKind() == GET_ITEM(14, 22))
		{
			CreationCount++;
		}
	}

	if (ChaosCount != 1 || CreationCount != 1)
	{
		return false;
	}

	rate = gServerInfo.m_FruitMixRate[lpObj->AccountLevel];

	rate = ((rate > 100) ? 100 : rate);

	money = gServerInfo.m_FruitMixCost[lpObj->AccountLevel];

	return true;
}

void CChaosBox::Wing1Mix(LPOBJ lpObj)
{
	DWORD rate = 0;

	DWORD money = 0;

	if (this->GetWing1MixRates(lpObj->Index, rate, money) == false)
	{
		return;
	}

	lpObj->ChaosSuccessRate = rate;

	lpObj->ChaosMoney = money;

	if (lpObj->Money < ((DWORD)lpObj->ChaosMoney))
	{
		this->GCChaosMixSend(lpObj->Index, 2, 0);

		return;
	}

	lpObj->Money -= lpObj->ChaosMoney;

	GCMoneySend(lpObj->Index, lpObj->Money);

	if ((GetLargeRand() % 100) < lpObj->ChaosSuccessRate)
	{
		WORD ItemIndex = 0;

		BYTE ItemOption2 = 0;

		BYTE ItemOption3 = 0;

		CRandomManager RandomManager;

		RandomManager.AddElement(GET_ITEM(12, 0), 1);

		RandomManager.AddElement(GET_ITEM(12, 1), 1);

		RandomManager.AddElement(GET_ITEM(12, 2), 1);

		RandomManager.GetRandomElement(&ItemIndex);

		gItemOptionRate.GetItemLuckOption(5, &ItemOption2);

		gItemOptionRate.GetItemAddOption(5, &ItemOption3);

		GDCreateItemSend(lpObj->Index, 0xFF, 0, 0, ItemIndex, 0, 0, 0, ItemOption2, ItemOption3, -1, 0);

		gLog.Output(LOG_CHAOS_MIX, "[Wing1Mix][Success][%s][%s] - (ChaosSuccessRate: %d, ChaosMoney: %d)", lpObj->Account, lpObj->Name, lpObj->ChaosSuccessRate, lpObj->ChaosMoney);
	}
	else
	{
		this->ChaosBoxInit(lpObj);

		this->GCChaosBoxSend(lpObj);

		this->GCChaosMixSend(lpObj->Index, 0, 0);

		gLog.Output(LOG_CHAOS_MIX, "[Wing1Mix][Failure][%s][%s] - (ChaosSuccessRate: %d, ChaosMoney: %d)", lpObj->Account, lpObj->Name, lpObj->ChaosSuccessRate, lpObj->ChaosMoney);
	}
}

bool CChaosBox::GetWing1MixRates(int aIndex, DWORD& rate, DWORD& money)
{
	LPOBJ lpObj = &gObj[aIndex];

	int MixMoney = 0;

	bool IsChaos = false;

	int JewelCount = 0;

	int JewelMoney = 0;

	bool IsItem = false;

	int ItemCount = 0;

	int ItemMoney = 0;

	for (int n = 0; n < CHAOS_BOX_SIZE; n++)
	{
		if (lpObj->ChaosBox[n].IsItem() == false)
		{
			continue;
		}

		if (lpObj->ChaosBox[n].GetKind() == GET_ITEM(12, 15))
		{
			lpObj->ChaosBox[n].OldValue();

			if (!IsChaos)
			{
				MixMoney += lpObj->ChaosBox[n].m_OldBuyMoney;

				IsChaos = true;
			}
			else
			{
				JewelCount++;

				JewelMoney += lpObj->ChaosBox[n].m_OldBuyMoney;
			}
		}
		else if (lpObj->ChaosBox[n].GetKind() == GET_ITEM(14, 13) || lpObj->ChaosBox[n].GetKind() == GET_ITEM(14, 14))
		{
			JewelCount++;

			lpObj->ChaosBox[n].OldValue();

			JewelMoney += lpObj->ChaosBox[n].m_OldBuyMoney;
		}
		else if ((lpObj->ChaosBox[n].GetKind() == GET_ITEM(2, 6) || lpObj->ChaosBox[n].GetKind() == GET_ITEM(4, 6) || lpObj->ChaosBox[n].GetKind() == GET_ITEM(5, 7)) && lpObj->ChaosBox[n].m_Level >= 4 && lpObj->ChaosBox[n].m_AddOption >= 1)
		{
			if (!IsItem)
			{
				MixMoney += lpObj->ChaosBox[n].m_BuyMoney;

				IsItem = true;
			}
			else
			{
				ItemCount++;

				ItemMoney += lpObj->ChaosBox[n].m_BuyMoney;
			}
		}
		else if (lpObj->ChaosBox[n].m_Level >= 4 && lpObj->ChaosBox[n].m_AddOption >= 1)
		{
			ItemCount++;

			ItemMoney += lpObj->ChaosBox[n].m_BuyMoney;
		}
	}

	if (!IsChaos || !IsItem)
	{
		return false;
	}

	if (gServerInfo.m_Wing1MixRate[lpObj->AccountLevel] == -1)
	{
		rate = (MixMoney / 20000);
	}
	else
	{
		rate = gServerInfo.m_Wing1MixRate[lpObj->AccountLevel];
	}

	if (gServerInfo.m_Wing1MixAddItemRate[lpObj->AccountLevel] == -1)
	{
		rate += (ItemMoney / 20000);
	}
	else
	{
		rate += (ItemCount * gServerInfo.m_Wing1MixAddItemRate[lpObj->AccountLevel]);
	}

	if (gServerInfo.m_Wing1MixAddJewelRate[lpObj->AccountLevel] == -1)
	{
		rate += (JewelMoney / 20000);
	}
	else
	{
		rate += (JewelCount * gServerInfo.m_Wing1MixAddJewelRate[lpObj->AccountLevel]);
	}

	rate = ((rate > 100) ? 100 : rate);

	if (gServerInfo.m_Wing1MixCost[lpObj->AccountLevel] == -1)
	{
		money = rate * 10000;
	}
	else
	{
		money = gServerInfo.m_Wing1MixCost[lpObj->AccountLevel];
	}

	return true;
}

void CChaosBox::BloodCastleMix(LPOBJ lpObj)
{
	DWORD rate = 0;

	DWORD money = 0;

	int Level = 0;

	if (this->GetBloodCastleMixRates(lpObj->Index, rate, money, Level) == false)
	{
		return;
	}

	lpObj->ChaosSuccessRate = rate;

	lpObj->ChaosMoney = money;

	if (lpObj->Money < ((DWORD)lpObj->ChaosMoney))
	{
		this->GCChaosMixSend(lpObj->Index, 2, 0);

		return;
	}

	lpObj->Money -= lpObj->ChaosMoney;

	GCMoneySend(lpObj->Index, lpObj->Money);

	if ((GetLargeRand() % 100) <= lpObj->ChaosSuccessRate)
	{
		GDCreateItemSend(lpObj->Index, 0xFF, 0, 0, GET_ITEM(13, 18), Level, 1, 0, 0, 0, -1, 0);

		gLog.Output(LOG_CHAOS_MIX, "[BloodCastleMix][Success][%s][%s] - (ChaosSuccessRate: %d, ChaosMoney: %d)", lpObj->Account, lpObj->Name, lpObj->ChaosSuccessRate, lpObj->ChaosMoney);
	}
	else
	{
		this->ChaosBoxInit(lpObj);

		this->GCChaosBoxSend(lpObj);

		this->GCChaosMixSend(lpObj->Index, 0, 0);

		gLog.Output(LOG_CHAOS_MIX, "[BloodCastleMix][Failure][%s][%s] - (ChaosSuccessRate: %d, ChaosMoney: %d)", lpObj->Account, lpObj->Name, lpObj->ChaosSuccessRate, lpObj->ChaosMoney);
	}
}

bool CChaosBox::GetBloodCastleMixRates(int aIndex, DWORD& rate, DWORD& money, int& ScrollLevel)
{
	LPOBJ lpObj = &gObj[aIndex];

	int ChaosCount = 0;

	int ScrollCount = 0;

	int BoneCount = 0;

	int BoneLevel = 0;

	for (int n = 0; n < CHAOS_BOX_SIZE; n++)
	{
		if (lpObj->ChaosBox[n].IsItem() == false)
		{
			continue;
		}

		if (lpObj->ChaosBox[n].GetKind() == GET_ITEM(12, 15))
		{
			ChaosCount++;
		}
		else if (lpObj->ChaosBox[n].GetKind() == GET_ITEM(13, 16))
		{
			ScrollCount++;

			ScrollLevel = lpObj->ChaosBox[n].m_Level;
		}
		else if (lpObj->ChaosBox[n].GetKind() == GET_ITEM(13, 17))
		{
			BoneCount++;

			BoneLevel = lpObj->ChaosBox[n].m_Level;
		}
	}

	if (ChaosCount != 1 || ScrollCount != 1 || BoneCount != 1 || ScrollLevel != BoneLevel)
	{
		return false;
	}

	if (ScrollLevel > MAX_BC_LEVEL || BoneLevel > MAX_BC_LEVEL)
	{
		this->GCChaosMixSend(lpObj->Index, 8, 0);

		return false;
	}

	switch (ScrollLevel)
	{
		case 1:
		{
			rate = gServerInfo.m_BloodCastleMixRate1[lpObj->AccountLevel];

			money = gServerInfo.m_BloodCastleMixCost1[lpObj->AccountLevel];

			break;
		}

		case 2:
		{
			rate = gServerInfo.m_BloodCastleMixRate2[lpObj->AccountLevel];

			money = gServerInfo.m_BloodCastleMixCost2[lpObj->AccountLevel];

			break;
		}

		case 3:
		{
			rate = gServerInfo.m_BloodCastleMixRate3[lpObj->AccountLevel];

			money = gServerInfo.m_BloodCastleMixCost3[lpObj->AccountLevel];

			break;
		}

		case 4:
		{
			rate = gServerInfo.m_BloodCastleMixRate4[lpObj->AccountLevel];

			money = gServerInfo.m_BloodCastleMixCost4[lpObj->AccountLevel];

			break;
		}

		case 5:
		{
			rate = gServerInfo.m_BloodCastleMixRate5[lpObj->AccountLevel];

			money = gServerInfo.m_BloodCastleMixCost5[lpObj->AccountLevel];

			break;
		}

		case 6:
		{
			rate = gServerInfo.m_BloodCastleMixRate6[lpObj->AccountLevel];

			money = gServerInfo.m_BloodCastleMixCost6[lpObj->AccountLevel];

			break;
		}
	}

	rate = ((rate > 100) ? 100 : rate);

	return true;
}

void CChaosBox::Wing2Mix(LPOBJ lpObj)
{
	DWORD rate = 0;

	DWORD money = 0;

	if (this->GetWing2MixRates(lpObj->Index, rate, money) == false)
	{
		return;
	}

	lpObj->ChaosSuccessRate = rate;

	lpObj->ChaosMoney = money;

	if (lpObj->Money < ((DWORD)lpObj->ChaosMoney))
	{
		this->GCChaosMixSend(lpObj->Index, 2, 0);

		return;
	}

	lpObj->Money -= lpObj->ChaosMoney;

	GCMoneySend(lpObj->Index, lpObj->Money);

	if ((GetLargeRand() % 100) < lpObj->ChaosSuccessRate)
	{
		WORD ItemIndex = 0;

		BYTE ItemLuckOption = 0;

		BYTE ItemAddOption = 0;

		BYTE ItemExceOption = 0;

		CRandomManager RandomManager;

		RandomManager.AddElement(GET_ITEM(12, 3), (100 - gServerInfo.m_Wing2CustomMixRate[lpObj->AccountLevel]));

		RandomManager.AddElement(GET_ITEM(12, 4), (100 - gServerInfo.m_Wing2CustomMixRate[lpObj->AccountLevel]));

		RandomManager.AddElement(GET_ITEM(12, 5), (100 - gServerInfo.m_Wing2CustomMixRate[lpObj->AccountLevel]));

		RandomManager.AddElement(GET_ITEM(12, 6), (100 - gServerInfo.m_Wing2CustomMixRate[lpObj->AccountLevel]));

		for (int n = 0; n < MAX_CUSTOM_WING; n++)
		{
			CUSTOM_WING_INFO* lpInfo = gCustomWing.GetInfo(n);

			if (lpInfo == NULL)
			{
				continue;
			}

			// Un ala que no es de la seccion 12 (la Capa del Lord, 13,30) no
			// sale de la mezcla de alas: tiene la suya.
			if (GET_ITEM_SECTION(lpInfo->ItemIndex) != 12)
			{
				continue;
			}

			RandomManager.AddElement(lpInfo->ItemIndex, gServerInfo.m_Wing2CustomMixRate[lpObj->AccountLevel]);
		}

		RandomManager.GetRandomElement(&ItemIndex);

#if MU_VERSION >= MU_VERSION_099
		// Con el Crest of Monarch sale la Capa del Lord (Webzen 0.99.15).
		for (int n = 0; n < CHAOS_BOX_SIZE; n++)
		{
			if (lpObj->ChaosBox[n].IsItem() != false && lpObj->ChaosBox[n].GetKind() == GET_ITEM(13, 14) && lpObj->ChaosBox[n].m_Level == 1)
			{
				ItemIndex = GET_ITEM(13, 30);
			}
		}
#endif

		gItemOptionRate.GetItemLuckOption(4, &ItemLuckOption);

		gItemOptionRate.GetItemAddOption(4, &ItemAddOption);

		gItemOptionRate.GetItemExceOption(4, &ItemExceOption);

		gItemOptionRate.MakeExceOption(ItemIndex, ItemExceOption, &ItemExceOption);

		GDCreateItemSend(lpObj->Index, 0xFF, 0, 0, ItemIndex, 0, 0, 0, ItemLuckOption, ItemAddOption, -1, (ItemExceOption + (32 * (GetLargeRand() % 2))));

		gLog.Output(LOG_CHAOS_MIX, "[Wing2Mix][Success][%s][%s] - (ChaosSuccessRate: %d, ChaosMoney: %d)", lpObj->Account, lpObj->Name, lpObj->ChaosSuccessRate, lpObj->ChaosMoney);
	}
	else
	{
		this->ChaosBoxInit(lpObj);

		this->GCChaosBoxSend(lpObj);

		this->GCChaosMixSend(lpObj->Index, 0, 0);

		gLog.Output(LOG_CHAOS_MIX, "[Wing2Mix][Failure][%s][%s] - (ChaosSuccessRate: %d, ChaosMoney: %d)", lpObj->Account, lpObj->Name, lpObj->ChaosSuccessRate, lpObj->ChaosMoney);
	}
}

bool CChaosBox::GetWing2MixRates(int aIndex, DWORD& rate, DWORD& money)
{
	LPOBJ lpObj = &gObj[aIndex];

	int ChaosCount = 0;

	int FeatherCount = 0;

	int WingItemCount = 0;

	int WingItemMoney = 0;

	int ItemCount = 0;

	int ItemMoney = 0;

	for (int n = 0; n < CHAOS_BOX_SIZE; n++)
	{
		if (lpObj->ChaosBox[n].IsItem() == false)
		{
			continue;
		}

		if (lpObj->ChaosBox[n].GetKind() == GET_ITEM(12, 15))
		{
			ChaosCount++;
		}
#if MU_VERSION >= MU_VERSION_099
		// 0.99: con el Crest of Monarch (13,14 +1) en lugar de la pluma, la
		// misma mezcla da la Capa del Lord (Wing2Mix).
		else if (lpObj->ChaosBox[n].GetKind() == GET_ITEM(13, 14) && lpObj->ChaosBox[n].m_Level <= 1)
#else
		else if (lpObj->ChaosBox[n].GetKind() == GET_ITEM(13, 14) && lpObj->ChaosBox[n].m_Level == 0)
#endif
		{
			FeatherCount++;
		}
		else if ((lpObj->ChaosBox[n].GetKind() >= GET_ITEM(12, 0) && lpObj->ChaosBox[n].GetKind() <= GET_ITEM(12, 2)))
		{
			WingItemCount++;

			WingItemMoney += lpObj->ChaosBox[n].m_BuyMoney;
		}
		else if (lpObj->ChaosBox[n].IsExcItem() != false && lpObj->ChaosBox[n].m_Level >= 4)
		{
			ItemCount++;

			ItemMoney += lpObj->ChaosBox[n].m_BuyMoney;
		}
	}

	if (ChaosCount != 1 || FeatherCount != 1 || WingItemCount != 1)
	{
		return false;
	}

	if (gServerInfo.m_Wing2MixRate[lpObj->AccountLevel] == -1)
	{
		rate = (WingItemMoney / 4000000);
	}
	else
	{
		rate = gServerInfo.m_Wing2MixRate[lpObj->AccountLevel];
	}

	if (gServerInfo.m_Wing2MixAddItemRate[lpObj->AccountLevel] == -1)
	{
		rate += (ItemMoney / 40000);
	}
	else
	{
		rate += (ItemCount * gServerInfo.m_Wing2MixAddItemRate[lpObj->AccountLevel]);
	}

	if (gServerInfo.m_Wing2MixRate[lpObj->AccountLevel] == -1)
	{
		rate = ((rate > 90) ? 90 : rate);
	}
	else
	{
		rate = ((rate > 100) ? 100 : rate);
	}

	money = gServerInfo.m_Wing2MixCost[lpObj->AccountLevel];

	return true;
}