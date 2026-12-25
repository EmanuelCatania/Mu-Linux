#pragma once

#include "../Common/MuVersion.h"

#define INVENTORY_WEAR_SIZE 12
#define INVENTORY_MAIN_SIZE 76
#if MU_VERSION >= MU_VERSION_098
// 0.98: la tienda personal ocupa 76..107 (8x4), como en la 0.99.
#define INVENTORY_SIZE 108
#else
#define INVENTORY_SIZE 76
#endif
#define TRADE_SIZE 32
#define WAREHOUSE_SIZE 120
#define CHAOS_BOX_SIZE 32
#define MAX_EXC_OPTION 6
#define MAX_SPECIAL_OPTION 9
#define MAX_RESISTANCE_TYPE 4
#define MAX_ITEM_PRICE 2000000000
#define MAX_ITEM_BYTE_SIZE 10

// Colores de los Glow Crystals (CItem::m_Glow).  El cliente tiene la misma
// paleta: el índice viaja tal cual.
#define ITEM_GLOW_NONE 0
#define ITEM_GLOW_MAX 24                // 1..12 el Glow Crystal (14, 100) +0..+11,
                                        // 13..24 el de mezclas (14, 101) +0..+11

enum eSpecialNumber
{
	SPECIAL_SKILL_OPTION = 0, // SKILL
	SPECIAL_LUCK_OPTION = 1, // LUCK
	SPECIAL_ADDITIONAL_OPTION = 2, // ADDOPTION
	SPECIAL_EXCELLENT1 = 3,
	SPECIAL_EXCELLENT2 = 4,
	SPECIAL_EXCELLENT3 = 5,
	SPECIAL_EXCELLENT4 = 6,
	SPECIAL_EXCELLENT5 = 7,
	SPECIAL_EXCELLENT6 = 8,
};

// Las armas, los escudos y las cinco piezas de armadura (las secciones 0 a 11),
// sin las flechas y las saetas: los items que tienen el brillo de los +N.
bool ItemGlow_Supports(int index);

// 0.99: opción de set de un ítem ancient (CItem::m_SetOption), con los valores
// de Webzen: 0 = no es ancient; si no, bits 0-1 = a cuál de los dos sets del
// ítem pertenece (1 o 2) y bits 2-3 = el bono de stat (1 = +5, 2 = +10).  O sea
// 5, 6, 9 o 10.  Al cliente viaja tal cual en el byte 4 del ítem.  En la base
// el ítem no tiene un byte libre: se guarda como un código de 0 a 4 en los
// tres bits altos del byte del brillo (el brillo usa los cinco bajos).
#define ITEM_GLOW_STORED_MASK 0x1F
#define ITEM_SET_STORED_SHIFT 5

static_assert(ITEM_GLOW_MAX <= ITEM_GLOW_STORED_MASK, "el brillo guardado tiene que entrar en cinco bits");

BYTE ItemSetOption_Pack(BYTE setOption);    // m_SetOption -> código guardado (0..4)

BYTE ItemSetOption_Unpack(BYTE code);       // código guardado -> m_SetOption

class CItem
{
public:

	CItem();

	void Clear();

	bool IsItem();

	// 0.97.20: índice con el que la lógica decide qué clase de item es (arco,
	// ala, joya, poción...): el del vanilla que imita un agregado (>= 512),
	// el propio para un vanilla.  m_Index sigue siendo el item real (tabla,
	// formato del item, base de datos).
	int GetKind() const;

	bool IsExcItem();

	// 0.99: ancient (tiene opción de set y el ítem es de algún set).
	bool IsSetItem() const;

	bool IsClass(int Class, int ChangeUp);

	void Convert(int index, BYTE SkillOption, BYTE LuckOption, BYTE AddOption, BYTE ExceOption);

	void Value();

	void OldValue();

	int GetItemSkill();

	int GetDamageMin();

	int GetDamageMax();

	int GetDefense();

	int GetDefenseSuccessRate();

	bool WeaponDurabilityDown(int aIndex, int defense, int type);

	bool ArmorDurabilityDown(int aIndex, int damage);

	bool WingDurabilityDown(int aIndex, int decrease);

	bool PendantDurabilityDown(int aIndex, int decrease);

	bool RingDurabilityDown(int aIndex, int decrease);

	bool CheckDurabilityState();

public:

	DWORD m_Serial;

	short m_Index;

	short m_Level;

	BYTE m_Slot;

	BYTE m_Class;

	BYTE m_TwoHand;

	BYTE m_AttackSpeed;

	BYTE m_WalkSpeed;

	WORD m_DamageMin;

	WORD m_DamageMax;

	BYTE m_DefenseSuccessRate;

	WORD m_Defense;

	WORD m_MagicDefense;

	BYTE m_Speed;

	WORD m_BaseDamageMin;

	WORD m_BaseDefense;

	WORD m_MagicDamageRate;

	float m_Durability;

	float m_BaseDurability;

	WORD m_DurabilitySmall;

	WORD m_SpecialIndex[MAX_SPECIAL_OPTION];

	WORD m_SpecialValue[MAX_SPECIAL_OPTION];

	WORD m_RequireStrength;

	WORD m_RequireDexterity;

	WORD m_RequireEnergy;

	WORD m_RequireLevel;

	WORD m_RequireVitality;

	WORD m_RequireLeadership;

	BYTE m_Resistance[MAX_RESISTANCE_TYPE];

	DWORD m_SellMoney;

	DWORD m_BuyMoney;

	int m_Value;

	int m_ItemExist;

	int m_OldSellMoney;

	int m_OldBuyMoney;
#if MU_VERSION >= MU_VERSION_098
	// Precio en la tienda personal (0.98).  Sólo en memoria: se pierde al salir.
	int m_PShopValue;
#endif

	BYTE m_SkillOption;

	BYTE m_LuckOption;

	BYTE m_AddOption;

	BYTE m_ExceOption;

	float m_DurabilityState[4];

	float m_CurrentDurabilityState;

	bool m_QuestItem;

	bool m_IsValidItem;

	BYTE m_OptionsQuant;

	// Color del brillo de los +N teñido con un Glow Crystal (ITEM_GLOW_*): 0 =
	// el del item.  Va en el byte 8 del item en la base y en el 6 por la red.
	BYTE m_Glow;

	// Opción de set (ancient): ver ITEM_SET_STORED_SHIFT.  Sólo hace ancient a
	// un ítem que es de algún set (IsSetItem, ItemSet.h).
	BYTE m_SetOption;
#if MU_VERSION >= MU_VERSION_099
	// Mascota del Dark Lord (13,4 y 13,5): nivel y experiencia.  No entran en
	// los bytes del ítem: se guardan por serial en la tabla PetItemInfo del
	// DataServer (DarkLordPet.h).  m_PetLoaded: PET_LOAD_NONE mientras no se
	// pidieron, PET_LOAD_WAIT con el pedido en curso, PET_LOAD_DONE con los
	// valores cargados.  Sólo una mascota cargada gana experiencia y se guarda.
	BYTE m_PetLevel;
	DWORD m_PetExp;
	BYTE m_PetLoaded;
#endif
};