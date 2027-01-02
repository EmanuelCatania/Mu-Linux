#include "stdafx.h"
#include "AccountSecurity.h"
#include "GameMain.h"
#include "Log.h"
#include "Message.h"
#include "Notice.h"
#include "Util.h"
#include "../Common/SecureRandom.h"
#include <ctime>

CAccountSecurity gAccountSecurity;

namespace
{
	// Pedidos de alta, cambio o recuperación que acepta una conexión antes de
	// cortarla: alcanza para equivocarse varias veces y no para probar claves.
	constexpr int MaxOpsPerConnection = 12;
	// Latidos que se aceptan por conexión (uno cada 10 segundos): un cuarto de
	// hora con la ventana abierta, y después corta como cualquier otra.
	constexpr int MaxKeepAlives = 90;
	constexpr int MaxAppTries = 5;
	constexpr DWORD PromptIntervalMs = 1500;
	constexpr DWORD VerifyIntervalMs = 1000;

	void Decrypt(char* out, const char* in)
	{
		PacketArgumentDecrypt(out, (char*)in, 10);

		out[10] = 0;
	}
}

void CAccountSecurity::Reset(int aIndex)
{
	if (OBJECT_USER_RANGE(aIndex) == 0)
	{
		return;
	}

	Get(aIndex) = State();
}

void CAccountSecurity::OnLogin(int aIndex, int mode, int removalHours)
{
	if (OBJECT_USER_RANGE(aIndex) == 0)
	{
		return;
	}

	State& state = Get(aIndex);

	state.mode = (BYTE)mode;
	state.unlocked = (mode == AccountSecurity::ModeNone);
	state.removalHours = (WORD)((mode == AccountSecurity::ModeNone) ? 0 : removalHours);
	state.pending = false;
	state.waiting = false;
}

void CAccountSecurity::OnEnterWorld(LPOBJ lpObj)
{
	if (lpObj->Type != OBJECT_USER || OBJECT_USER_RANGE(lpObj->Index) == 0)
	{
		return;
	}

	const State& state = Get(lpObj->Index);

	if (state.removalHours == 0)
	{
		return;
	}

	gNotice.GCNoticeSend(lpObj->Index, 1, gMessage.GetTextMessage(200, lpObj->Lang), (int)state.removalHours);

	gNotice.GCNoticeSend(lpObj->Index, 1, gMessage.GetTextMessage(201, lpObj->Lang));
}

void CAccountSecurity::CommandUnlock(LPOBJ lpObj)
{
	if (lpObj->Type != OBJECT_USER || OBJECT_USER_RANGE(lpObj->Index) == 0)
	{
		return;
	}

	State& state = Get(lpObj->Index);

	if (state.mode == AccountSecurity::ModeNone)
	{
		gNotice.GCNoticeSend(lpObj->Index, 1, gMessage.GetTextMessage(203, lpObj->Lang));

		return;
	}

	if (state.unlocked != false)
	{
		gNotice.GCNoticeSend(lpObj->Index, 1, gMessage.GetTextMessage(204, lpObj->Lang));

		return;
	}

	state.lastPrompt = GetTickCount();

	this->SendState(lpObj->Index, SECURITY_STATE_REQUIRED);
}

bool CAccountSecurity::IsLocked(int aIndex) const
{
	if (OBJECT_USER_RANGE(aIndex) == 0)
	{
		return false;
	}

	const State& state = m_State[aIndex - OBJECT_START_USER];

	return state.mode != AccountSecurity::ModeNone && state.unlocked == false;
}

bool CAccountSecurity::Allow(LPOBJ lpObj)
{
	if (lpObj->Type != OBJECT_USER || OBJECT_USER_RANGE(lpObj->Index) == 0)
	{
		return true;
	}

	State& state = Get(lpObj->Index);

	if (state.mode == AccountSecurity::ModeNone || state.unlocked != false)
	{
		return true;
	}

	// El cliente repite el pedido mientras el jugador insiste: un solo cartel.
	const DWORD now = GetTickCount();

	if (state.lastPrompt == 0 || now - state.lastPrompt >= PromptIntervalMs)
	{
		state.lastPrompt = now;

		this->SendState(lpObj->Index, SECURITY_STATE_REQUIRED);
	}

	return false;
}

void CAccountSecurity::Reply(int aIndex, BYTE op, BYTE result, const char* secret)
{
	PMSG_ACCOUNT_SECURITY_SEND pMsg;

	memset(&pMsg, 0, sizeof(pMsg));

	pMsg.header.set(0xF1, 0x10, sizeof(pMsg));

	pMsg.op = op;

	pMsg.result = result;

	if (secret != nullptr)
	{
		memcpy(pMsg.appSecret, secret, Totp::SecretChars);
	}

	DataSend(aIndex, (BYTE*)&pMsg, pMsg.header.size);
}

void CAccountSecurity::SendState(int aIndex, BYTE value)
{
	PMSG_SECURITY_STATE_SEND pMsg;

	pMsg.header.set(0xF3, 0xC0, sizeof(pMsg));

	pMsg.state = value;

	pMsg.mode = Get(aIndex).mode;

	DataSend(aIndex, (BYTE*)&pMsg, pMsg.header.size);
}

void CAccountSecurity::Forward(int aIndex, BYTE op, BYTE mode, const char* account, const char* password, const char* newPassword, const char* secondary, const char* secret)
{
	SDHP_ACCOUNT_SECURITY_RECV pMsg;

	memset(&pMsg, 0, sizeof(pMsg));

	pMsg.header.set(0x10, sizeof(pMsg));

	pMsg.index = (WORD)aIndex;

	pMsg.op = op;

	pMsg.mode = mode;

	TextField::CopyString(pMsg.account, account);

	TextField::CopyString(pMsg.password, password);

	TextField::CopyString(pMsg.newPassword, newPassword);

	TextField::CopyString(pMsg.secondary, secondary);

	if (secret != nullptr)
	{
		memcpy(pMsg.appSecret, secret, Totp::SecretChars);
	}

	TextField::CopyString(pMsg.IpAddress, gObj[aIndex].IpAddr);

	Get(aIndex).waiting = true;

	gJoinServerConnection.DataSend((BYTE*)&pMsg, pMsg.header.size);
}

void CAccountSecurity::CGAccountSecurityRecv(PMSG_ACCOUNT_SECURITY_RECV* lpMsg, int aIndex, int size)
{
	if (OBJECT_USER_RANGE(aIndex) == 0 || size < (int)sizeof(PMSG_ACCOUNT_SECURITY_RECV))
	{
		return;
	}

	LPOBJ lpObj = &gObj[aIndex];

	// Sólo antes de entrar con una cuenta.
	if (lpObj->Connected != OBJECT_CONNECTED)
	{
		return;
	}

	State& state = Get(aIndex);

	if (lpMsg->op == CLIENT_OP_KEEP_ALIVE)
	{
		if (state.keepAlives < MaxKeepAlives)
		{
			state.keepAlives++;

			lpObj->ConnectTickCount = GetTickCount();
		}

		return;
	}

	if (state.waiting != false)
	{
		return;
	}

	lpObj->ConnectTickCount = GetTickCount();

	if (++state.ops > MaxOpsPerConnection)
	{
		CloseClient(aIndex);

		return;
	}

	char account[11], password[ACCOUNT_PASSWORD_BUFFER], newPassword[ACCOUNT_PASSWORD_BUFFER], secondary[11];

	Decrypt(account, lpMsg->account);
	PasswordArgumentDecrypt(password, lpMsg->password);
	PasswordArgumentDecrypt(newPassword, lpMsg->newPassword);
	Decrypt(secondary, lpMsg->secondary);

	switch (lpMsg->op)
	{
		case AccountSecurity::OpRegister:
		{
			state.pending = false;

			if (lpMsg->mode == AccountSecurity::ModeApp)
			{
				// Primero se mira que la cuenta se pueda crear; el secreto se
				// arma cuando el JoinServer contesta.
				TextField::CopyString(state.account, account);
				TextField::CopyString(state.password, password);

				this->Forward(aIndex, AccountSecurity::OpCheckName, AccountSecurity::ModeApp, account, password, "", "", nullptr);
			}
			else
			{
				this->Forward(aIndex, AccountSecurity::OpRegister, lpMsg->mode, account, password, "", secondary, nullptr);
			}

			break;
		}

		case CLIENT_OP_CONFIRM_APP:
		{
			if (state.pending == false)
			{
				this->Reply(aIndex, AccountSecurity::OpRegister, AccountSecurity::ResultError);

				break;
			}

			std::uint8_t raw[Totp::SecretBytes];

			if (Totp::DecodeSecret(state.secret, raw) == false || Totp::Verify(raw, secondary, (std::uint64_t)time(NULL), 0) == 0)
			{
				if (++state.pendingTries >= MaxAppTries)
				{
					state.pending = false;

					this->Reply(aIndex, AccountSecurity::OpRegister, AccountSecurity::ResultTooManyTries);
				}
				else
				{
					this->Reply(aIndex, AccountSecurity::OpRegister, AccountSecurity::ResultWrongSecondary);
				}

				break;
			}

			state.pending = false;

			this->Forward(aIndex, AccountSecurity::OpRegister, AccountSecurity::ModeApp, state.account, state.password, "", "", state.secret);

			break;
		}

		case AccountSecurity::OpLostPassword:
		{
			this->Forward(aIndex, AccountSecurity::OpLostPassword, 0, account, "", newPassword, secondary, nullptr);

			break;
		}

		case AccountSecurity::OpChangePassword:
		{
			this->Forward(aIndex, AccountSecurity::OpChangePassword, 0, account, password, newPassword, secondary, nullptr);

			break;
		}

		default:
		{
			this->Reply(aIndex, lpMsg->op, AccountSecurity::ResultError);

			break;
		}
	}
}

void CAccountSecurity::CGSecurityVerifyRecv(PMSG_SECURITY_VERIFY_RECV* lpMsg, int aIndex, int size)
{
	if (OBJECT_USER_RANGE(aIndex) == 0 || size < (int)sizeof(PMSG_SECURITY_VERIFY_RECV))
	{
		return;
	}

	LPOBJ lpObj = &gObj[aIndex];

	if (lpObj->Connected != OBJECT_LOGGED && lpObj->Connected != OBJECT_ONLINE)
	{
		return;
	}

	State& state = Get(aIndex);

	if (state.mode == AccountSecurity::ModeNone || state.unlocked != false)
	{
		this->SendState(aIndex, SECURITY_STATE_UNLOCKED);

		return;
	}

	const DWORD now = GetTickCount();

	if (state.waiting != false || (state.lastVerify != 0 && now - state.lastVerify < VerifyIntervalMs))
	{
		return;
	}

	state.lastVerify = now;

	char secondary[11];

	Decrypt(secondary, lpMsg->secondary);

	this->Forward(aIndex, AccountSecurity::OpVerify, 0, lpObj->Account, "", "", secondary, nullptr);
}

void CAccountSecurity::JGAccountSecurityRecv(SDHP_ACCOUNT_SECURITY_SEND* lpMsg)
{
	const int aIndex = lpMsg->index;

	if (OBJECT_USER_RANGE(aIndex) == 0)
	{
		return;
	}

	LPOBJ lpObj = &gObj[aIndex];

	State& state = Get(aIndex);

	if (state.waiting == false)
	{
		return;
	}

	state.waiting = false;

	lpMsg->account[sizeof(lpMsg->account) - 1] = 0;

	if (lpMsg->op == AccountSecurity::OpVerify)
	{
		// La respuesta es de la cuenta que la pidió: el slot pudo cambiar de
		// dueño mientras el JoinServer contestaba.
		if ((lpObj->Connected != OBJECT_LOGGED && lpObj->Connected != OBJECT_ONLINE) || _stricmp(lpObj->Account, lpMsg->account) != 0)
		{
			return;
		}

		if (lpMsg->result == AccountSecurity::ResultOk)
		{
			state.unlocked = true;

			this->SendState(aIndex, SECURITY_STATE_UNLOCKED);

			// El JoinServer ya canceló el pedido al validar la secundaria.
			if (state.removalHours != 0)
			{
				state.removalHours = 0;

				gNotice.GCNoticeSend(aIndex, 1, gMessage.GetTextMessage(202, lpObj->Lang));
			}
		}
		else
		{
			this->SendState(aIndex, (lpMsg->result == AccountSecurity::ResultTooManyTries) ? SECURITY_STATE_TOO_MANY : SECURITY_STATE_WRONG);
		}

		return;
	}

	if (lpObj->Connected != OBJECT_CONNECTED)
	{
		return;
	}

	if (lpMsg->op == AccountSecurity::OpCheckName)
	{
		if (lpMsg->result != AccountSecurity::ResultOk || _stricmp(state.account, lpMsg->account) != 0)
		{
			this->Reply(aIndex, AccountSecurity::OpRegister, (lpMsg->result != AccountSecurity::ResultOk) ? lpMsg->result : (BYTE)AccountSecurity::ResultError);

			return;
		}

		std::uint8_t raw[Totp::SecretBytes];

		if (SecureRandomBytes(raw, sizeof(raw)) == false)
		{
			this->Reply(aIndex, AccountSecurity::OpRegister, AccountSecurity::ResultError);

			return;
		}

		Totp::EncodeSecret(raw, state.secret);

		state.pending = true;
		state.pendingTries = 0;

		this->Reply(aIndex, AccountSecurity::OpRegister, AccountSecurity::ResultNeedApp, state.secret);

		return;
	}

	this->Reply(aIndex, lpMsg->op, lpMsg->result);
}
