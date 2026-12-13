#pragma once

#include "User.h"
#include "Item.h"
#include "ItemManager.h"
#include "../Common/DuelProtocol.h"
#include <vector>

// Duelo entre dos jugadores (Common/DuelProtocol.h).
//
// Uno reta con /duel, el otro acepta, y los dos eligen el modo: apuesta,
// puntos o práctica.  Si no coinciden vale "puntos", salvo que alguno haya
// elegido práctica: ahí es práctica.  Con apuesta se abre la ventana de trade
// y cada uno deja lo suyo; nada cambia de manos hasta que termina la pelea.
//
// La pelea es en la arena (MAP_DUEL_ARENA).  Cada duelo tiene su sala: el
// viewport sólo junta a los que comparten sala, así que varios duelos usan el
// mismo mapa sin verse.  Gana el primero en llegar a Duel::WinScore.

#define MAP_DUEL_ARENA 17

class CDuel
{
public:
	void Init();

	// Una vez por segundo.
	void MainProc();

	void CGDuelRecv(PMSG_DUEL_RECV* lpMsg, int aIndex, int size);

	// Cualquier paquete del cliente: cuenta como señal de vida y, salvo el
	// latido, como actividad.
	void OnPacket(int aIndex, BYTE head);

	// true si la muerte fue dentro de un duelo (revive en la arena y no hay
	// penalización de PK).
	bool OnUserDie(LPOBJ lpTarget, LPOBJ lpKiller);

	// El objeto se va del server.
	void OnUserLeave(int aIndex);

	// El cliente pidió cerrar o volver a la lista de personajes.
	void OnCloseRequest(int aIndex);

	// Los dos confirmaron el trade de la apuesta.  true si el trade era de un
	// duelo (y no hay que intercambiar nada).
	bool OnBetConfirmed(int aIndex, int bIndex);

	// El trade de la apuesta se canceló.
	void OnBetCancelled(int aIndex);

	bool GetRespawn(LPOBJ lpObj, short* x, short* y);

	// Dos jugadores en la arena sólo se atacan durante la pelea.
	bool CanAttack(LPOBJ lpObj, LPOBJ lpTarget);

	// Está en un duelo, en cualquier etapa.
	bool IsDueling(int aIndex);

	// Tiene una apuesta en juego o está peleando: no puede comerciar, tirar,
	// vender ni irse con comandos.
	bool IsLocked(int aIndex);

private:
	enum State
	{
		StateRequest,   // esperando que el retado conteste
		StateChoose,    // los dos eligen el modo
		StateBet,       // ventana de trade abierta
		StateCountdown, // en la arena, cuenta regresiva
		StateFight,
		StateFinished,  // terminó: esperando para devolverlos a Lorencia
	};

	struct Player
	{
		int index = -1;
		char name[CHARACTER_NAME_BUFFER] = {};
		int choice = -1;
		int score = 0;
		DWORD lastAction = 0;
		DWORD lastPacket = 0;
		DWORD lastDeath = 0;
		int lastAward = 0;      // puntos que dio su última muerte al rival
		int lastX = 0;
		int lastY = 0;
		bool closing = false;
		std::vector<CItem> stake;
		DWORD stakeMoney = 0;
	};

	struct Room
	{
		int id = 0;
		State state = StateRequest;
		int mode = Duel::ModePoints;
		DWORD stateTick = 0;
		DWORD prepTick = 0;
		DWORD settleTick = 0;
		Player player[2];
	};

	Room* Find(int aIndex, int* slot = nullptr);

	void Remove(int id);

	void Send(int aIndex, BYTE event, BYTE value = 0, int time = 0, const Room* room = nullptr, int slot = 0);

	void SendScore(Room& room);

	void Request(int aIndex, int bIndex);

	void Answer(int aIndex, bool accept);

	void Choose(int aIndex, int mode);

	void ResolveMode(Room& room);

	bool OpenBet(Room& room);

	void EnterArena(Room& room);

	void Cancel(Room& room, BYTE reason);

	void Finish(Room& room, int winner, BYTE reason);

	void PayStake(Room& room, int winner);

	void SendHome(int aIndex);

	int PrepLeft(const Room& room) const;

	std::vector<Room> m_Rooms;

	int m_NextId = 1;
};

extern CDuel gDuel;
