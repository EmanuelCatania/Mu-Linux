#pragma once
// Ventana de comandos (0.98, Webzen 0.98.10, "커맨드 창"): ocho botones a la
// derecha de la pantalla.  Se elige un comando y se hace click derecho sobre un
// jugador que esté a menos de 3 casillas: Comerciar, Comprar (su tienda
// personal), Party, Susurrar, Guild, Agregar amigo, Seguir y Duelo.  La tecla D
// la abre y la cierra, como el tooltip "Cerrar (D)" del 0.98.10.
//
// Las acciones siguen la 5.2 (NewUICommandWindow.cpp).  Duelo queda deshabilitado
// hasta que el server tenga duelos.

#include "app/config/MuVersion.h"

#if MU_VERSION >= MU_VERSION_098

namespace CommandWindow {

void Toggle();
void Close();
bool IsOpen();
// Al entrar al mundo o volver a char-select.
void Reset();

// El mouse está sobre la ventana (no es un click al mundo).
bool Contains(int x, int y);

// Botones, click derecho sobre el jugador y el seguimiento (UpdateWindowsMouse).
void UpdateMouse();
void Render();
// El nombre del jugador junto al cursor, con un comando elegido.
void RenderCursor();

} // namespace CommandWindow

#endif
