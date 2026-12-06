#pragma once
#include <windows.h>

// 0.98: amigos y correo (tecla F).  En Webzen llegaron con la 0.97.26 (el
// mensajero y las cartas); la ventana es propia, flotante y movible como la de
// skins.  La lista, los pedidos y las cartas los guarda el DataServer
// (server/Source/MuServer/DataServer/Friend.cpp) y llegan por los opcodes
// 0xC0..0xC8 (GameServer/Friend.h).
namespace FriendWindow {

void Toggle();
void Close();
bool IsOpen();

// El mouse está sobre la ventana (o moviéndola): no es un click al mundo.
bool Contains(int x, int y);

// Un campo de texto tiene el foco: las letras van ahí y no a los atajos.
bool HasTextFocus();
// Una tecla de texto (WM_CHAR, code point).  true si la tomó un campo.
bool OnChar(int character);

// Al entrar al mundo (F3/03): pide la lista, los pedidos y las cartas.
void RequestList();
// Al desconectar o cambiar de personaje.
void Reset();

void UpdateMouse();
void Render();

// Paquetes del server (net/Recv/Recv_Friend.cpp).  Los nombres llegan en
// campos de 40 bytes que pueden no terminar en NUL.
void OnListBegin();
void OnListEntry(const char* name, BYTE server);
void OnResult(BYTE result, const char* name, BYTE server);
void OnIncoming(const char* name);
void OnDelete(BYTE result, const char* name);
void OnState(const char* name, BYTE server);
void OnMailResult(BYTE result, DWORD window);
void OnMailEntry(DWORD id, const char* name, const char* date, const char* subject, BYTE state);
void OnMailText(DWORD id, const char* body, int size);
void OnMailDelete(BYTE result, DWORD id);

} // namespace FriendWindow
