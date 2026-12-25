#pragma once

#include "ChaosRecipes.h"

#include <vector>

#include "ItemManager.h"
#include "ProtocolDefines.h"
#include "User.h"

enum eChaosMixNumber
{
	CHAOS_MIX_CHAOS_ITEM = 1,
	CHAOS_MIX_DEVIL_SQUARE = 2,
	CHAOS_MIX_PLUS_ITEM_LEVEL1 = 3,
	CHAOS_MIX_PLUS_ITEM_LEVEL2 = 4,
	CHAOS_MIX_DINORANT = 5,
	CHAOS_MIX_FRUIT = 6,
	CHAOS_MIX_WING2 = 7,
	CHAOS_MIX_BLOOD_CASTLE = 8,
	CHAOS_MIX_WING1 = 11,
#if MU_VERSION >= MU_VERSION_099
	// 0.99: +12 y +13 (Webzen usa 22 y 23, que acá son recetas de Recipes.toml).
	CHAOS_MIX_PLUS_ITEM_LEVEL3 = 12,
	CHAOS_MIX_PLUS_ITEM_LEVEL4 = 13,
#endif
};

//**********************************************//
//************ GameServer -> Client ************//
//**********************************************//

struct PMSG_CHAOS_MIX_SEND
{
	PBMSG_HEAD header; // C1:86
	BYTE result;
	BYTE ItemInfo[MAX_ITEM_INFO];
};

struct PMSG_CHAOS_MIX_RATE_SEND
{
	PBMSG_HEAD header; // C1:88
	DWORD rate;
	DWORD money;
	// Desde la 0.97.50: la receta que reconoció el server (GetChaosMixType).
	// Un cliente anterior lee sólo los 12 primeros bytes.
	int type;
};

// La misma respuesta para una receta agregada (Data/ChaosMix/Recipes.toml):
// agrega lo que el cliente no tiene en su Text.bmd, en el idioma del jugador.
struct PMSG_CHAOS_MIX_RECIPE_SEND
{
	PBMSG_HEAD header; // C1:88
	DWORD rate;
	DWORD money;
	int type;
	BYTE width;		// tamaño del item que sale, para ver si entra en el inventario
	BYTE height;
	BYTE lines;		// líneas de ayuda
	BYTE reserved;
	char name[CHAOS_RECIPE_TEXT_SIZE];
	char help[CHAOS_RECIPE_HELP_LINES][CHAOS_RECIPE_TEXT_SIZE];
};

// C2:F3:E5 — el título y el menú del selector de un NPC de mezclas
// (Data/ChaosMix/Npcs.toml).  Va justo antes del 0x30 que abre el chaos box: el
// cliente muestra este selector en lugar del del Chaos Goblin.  Un cliente
// anterior lo ignora y muestra el del Goblin; las recetas son las mismas.
struct PMSG_CHAOS_STATION_ITEM
{
	BYTE enabled;
	BYTE lines;		// líneas de ayuda
	char name[CHAOS_RECIPE_TEXT_SIZE];
	char help[CHAOS_STATION_MENU_HELP][CHAOS_RECIPE_TEXT_SIZE];
};

struct PMSG_CHAOS_STATION_SEND
{
	PSWMSG_HEAD header; // C2:F3:E5
	BYTE count;		// opciones del menú
	WORD npc;		// índice de Monster.txt
	char name[CHAOS_RECIPE_TEXT_SIZE];
	PMSG_CHAOS_STATION_ITEM item[CHAOS_STATION_MENU_ITEMS];
};

static_assert(sizeof(PMSG_CHAOS_STATION_ITEM) == 2 + CHAOS_RECIPE_TEXT_SIZE * (1 + CHAOS_STATION_MENU_HELP), "F3:E5 opción");
static_assert(sizeof(PMSG_CHAOS_STATION_SEND) == 8 + CHAOS_RECIPE_TEXT_SIZE + CHAOS_STATION_MENU_ITEMS * sizeof(PMSG_CHAOS_STATION_ITEM), "F3:E5");

// C2:F3:DC — las recetas de un NPC de mezclas, para la guía del panel del
// chaos box (el botón "Recetas").  Va después del F3:E5.  Un cliente anterior
// lo ignora.
#define CHAOS_GUIDE_MAX_RECIPES 64      // 64 * 105 bytes: entra en un paquete de 8192

struct PMSG_CHAOS_GUIDE_INGREDIENT
{
	BYTE section;
	BYTE index[2];		// little endian
	BYTE count;
	BYTE minLevel;
	BYTE maxLevel;
};

struct PMSG_CHAOS_GUIDE_RECIPE
{
	BYTE kind;		// eChaosRecipeKind
	BYTE glow;		// dye: el color
	BYTE ingredients;
	BYTE resultSection;	// create: el item que sale
	BYTE resultIndex[2];
	BYTE resultLevel;
	BYTE rate;
	BYTE menu;		// botón del selector (1 o 2); 0 = en todos
	char name[CHAOS_RECIPE_TEXT_SIZE];
	PMSG_CHAOS_GUIDE_INGREDIENT ingredient[CHAOS_RECIPE_MAX_INGREDIENTS];
};

struct PMSG_CHAOS_GUIDE_SEND
{
	PSWMSG_HEAD header; // C2:F3:DC
	BYTE count;
	// PMSG_CHAOS_GUIDE_RECIPE recipe[count];
};

static_assert(sizeof(PMSG_CHAOS_GUIDE_INGREDIENT) == 6, "F3:DC ingrediente");
static_assert(sizeof(PMSG_CHAOS_GUIDE_RECIPE) == 9 + CHAOS_RECIPE_TEXT_SIZE + 6 * CHAOS_RECIPE_MAX_INGREDIENTS, "F3:DC receta");
static_assert(sizeof(PMSG_CHAOS_GUIDE_SEND) == 6, "F3:DC");

//**********************************************//
//************ Client -> GameServer ************//
//**********************************************//

struct PMSG_CHAOS_MIX_RECV
{
	PBMSG_HEAD header; // C1:86
	BYTE type;
};

struct PMSG_CHAOS_MIX_RATE_RECV
{
	PBMSG_HEAD header; // C1:88
	int type;
};

//**********************************************//
//**********************************************//
//**********************************************//

class CChaosBox
{
public:

	CChaosBox();

	~CChaosBox();

	void ChaosBoxInit(LPOBJ lpObj);

	void ChaosBoxItemDown(LPOBJ lpObj, int slot);

	void ChaosBoxItemKeep(LPOBJ lpObj, int slot);

	void GCChaosBoxSend(LPOBJ lpObj);

	void CGChaosMixCloseRecv(int aIndex);

	void CGChaosMixRecv(PMSG_CHAOS_MIX_RECV* lpMsg, int aIndex);

	void GCChaosMixSend(int aIndex, BYTE result, CItem* lpItem);

	void CGChaosMixRateRecv(PMSG_CHAOS_MIX_RATE_RECV* lpMsg, int aIndex);

	bool GetChaosMixRateAndMoney(int aIndex, int type, DWORD& rate, DWORD& money);

	int GetChaosMixType(LPOBJ lpObj);

	// Mezclas agregadas (Data/ChaosMix/Recipes.toml y Npcs.toml).
	void LoadRecipes(const char* dataDir);

	const ChaosRecipeDef* FindRecipe(int id) const;

	// La receta del NPC que abrió el chaos box que coincide con su contenido.
	// En una add_skill, dye o undye, `targetSlot` es el lugar del item que se modifica.
	const ChaosRecipeDef* MatchRecipe(LPOBJ lpObj, int* targetSlot = nullptr) const;

	// El NPC de mezclas con el que habla el jugador (índice de Monster.txt).
	int GetMixNpc(LPOBJ lpObj) const;

	const ChaosStationDef* FindStation(int npc) const;

	void GCChaosStationSend(int aIndex, const ChaosStationDef& station);

	void GCChaosGuideSend(int aIndex, int npc);

	bool GetRecipeRate(LPOBJ lpObj, const ChaosRecipeDef& recipe, DWORD& rate, int& targetSlot) const;

	void RecipeMix(LPOBJ lpObj, const ChaosRecipeDef& recipe);

	void SkillMix(LPOBJ lpObj, const ChaosRecipeDef& recipe);

	void GlowMix(LPOBJ lpObj, const ChaosRecipeDef& recipe);

	void ChaosItemMix(LPOBJ lpObj);
	bool GetChaosItemMixRates(int aIndex, DWORD& rate, DWORD& money);

	void DevilSquareMix(LPOBJ lpObj);
	bool GetDevilSquareMixRates(int aIndex, DWORD& rate, DWORD& money, int& EyeLevel);

	void PlusItemLevelMix(LPOBJ lpObj, int type);
	bool GetPlusItemLevelMixRates(int aIndex, DWORD& rate, DWORD& money, int type, int& ItemSlot);

	void DinorantMix(LPOBJ lpObj);
	bool GetDinorantMixRates(int aIndex, DWORD& rate, DWORD& money);

	void FruitMix(LPOBJ lpObj);
	bool GetFruitMixRates(int aIndex, DWORD& rate, DWORD& money);

	void Wing1Mix(LPOBJ lpObj);
	bool GetWing1MixRates(int aIndex, DWORD& rate, DWORD& money);

	void BloodCastleMix(LPOBJ lpObj);
	bool GetBloodCastleMixRates(int aIndex, DWORD& rate, DWORD& money, int& ScrollLevel);

	void Wing2Mix(LPOBJ lpObj);
	bool GetWing2MixRates(int aIndex, DWORD& rate, DWORD& money);

private:

	std::vector<ChaosRecipeDef> m_Recipes;

	std::vector<ChaosStationDef> m_Stations;
};

extern CChaosBox gChaosBox;