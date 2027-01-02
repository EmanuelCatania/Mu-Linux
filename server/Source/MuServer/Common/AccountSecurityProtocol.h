#pragma once

// Contraseña secundaria de la cuenta y altas desde el cliente: mensajes entre
// el GameServer y el JoinServer (cabecera 0x10), y los códigos de resultado
// que también ve el cliente.
//
// La secundaria protege las acciones que mueven cosas de valor (borrar un
// personaje, el baúl, comerciar, vender, tirar ítems, el guild) y permite
// cambiar o recuperar la contraseña principal.  Tres modos: sin secundaria,
// una contraseña propia o una app autenticadora (TOTP, Common/Totp.h).

#include "PasswordRules.h"
#include "ProtocolDefines.h"
#include "Totp.h"

namespace AccountSecurity
{
	enum Mode : unsigned char
	{
		ModeNone = 0,
		ModePassword = 1,
		ModeApp = 2,
	};

	enum Op : unsigned char
	{
		OpRegister = 1,     // alta de cuenta
		OpCheckName = 2,    // ¿la cuenta está libre y esta IP puede crear otra?
		OpLostPassword = 3, // cuenta + secundaria + contraseña nueva
		OpChangePassword = 4, // cuenta + contraseña actual + nueva (+ secundaria si tiene)
		OpVerify = 5,       // dentro del juego: desbloquea las acciones protegidas
	};

	enum Result : unsigned char
	{
		ResultError = 0,
		ResultOk = 1,
		ResultAccountExists = 2,
		ResultBadSyntax = 3,
		ResultIpLimit = 4,
		ResultWrongSecondary = 5,
		ResultWrongPassword = 6,
		ResultNoSecondary = 7,   // la cuenta no tiene secundaria: no se puede recuperar
		ResultNoAccount = 8,
		ResultTooManyTries = 9,
		ResultDisabled = 10,     // el server no acepta altas desde el cliente
		ResultNeedApp = 11,      // alta en modo app: falta confirmar con el código
	};

	constexpr int MinSecondary = 4;
	constexpr int MaxSecondary = 10;
	constexpr int MinAccount = 4;
	constexpr int MaxAccount = 10;
}

#pragma pack(push, 1)

struct SDHP_ACCOUNT_SECURITY_RECV
{
	PBMSG_HEAD header; // C1:10 GameServer -> JoinServer
	WORD index;
	BYTE op;
	BYTE mode;
	char account[11];
	char password[ACCOUNT_PASSWORD_BUFFER];
	char newPassword[ACCOUNT_PASSWORD_BUFFER];
	char secondary[11];
	char appSecret[Totp::SecretChars + 1];
	char IpAddress[16];
};

struct SDHP_ACCOUNT_SECURITY_SEND
{
	PBMSG_HEAD header; // C1:10 JoinServer -> GameServer
	WORD index;
	BYTE op;
	BYTE result;
	char account[11];
};

// El tamaño viaja en un byte.
static_assert(sizeof(SDHP_ACCOUNT_SECURITY_RECV) <= 255, "C1:10");

#pragma pack(pop)
