#pragma once
// Ventana de la tienda personal (0.98, Webzen 0.98.06/0.98.10).  El estado y
// los paquetes 0x3F están en game/item/PersonalShop.cpp; acá van la ventana,
// el botón del inventario, los diálogos y los carteles sobre los jugadores.
//
// La interfaz sigue la del cliente KOR 0.98.10 (doc-port/tienda-personal-ui):
// la ventana va a la izquierda del inventario, con la grilla 8x4 en
// (WX+15, WY+110), el título de la tienda, los botones Abrir/Aplicar y Cerrar
// y el aviso.  En modo 2 muestra la tienda de otro jugador.
//
// La tienda de otro se pide como en el 0.98.10, desde la ventana de comandos
// (ui/CommandWindow.cpp, click derecho sobre el jugador con "Comprar").
// DESVIACION: además el cartel sobre el jugador se puede clickear, y está el
// comando /buy con el jugador seleccionado (en Webzen era /purchase).

#include "app/config/MuVersion.h"

#if MU_VERSION >= MU_VERSION_098

using BYTE = unsigned char;

namespace PersonalShopWindow {

// Botón del inventario y tecla S: abre o cierra la tienda propia.
void Toggle();
// Cierra la ventana.  Con la tienda de otro abierta, le avisa al server (0x07).
// La tienda propia sigue abierta en el server.
void Close();
// Al entrar al mundo o volver a char-select.
void Reset();

bool IsVisible();
// La ventana muestra la tienda de otro (modo 2).
bool IsViewing();
// La grilla que se dibuja: la propia o la que se está mirando.
BYTE* GridPool();
int OriginX();

// Un diálogo con campo de texto tiene el foco.
bool HasTextFocus();
// Hay un diálogo abierto encima de todo (precio, compra, confirmación).
bool HasModalDialog();
// Con un diálogo abierto, los modelos de ítems que caen debajo de él no se
// dibujan: el pase 3D va después del 2D y quedaban encima.  El ítem del propio
// diálogo y el que lleva el mouse sí se dibujan.
bool HidesItemAt(float x, float y, float w, float h);
bool OnChar(int character);
// El mouse está sobre un diálogo o un cartel (no es un click al mundo).
bool Contains(int x, int y);

// Clicks de los diálogos, los botones de la ventana y los carteles
// (UpdateWindowsMouse).
void UpdateMouse();
// Hover y clicks de la grilla (Inventory_HitTest, después del reset de colores).
void GridHitTest();

void Render();               // la ventana (Render_QuickButtons_)
void RenderDialog();         // el diálogo abierto, encima de todo
void Render3D();             // el ítem del diálogo (pase de ítems 3D)
void RenderInventoryButton();// el botón del pie del inventario
void RenderSigns();          // los carteles sobre los jugadores

// Click derecho sobre un ítem de la tienda propia: pide el precio.
void AskPrice(int cell);
// Click sobre un ítem de la tienda de otro: confirma la compra.
void AskBuy(int cell);
// El server confirmó un 0x24 que toca la grilla de la tienda.
void OnMoveConfirmed(const BYTE* sourcePool, int sourceCell, const BYTE* targetPool, int targetCell);
// Antes de mover un ítem de o hacia la tienda abierta: el server la cierra.
void BeforeMove(const BYTE* sourcePool, const BYTE* targetPool);

// Línea de precio del tooltip de un ítem de la grilla.  false si el ítem no es
// de ninguna de las dos grillas.  `red`: no tiene precio, o no alcanza el zen.
bool TooltipPrice(const void* item, char* text, int size, bool* red);

// /personalshop: abre la tienda propia (desde nivel 6).
void OpenOwnFromCommand();
// /shopview on|off (Webzen 0.98.12): muestra u oculta los carteles de las
// tiendas de los demás.  Ocultos tampoco se pueden clickear.
void SetSignsVisible(bool visible);
// /buy y el click en un cartel: pide la tienda de ese jugador (0x05).
void RequestView(int key, const char* name);

} // namespace PersonalShopWindow

#endif
