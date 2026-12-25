#include "stdafx.h"
#include "game/core/CharacterClass.h"
#include "game/core/HeroVitals.h"
#include "game/item/ItemServerInfo.h"
#include "assets/data/ContentCatalog.h"
#include "assets/text/ClientText.h"
#include "app/config/MuVersion.h"
#include "structs.h"
#include "globals.h"
#include "functions.h"
#include "game/entity/DarkLordPets.h"

bool Hero_IsDarkLord()
{
#if MU_VERSION >= MU_VERSION_099
    const BYTE* ca = (const BYTE*)(uintptr_t)CharacterAttribute;
    return ca && CharacterClass_IsDarkLord(ca[11]);
#else
    return false;
#endif
}

// El server manda en el 0xDE qué clases puede crear la cuenta: bit 0 Magic
// Gladiator, bit 2 Dark Lord (0.99); el bit 1 va siempre, y dice que el dato
// llegó.  Sin él vale la regla del 0.97k: Magic Gladiator con algún personaje
// de nivel 220.
bool CharacterCreate_Allowed(int cls)
{
    if (cls < 0 || cls > 4) return false;
    if (cls < 3) return true;
#if MU_VERSION >= MU_VERSION_099
    if (g_CharCreationEnable & 2) return (g_CharCreationEnable & (cls == 3 ? 1 : 4)) != 0;
#endif
    if (cls != 3) return false;
    const char* e = (const char*)CharactersClient;
    for (int i = 0; e && i < 5; i++, e += CHARACTER_STRIDE)
        if (*e != '\0' && ((const CHARACTER*)(uintptr_t)e)->Level > 0xdb) return true;
    return false;
}

int CharacterCreate_Next(int cls)
{
    for (int next = cls + 1; next <= 4; next++)
        if (CharacterCreate_Allowed(next)) return next;
    return -1;
}

int CharacterCreate_Prev(int cls)
{
    for (int prev = cls - 1; prev >= 0; prev--)
        if (CharacterCreate_Allowed(prev)) return prev;
    return -1;
}

const char* CharacterClass_Name(BYTE classByte)
{
#if MU_VERSION >= MU_VERSION_099
    if (CharacterClass_IsDarkLord(classByte)) return gClientText.Get(ClientTextId::ClassDarkLord);
#endif
    const int row = 4 * CharacterClass_Step(classByte) + 20 + CharacterClass_Base(classByte);
    return (row >= 20 && row < 27) ? GlobalText[row] : "";
}

bool Item_UsableByDarkLord(int type)
{
#if MU_VERSION >= MU_VERSION_099
    return gContentCatalog.GetItemRequireClassDL(type) != 0;
#else
    (void)type;
    return false;
#endif
}

int Item_RequireLeadership(const ITEM* item)
{
#if MU_VERSION >= MU_VERSION_099
    if (!item || item->Type < 0) return 0;
    // El Dark Raven pide más liderazgo con cada nivel; el server contesta por
    // tipo de ítem y no lo sabe.
    if (const int pet = DarkLordPets::RequireLeadership(item)) return pet;
    if (const ItemServerValues* values = ItemServerInfo::Find(item)) return values->RequireLeadership;
    // Hasta que el server responde: la misma cuenta que la fuerza (base del
    // catálogo por el nivel del ítem; +25 de nivel si es excelente).
    const int base = gContentCatalog.GetItemRequireLeadership(item->Type);
    const ITEM_ATTRIBUTE* table = (const ITEM_ATTRIBUTE*)(uintptr_t)DAT_07d78068;
    if (!base || !table) return 0;
    // Un orbe o un pergamino (12,7 en adelante) pide el liderazgo de su fila tal cual.
    if (item->Type >= 12 * 32 + 7) return base;
    int itemLevel = table[item->Type].Level;
    if (item->Option1 & 0x3F) itemLevel += 25;
    const int level = (item->Level >> 3) & 15;
    return base * (itemLevel + 3 * level) * 3 / 100 + 20;
#else
    (void)item;
    return 0;
#endif
}

void ItemHelp_RequireClassAll(int type, const BYTE* attributeRow)
{
#if MU_VERSION >= MU_VERSION_099
    const DWORD kRowMax = 28;                     // CHARMENU_ROW_MAX de CharMenu_Build.cpp
    if (!attributeRow) return;
    const bool usable = Item_UsableByDarkLord(type);
    const bool hero = Hero_IsDarkLord();
    int others = 0;
    for (int c = 0; c < MAX_CLASS; ++c) if (attributeRow[56 + c]) ++others;

    if (hero || (usable && others == 0)) {
        // El Dark Lord ve una sola línea, como el Magic Gladiator; un ítem sólo
        // de Dark Lord tampoco tiene ninguna de las otras cuatro clases.
        if (!usable && others == 0) return;       // sin clases: el original no dice nada
        if (TextNum > kRowMax - 4) return;
        crt_sprintf(TextList + TextNum * 100, "\n");
        ++TextNum; ++DAT_07eaa158;
        crt_sprintf(TextList + TextNum * 100, GlobalText[(hero && !usable) ? 60 : 61],
                    gClientText.Get(ClientTextId::ClassDarkLord));
        // Como el original: 0 si el héroe lo puede usar; 5 si su clase no figura.
        TextListColor[TextNum] = (hero && usable) ? 0 : 5;
        TextBold[TextNum] = 0;
        ++TextNum;
        return;
    }

    // Otra clase: las líneas del original y, si el Dark Lord también lo usa y
    // el original listó clases, una más con el mismo color.
    const int before = TextNum;
    ItemHelp_RequireClass(attributeRow);
    // El Magic Gladiator ve una sola línea, la suya: no se le agrega otra.
    const BYTE* ca = (const BYTE*)(uintptr_t)CharacterAttribute;
    const bool gladiator = ca && CharacterClass_Base(ca[11]) == 3;
    if (usable && !gladiator && TextNum > (DWORD)before && others < 3 && TextNum < kRowMax - 1) {
        crt_sprintf(TextList + TextNum * 100, GlobalText[61], gClientText.Get(ClientTextId::ClassDarkLord));
        TextListColor[TextNum] = TextListColor[TextNum - 1];
        TextBold[TextNum] = 0;
        ++TextNum;
    }
#else
    (void)type;
    ItemHelp_RequireClass(attributeRow);
#endif
}
