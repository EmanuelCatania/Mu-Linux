#pragma once

// Skins (0.97.51): mensajes entre el GameServer y el DataServer (cabecera 0x08).
// Las tablas las crea el DataServer al arrancar (Skin.cpp):
//   AccountSkin      los desbloqueos de cada cuenta (SkinKey, nivel y colores)
//   AccountSkinCode  los códigos que ya canjeó cada cuenta
//   CharacterSkin    la skin elegida por cada personaje
//
// SkinKey: "set:<índice>" para un set del juego (el índice del item en las
// secciones 7..11), "weapon:<índice>" para un arma o escudo del juego (el
// índice del item, secciones 0..6) y "skin:<clave>" para una de
// Data/Skins/Skins.toml.

#include "ProtocolDefines.h"

#define SKIN_DB_KEY_SIZE 24            // "skin:" + clave de 15 + 0
#define SKIN_DB_MAX_UNLOCKS 256
#define SKIN_DB_MAX_CODES 64

#pragma pack(push, 1)

struct SKIN_DB_UNLOCK
{
	char key[SKIN_DB_KEY_SIZE];
	BYTE level;                        // set del juego: el +N más alto con el que se completó
	DWORD glowMask;                    // set del juego: bit n = color n (1..24) del set entero;
	                                   // bit 0 = se completó con todas las piezas excelentes
};

struct SKIN_DB_CODE
{
	char code[SKIN_DB_KEY_SIZE];
};

struct SKIN_DB_SELECTION
{
	char setKey[SKIN_DB_KEY_SIZE];     // vacío = sin skin de set
	BYTE setLevel;
	BYTE setGlow;
	char wingKey[SKIN_DB_KEY_SIZE];    // vacío = sin skin de alas
	char petKey[SKIN_DB_KEY_SIZE];     // vacío = sin skin de pet
	char weaponKey[SKIN_DB_KEY_SIZE];  // vacío = sin skin de arma
	BYTE weaponLevel;
	BYTE setExcellent;
	WORD gameWeapon[2];                // armas del juego: el índice del item + 1 (0 = ninguna)
	BYTE gameWeaponLevel[2];
	BYTE gameWeaponExcellent[2];
};

// GameServer -> DataServer 0x08:00: pide los desbloqueos de la cuenta y la
// skin elegida del personaje.
struct SDHP_SKIN_GET_SEND
{
	PSBMSG_HEAD header;
	WORD index;
	char account[11];
	char name[11];
};

// DataServer -> GameServer 0x08:00 (C2): unlocks[unlocks] y después codes[codes].
struct SDHP_SKIN_GET_RECV
{
	PSWMSG_HEAD header;
	WORD index;
	char account[11];
	char name[11];
	SKIN_DB_SELECTION selection;
	WORD unlocks;
	WORD codes;
};

// GameServer -> DataServer 0x08:01: guarda (o mejora) un desbloqueo.
struct SDHP_SKIN_UNLOCK_SAVE_SEND
{
	PSBMSG_HEAD header;
	char account[11];
	SKIN_DB_UNLOCK unlock;
};

// GameServer -> DataServer 0x08:02: la skin elegida del personaje.
struct SDHP_SKIN_SELECT_SAVE_SEND
{
	PSBMSG_HEAD header;
	char name[11];
	SKIN_DB_SELECTION selection;
};

// GameServer -> DataServer 0x08:03: un código canjeado.
struct SDHP_SKIN_CODE_SAVE_SEND
{
	PSBMSG_HEAD header;
	char account[11];
	SKIN_DB_CODE code;
};

#pragma pack(pop)
