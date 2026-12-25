#pragma once
// Sets ancient (0.99).
//
// Un ítem es ancient si trae una opción de set válida (el byte 4 de los 7 del
// ítem, que el cliente guarda en ITEM::byColorState) y su tipo está en la tabla
// de sets.  La tabla la manda el server en la sección F3:DE del catálogo
// (Data/Items/Sets.toml): no hay ItemSetType.bmd ni ItemSetOption.bmd.
//
// La opción de set: bits 0-1 = tipo de set (1 o 2), bits 2-3 = bono de la
// pieza (1 = +5, 2 = +10 al stat que le toca a esa pieza).
//
// Lo que da el set (las opciones por cantidad de piezas y las del set
// completo) lo calcula el server; acá sólo se muestra.  Las fórmulas propias
// del ítem ancient (daño, defensa, bloqueo) sí se repiten, porque esos números
// del tooltip los calcula el cliente (CItem::Convert del server).
#include <cstddef>
#include "platform/PlatformHeaders.h"
#include "app/config/MuVersion.h"

#if MU_VERSION >= MU_VERSION_099

struct ITEM;
struct ITEM_t;

namespace ItemSets
{
constexpr int MaxPieces = 12;
constexpr int MaxTiers = 6;        // Tier[0] = con 2 piezas
constexpr int TierOptions = 2;
constexpr int FullOptions = 5;
constexpr int StatCount = 4;       // 0 fuerza, 1 agilidad, 2 energía, 3 vitalidad

struct Option
{
    int Id = -1;                   // eItemSetOption del server; -1 = lugar vacío
    int Value = 0;
};

struct Set
{
    int    Id = 0;
    char   Name[25] = {};
    int    PieceCount = 0;
    int    Piece[MaxPieces] = {};      // tipo de ítem
    int    PieceStat[MaxPieces] = {};  // 0..3, o -1 si la pieza no da bono
    int    TierCount = 0;
    Option Tier[MaxTiers][TierOptions];
    int    FullCount = 0;
    Option Full[FullOptions];
};

// Al desconectar o al recibir la sección de nuevo.
void Clear();
// Registros CATALOG_ITEM_SET tal como llegan en el F3:DE.
void Load(const BYTE* records, int recordSize, int count);

// El byte de opción de set es válido.
bool IsOption(int ext);
// La opción de set del ítem si es válida, o 0.
int OptionOf(const ITEM* item);
// Set al que pertenece ese tipo de ítem, o nullptr.
const Set* Find(int itemType);
// Set del ítem si es ancient (opción válida y tipo en un set), o nullptr.
const Set* SetOf(const ITEM* item);
inline bool IsAncient(const ITEM* item) { return SetOf(item) != nullptr; }

// Bono de la pieza: devuelve 5 o 10 y deja en `stat` a cuál (0..3).  0 si el
// ítem no es ancient o esa pieza no da bono.
int StatBonus(const ITEM* item, int* stat);

// Piezas distintas del set que lleva puestas el héroe (dos iguales cuentan una).
int CountEquipped(const Set& set);
// El héroe lleva puesto algún ancient.
bool HeroWearsAny();

// Fórmulas del ítem ancient sobre un ítem recién convertido por ItemConvert.
void ApplyItemBonus(ITEM* item);

// "Fuerza +10", "Probabilidad de daño crítico +5%"...  Devuelve false si el
// cliente no conoce esa opción.
bool FormatOption(const Option& option, char* out, size_t capacity);
// "Fuerza +5": el bono de la pieza.
void FormatStatBonus(int stat, int value, char* out, size_t capacity);

// Arma en la lista de texto del tooltip (TextList / TextListColor / TextBold)
// las opciones del set a partir de la línea `line`: el nombre con las piezas
// puestas, cada escalón y las del set completo, en claro las que están activas
// y en gris las que no.  Devuelve la línea siguiente a la última escrita; no
// pasa de `maxLines`.
int AppendSetLines(const Set& set, int line, int maxLines);

// Barra "opciones de set" del inventario, visible si el héroe lleva algún
// ancient; con el cursor encima lista los sets que lleva y sus opciones.
// (startX, startY) es el origen del panel del inventario.
void RenderInventoryBar(int startX, int startY);

// Nombre flotante de un ítem ancient del suelo: "<Set> <ítem> +N" en verde
// sobre azul.  `sort` como en RenderItemName (true = sobre el ítem, false =
// junto al cursor).  Devuelve false si el ítem no es ancient y no dibuja nada.
bool RenderGroundName(const ITEM_t* ground, bool sort);
}

#endif
