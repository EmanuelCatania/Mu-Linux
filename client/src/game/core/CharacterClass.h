#pragma once
// CharacterClass.h — quinta clase (Dark Lord, 0.99).
//
// El byte de clase del cliente es `clase | (evolución << 3)`.  Las tablas por
// clase del 0.97k son de cuatro (RequireClass de ITEM_ATTRIBUTE, los nombres
// GlobalText[20..26], los modelos 912 + clase + 4 * evolución) y con la clase 4
// esas cuentas caen sobre la segunda evolución del Dark Wizard.  Lo que depende
// de la clase pasa por acá en vez de repetir la cuenta.

#include "platform/PlatformHeaders.h"
#include "game/item/ItemTypes.h"

// Clase base (0..4) y evolución del byte de clase.
inline int CharacterClass_Base(BYTE classByte) { return classByte & 7; }
inline int CharacterClass_Step(BYTE classByte) { return classByte >> 3; }
inline bool CharacterClass_IsDarkLord(BYTE classByte) { return (classByte & 7) == 4; }

// El héroe es un Dark Lord.  Siempre false antes de la 0.99.
bool Hero_IsDarkLord();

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
