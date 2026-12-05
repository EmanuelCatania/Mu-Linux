#include "stdafx.h"
#include "SkinSystem.h"
#include "DefaultClassInfo.h"
#include "GameMain.h"
#include "ItemManager.h"
#include "Log.h"
#include "TextField.h"
#include "Util.h"

#include <cstdio>
#include <cstring>

CSkinSystem gSkinSystem;

namespace
{
	std::string GameSetKey(int setIndex)
	{
		return "set:" + std::to_string(setIndex);
	}

	std::string GameWeaponKey(int itemIndex)
	{
		return "weapon:" + std::to_string(itemIndex);
	}

	// Las armas y escudos que desbloquean su skin: secciones 0..6, sin las
	// flechas ni las saetas.
	bool IsSkinWeapon(int itemIndex)
	{
		const int section = GET_ITEM_SECTION(itemIndex);

		return section >= 0 && section <= 6 && itemIndex != GET_ITEM(4, 7) && itemIndex != GET_ITEM(4, 15);
	}

	std::string SkinKey(const char* key)
	{
		return std::string("skin:") + key;
	}

	// Las skins de Content/skin que van aparte del set: su campo del look, el
	// de la base y el tipo que tienen que tener.
	struct ExtraKey
	{
		char (PMSG_SKIN_LOOK::*look)[SKIN_KEY_SIZE];

		char (SKIN_DB_SELECTION::*db)[SKIN_DB_KEY_SIZE];

		int kind;
	};

	const ExtraKey kExtraKeys[] =
	{
		{ &PMSG_SKIN_LOOK::wingKey, &SKIN_DB_SELECTION::wingKey, SKIN_KIND_WINGS },
		{ &PMSG_SKIN_LOOK::petKey, &SKIN_DB_SELECTION::petKey, SKIN_KIND_PET },
		{ &PMSG_SKIN_LOOK::weaponKey, &SKIN_DB_SELECTION::weaponKey, SKIN_KIND_WEAPON },
	};

	// La clave de Content/skin de un PMSG_SKIN_LOOK, ya terminada en 0.
	std::string LookKey(const char (&text)[SKIN_KEY_SIZE])
	{
		char key[SKIN_KEY_SIZE];

		TextField::Copy(key, text);

		return key;
	}

	// Pieza de la sección 7..11 (casco, armadura, pantalón, guantes, botas)
	// de cada wear slot 2..6.
	const int kSetSection[5] = { 7, 8, 9, 10, 11 };
}

CSkinSystem::CSkinSystem() : m_Players(MAX_OBJECT_USER)
{
}

void CSkinSystem::Load(const char* dataDir)
{
	SkinRegistry registry;

	std::string error;

	if (!SkinRegistry_Load(dataDir, registry, error))
	{
		LogAdd(LOG_RED, "[Skins] Skins.toml no se cargó%s: %s", this->m_Registry.Skins.empty() ? "" : " (quedan las skins de antes)", error.c_str());

		return;
	}

	this->m_Registry = registry;

	LogAdd(LOG_BLACK, "[Skins] %d skins y %d códigos", (int)registry.Skins.size(), (int)registry.Codes.size());
}

CSkinSystem::Player* CSkinSystem::Get(int aIndex)
{
	if (aIndex < OBJECT_START_USER || aIndex >= MAX_OBJECT)
	{
		return nullptr;
	}

	return &this->m_Players[aIndex - OBJECT_START_USER];
}

int CSkinSystem::GameSetClassMask(int setIndex) const
{
	// Las clases del set son las de su armadura.
	if (setIndex < 0 || setIndex >= MAX_ITEM_TYPE_EX)
	{
		return 0;
	}

	return this->ItemClassMask(GET_ITEM(8, setIndex));
}

int CSkinSystem::ItemClassMask(int itemIndex) const
{
	ITEM_INFO info;

	if (gItemManager.GetInfo(itemIndex, &info) == 0)
	{
		return 0;
	}

	int mask = 0;

	for (int n = 0; n < MAX_CLASS && n < SKIN_CLASSES; n++)
	{
		if (info.RequireClass[n] != 0)
		{
			mask |= 1 << n;
		}
	}

	return mask;
}

void CSkinSystem::GDSkinGetSend(int aIndex)
{
	Player* player = this->Get(aIndex);

	if (player == nullptr)
	{
		return;
	}

	*player = Player();

	SDHP_SKIN_GET_SEND pMsg;

	pMsg.header.set(0x08, 0x00, sizeof(pMsg));

	pMsg.index = (WORD)aIndex;

	TextField::Copy(pMsg.account, gObj[aIndex].Account);

	TextField::Copy(pMsg.name, gObj[aIndex].Name);

	gDataServerConnection.DataSend((BYTE*)&pMsg, sizeof(pMsg));
}

void CSkinSystem::DGSkinGetRecv(SDHP_SKIN_GET_RECV* lpMsg)
{
	const int aIndex = lpMsg->index;

	Player* player = this->Get(aIndex);

	if (player == nullptr || gObjIsAccountValid(aIndex, lpMsg->account) == 0 || strncmp(gObj[aIndex].Name, lpMsg->name, sizeof(lpMsg->name)) != 0)
	{
		return;
	}

	const BYTE* data = (const BYTE*)lpMsg + sizeof(SDHP_SKIN_GET_RECV);

	*player = Player();

	for (int n = 0; n < lpMsg->unlocks; n++)
	{
		SKIN_DB_UNLOCK info;

		memcpy(&info, data, sizeof(info));

		data += sizeof(info);

		char key[SKIN_DB_KEY_SIZE];

		TextField::Copy(key, info.key);

		player->Unlocks[key] = Unlock{ info.level, info.glowMask };
	}

	for (int n = 0; n < lpMsg->codes; n++)
	{
		SKIN_DB_CODE info;

		memcpy(&info, data, sizeof(info));

		data += sizeof(info);

		char code[SKIN_DB_KEY_SIZE];

		TextField::Copy(code, info.code);

		player->Codes.insert(code);
	}

	player->Loaded = true;

	// La skin guardada: "set:N" es un set del juego y "skin:<clave>" uno de
	// Content/skin.  Se vuelve a validar (el set pudo cambiar de clase, o la
	// skin salir de Skins.toml).
	PMSG_SKIN_LOOK look = {};

	char setKey[SKIN_DB_KEY_SIZE];

	TextField::Copy(setKey, lpMsg->selection.setKey);

	if (strncmp(setKey, "set:", 4) == 0)
	{
		look.setKind = SKIN_KIND_GAME_SET;

		look.setIndex = (WORD)atoi(setKey + 4);

		look.setLevel = lpMsg->selection.setLevel;

		look.setGlow = lpMsg->selection.setGlow;
	}
	else if (strncmp(setKey, "skin:", 5) == 0)
	{
		look.setKind = SKIN_KIND_SET;

		TextField::CopyString(look.setKey, setKey + 5);
	}

	for (const ExtraKey& extra : kExtraKeys)
	{
		char key[SKIN_DB_KEY_SIZE];

		TextField::Copy(key, lpMsg->selection.*extra.db);

		if (strncmp(key, "skin:", 5) == 0)
		{
			TextField::CopyString(look.*extra.look, key + 5);
		}
	}

	look.weaponLevel = lpMsg->selection.weaponLevel;

	look.setExcellent = lpMsg->selection.setExcellent;

	for (int n = 0; n < 2; n++)
	{
		look.gameWeapon[n] = lpMsg->selection.gameWeapon[n];

		look.gameWeaponLevel[n] = lpMsg->selection.gameWeaponLevel[n];

		look.gameWeaponExcellent[n] = lpMsg->selection.gameWeaponExcellent[n];
	}

	if (!this->LookAllowed(&gObj[aIndex], *player, look))
	{
		look = PMSG_SKIN_LOOK();
	}

	player->Look = look;

	// Un set completo puesto antes de que llegaran los desbloqueos.
	this->CheckSetUnlock(&gObj[aIndex]);

	this->CheckWeaponUnlock(&gObj[aIndex]);

	this->GCSkinListSend(aIndex);

	this->GCSkinViewportSend(aIndex, -1);
}

bool CSkinSystem::LookAllowed(LPOBJ lpObj, const Player& player, PMSG_SKIN_LOOK& look) const
{
	const int classBit = (lpObj->Class < SKIN_CLASSES) ? (1 << lpObj->Class) : 0;

	if (look.setKind == SKIN_KIND_GAME_SET)
	{
		auto it = player.Unlocks.find(GameSetKey(look.setIndex));

		if (it == player.Unlocks.end() || look.setLevel > it->second.Level || (this->GameSetClassMask(look.setIndex) & classBit) == 0)
		{
			return false;
		}

		if (look.setGlow != ITEM_GLOW_NONE && (look.setGlow > ITEM_GLOW_MAX || (it->second.GlowMask & (1u << look.setGlow)) == 0))
		{
			return false;
		}

		if (look.setExcellent > 1 || (look.setExcellent != 0 && (it->second.GlowMask & SKIN_EXCELLENT_BIT) == 0))
		{
			return false;
		}

		memset(look.setKey, 0, sizeof(look.setKey));
	}
	else if (look.setKind == SKIN_KIND_SET)
	{
		const std::string key = LookKey(look.setKey);

		const SkinDef* skin = this->m_Registry.Find(key);

		if (skin == nullptr || skin->Kind != SKIN_KIND_SET || (skin->ClassMask & classBit) == 0
			|| (!skin->Free && player.Unlocks.count(SkinKey(key.c_str())) == 0))
		{
			return false;
		}

		look.setIndex = 0;

		look.setLevel = 0;

		look.setGlow = ITEM_GLOW_NONE;
	}
	else if (look.setKind != SKIN_KIND_NONE)
	{
		return false;
	}
	else
	{
		memset(look.setKey, 0, sizeof(look.setKey));

		look.setIndex = 0;

		look.setLevel = 0;

		look.setGlow = ITEM_GLOW_NONE;
	}

	for (const ExtraKey& extra : kExtraKeys)
	{
		const std::string key = LookKey(look.*extra.look);

		if (!key.empty())
		{
			const SkinDef* skin = this->m_Registry.Find(key);

			if (skin == nullptr || skin->Kind != extra.kind || (skin->ClassMask & classBit) == 0
				|| (!skin->Free && player.Unlocks.count(SkinKey(key.c_str())) == 0))
			{
				return false;
			}
		}

		TextField::CopyString(look.*extra.look, key.c_str());
	}

	// El brillo de excelente es sólo del set del juego.
	if (look.setKind != SKIN_KIND_GAME_SET)
	{
		look.setExcellent = 0;
	}

	// Las armas del juego: desbloqueadas, del +N y el excelente desbloqueados, y
	// que la clase las pueda usar.
	for (int n = 0; n < 2; n++)
	{
		if (look.gameWeapon[n] == 0)
		{
			look.gameWeaponLevel[n] = 0;

			look.gameWeaponExcellent[n] = 0;

			continue;
		}

		const int itemIndex = look.gameWeapon[n] - 1;

		auto it = player.Unlocks.find(GameWeaponKey(itemIndex));

		if (!IsSkinWeapon(itemIndex) || it == player.Unlocks.end() || look.gameWeaponLevel[n] > it->second.Level
			|| look.gameWeaponExcellent[n] > 1 || (look.gameWeaponExcellent[n] != 0 && (it->second.GlowMask & SKIN_EXCELLENT_BIT) == 0)
			|| (this->ItemClassMask(itemIndex) & classBit) == 0)
		{
			return false;
		}
	}

	// El +N del arma de skin es sólo visual; sin arma de skin no hay nivel.
	if (LookKey(look.weaponKey).empty())
	{
		look.weaponLevel = 0;
	}
	else if (look.weaponLevel > SKIN_WEAPON_MAX_LEVEL)
	{
		return false;
	}

	return true;
}

void CSkinSystem::CheckSetUnlock(LPOBJ lpObj)
{
	if (lpObj->Type != OBJECT_USER || lpObj->ArmorSetBonus == 0)
	{
		return;
	}

	Player* player = this->Get(lpObj->Index);

	if (player == nullptr || !player->Loaded)
	{
		return;
	}

	// El mismo set completo que ArmorSetBonus (CharacterCalcAttribute): el MG
	// no lleva casco.
	int level = 15;

	int glow = -1;

	// El excelente cuenta sólo si lo son todas las piezas.
	bool excellent = true;

	for (int n = 2; n <= 6; n++)
	{
		if (n == 2 && lpObj->Class == CLASS_MG)
		{
			continue;
		}

		const CItem& item = lpObj->Inventory[n];

		level = (item.m_Level < level) ? item.m_Level : level;

		// Un color cuenta sólo si el set entero está teñido con él.
		glow = (glow == -1 || glow == item.m_Glow) ? item.m_Glow : ITEM_GLOW_NONE;

		excellent = excellent && (item.m_ExceOption & 0x3F) != 0;
	}

	const int setIndex = GET_ITEM_SUB(lpObj->Inventory[3].m_Index);

	const std::string key = GameSetKey(setIndex);

	auto it = player->Unlocks.find(key);

	const bool existed = it != player->Unlocks.end();

	const Unlock before = existed ? it->second : Unlock();

	const bool newLevel = !existed || level > before.Level;

	const bool newGlow = glow > ITEM_GLOW_NONE && glow <= ITEM_GLOW_MAX && (before.GlowMask & (1u << glow)) == 0;

	const bool newExcellent = excellent && (before.GlowMask & SKIN_EXCELLENT_BIT) == 0;

	if (!newLevel && !newGlow && !newExcellent)
	{
		return;
	}

	Unlock& unlock = player->Unlocks[key];

	unlock.Level = (BYTE)((level > before.Level) ? level : before.Level);

	if (newGlow)
	{
		unlock.GlowMask |= 1u << glow;
	}

	if (newExcellent)
	{
		unlock.GlowMask |= SKIN_EXCELLENT_BIT;
	}

	this->SaveUnlock(lpObj, *player, key);

	this->GCSkinUnlockSend(lpObj->Index, SKIN_KIND_GAME_SET, (BYTE)level, newGlow ? (BYTE)glow : (BYTE)ITEM_GLOW_NONE, (WORD)setIndex, "");

	this->GCSkinListSend(lpObj->Index);
}

void CSkinSystem::CheckWeaponUnlock(LPOBJ lpObj)
{
	if (lpObj->Type != OBJECT_USER)
	{
		return;
	}

	Player* player = this->Get(lpObj->Index);

	if (player == nullptr || !player->Loaded)
	{
		return;
	}

	bool changed = false;

	for (int n = 0; n < 2; n++)
	{
		CItem& item = lpObj->Inventory[n];

		if (item.IsItem() == 0 || !IsSkinWeapon(item.m_Index))
		{
			continue;
		}

		const std::string key = GameWeaponKey(item.m_Index);

		auto it = player->Unlocks.find(key);

		const bool existed = it != player->Unlocks.end();

		const Unlock before = existed ? it->second : Unlock();

		const int level = item.m_Level;

		// La excelente desbloquea también la normal: la normal es el desbloqueo
		// en sí, y el bit suma el brillo.
		const bool newExcellent = (item.m_ExceOption & 0x3F) != 0 && (before.GlowMask & SKIN_EXCELLENT_BIT) == 0;

		if (existed && level <= before.Level && !newExcellent)
		{
			continue;
		}

		Unlock& unlock = player->Unlocks[key];

		unlock.Level = (BYTE)((level > before.Level) ? level : before.Level);

		if (newExcellent)
		{
			unlock.GlowMask |= SKIN_EXCELLENT_BIT;
		}

		this->SaveUnlock(lpObj, *player, key);

		changed = true;
	}

	// Sin aviso en el chat: sólo se refresca la lista de la ventana de skins.
	if (changed)
	{
		this->GCSkinListSend(lpObj->Index);
	}
}

void CSkinSystem::SaveUnlock(LPOBJ lpObj, Player& player, const std::string& key)
{
	SDHP_SKIN_UNLOCK_SAVE_SEND pMsg;

	memset(&pMsg, 0, sizeof(pMsg));

	pMsg.header.set(0x08, 0x01, sizeof(pMsg));

	TextField::Copy(pMsg.account, lpObj->Account);

	TextField::CopyString(pMsg.unlock.key, key.c_str());

	pMsg.unlock.level = player.Unlocks[key].Level;

	pMsg.unlock.glowMask = player.Unlocks[key].GlowMask;

	gDataServerConnection.DataSend((BYTE*)&pMsg, sizeof(pMsg));
}

void CSkinSystem::SaveSelection(LPOBJ lpObj, const Player& player)
{
	SDHP_SKIN_SELECT_SAVE_SEND pMsg;

	memset(&pMsg, 0, sizeof(pMsg));

	pMsg.header.set(0x08, 0x02, sizeof(pMsg));

	TextField::Copy(pMsg.name, lpObj->Name);

	const PMSG_SKIN_LOOK& look = player.Look;

	if (look.setKind == SKIN_KIND_GAME_SET)
	{
		TextField::CopyString(pMsg.selection.setKey, GameSetKey(look.setIndex).c_str());

		pMsg.selection.setLevel = look.setLevel;

		pMsg.selection.setGlow = look.setGlow;
	}
	else if (look.setKind == SKIN_KIND_SET)
	{
		TextField::CopyString(pMsg.selection.setKey, SkinKey(LookKey(look.setKey).c_str()).c_str());
	}

	for (const ExtraKey& extra : kExtraKeys)
	{
		const std::string key = LookKey(look.*extra.look);

		if (!key.empty())
		{
			TextField::CopyString(pMsg.selection.*extra.db, SkinKey(key.c_str()).c_str());
		}
	}

	pMsg.selection.weaponLevel = look.weaponLevel;

	pMsg.selection.setExcellent = look.setExcellent;

	for (int n = 0; n < 2; n++)
	{
		pMsg.selection.gameWeapon[n] = look.gameWeapon[n];

		pMsg.selection.gameWeaponLevel[n] = look.gameWeaponLevel[n];

		pMsg.selection.gameWeaponExcellent[n] = look.gameWeaponExcellent[n];
	}

	gDataServerConnection.DataSend((BYTE*)&pMsg, sizeof(pMsg));
}

void CSkinSystem::CGSkinSelectRecv(PMSG_SKIN_SELECT_RECV* lpMsg, int aIndex)
{
	if (gObjIsConnectedGP(aIndex) == 0)
	{
		return;
	}

	Player* player = this->Get(aIndex);

	if (player == nullptr || !player->Loaded)
	{
		return;
	}

	PMSG_SKIN_LOOK look = lpMsg->look;

	if (!this->LookAllowed(&gObj[aIndex], *player, look))
	{
		// Lo que pidió no vale: se le vuelve a mandar la que tiene.
		this->GCSkinViewportSend(aIndex, aIndex, true);

		return;
	}

	player->Look = look;

	this->SaveSelection(&gObj[aIndex], *player);

	this->GCSkinViewportSend(aIndex, -1, true);
}

void CSkinSystem::CGSkinCodeRecv(PMSG_SKIN_CODE_RECV* lpMsg, int aIndex)
{
	if (gObjIsConnectedGP(aIndex) == 0)
	{
		return;
	}

	Player* player = this->Get(aIndex);

	PMSG_SKIN_CODE_RESULT_SEND pMsg;

	pMsg.header.set(0xF3, 0xD7, sizeof(pMsg));

	pMsg.result = SKIN_CODE_OK;

	pMsg.unlocked = 0;

	const std::string code = SkinRegistry_NormalizeCode(lpMsg->code, sizeof(lpMsg->code));

	const SkinCodeDef* def = code.empty() ? nullptr : this->m_Registry.FindCode(code);

	if (player == nullptr || !player->Loaded)
	{
		pMsg.result = SKIN_CODE_NOT_READY;
	}
	else if (def == nullptr)
	{
		pMsg.result = SKIN_CODE_INVALID;
	}
	else if (player->Codes.count(code) != 0)
	{
		pMsg.result = SKIN_CODE_USED;
	}
	else
	{
		LPOBJ lpObj = &gObj[aIndex];

		player->Codes.insert(code);

		SDHP_SKIN_CODE_SAVE_SEND save;

		memset(&save, 0, sizeof(save));

		save.header.set(0x08, 0x03, sizeof(save));

		TextField::Copy(save.account, lpObj->Account);

		TextField::CopyString(save.code.code, code.c_str());

		gDataServerConnection.DataSend((BYTE*)&save, sizeof(save));

		for (const std::string& skin : def->Skins)
		{
			const std::string key = SkinKey(skin.c_str());

			if (player->Unlocks.count(key) != 0)
			{
				continue;
			}

			player->Unlocks[key] = Unlock();

			this->SaveUnlock(lpObj, *player, key);

			const SkinDef* info = this->m_Registry.Find(skin);

			this->GCSkinUnlockSend(aIndex, (BYTE)(info ? info->Kind : SKIN_KIND_SET), 0, ITEM_GLOW_NONE, 0, skin.c_str());

			pMsg.unlocked++;
		}

		gLog.Output(LOG_GENERAL, "[Skins][%s][%s] canjeó el código %s (%d skins nuevas)", lpObj->Account, lpObj->Name, code.c_str(), pMsg.unlocked);

		this->GCSkinListSend(aIndex);
	}

	DataSend(aIndex, (BYTE*)&pMsg, pMsg.header.size);
}

void CSkinSystem::GCSkinListSend(int aIndex)
{
	Player* player = this->Get(aIndex);

	if (player == nullptr || !player->Loaded)
	{
		return;
	}

	BYTE send[sizeof(PMSG_SKIN_LIST_SEND) + SKIN_LIST_MAX * sizeof(PMSG_SKIN_LIST_ENTRY)];

	PMSG_SKIN_LIST_SEND pMsg;

	pMsg.count = 0;

	int size = sizeof(pMsg);

	auto add = [&](const PMSG_SKIN_LIST_ENTRY& entry)
	{
		if (pMsg.count < SKIN_LIST_MAX)
		{
			memcpy(&send[size], &entry, sizeof(entry));

			size += sizeof(entry);

			pMsg.count++;
		}
	};

	for (const auto& [key, unlock] : player->Unlocks)
	{
		PMSG_SKIN_LIST_ENTRY entry;

		memset(&entry, 0, sizeof(entry));

		if (strncmp(key.c_str(), "set:", 4) == 0)
		{
			entry.kind = SKIN_KIND_GAME_SET;

			entry.setIndex = (WORD)atoi(key.c_str() + 4);

			entry.level = unlock.Level;

			entry.glowMask = unlock.GlowMask;

			entry.classMask = (BYTE)this->GameSetClassMask(entry.setIndex);
		}
		else if (strncmp(key.c_str(), "weapon:", 7) == 0)
		{
			const int itemIndex = atoi(key.c_str() + 7);

			if (!IsSkinWeapon(itemIndex))
			{
				continue;
			}

			entry.kind = SKIN_KIND_GAME_WEAPON;

			entry.setIndex = (WORD)itemIndex;

			entry.level = unlock.Level;

			entry.glowMask = unlock.GlowMask;

			entry.classMask = (BYTE)this->ItemClassMask(itemIndex);
		}
		else if (strncmp(key.c_str(), "skin:", 5) == 0)
		{
			const SkinDef* skin = this->m_Registry.Find(key.substr(5));

			if (skin == nullptr || skin->Free)
			{
				continue;   // ya no está en Skins.toml, o va con las libres
			}

			entry.kind = (BYTE)skin->Kind;

			entry.classMask = (BYTE)skin->ClassMask;

			TextField::CopyString(entry.key, skin->Key.c_str());
		}
		else
		{
			continue;
		}

		add(entry);
	}

	for (const SkinDef& skin : this->m_Registry.Skins)
	{
		if (!skin.Free)
		{
			continue;
		}

		PMSG_SKIN_LIST_ENTRY entry;

		memset(&entry, 0, sizeof(entry));

		entry.kind = (BYTE)skin.Kind;

		entry.classMask = (BYTE)skin.ClassMask;

		TextField::CopyString(entry.key, skin.Key.c_str());

		add(entry);
	}

	pMsg.header.set(0xF3, 0xD8, size);

	memcpy(send, &pMsg, sizeof(pMsg));

	DataSend(aIndex, send, size);
}

void CSkinSystem::GCSkinUnlockSend(int aIndex, BYTE kind, BYTE level, BYTE glow, WORD setIndex, const char* key)
{
	PMSG_SKIN_UNLOCK_SEND pMsg;

	memset(&pMsg, 0, sizeof(pMsg));

	pMsg.header.set(0xF3, 0xD6, sizeof(pMsg));

	pMsg.kind = kind;

	pMsg.level = level;

	pMsg.glow = glow;

	pMsg.setIndex = setIndex;

	TextField::CopyString(pMsg.key, key);

	DataSend(aIndex, (BYTE*)&pMsg, pMsg.header.size);
}

void CSkinSystem::GCSkinViewportSend(int aIndex, int receiver, bool always)
{
	Player* player = this->Get(aIndex);

	if (player == nullptr || !player->Loaded)
	{
		return;
	}

	const PMSG_SKIN_LOOK& look = player->Look;

	if (!always && look.setKind == SKIN_KIND_NONE && look.wingKey[0] == 0 && look.petKey[0] == 0 && look.weaponKey[0] == 0
		&& look.gameWeapon[0] == 0 && look.gameWeapon[1] == 0)
	{
		return;
	}

	PMSG_SKIN_VIEWPORT_SEND pMsg;

	pMsg.header.set(0xF3, 0xD9, sizeof(pMsg));

	pMsg.index[0] = SET_NUMBERHB(aIndex);

	pMsg.index[1] = SET_NUMBERLB(aIndex);

	pMsg.look = look;

	if (receiver >= 0)
	{
		DataSend(receiver, (BYTE*)&pMsg, pMsg.header.size);

		return;
	}

	DataSend(aIndex, (BYTE*)&pMsg, pMsg.header.size);

	MsgSendV2(&gObj[aIndex], (BYTE*)&pMsg, pMsg.header.size);
}
