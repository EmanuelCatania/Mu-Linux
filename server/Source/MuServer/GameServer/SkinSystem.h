#pragma once

// Skins (0.97.51): cambian cómo se ve el personaje, no sus estadísticas.  Ver
// Common/SkinRegistry.h (qué skins hay) y Common/SkinProtocol.h (DataServer).
//
// Cliente <-> GameServer:
//   C2:F3:D8  -> la lista de skins desbloqueadas de la cuenta
//   C1:F3:D9  -> la skin de un personaje (uno mismo y el viewport)
//   C1:F3:D6  -> aviso: se desbloqueó una skin
//   C1:F3:D7  -> resultado de canjear un código
//   C1:F3:D8 <-  elegir skin
//   C1:F3:D7 <-  canjear un código

#include "ProtocolDefines.h"
#include "SkinProtocol.h"
#include "SkinRegistry.h"
#include "User.h"

#include <map>
#include <set>
#include <string>
#include <vector>

#define SKIN_LIST_MAX 256

#pragma pack(push, 1)

// Cómo se ve un personaje.  setKind: eSkinKind (0 = sin skin de set).
struct PMSG_SKIN_LOOK
{
	BYTE setKind;
	BYTE setLevel;      // set del juego: el +N con el que se ve
	BYTE setGlow;       // set del juego: el color (0 = el brillo de siempre)
	WORD setIndex;      // set del juego: índice del item en las secciones 7..11
	char setKey[SKIN_KEY_SIZE];    // set de Content/skin
	char wingKey[SKIN_KEY_SIZE];   // alas de Content/skin; vacío = las propias
	char petKey[SKIN_KEY_SIZE];    // pet de Content/skin; vacío = el propio
	char weaponKey[SKIN_KEY_SIZE]; // arma de Content/skin; vacío = las propias
	BYTE weaponLevel;   // arma de Content/skin: el +N con el que se ve (0..SKIN_WEAPON_MAX_LEVEL)
	BYTE setExcellent;  // set del juego: 1 = con el brillo de excelente
	// Hasta dos armas del juego desbloqueadas; cada una se ve sobre el arma
	// puesta de su misma categoría (como weaponKey).
	WORD gameWeapon[2];          // el índice del item + 1; 0 = ninguna
	BYTE gameWeaponLevel[2];     // el +N con el que se ve
	BYTE gameWeaponExcellent[2]; // 1 = con el brillo de excelente
};

struct PMSG_SKIN_LIST_ENTRY
{
	BYTE kind;          // eSkinKind
	BYTE level;         // set del juego: el +N más alto desbloqueado
	WORD setIndex;      // set del juego
	DWORD glowMask;     // set del juego: bit n = color n desbloqueado; bit 0 = excelente
	BYTE classMask;     // bit = clase que la puede usar (0 DW, 1 DK, 2 FE, 3 MG)
	char key[SKIN_KEY_SIZE];       // de Content/skin
};

struct PMSG_SKIN_LIST_SEND
{
	PSWMSG_HEAD header; // C2:F3:D8
	BYTE count;
	// PMSG_SKIN_LIST_ENTRY entry[count];
};

struct PMSG_SKIN_VIEWPORT_SEND
{
	PSBMSG_HEAD header; // C1:F3:D9
	BYTE index[2];
	PMSG_SKIN_LOOK look;
};

struct PMSG_SKIN_UNLOCK_SEND
{
	PSBMSG_HEAD header; // C1:F3:D6
	BYTE kind;
	BYTE level;
	BYTE glow;
	WORD setIndex;
	char key[SKIN_KEY_SIZE];
};

struct PMSG_SKIN_CODE_RESULT_SEND
{
	PSBMSG_HEAD header; // C1:F3:D7
	BYTE result;        // eSkinCodeResult
	BYTE unlocked;      // cuántas skins nuevas
};

struct PMSG_SKIN_SELECT_RECV
{
	PSBMSG_HEAD header; // C1:F3:D8
	PMSG_SKIN_LOOK look;
};

struct PMSG_SKIN_CODE_RECV
{
	PSBMSG_HEAD header; // C1:F3:D7
	char code[SKIN_KEY_SIZE];
};

#pragma pack(pop)

// Los mismos tamaños que GameServerProtocol.h del cliente.
static_assert(sizeof(PMSG_SKIN_LOOK) == 79, "PMSG_SKIN_LOOK");
static_assert(sizeof(PMSG_SKIN_LIST_ENTRY) == 25, "PMSG_SKIN_LIST_ENTRY");
static_assert(sizeof(PMSG_SKIN_VIEWPORT_SEND) == 85, "PMSG_SKIN_VIEWPORT_SEND");
static_assert(sizeof(PMSG_SKIN_UNLOCK_SEND) == 25, "PMSG_SKIN_UNLOCK_SEND");

enum eSkinCodeResult
{
	SKIN_CODE_OK = 0,
	SKIN_CODE_INVALID = 1,
	SKIN_CODE_USED = 2,
	SKIN_CODE_NOT_READY = 3,
};

class CSkinSystem
{
public:
	CSkinSystem();

	void Load(const char* dataDir);

	// Al entrar al mundo: pide los desbloqueos y la skin elegida.
	void GDSkinGetSend(int aIndex);

	void DGSkinGetRecv(SDHP_SKIN_GET_RECV* lpMsg);

	// Después de calcular ArmorSetBonus: el set completo desbloquea su skin.
	void CheckSetUnlock(LPOBJ lpObj);

	// Lo mismo con las armas y escudos puestos, sin aviso: cambiar de arma es
	// lo de todos los días.
	void CheckWeaponUnlock(LPOBJ lpObj);

	void CGSkinSelectRecv(PMSG_SKIN_SELECT_RECV* lpMsg, int aIndex);

	void CGSkinCodeRecv(PMSG_SKIN_CODE_RECV* lpMsg, int aIndex);

	// La skin de aIndex a receiver; receiver -1 = a él y a su viewport.  Sin
	// skin no manda nada salvo con `always` (al sacársela).
	void GCSkinViewportSend(int aIndex, int receiver, bool always = false);

private:
	struct Unlock
	{
		BYTE Level = 0;

		DWORD GlowMask = 0;
	};

	struct Player
	{
		bool Loaded = false;

		std::map<std::string, Unlock> Unlocks;    // SkinKey de la base

		std::set<std::string> Codes;

		PMSG_SKIN_LOOK Look = {};
	};

	Player* Get(int aIndex);

	int GameSetClassMask(int setIndex) const;

	int ItemClassMask(int itemIndex) const;

	bool LookAllowed(LPOBJ lpObj, const Player& player, PMSG_SKIN_LOOK& look) const;

	void SaveUnlock(LPOBJ lpObj, Player& player, const std::string& key);

	void SaveSelection(LPOBJ lpObj, const Player& player);

	void GCSkinListSend(int aIndex);

	void GCSkinUnlockSend(int aIndex, BYTE kind, BYTE level, BYTE glow, WORD setIndex, const char* key);

	SkinRegistry m_Registry;

	std::vector<Player> m_Players;
};

extern CSkinSystem gSkinSystem;
