#pragma once

#include "User.h"
#include "Protocol.h"
#include "../Common/AccountSecurityProtocol.h"

// Contraseña secundaria de la cuenta (Common/AccountSecurityProtocol.h).
//
// Antes del login el cliente puede crear una cuenta, recuperar la contraseña o
// cambiarla (C3:F1:10).  Dentro del juego, la primera acción protegida de la
// sesión se rechaza y el cliente recibe el pedido de la secundaria (F3:C0);
// con la secundaria correcta la sesión queda desbloqueada hasta desconectarse.

#pragma pack(push, 1)

// Los textos van con el mismo XOR que la cuenta y la contraseña del login.
struct PMSG_ACCOUNT_SECURITY_RECV
{
	PSBMSG_HEAD header; // C3:F1:10
	BYTE op;            // AccountSecurity::Op, o CLIENT_OP_CONFIRM_APP
	BYTE mode;          // AccountSecurity::Mode (sólo en el alta)
	char account[10];
	char password[ACCOUNT_PASSWORD_SIZE];
	char newPassword[ACCOUNT_PASSWORD_SIZE];
	char secondary[10];
};

struct PMSG_ACCOUNT_SECURITY_SEND
{
	PSBMSG_HEAD header; // C1:F1:10
	BYTE op;
	BYTE result;        // AccountSecurity::Result
	char appSecret[Totp::SecretChars + 1]; // sólo con ResultNeedApp
};

struct PMSG_SECURITY_VERIFY_RECV
{
	PSBMSG_HEAD header; // C3:F3:C0
	char secondary[10];
};

struct PMSG_SECURITY_STATE_SEND
{
	PSBMSG_HEAD header; // C1:F3:C0
	BYTE state;         // SECURITY_STATE
	BYTE mode;          // AccountSecurity::Mode
};

#pragma pack(pop)

// El cliente tiene el espejo de estos cuatro (client/src/net/Protocol).
static_assert(sizeof(PMSG_ACCOUNT_SECURITY_RECV) == 170, "F1:10");
static_assert(sizeof(PMSG_ACCOUNT_SECURITY_SEND) == 39, "F1:10");
static_assert(sizeof(PMSG_SECURITY_VERIFY_RECV) == 14, "F3:C0");
static_assert(sizeof(PMSG_SECURITY_STATE_SEND) == 6, "F3:C0");

// El alta en modo app va en dos pasos: el server manda el secreto y el cliente
// lo confirma con un código de la app.
constexpr BYTE CLIENT_OP_CONFIRM_APP = 6;

// Latido de la ventana de cuenta del cliente: el server corta a los 30 segundos
// una conexión que todavía no entró, y completar un alta (o escanear el QR)
// lleva más.  No tiene respuesta.
constexpr BYTE CLIENT_OP_KEEP_ALIVE = 0;

enum SECURITY_STATE : BYTE
{
	SECURITY_STATE_REQUIRED = 0, // la acción se rechazó: hay que escribir la secundaria
	SECURITY_STATE_UNLOCKED = 1,
	SECURITY_STATE_WRONG = 2,
	SECURITY_STATE_TOO_MANY = 3,
};

class CAccountSecurity
{
public:
	// Conexión nueva en el slot.
	void Reset(int aIndex);

	// Cuenta recién validada por el JoinServer.
	void OnLogin(int aIndex, int mode, int removalHours);

	// El personaje entró al mundo: si hay un pedido de quitar la protección
	// (lo anota la web, con una espera), se le avisa.
	void OnEnterWorld(LPOBJ lpObj);

	// Comando /2fa: pide la secundaria para desbloquear la sesión, que además
	// cancela ese pedido.
	void CommandUnlock(LPOBJ lpObj);

	// true si la acción protegida puede seguir.  Si no, le pide la secundaria
	// al cliente y quien llama descarta el pedido.
	bool Allow(LPOBJ lpObj);

	// La cuenta tiene secundaria y todavía no la escribió en esta sesión.
	bool IsLocked(int aIndex) const;

	void CGAccountSecurityRecv(PMSG_ACCOUNT_SECURITY_RECV* lpMsg, int aIndex, int size);

	void CGSecurityVerifyRecv(PMSG_SECURITY_VERIFY_RECV* lpMsg, int aIndex, int size);

	void JGAccountSecurityRecv(SDHP_ACCOUNT_SECURITY_SEND* lpMsg);

private:
	struct State
	{
		BYTE mode = 0;
		bool unlocked = false;
		WORD removalHours = 0;     // pedido de quitar la protección en curso
		bool waiting = false;      // hay un pedido en el JoinServer
		BYTE ops = 0;              // pedidos de esta conexión antes del login
		BYTE keepAlives = 0;       // latidos de la ventana de cuenta
		DWORD lastPrompt = 0;
		DWORD lastVerify = 0;
		// Alta en modo app a medio hacer.
		bool pending = false;
		BYTE pendingTries = 0;
		char account[11] = {};
		char password[ACCOUNT_PASSWORD_BUFFER] = {};
		char secret[Totp::SecretChars + 1] = {};
	};

	State& Get(int aIndex) { return m_State[aIndex - OBJECT_START_USER]; }

	void Reply(int aIndex, BYTE op, BYTE result, const char* secret = nullptr);

	void SendState(int aIndex, BYTE state);

	void Forward(int aIndex, BYTE op, BYTE mode, const char* account, const char* password, const char* newPassword, const char* secondary, const char* secret);

	State m_State[MAX_OBJECT_USER];
};

extern CAccountSecurity gAccountSecurity;
