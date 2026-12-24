#pragma once
// CharacterClass.h — quinta clase (Dark Lord, 0.99).
//
// El byte de clase del cliente es `clase | (evolución << 3)`.  Las tablas por
// clase del 0.97k son de cuatro (RequireClass de ITEM_ATTRIBUTE, los nombres
// GlobalText[20..26], los modelos 912 + clase + 4 * evolución) y con la clase 4
// esas cuentas caen sobre la segunda evolución del Dark Wizard.  Lo que depende
// de la clase pasa por acá en vez de repetir la cuenta.

#include "platform/PlatformHeaders.h"
#include "app/config/MuVersion.h"
#include "game/item/ItemTypes.h"

// Clase base (0..4) y evolución del byte de clase.
inline int CharacterClass_Base(BYTE classByte) { return classByte & 7; }
inline int CharacterClass_Step(BYTE classByte) { return classByte >> 3; }
inline bool CharacterClass_IsDarkLord(BYTE classByte) { return (classByte & 7) == 4; }

// El héroe es un Dark Lord.  Siempre false antes de la 0.99.
bool Hero_IsDarkLord();

// Modelo del cuerpo sin armadura.  part: 0 casco, 1 armadura, 2 pantalón,
// 3 guantes, 4 botas.  Los del 0.97k son 912 + 7 * part + clase + 4 *
// evolución (HelmClass01..04, HelmClass201..203...); con la clase 4 esa cuenta
// cae sobre el Soul Master, así que el Dark Lord tiene los suyos (*Class05)
// en slots del cliente: 969..973.
constexpr int MODEL_BODY_DARK_LORD = 969;
inline int CharacterClass_BodyModel(int base, int step, int part)
{
    if (base == 4) return MODEL_BODY_DARK_LORD + part;
    return 912 + 7 * part + base + 4 * step;
}
inline int CharacterClass_BodyModel(BYTE classByte, int part)
{
    return CharacterClass_BodyModel(classByte & 7, classByte >> 3, part);
}

// Magic Gladiator y Dark Lord: entran a los mapas y a los eventos con dos
// tercios del nivel (su propia tabla), y corren sin botas +5.
inline bool CharacterClass_IsHighClass(BYTE classByte)
{
#if MU_VERSION >= MU_VERSION_099
    return (classByte & 7) == 3 || (classByte & 7) == 4;
#else
    return (classByte & 7) == 3;
#endif
}

// Creación de personaje.  Las clases van en orden (0 DW .. 3 MG, 4 DL); el
// Magic Gladiator y el Dark Lord dependen de la cuenta.  Next/Prev devuelven
// la clase permitida que sigue, o -1 si no hay.
bool CharacterCreate_Allowed(int cls);
int CharacterCreate_Next(int cls);
int CharacterCreate_Prev(int cls);
// Modelo de la cara que se muestra al crear: Face01..04 en 170..173 y la del
// Dark Lord (Face05) en un slot del cliente, porque el 174 es de Lorencia.
constexpr int MODEL_FACE_DARK_LORD = 974;
inline int CharacterCreate_FaceModel(int cls) { return cls == 4 ? MODEL_FACE_DARK_LORD : 170 + cls; }
inline bool CharacterCreate_IsFaceModel(int type) { return (type >= 170 && type <= 173) || type == MODEL_FACE_DARK_LORD; }

// Nombre de la clase para mostrar.
const char* CharacterClass_Name(BYTE classByte);

// El ítem lo puede usar el Dark Lord (columna DL= de Item.txt, por el catálogo).
bool Item_UsableByDarkLord(int type);

// Liderazgo que pide el ítem con su nivel: el del server (F3:EB) si ya
// respondió; si no, la cuenta local con la base del catálogo.
int Item_RequireLeadership(const ITEM* item);

// Líneas "puede / no puede ser equipado por <clase>" del tooltip: las del
// original (ItemHelp_RequireClass, cuatro clases) más la del Dark Lord.
void ItemHelp_RequireClassAll(int type, const BYTE* attributeRow);
