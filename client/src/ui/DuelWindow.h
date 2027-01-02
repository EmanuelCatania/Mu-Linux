#pragma once
#include "ui/ChatSend.h"

// DESVIACION 0.97.55: duelos.
//
// /duel sobre un jugador lo reta.  Si acepta, los dos eligen el modo (apuesta,
// puntos o práctica); con apuesta se abre la ventana de comercio y cada uno
// deja lo suyo.  La pelea es en la arena de duelos, a 15 puntos.  Acá están
// los carteles, el contador de la preparación y el marcador.
namespace DuelWindow {

// "/duel" o "/duel nombre".  true si el texto era el comando.
bool TryChatCommand(const char* text, ChatLine& line);
// Reta al personaje de esa key (lo mismo que /duel).
void Request(unsigned key);

// Peleando en la arena: el rival se ataca sin Ctrl.
bool IsFighting();

// Un cartel del duelo tapa ese punto: no es un click al mundo.
bool Contains(int x, int y);
// El rectángulo del cuadro, si está abierto: tapa a los ítems 3D de los paneles.
bool Area(int& x, int& y, int& width, int& height);

// Al desconectar o cambiar de personaje.
void Reset();

void UpdateMouse();
void Render();

// F3:C1 del server.
void OnPacket(const unsigned char* msg, int size);

} // namespace DuelWindow
