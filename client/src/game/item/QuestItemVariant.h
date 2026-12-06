#pragma once
// 0.98 (Webzen 0.97.12): los items de las quests de Marlon son las variantes +1
// de dos items de quest del 0.97 (5.2 ZzzInventory.cpp / ZzzObject.cpp):
//   14,23 +1  Ring of Glory  (modelo 959 = QuestItem3rd00.bmd, 5.2 MODEL_EVENT + 12)
//   14,24 +1  Dark Stone     (modelo 960 = QuestItem3rd01.bmd, 5.2 MODEL_EVENT + 13)
// En el 0.97 nunca existen con nivel 1, así que la 0.97 no se entera.

#include "app/config/MuVersion.h"
#include "assets/text/ClientText.h"

// Modelo de la variante, o -1 si el item no tiene una.  level es el +N.
inline int QuestItemVariantModel(int type, int level)
{
#if MU_VERSION >= MU_VERSION_098
    if (level == 1 && type == 471) return 959;
    if (level == 1 && type == 472) return 960;
#else
    (void)type; (void)level;
#endif
    return -1;
}

// Nombre de la variante por modelo (959/960), o nullptr.
inline const char* QuestItemVariantNameByModel(int model)
{
#if MU_VERSION >= MU_VERSION_098
    if (model == 959) return gClientText.Get(ClientTextId::QuestRingOfGlory);
    if (model == 960) return gClientText.Get(ClientTextId::QuestDarkStone);
#else
    (void)model;
#endif
    return nullptr;
}

inline const char* QuestItemVariantName(int type, int level)
{
    const int model = QuestItemVariantModel(type, level);
    return model > 0 ? QuestItemVariantNameByModel(model) : nullptr;
}
