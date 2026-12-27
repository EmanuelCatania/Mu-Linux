// IDA: OpenPlayerTextures @ 0x00507610 — Model_LoadPlayerEquipmentTextures
// Loads player skin textures (slots 0x12d-0x133) and binds texture paths to
// all class/tier equipment model slots using OpenTexture (Model_LoadTextures).
// Also loads robe textures at the end.
// Monster models are handled by Monster_Data.cpp (Monster_LoadStartupData, IDA: Monster_Data_Load).
#include "stdafx.h"
#include "assets/data/AssetList.h"
#include "globals.h"
#include "functions.h"

// IDA: OpenPlayerTextures
void __cdecl Model_LoadPlayerEquipmentTextures(void)
{
    // Initialise texture slot 0x12d (Barbarian skin)
    SetMaxTextures(0x12d);
    OpenJPG("Player\\skin_barbarian_01.jpg", 0x12d, 0x2600, 0x2900, 0, '\x01');
    TextureCurrent++;
    OpenJPG("Player\\level_man022.jpg",      0x12e, 0x2600, 0x2900, 0, '\x01');
    TextureCurrent++;
    OpenJPG("Player\\skin_wizard_01.jpg",    0x12f, 0x2600, 0x2900, 0, '\x01');
    TextureCurrent++;
    OpenJPG("Player\\level_man01.jpg",       0x130, 0x2600, 0x2900, 0, '\x01');
    TextureCurrent++;
    OpenJPG("Player\\skin_archer_01.jpg",    0x131, 0x2600, 0x2900, 0, '\x01');
    TextureCurrent++;
    OpenJPG("Player\\level_man033.jpg",      0x132, 0x2600, 0x2900, 0, '\x01');
    TextureCurrent++;
    OpenJPG("Player\\skin_special_01.jpg",   0x133, 0x2600, 0x2900, 0, '\x01');
    TextureCurrent++;
    // 0.99: la piel del Dark Lord.  El índice de piel es clase * 2 + evolución
    // (8), o sea la textura 0x135 (5.2 BITMAP_SKIN + 8).  La 0x134 queda libre.
    OpenJPG("Player\\level_man02.jpg",       0x135, 0x2600, 0x2900, 0, '\x01');

    // Texturas de los modelos del personaje y de la capa del Magic Gladiator:
    // [textures] de Content/player/models.toml.
#if MU_VERSION >= MU_VERSION_099
    // 0.99B (0x005A3D8E): LoadBitmap("Player\hair_r.jpg", BITMAP_HAIR, GL_NEAREST,
    // GL_CLAMP).  El pelo del Dark Lord, común a su cabeza y a sus cascos; las
    // mallas "hair*" se apuntan acá al cargar el modelo (BMD_LegacyLoading.cpp).
    OpenJPG("Player\\hair_R.jpg",            0x136, 0x2600, 0x2900, 0, '\x01');
    SetMaxTextures(0x137);
#else
    SetMaxTextures(0x136);
#endif
    // 490..492 son las capas del Magic Gladiator.
    AssetList_Load("player/models.toml", "textures", 490);
}
