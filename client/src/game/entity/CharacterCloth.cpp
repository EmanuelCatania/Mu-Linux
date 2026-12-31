#include "stdafx.h"
#include "game/item/ItemDefines.h"
#include "render/EffectIds.h"
#include "game/physics/ClothTypes.h"
#include "game/entity/CharacterCloth.h"
#include "game/entity/ObjectPose.h"
#include "game/entity/ClothPresentation.h"
#include "render/BufferedDraw.h"
#include "render/Gfx.h"
#include "app/config/UserSettings.h"
#include "render/EquipmentVisuals.h"
#include "assets/data/ContentCatalog.h"
#include "game/core/CharacterClass.h"
#include <cstring>

extern "C" const char* Guild_GetMarkName(int row);
// El owner se transporta como puntero nativo, sin pasar sus bits por float.
// IDA aloca los widgets de tela con el prefijo de count del `eh vector
// constructor iterator`: `raw = operator_new(sizeof(ClothWidget)+4); *raw = 1; obj = raw + 1;`
// El objeto vive en **+4** y el count en +0. El dtor (`sub_45AAA0` con flags&2)
// lee `*((int*)obj - 1)` y libera `obj - 4`, así que sin el prefijo leía el
// header del heap y liberaba un puntero inválido → AV dentro de operator_delete.
static inline void *ClothNew(void) {
    int *raw = (int *)operator_new(sizeof(ClothWidget)+4);
    if (!raw) return nullptr;
    raw[0] = 1;                       // count = 1 elemento
    return Widget_CtorBase(raw + 1);     // el ctor recibe el objeto, no el bloque
}

// Lo mismo para varias telas de un objeto (el `eh vector` con count > 1 que
// DeleteCloth ya recorre con OBJECT::ClothCount).
static ClothWidget *ClothNewArray(int count) {
    int *raw = (int *)operator_new(sizeof(ClothWidget) * count + 4);
    if (!raw) return nullptr;
    raw[0] = count;
    ClothWidget *widgets = reinterpret_cast<ClothWidget*>(raw + 1);
    for (int i = 0; i < count; ++i) Widget_CtorBase(widgets + i);
    return widgets;
}

// 0.99: las telas del Dark Lord (0.99B RenderCharacter; 5.2 ZzzCharacter.cpp,
// rama CLASS_DARK_LORD de bCloak).  Tres existen siempre: [0] y [1] el pelo
// largo, [2] la Capa del Lord, que sólo se dibuja con la capa puesta
// (Entity_UpdateRender.cpp).  Los números del pelo salen del binario 0.99B:
//     Create(o, 20, 0, 0, 20, 6, 5, 30, 70, 598, 598, 0xC0000205)
//     Create(o, 20, 0, 5, 18, 5, 5, 30, 70, 598, 598, 0x80002205)
// y el viento y las esferas de choque, de 5.2 (SetWindMinMax, AddCollisionSphere).
// La cuarta, [3], es el faldón de atrás del cuerpo sin armadura (ArmorClass05):
// existe sólo mientras el pecho es el de la clase.  0.99B (0x004C8E7C):
//     Create(o, 18, 0, 10, -5, 5, 5, 50, 90, 0x6A0, 0x6A0, 0x1406)
//     AddCollisionSphere(0, -15, -20, 30, 2)
// PCT_MASK_ALPHA | PCT_HEAVY | PCT_STICKED | PCT_SHORT_SHOULDER.  Si el pecho
// vuelve a ser el de la clase después de haber tenido una armadura, el binario
// la arma de nuevo con otros números (0x004C8FCE): y = 8 y 0x1407.
static void DarkLordCloth_Tick(CHARACTER* character)
{
    OBJECT& object = character->Object;
    const bool bodyArmor = character->BodyPart[2].Type == MODEL_BODY_DARK_LORD + 1;
    const auto createSkirt = [&object](ClothWidget* skirt, float y, int flags) {
        GridSpring_Create(skirt, &object, 18, y, -5.0f, 5, 5, 50.0f, 90.0f,
                     BITMAP_SKIRT_DARK_LORD, BITMAP_SKIRT_DARK_LORD, flags);
        VerletNode_AddToSystem(skirt, 0.0f, -15.0f, -20.0f, 30.0f, 2);
    };
    if (object.Cloth == nullptr) {
        ClothWidget* cloth = ClothNewArray(4);
        if (!cloth) return;
        // PCT_CURVED | PCT_RUBBER2 | PCT_MASK_LIGHT | PCT_SHORT_SHOULDER | PCT_OPT_HAIR
        GridSpring_Create(&cloth[0], &object, 20, 0.0f, 20.0f, 6, 5, 30.0f, 70.0f,
                     BITMAP_HAIR_DARK_LORD, BITMAP_HAIR_DARK_LORD,
                     (int)(0xC0000205u | ClothWindBits(10, 50)));
        VerletNode_AddToSystem(&cloth[0], -10.0f, 20.0f, 20.0f, 27.0f, 17);
        VerletNode_AddToSystem(&cloth[0],  10.0f, 20.0f, 20.0f, 27.0f, 17);
        // PCT_CURVED | PCT_RUBBER2 | PCT_MASK_BLEND | PCT_SHORT_SHOULDER | PCT_OPT_HAIR
        GridSpring_Create(&cloth[1], &object, 20, 5.0f, 18.0f, 5, 5, 30.0f, 70.0f,
                     BITMAP_HAIR_DARK_LORD, BITMAP_HAIR_DARK_LORD,
                     (int)(0x80002205u | ClothWindBits(8, 40)));
        VerletNode_AddToSystem(&cloth[1], -10.0f, 20.0f, 20.0f, 27.0f, 17);
        VerletNode_AddToSystem(&cloth[1],  10.0f, 20.0f, 20.0f, 27.0f, 17);
        // 5.2: Create(o, 19, 0, 8, 10, 10, 10, 180, 180, BITMAP_ROBE+7,
        // BITMAP_ROBE+7, PCT_CURVED | PCT_SHORT_SHOULDER | PCT_MASK_ALPHA);
        // el 0.99B pasa las mismas banderas (0x1005).
        GridSpring_Create(&cloth[2], &object, 19, 8.0f, 10.0f,
                     10, 10, 180.0f, 180.0f, BITMAP_ROBE_DARK_LORD, BITMAP_ROBE_DARK_LORD, 0x1005);
        VerletNode_AddToSystem(&cloth[2], -10.0f, -10.0f, -10.0f, 25.0f, 17);
        VerletNode_AddToSystem(&cloth[2],  10.0f, -10.0f, -10.0f, 25.0f, 17);
        VerletNode_AddToSystem(&cloth[2], -10.0f, -10.0f,  20.0f, 27.0f, 17);
        VerletNode_AddToSystem(&cloth[2],  10.0f, -10.0f,  20.0f, 27.0f, 17);
        object.Cloth = cloth;
        object.ClothCount = 3;
        if (bodyArmor) {
            createSkirt(&cloth[3], 10.0f, 0x1406);
            object.ClothCount = 4;
        }
    }
    ClothWidget* cloth = static_cast<ClothWidget*>(object.Cloth);
    if (!bodyArmor && object.ClothCount == 4) {
        Widget_Release(&cloth[3], 0, 0);   // 5.2 pCloth[3].Destroy()
        object.ClothCount = 3;
    } else if (bodyArmor && object.ClothCount == 3) {
        createSkirt(&cloth[3], 8.0f, 0x1407);
        object.ClothCount = 4;
    }
    const int count = object.ClothCount;
    for (int i = 0; i < count; ++i) {
        if (!Widget_CheckState(cloth + i, 0x3ba3d70a, 5)) {
            DeleteCloth(character, &object, nullptr);   // se rompió: se arma de nuevo en el paso siguiente
            return;
        }
    }
}




void __fastcall SpringNode_GetPos(void *node, float *out);

// 0.99 (5.2 CPhysicsCloth::Render con PCT_MASK_BLEND y PCT_MASK_LIGHT): el
// pelo del Dark Lord se suma al fondo, y la tela con PCT_MASK_LIGHT además
// brilla: un destello en cada nodo, más chico y más fuerte hacia la primera
// columna, y una luz que late.  El índice del nodo avanza de corrido mientras
// el bucle recorre columnas por filas, igual que en el original.
// Va aparte de ClothWidget_Render (0x00408FF0), que queda como en el 0.97k.
static void DarkLordHair_Render(ClothWidget* widget)
{
    const int cols = widget->Columns;
    const int rows = widget->Rows;
    const int count = widget->NodeCount;
    ClothNode* nodes = widget->Nodes;
    float verts[3 * 64];
    if (cols < 2 || rows < 2 || count <= 0 || count > 64 || !nodes) return;

    for (int r = 0; r < rows; ++r)
        for (int c = 0; c < cols; ++c) {
            const int index = c + r * cols;
            SpringNode_GetPos(nodes + index, &verts[3 * index]);
            ClothPresentation_Vertex(widget, index, &verts[3 * index]);
        }

    // PCT_MASK_BLEND llega a EnableAlphaBlend directo; la tela con luz pasa
    // por DisableAlphaBlend y termina en el mismo estado.
    GL_SetBlendAdditive();
    BufferedDraw::Color3f(1.0f, 1.0f, 1.0f);
    const bool light = (widget->Flags & CLOTH_LIGHT) != 0;
    if (light) {
        const float lum = sinf(WorldTime * 0.001f) * 0.1f + 0.4f;
        // DESVIACION: el 0.99B (Render, 0x00431FE0) no tiene resplandor de
        // imagen.  Con el nuestro encendido la banda blanca del pelo ya suelta
        // su propio halo, y sumarle los treinta destellos enteros lo dobla: el
        // mechón queda como una mancha.  Se les descuenta la parte que pone el
        // resplandor (0.35 en suave, 0.65 en fuerte); apagado, van enteros.
        const float glow = Gfx::SceneEffectsSupported() ? 1.0f - gUserSettings.BloomAmount() : 1.0f;
        int offset = 0;
        for (int i = 0; i < cols; ++i)
            for (int j = 0; j < rows; ++j) {
                const float scale = i * 0.2f + 0.4f;
                const float lum2 = lum * (cols - i) / 5.0f * glow;
                float spark[3] = { lum2, lum2, lum2 };
                CreateSprite(BITMAP_LIGHT, &verts[3 * offset], scale, spark, 0, 0.0f, 0);
                ++offset;
            }
        BufferedDraw::Color3f(lum, lum, lum);
    }

    float texture;
    std::memcpy(&texture, &widget->FrontTexture, 4);   // el id viaja en los bits del float
    ClothWidget_EmitQuads(widget, nullptr, 1, texture, verts);
    // 5.2: sin cara de atrás si la tela es a la vez PCT_MASK_BLEND y PCT_MASK_LIGHT.
    if ((widget->Flags & CLOTH_DRAW_MASK) != CLOTH_DRAW_BLEND || !light) {
        std::memcpy(&texture, &widget->BackTexture, 4);
        ClothWidget_EmitQuads(widget, nullptr, 0, texture, verts);
    }
}

// 5.2 saltea la capa ([2]) si no la lleva puesta, y el pelo ([0] y [1]) y el
// faldón ([3]) si está transformado en esqueleto
// (CChangeRingManager::CheckDarkLordHair).
void DarkLordCloth_Render(CHARACTER* entity)
{
    OBJECT& object = entity->Object;
    ClothWidget* cloth = static_cast<ClothWidget*>(object.Cloth);
    if (!cloth) return;
    const bool wearsCape = entity->Wing.Type == MODEL_CAPE_OF_LORD;
    const bool skeleton = object.SubType >= 206 && object.SubType <= 208;
    const int count = object.ClothCount;
    for (int i = 0; i < count; ++i) {
        if (i == 2) {
            if (wearsCape) ClothWidget_Render(cloth + i);
        } else if (i == 3) {
            if (!skeleton) ClothWidget_Render(cloth + i);
        } else if (!skeleton) {
            DarkLordHair_Render(cloth + i);
        }
    }
}

// IDA: Calc_RenderObject precedía a SpringMesh_Create dentro de RenderCharacter.
// DESVIACION: recrear su geometría SIM antes del alta, sin heredar vértices del draw.
static void PrepareMeshClothVertices(CHARACTER* entity) {
    OBJECT &owner=*AsObject(entity);
    void *model=static_cast<void*>(AsModel(Models)+owner.Type);
    EquipmentModelContext context(model);
    float *bones=owner.EnableBoneMatrix ? (float *)owner.BoneMatrices : (float *)g_BoneScratch;
    AsModel(model)->BodyHeight=0;
    ObjectPose_PrepareBones(AsObject(entity),model,bones,1);
    float minimum[3],maximum[3],bounds[15];
    memcpy(minimum,owner.BoundingBoxMin,sizeof(minimum)); memcpy(maximum,owner.BoundingBoxMax,sizeof(maximum));
    const float lod=_DAT_005597c8;
    _DAT_005597c8=1;
    Skeleton_Transform(model,bones,minimum,maximum,bounds,1);
    _DAT_005597c8=lod;
}

// IDA: rutas de tela de RenderCharacter (0x00456770).
// DESVIACION: creación, cinco subpasos y destrucción se ejecutan por tick;
// los callers de render conservan sólo la llamada al dibujo de la tela viva.
void CharacterCloth_Tick(CHARACTER* entity)
{
    CHARACTER* character = entity;
    const BYTE bVar7 = AsCharacter(entity)->MonsterIndex;
    if (bVar7 == 89 || bVar7 == 95 || bVar7 == 112 || bVar7 == 118 ||
        bVar7 == 124 || bVar7 == 130 || bVar7 == 136) {
        if (character->Object.Cloth == 0) {
            // IDA 0x456770 L308-323:
            //     v9 = (float *)(block + 4);
            //     *(_DWORD *)block = 1;                  // prefijo de count
            //     eh_vector_ctor(block + 4, 0x60, 1, sub_4093A0, sub_4093C0);
            //     sub_4093E0(v9, ...); sub_409250(v9, ...); sub_409250(v9, ...);
            //     *(_DWORD *)(c + 388) = v9;             // guarda el OBJETO
            //
            // En c+388 va el objeto (`block + 4`), no `block`: el tick de la tela
            // (`sub_408CB0`) arranca con una llamada por vtable --
            // `(*(void(**)(_DWORD*))(*a1 + 8))(a1)` -- y leeria el prefijo de count como
            // si fuera la vtable.
            //
            // Los tipos de monstruo de este case (+0x2EB: 89, 95, 112, 118, 124,
            // 130, 136) incluyen el 130 = "Magic Skeleton", que es el que aparece
            // al caer la puerta del evento de Blood Castle.
            void *puVar8 = operator_new(sizeof(ClothMeshWidget)+4);
            *(int *)puVar8 = 1;                    // count del eh vector ctor
            void *clothObj = (char *)puVar8 + 4;   // el objeto vive en +4
            ClothConstruct(static_cast<ClothMeshWidget*>(clothObj), 1, Widget_Ctor);
            PrepareMeshClothVertices(entity);
            SpringMesh_Create(clothObj, &character->Object, 2, 0x12, 0x400, -1);
            VerletNode_AddToSystem(clothObj, 0.0f,   0.0f, 0.0f, 50.0f, 18);
            VerletNode_AddToSystem(clothObj, 0.0f, -20.0f, 0.0f, 30.0f, 18);
            character->Object.Cloth = clothObj;
            character->Object.ClothCount = 1;
        }
        ClothWidget* piVar16 = static_cast<ClothWidget*>(character->Object.Cloth);
        if (piVar16) {
            int iVar9 = (int)(size_t)Widget_CheckState(piVar16, 0x3ba3d70a, 5);
            if (iVar9 == 0)
                DeleteCloth(character, &character->Object, nullptr);
        }

    }
    if (bVar7 == 71 || bVar7 == 74) {

        // Glow bar widget for special skill (0x1ed = Meteor / 0x1ef = another)
        if (character->Object.Cloth == 0) {
            int iType = (bVar7 == 0x47) ? 0x1ed : 0x1ef;
            void *puVar8 = ClothNew();
            // IDA L493: sub_408130(v33, c, 19, 10.0, 0, 5, 15, 30.0, 300.0, tex, tex, 0x1100)
            // (los enteros del decompile: 1106247680 = 0x41F00000 = 30.0;
            // 1133903872 = 0x43960000 = 300.0).
            GridSpring_Create(puVar8, &character->Object, 0x13, 10.0f, 0.0f,
                         5, 0xf, 30.0f, 300.0f, iType, iType, 0x1100);
            character->Object.Cloth = puVar8;
            character->Object.ClothCount = 1;
        }
        ClothWidget* piVar16 = static_cast<ClothWidget*>(character->Object.Cloth);
        if (piVar16) {
            int iVar9 = (int)(size_t)Widget_CheckState(piVar16, 0x3ba3d70a, 5);
            if (iVar9 == 0) DeleteCloth(character, &character->Object, nullptr);
        }

    }
    if (bVar7 == 77) {
        OBJECT &o = AsCharacter(entity)->Object;
        float *bones = (float *)o.BoneMatrices;
        if (bones) memcpy(g_AttackEffectMatrix_04D, bones + 1152 / sizeof(float), sizeof(g_AttackEffectMatrix_04D));
        ++o.Type;
        void *selectModel = static_cast<void*>(AsModel(Models) + o.Type);
        char context[sizeof(BMD)];
        memcpy(context, selectModel, sizeof(context));
        ObjectPose_PrepareSimulation(AsObject(entity), 1);
        if (bones) {
            memcpy(g_AttackEffectMatrix_04D_Alt, bones + 1104 / sizeof(float), sizeof(g_AttackEffectMatrix_04D_Alt));
            memcpy(g_AttackEffectMatrix_04D_Aux, bones + 672 / sizeof(float), sizeof(g_AttackEffectMatrix_04D_Aux));
        }
        if (character->Object.Cloth == 0) {
            void *puVar8 = ClothNew();
            // IDA L598: sub_408130(v27, o, 10, -10.0, 0, 5, 12, 15.0, 240.0, 1275, 1275, 0x1100)
            // El ancho era 60.0; 1097859072 = 0x41700000 = 15.0.
            GridSpring_Create(puVar8, &character->Object, 10, -10.0f, 0.0f,
                         5, 0xc, 15.0f, 240.0f, 0x4fb, 0x4fb, 0x1100);
            VerletNode_AddToSystem(puVar8, 0.0f, 0.0f, 40.0f, 30.0f, 10);
            character->Object.Cloth = puVar8;
            character->Object.ClothCount = 1;
        }
        ClothWidget* piVar16 = static_cast<ClothWidget*>(character->Object.Cloth);
        if (piVar16) {
            int iVar9 = (int)(size_t)Widget_CheckState(piVar16, 0x3ba3d70a, 5);
            if (iVar9 == 0) DeleteCloth(character, &character->Object, nullptr);
        }

        memcpy(selectModel, context, sizeof(context));
        --o.Type;
    }
    OBJECT &object = AsCharacter(entity)->Object;
    const bool subtypeNpc = object.Type == 390 && object.SubType >= 206 && object.SubType <= 208;
    if (!subtypeNpc && !AsCharacter(entity)->Change) {
        PART_t *piVar16 = character->BodyPart;
        for (int slot = 0; slot < 6; ++slot, ++piVar16) {
            const short raw = piVar16->Type;
            if (raw == -1) continue;
            const int iVar9 = gContentCatalog.EntityDrawModel(character, raw);
            const bool isGrandSoulPants = (iVar9 == 706);
            if (piVar16->Cloth == nullptr && isGrandSoulPants) {
                // IDA: operator_new(sizeof(ClothWidget)) + sub_407FE0, SIN el prefijo de
                // count del `eh vector` (a diferencia de la capa del MG):
                // DeleteCloth la libera con el dtor en modo 1.
                void *cloth = Widget_CtorBase(operator_new(sizeof(ClothWidget)));
                // sub_408130(obj, c, 2, 10.0, 10.0, 5, 15, 45.0, 85.0,
                //            1276, 1276, 0x1400)
                GridSpring_Create(cloth, &character->Object, 2, 10.0f, 10.0f,
                             5, 15, 45.0f, 85.0f, 1276, 1276, 0x1400);
                // sub_409250(obj, 0, -15.0, -20.0, 30.0, 2)
                VerletNode_AddToSystem(cloth, 0.0f, -15.0f, -20.0f, 30.0f, 2);
                piVar16->Cloth = cloth;
            }
            if (piVar16->Cloth) {
                if (!isGrandSoulPants) {
                    DeleteCloth(character, nullptr, nullptr);          // DeleteCloth(c, 0, 0)
                } else if (!Widget_CheckState(piVar16->Cloth, 0x3ba3d70a, 5)) {
                    DeleteCloth(character, &character->Object, nullptr);  // DeleteCloth(c, o, 0)
                }
            }

        }
    }
    if (object.Type == 390 && (AsCharacter(entity)->Class & 7) == 4) {
        DarkLordCloth_Tick(character);
    } else if (object.Type == 390) {
        BYTE* cb = reinterpret_cast<BYTE*>(character);
        bool bCape = false;
        if (((AsCharacter(cb)->Class & 7) == 3) && (character->Object.Type == 390))
            bCape = true;                    // Magic Gladiator
        if (AsCharacter(cb)->MonsterIndex == 55)
            bCape = true;

        // IDA RenderCharacter: Soccer gives the standard cloth cape to
        // both participating guilds.  The observer branch is also kept
        // because it is part of the same original predicate, even though
        // the current MuEmu build does not emit F3/23 observer state.
        const short guildIndex = AsCharacter(cb)->GuildMarkIndex;
        if (guildIndex != -1) {
            const char* guildName = Guild_GetMarkName(guildIndex);
            if (EnableSoccer && Hero) {
                const short heroGuild = AsCharacter(Hero)->GuildMarkIndex;
                if (heroGuild != -1 &&
                    (strcmp(Guild_GetMarkName(heroGuild), guildName) == 0 ||
                     strcmp(GuildWarName, guildName) == 0)) {
                    bCape = true;
                }
            }
            if (SoccerObserver &&
                (strcmp(SoccerTeamName[0], guildName) == 0 ||
                 strcmp(SoccerTeamName[1], guildName) == 0)) {
                bCape = true;
            }
        }

        if (bCape) {
            if (character->Object.Cloth == 0) {
                void* cloth = ClothNew();
                if (AsCharacter(cb)->MonsterIndex == 55) {
                    GridSpring_Create(cloth, &character->Object, 19, 10.0f, 0.0f,
                                 10, 10, 55.0f, 140.0f, 492, 492, 4097);
                    VerletNode_AddToSystem(cloth, -10.0f, -10.0f, -10.0f, 35.0f, 17);
                    VerletNode_AddToSystem(cloth,  10.0f, -10.0f, -10.0f, 35.0f, 17);
                    VerletNode_AddToSystem(cloth,   0.0f, -10.0f, -20.0f, 50.0f, 19);
                } else {
                    GridSpring_Create(cloth, &character->Object, 19, 10.0f, 0.0f,
                                 10, 10, 75.0f, 120.0f, 490, 491, 1029);
                    VerletNode_AddToSystem(cloth, -10.0f, -10.0f, -10.0f, 25.0f, 17);
                    VerletNode_AddToSystem(cloth,  10.0f, -10.0f, -10.0f, 25.0f, 17);
                    VerletNode_AddToSystem(cloth, -10.0f, -10.0f,  20.0f, 27.0f, 17);
                    VerletNode_AddToSystem(cloth,  10.0f, -10.0f,  20.0f, 27.0f, 17);
                }
                character->Object.Cloth = cloth;
                character->Object.ClothCount = 1;
            }
            ClothWidget* pCloth = static_cast<ClothWidget*>(character->Object.Cloth);
            if (pCloth) {
                int alive = (int)(size_t)Widget_CheckState(pCloth, 0x3ba3d70a, 5);
                if (alive == 0) {
                    DeleteCloth(character, &character->Object, nullptr);
                }
            }
        }
    }
}
