#pragma once
// Piezas de ventana hechas con las texturas del juego, para las ventanas que
// no existían en el cliente original: el marco de la caja de mensajes
// (Message_box1/2), el botón de piedra (text_button) y el campo hundido
// (Level_box).  Coordenadas lógicas de 640x480.

#include "ui/PanelAnchor.h"

namespace Ui::Skin {

// El marco de la caja de mensajes estirado a cualquier alto.
void Panel(int x, int y, int width, int height);

// La caja de mensajes entera (Message_box) estirada: carteles bajos.
void Box(int x, int y, int width, int height);

// Botón de piedra con su texto; resaltado con el mouse encima o `selected`.
void Button(const Rect& rect, const char* text, bool selected = false);

// Campo de texto hundido; `focus` lo resalta.
void Field(int x, int y, int width, int height, bool focus);

// Color de los títulos (el dorado de los carteles del juego).
constexpr unsigned TitleColor = 0xFF66CCFFu;

}
