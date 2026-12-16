#pragma once
// Tienda personal (0.98, Webzen 0.98.06/0.98.10).  El server es
// GameServer/PersonalShop.cpp: los ítems de la tienda propia son los slots
// 76..107 del inventario (grilla 8x4) y se mueven con el 0x24, flag 4.  Acá
// vive el estado del cliente (las dos grillas, los precios, los carteles de
// los demás) y los paquetes 0x3F; las ventanas van aparte.

#include "app/config/MuVersion.h"

#if MU_VERSION >= MU_VERSION_098

#include <cstdint>

#include "platform/PlatformHeaders.h"   // BYTE y DWORD, iguales en Windows y Linux

// Grillas de 32 celdas de ITEM (0x44): la tienda propia y la que se mira.
extern "C" BYTE OffsetPShopItems[];
extern "C" BYTE OffsetPShopViewItems[];

namespace PersonalShop {

constexpr int SlotBase = 76;      // primer slot de la tienda en el inventario
constexpr int Slots = 32;         // 8 x 4
constexpr int GridW = 8;
constexpr int GridH = 4;
constexpr int TitleSize = 36;     // PSHOP_TEXT_SIZE del server
constexpr int NameSize = 40;      // CHARACTER_NAME_SIZE
constexpr int MoveFlag = 4;       // flag del 0x24
constexpr DWORD MaxPrice = 999999999;

// Vacía las dos grillas y olvida tienda, carteles y precios (cambio de mapa,
// vuelta a char-select).
void Reset();
void ClearOwnGrid();

// ── Tienda propia ──────────────────────────────────────────────────────────
bool IsOpen();                    // el server confirmó la apertura
const char* Title();
DWORD Price(int cell);            // 0 = sin precio
void MoveOwnPrice(int fromCell, int toCell);
void ForgetOwnPrice(int cell);
bool AllPriced();                 // hay ítems y todos tienen precio

void SendSetPrice(int cell, DWORD price);
void SendOpen(const char* title);
void SendClose();

// ── Tienda de otro ─────────────────────────────────────────────────────────
bool IsViewing();
int ViewKey();                    // índice de red del dueño
const char* ViewName();
const char* ViewTitle();
DWORD ViewPrice(int cell);

void SendView(int key, const char* name);
void SendBuy(int cell);
void SendLeave();

// ── Carteles ───────────────────────────────────────────────────────────────
// Título de la tienda abierta del jugador con ese índice de red, o nullptr.
const char* Sign(int key);

// Avisos para las ventanas (las setean ellas al arrancar).
struct Callbacks {
    void (*onOwnOpened)() = nullptr;          // 3F/02 ok
    void (*onOwnClosed)() = nullptr;          // 3F/03 propio
    void (*onViewOpened)() = nullptr;         // 3F/05 ok
    void (*onViewChanged)() = nullptr;        // 3F/13
    void (*onViewClosed)() = nullptr;         // 3F/12 o cierre del dueño
    // Resultado de un pedido (subcódigo 0x01/0x02/0x06 y su código), para el
    // mensaje que corresponda.
    void (*onResult)(int sub, int result) = nullptr;
    void (*onSold)(int cell, const char* buyer) = nullptr;   // 3F/08
};
void SetCallbacks(const Callbacks& callbacks);

} // namespace PersonalShop

#endif
