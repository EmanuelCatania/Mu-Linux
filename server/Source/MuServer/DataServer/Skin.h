#pragma once

// Skins (0.97.51): desbloqueos por cuenta, códigos canjeados y la skin elegida
// por personaje.  Ver Common/SkinProtocol.h.

#include "SkinProtocol.h"

class CSkin
{
public:
	// Al conectar con la base: crea las tablas si no están (una base ya
	// creada no necesita migración).
	void CreateTables();

	void GDSkinGetRecv(SDHP_SKIN_GET_SEND* lpMsg, int index);

	void GDSkinUnlockSaveRecv(SDHP_SKIN_UNLOCK_SAVE_SEND* lpMsg);

	void GDSkinSelectSaveRecv(SDHP_SKIN_SELECT_SAVE_SEND* lpMsg);

	void GDSkinCodeSaveRecv(SDHP_SKIN_CODE_SAVE_SEND* lpMsg);
};

extern CSkin gSkin;
