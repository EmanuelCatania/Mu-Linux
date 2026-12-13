#pragma once

// Duelo entre dos jugadores: mensajes del cliente (F3:C1), del GameServer al
// DataServer (06:02, ranking) y las constantes que comparten.

#include "ProtocolDefines.h"
#include "TextLimits.h"

namespace Duel
{
	enum Mode : unsigned char
	{
		ModeBet = 0,      // cada uno apuesta ítems o zen; el ganador se lleva todo
		ModePoints = 1,   // el ganador suma puntos en el ranking de duelos
		ModePractice = 2, // no se gana ni se pierde nada
	};

	// Cliente -> server.
	enum ClientOp : unsigned char
	{
		OpRequest = 1, // index = a quién se reta
		OpAnswer = 2,  // value = 1 acepta, 0 rechaza
		OpChoose = 3,  // value = Mode
		OpLeave = 4,   // abandona: en la preparación cancela, en la pelea pierde
	};

	// Server -> cliente.
	enum Event : unsigned char
	{
		EventRequest = 1, // te retan (name = quién); time = segundos para contestar
		EventChoose = 2,  // elegí el modo (name = rival); time = segundos de preparación
		EventWait = 3,    // tu elección quedó anotada (value); falta el rival
		EventMode = 4,    // modo definitivo (value); con apuesta se abre el trade
		EventStart = 5,   // ya en la arena: cuenta regresiva (time), name = rival
		EventFight = 6,   // empieza la pelea
		EventScore = 7,   // score[0] = el tuyo, score[1] = el del rival
		EventEnd = 8,     // value = EndResult, time = EndReason
		EventError = 9,   // value = Error
	};

	enum EndResult : unsigned char
	{
		EndLost = 0,
		EndWon = 1,
		EndCancelled = 2,
	};

	enum EndReason : unsigned char
	{
		ReasonScore = 0,      // alguien llegó al puntaje
		ReasonIdle = 1,       // demasiado tiempo sin hacer nada
		ReasonDisconnect = 2, // se cortó la conexión de uno de los dos
		ReasonPrepTimeout = 3,
		ReasonLeft = 4,       // uno se fue (cerró el juego, cambió de mapa o abandonó)
		ReasonBetFailed = 5,
		ReasonDeclined = 6,
	};

	enum Error : unsigned char
	{
		ErrorLevel = 1,       // te falta nivel
		ErrorTargetLevel = 2, // al otro le falta nivel
		ErrorBusy = 3,        // vos estás ocupado
		ErrorTargetBusy = 4,
		ErrorPlace = 5,       // acá no se puede
		ErrorNoTarget = 6,
		ErrorNeedStake = 7,   // los dos tienen que apostar algo
		ErrorNoSpace = 8,     // a alguno no le entra la apuesta del otro
	};

	constexpr int MinLevel = 10;
	constexpr int WinScore = 15;
	constexpr int KillScore = 2;
	constexpr int DrawScore = 1;
	constexpr int RankingScore = 2;
	constexpr int RequestSeconds = 30;
	constexpr int PrepSeconds = 300;
	constexpr int CountdownSeconds = 5;
	constexpr int IdleSeconds = 120;
	constexpr int DoubleKillMs = 3000;
}

#pragma pack(push, 1)

struct PMSG_DUEL_RECV
{
	PSBMSG_HEAD header; // C1:F3:C1
	BYTE op;            // Duel::ClientOp
	BYTE value;
	BYTE index[2];
};

struct PMSG_DUEL_SEND
{
	PSBMSG_HEAD header; // C1:F3:C1
	BYTE event;         // Duel::Event
	BYTE value;
	BYTE mode;          // Duel::Mode
	BYTE score[2];
	WORD time;
	char name[CHARACTER_NAME_BUFFER];
};

struct SDHP_RANKING_DUEL_SAVE
{
	PSBMSG_HEAD header; // C1:06:02 GameServer -> DataServer
	char name[CHARACTER_NAME_BUFFER];
	BYTE won;
	DWORD score;
};

#pragma pack(pop)

// El cliente tiene el espejo de estos dos (client/src/net/Protocol).
static_assert(sizeof(PMSG_DUEL_RECV) == 8, "F3:C1");
static_assert(sizeof(PMSG_DUEL_SEND) == 52, "F3:C1");
