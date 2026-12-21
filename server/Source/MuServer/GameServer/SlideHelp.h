#pragma once

// Ayuda deslizante (0.98, Webzen 0.98.10): textos que cruzan la franja de
// arriba de la pantalla.  Webzen los traía en el slide.bmd del cliente, en
// tres grupos por nivel; acá salen de Data/Util/Slide.toml y el server elige
// el de cada jugador (nivel, tipo de cuenta e idioma) y lo manda como aviso
// (C1:0D) de tipo 10 (ayuda) u 11 (aviso del server, en negrita).
//
// Data/Util/Slide.toml:
//
//   interval = 60            segundos entre un texto y el siguiente de cada jugador; 0 = apagado
//
//   [[message]]
//   level   = [1, 15]        nivel del personaje (sin la clave, cualquiera)
//   account = [1, 3]         tipo de cuenta, AccountLevel: 0 gratis ... 3 (sin la clave, cualquiera)
//   weight  = 5              cuántas veces más seguido sale que uno común (1 a 100; sin la clave, 1)
//   notice  = true           aviso del server: en negrita y no se apaga desde las opciones
//   text    = { Eng = "...", Spn = "...", Por = "..." }    falta un idioma: sale el de Eng
//
// Se recarga con el resto de Util.

#include <string>
#include <vector>

#include "User.h"

#define SLIDE_NOTICE_HELP   10
#define SLIDE_NOTICE_SERVER 11

struct SLIDE_MESSAGE
{
	int MinLevel = 0;
	int MaxLevel = 0x7FFF;
	int MinAccount = 0;
	int MaxAccount = 0x7FFF;
	bool Notice = false;
	int Weight = 1;
	std::string Text[MAX_LANGUAGE];
};

class CSlideHelp
{
public:

	void Load(const char* path);

	// Al entrar al juego: el primer texto sale a los pocos segundos.
	void OnEnter(LPOBJ lpObj);

	// Una vez por segundo por jugador.
	void SecondProc(LPOBJ lpObj);

private:

	int m_Interval = 0;

	std::vector<SLIDE_MESSAGE> m_Messages;
};

extern CSlideHelp gSlideHelp;
