#pragma once
#include "platform/PlatformHeaders.h"
#include "ui/Cover.h"

// 0.98: amigos y correo (tecla F y el botón de la barra).  Webzen los agregó
// con la 0.97.26 (el mensajero y las cartas); la ventana copia la de la 5.2
// (UIWindows.cpp / UIControls.cpp): "My Friend" con las pestañas de amigos y
// de cartas, las ventanas de escribir y de leer una carta con la foto animada
// del personaje, y las ventanitas de pregunta.  Las salas de chat no están (el
// server no tiene ChatServer): el botón Chat abre un susurro.
//
// La lista, los pedidos y las cartas los guarda el DataServer
// (server/Source/MuServer/DataServer/Friend.cpp) y llegan por los opcodes
// 0xC0..0xC8 (GameServer/Friend.h).
namespace FriendWindow {

void Toggle();
void Close();
bool IsOpen();
// Suma los rectángulos de sus ventanas abiertas (ui/Cover.h).
void Covers(std::vector<Ui::Cover::Area>& out);

// El mouse está sobre alguna de las ventanas (o arrastrando): no es un click
// al mundo.
bool Contains(int x, int y);

// Un campo de texto tiene el foco: las letras van ahí y no a los atajos.
bool HasTextFocus();
// Una tecla de texto (WM_CHAR, code point).  true si la tomó un campo.
bool OnChar(int character);
// La rueda del mouse sobre una lista o la foto.  true si la tomó.
bool Wheel(int notches);

// La ventana de comandos (ui/CommandWindow.cpp): pedido de amistad y susurro.
void RequestFriend(const char* name);
void Whisper(const char* name);

// Al entrar al mundo (F3/03): pide la lista, los pedidos y las cartas.
void RequestList();
// Al desconectar o cambiar de personaje.
void Reset();

void UpdateMouse();
// Las ventanas (2D) y las fotos (3D, en el pase de ítems de HUD_Pass1).
void Render();
void Render3D();

// La barra de abajo de la 0.98 (Menu03_new_friend): la dibuja en lugar de la
// textura 232, con el botón apretado y el aviso de carta nueva.  false si la
// textura no está (se dibuja la de siempre).
bool RenderBar();
void RenderBarOverlay();
// El botón de la barra (582..634 x 435..453).  true si el click era suyo.
bool BarButtonClick(int mouseX, int mouseY);

// Paquetes del server (net/Recv/Recv_Friend.cpp).  Los nombres llegan en
// campos de 40 bytes que pueden no terminar en NUL.
void OnListBegin();
void OnListEntry(const char* name, BYTE server);
void OnResult(BYTE result, const char* name, BYTE server);
void OnIncoming(const char* name);
void OnDelete(BYTE result, const char* name);
void OnState(const char* name, BYTE server);
void OnMailResult(BYTE result, DWORD window);
// El regalo de una carta del admin (FRIEND_MAIL_GIFT); section 0xFF = sin ítem.
struct Gift {
    DWORD money = 0;
    BYTE section = 0xFF;
    WORD index = 0;
    BYTE level = 0;
    bool claimed = false;
};

// `gift`: la carta trae un regalo sin recibir.
void OnMailEntry(DWORD id, const char* name, const char* date, const char* subject, BYTE state, bool gift);
// `photo`: [CharSet:11][dir][action] (FRIEND_MAIL_PHOTO); los ceros son "sin foto".
void OnMailText(DWORD id, const BYTE* photo, const Gift& gift, const char* body, int size);
// `result`: FRIEND_GIFT_RESULT del server (GameServer/Friend.h).
void OnGiftResult(BYTE result, DWORD id, const Gift& gift);
void OnMailDelete(BYTE result, DWORD id);

} // namespace FriendWindow
