// NPC_ModelLoad.cpp
//
// Carga en runtime de modelos/texturas de NPC.

#include "stdafx.h"
#include "globals.h"
#include "functions.h"
#include "assets/model/NpcModelTable.h"
#include "audio/SoundTable.h"
// OpenNpc @ 0x005091D0 — carga el modelo y las texturas de un NPC.
// Cada modelo (335 Female, 338 Smith, 374 Sevina, ...) tiene su sección en
// Content/npc/models.toml.
void __cdecl OpenNpc(int Type) {
    // 0x005091D0 — Load NPC model + textures by Type
    // Models = DAT_05828d58, each entry is a BMD struct.
    // DAT_0055a7c4 = g_tex_ext_mode (0=plain, 1=compressed OZJ/OZT)
    // If g_tex_ext_mode!=0 and model already has bones (Data+0x26 > 0), skip loading.

    DWORD* pModels = (DWORD*)Models;
    // Check if already loaded: DAT_0055a7c4 != 0 and *(short*)(Models[Type].Data + 0x26) > 0
    // Models[Type].Data is at pModels + Type * BMD_STRIDE — but the actual struct size is
    // unknown here. The Ghidra code references Models[Type].Data at a pointer field.
    // For simplicity, we follow the Ghidra decompile pattern with the guard check.
    // The guard check is: if (DAT_0055a7c4 != 0 && bone_count > 0) return;
    // We skip this check since we can't reliably compute BMD struct offset without BMD_STRIDE.
    // The original binary does this check before the switch.
    char* model = (char*)Models + BMD_STRIDE * Type;
    if (DAT_0055a7c4 != 0 && *(short*)(model + 0x26) > 0)
        return;

    // Qué cargar para cada modelo sale de Content/npc/models.toml (y los
    // sonidos, de [npc.N] en audio/sound/sounds.toml). El orden es el del
    // binario: para cada variante i, primero los modelos de todas las partes y
    // después sus texturas; algunos slots se pisan entre variantes.
    // Como en IDA, los modelos se cargan sin texturas (AccessModel): las de cada
    // parte las abre el OpenTexture de abajo y las del modelo principal el bloque
    // común del final.  Con AccessModelWithTextures cada textura quedaba con una
    // referencia de más, que BMD__Release nunca devolvía.
    if (const NpcModel* npc = NpcModel_Get(Type)) {
        char* const folder = const_cast<char*>("Data\\Npc\\");
        AccessModel(Type, folder, npc->Model.c_str(), npc->Index);
        for (int i = 1; i <= npc->PartCount; i++) {
            for (const auto& part : npc->Parts)
                AccessModel(part.second + i, folder, part.first.c_str(), i);
            for (const auto& part : npc->Parts)
                OpenTexture(part.second + i, (void*)folder, 0x2600, true);
        }
        SoundTable_LoadNpc(Type);
        if (npc->Texture) OpenTexture(Type, (void*)folder, 0x2600, true);
        if (npc->MarksLoaded) DAT_0055a7c4 = '\x01';
    }

    // ── Post-switch: carga de la textura base del NPC (bloque común del original) ──
    // IDA OpenNpc @ 0x005091D0, tras el switch: `if (NumMeshes>0) OpenTexture(Type,"Npc\\",GL_NEAREST,1)`.
    // NumMeshes vive en Models[Type].Data+0x24 (stride 0xBC) — validado contra
    // BMD_Load.cpp:223 (escribe numMeshes en +0x24) y SMD_Parser BMD__RenderBody (guard de mesh).
    // Sin esto, los NPCs cuyo `case` no llama OpenTexture explícitamente (Smith 338,
    // Wizard 339, SnowMerchant/Smith/Wizard 340-342, ElfMerchant 344, Master 345,
    // Storage 346, Tournament 347, MixNpc 348, DevilNpc 349) cargan su geometría
    // (nMesh>0) pero SIN textura → se renderizan como bloque sólido ("cubo cyan").
    // Path "Npc\\": OpenTexture concatena SubFolder+texName y el
    // loader OZJ/TGA antepone "Data\\". OpenTexture ya guardea NumMeshes<=0 pero
    // replicamos el guard del binario original.
    //
    // Velocidad de animación (IDA L145-151): todas las acciones a 0.25.
    // BMD::Open no la inicializa y OpenNpc vuelve a correr cada vez que el NPC
    // entra al viewport: sin esto la acción quedaba con lo que hubiera en la
    // memoria y el NPC se congelaba (sin animación ni el sonido atado a ella).
    BMD* const loaded = AsModel((uintptr_t)Models + Type * BMD_STRIDE);
    if (loaded->NumActions > 0 && loaded->Actions)
        for (int i = 0; i < loaded->NumActions; ++i)
            *(float*)(loaded->Actions + sizeof(ModelAnimationAction) * i + 4) = 0.25f;
    if (*(short*)(Models + Type * BMD_STRIDE + 0x24) > 0)   // NumMeshes > 0
        OpenTexture(Type, (void*)"Npc\\", 0x2600 /*GL_NEAREST*/, true);
}
