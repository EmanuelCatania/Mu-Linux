#pragma once
#include "ui/Cover.h"

// DESVIACION 0.97.51: la ventana de skins (tecla K).
// Flotante y movible por su barra de título, como la de amigos/correo de la
// 0.99: el personaje con la skin elegida, la lista de lo que la cuenta tiene
// desbloqueado (game/item/Skins.h) y un campo para canjear códigos.  Cada
// cambio se manda al server, que lo guarda y se lo muestra a los demás.
namespace SkinWindow {

void Toggle();
void Close();
bool IsOpen();
// Suma su rectángulo si está abierta (ui/Cover.h).
void Covers(std::vector<Ui::Cover::Area>& out);

// El mouse está sobre la ventana (o arrastrándola): no es un click al mundo.
bool Contains(int x, int y);

// El campo del código tiene el foco: las letras van ahí y no a los atajos.
bool HasTextFocus();
// Una tecla de texto (WM_CHAR).  true si la tomó el campo del código.
bool OnChar(int character);

// Al desconectar o cambiar de personaje.
void Reset();

void UpdateMouse();
// El panel (2D) y el personaje (3D, en el pase de ítems de HUD_Pass1).
void Render();
void Render3D();

} // namespace SkinWindow
