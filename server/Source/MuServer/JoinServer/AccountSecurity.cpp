#include "stdafx.h"
#include "AccountSecurity.h"
#include "JoinServerProtocol.h"
#include "Log.h"
#include "QueryManager.h"
#include "SocketManager.h"
#include "Util.h"
#include "../Common/PasswordHash.h"
#include "../Common/SecureRandom.h"
#include <cstring>
#include <string>
#include <ctime>
#include <map>
#include <string>

// Contraseña secundaria y altas de cuenta desde el cliente.  Sólo MySQL, que
// es la base de todos los builds del server.
//
// MEMB_SECURITY guarda, por cuenta, el modo y el secreto: el hash bcrypt de la
// secundaria (modo contraseña) o el secreto TOTP en base32 (modo app).  El
// panel web lee y escribe la misma tabla.

#ifdef MYSQL

namespace
{
	int RegisterEnabled = 1;
	int MaxAccountsPerIp = 3;    // altas por IP cada RegisterWindowHours
	int RegisterWindowHours = 24;
	int MaxTries = 5;            // secundarias erradas antes del bloqueo
	int LockSeconds = 300;
	int HashCost = PasswordHash::DefaultCost;

	struct TryInfo
	{
		int count = 0;
		time_t lockedUntil = 0;
	};

	// Intentos fallidos por cuenta.  En memoria: un reinicio los borra, y con
	// eso alcanza para frenar la fuerza bruta.
	std::map<std::string, TryInfo> Tries;

	std::string Key(const char* account)
	{
		std::string key(account);

		for (char& c : key)
		{
			c = (char)tolower((unsigned char)c);
		}

		return key;
	}

	bool IsLocked(const char* account)
	{
		const auto it = Tries.find(Key(account));

		return it != Tries.end() && it->second.lockedUntil > time(NULL);
	}

	void NoteFailure(const char* account)
	{
		TryInfo& info = Tries[Key(account)];

		if (++info.count >= MaxTries)
		{
			info.count = 0;
			info.lockedUntil = time(NULL) + LockSeconds;

			LogAdd(LOG_RED, "[AccountSecurity] '%s' locked for %d seconds after %d wrong codes", account, LockSeconds, MaxTries);
		}
	}

	void NoteSuccess(const char* account)
	{
		Tries.erase(Key(account));
	}

	bool IsAlnum(const char* text, int minLength, int maxLength)
	{
		const int length = (int)strlen(text);

		if (length < minLength || length > maxLength)
		{
			return false;
		}

		for (int i = 0; i < length; i++)
		{
			if (isalnum((unsigned char)text[i]) == 0)
			{
				return false;
			}
		}

		return true;
	}

	// Imprimible y sin comillas ni barras: va dentro de consultas y de hashes.
	bool IsPlainText(const char* text, int minLength, int maxLength)
	{
		const int length = (int)strlen(text);

		if (length < minLength || length > maxLength)
		{
			return false;
		}

		for (int i = 0; i < length; i++)
		{
			const unsigned char c = (unsigned char)text[i];

			if (c < 0x21 || c > 0x7E || c == '\'' || c == '"' || c == '\\' || c == '`')
			{
				return false;
			}
		}

		return true;
	}

	bool IsIpText(const char* text)
	{
		const int length = (int)strlen(text);

		if (length < 2 || length > 15)
		{
			return false;
		}

		for (int i = 0; i < length; i++)
		{
			if (isxdigit((unsigned char)text[i]) == 0 && text[i] != '.' && text[i] != ':')
			{
				return false;
			}
		}

		return true;
	}

	bool AccountExists(const char* account)
	{
		const bool found = gQueryManager.ExecResultQuery("SELECT memb___id FROM MEMB_INFO WHERE memb___id='%s'", account) != false && gQueryManager.Fetch() != false;

		gQueryManager.Close();

		return found;
	}

	bool IpCanRegister(const char* ip)
	{
		if (MaxAccountsPerIp <= 0)
		{
			return true;
		}

		int count = 0;

		if (gQueryManager.ExecResultQuery("SELECT COUNT(*) AS total FROM MEMB_SECURITY WHERE reg_ip='%s' AND created_at > (NOW() - INTERVAL %d HOUR)", ip, RegisterWindowHours) != false && gQueryManager.Fetch() != false)
		{
			count = gQueryManager.GetAsInteger("total");
		}

		gQueryManager.Close();

		return count < MaxAccountsPerIp;
	}

	struct SecurityRow
	{
		int mode = AccountSecurity::ModeNone;
		char secret[64] = {};
		__int64 step = 0;
	};

	SecurityRow LoadRow(const char* account)
	{
		SecurityRow row;

		// Un pedido de quitar la protección que ya venció se cumple acá, por si
		// la web (que es la que los anota) no está corriendo.
		gQueryManager.ExecUpdateQuery("UPDATE MEMB_SECURITY s JOIN MEMB_SECURITY_REMOVAL r ON r.memb___id=s.memb___id SET s.mode=0, s.secret='', s.totp_step=0 WHERE s.memb___id='%s' AND r.due_at<=NOW()", account);

		gQueryManager.Close();

		if (gQueryManager.ExecResultQuery("SELECT mode, secret, totp_step FROM MEMB_SECURITY WHERE memb___id='%s'", account) != false && gQueryManager.Fetch() != false)
		{
			row.mode = gQueryManager.GetAsInteger("mode");

			gQueryManager.GetAsString("secret", row.secret, sizeof(row.secret));

			row.step = gQueryManager.GetAsInteger64("totp_step");
		}

		gQueryManager.Close();

		return row;
	}

	// La secundaria escrita coincide con la guardada.  En modo app además se
	// anota el paso usado, para que el mismo código no sirva dos veces.
	bool CheckSecondaryValue(const char* account, const SecurityRow& row, const char* secondary)
	{
		if (row.mode == AccountSecurity::ModePassword)
		{
			return IsPlainText(secondary, AccountSecurity::MinSecondary, AccountSecurity::MaxSecondary) && PasswordHash::Check(secondary, row.secret);
		}

		if (row.mode == AccountSecurity::ModeApp)
		{
			std::uint8_t secret[Totp::SecretBytes];

			if (Totp::DecodeSecret(row.secret, secret) == false)
			{
				return false;
			}

			const std::uint64_t step = Totp::Verify(secret, secondary, (std::uint64_t)time(NULL), (std::uint64_t)row.step);

			if (step == 0)
			{
				return false;
			}

			// El armador de consultas no tiene conversión de 64 bits: va como texto.
			const std::string stepText = std::to_string((unsigned long long)step);

			gQueryManager.ExecUpdateQuery("UPDATE MEMB_SECURITY SET totp_step='%s' WHERE memb___id='%s'", stepText.c_str(), account);

			gQueryManager.Close();

			return true;
		}

		return false;
	}

	// Quien usa bien la protección no la perdió: el pedido de quitarla (lo
	// anota la web, con una espera) se cancela.
	bool CheckSecondary(const char* account, const SecurityRow& row, const char* secondary)
	{
		if (CheckSecondaryValue(account, row, secondary) == false)
		{
			return false;
		}

		gQueryManager.ExecUpdateQuery("DELETE FROM MEMB_SECURITY_REMOVAL WHERE memb___id='%s'", account);

		gQueryManager.Close();

		return true;
	}

	BYTE Register(const SDHP_ACCOUNT_SECURITY_RECV* lpMsg, bool onlyCheck)
	{
		if (RegisterEnabled == 0)
		{
			return AccountSecurity::ResultDisabled;
		}

		if (IsAlnum(lpMsg->account, AccountSecurity::MinAccount, AccountSecurity::MaxAccount) == false || IsIpText(lpMsg->IpAddress) == false)
		{
			return AccountSecurity::ResultBadSyntax;
		}

		if (IsPlainText(lpMsg->password, AccountSecurity::MinPassword, AccountSecurity::MaxPassword) == false)
		{
			return AccountSecurity::ResultBadSyntax;
		}

		if (AccountExists(lpMsg->account) != false)
		{
			return AccountSecurity::ResultAccountExists;
		}

		if (IpCanRegister(lpMsg->IpAddress) == false)
		{
			return AccountSecurity::ResultIpLimit;
		}

		char secret[64] = {};

		if (lpMsg->mode == AccountSecurity::ModePassword)
		{
			if (IsPlainText(lpMsg->secondary, AccountSecurity::MinSecondary, AccountSecurity::MaxSecondary) == false)
			{
				return AccountSecurity::ResultBadSyntax;
			}

			if (onlyCheck == false && PasswordHash::Make(lpMsg->secondary, HashCost, secret, sizeof(secret)) == false)
			{
				return AccountSecurity::ResultError;
			}
		}
		else if (lpMsg->mode == AccountSecurity::ModeApp)
		{
			if (onlyCheck == false)
			{
				std::uint8_t raw[Totp::SecretBytes];

				if (Totp::DecodeSecret(lpMsg->appSecret, raw) == false)
				{
					return AccountSecurity::ResultBadSyntax;
				}

				memcpy(secret, lpMsg->appSecret, Totp::SecretChars);
			}
		}
		else if (lpMsg->mode != AccountSecurity::ModeNone)
		{
			return AccountSecurity::ResultBadSyntax;
		}

		if (onlyCheck != false)
		{
			return AccountSecurity::ResultOk;
		}

		char stored[PasswordHash::HashLength + 1] = {};

		if (AccountPasswordEncode(lpMsg->password, stored, sizeof(stored)) == false)
		{
			return AccountSecurity::ResultError;
		}

		// El "número personal" del 0.97k: 18 dígitos al azar, igual que la web.
		char personal[19] = {};

		std::uint8_t random[18];

		if (SecureRandomBytes(random, sizeof(random)) == false)
		{
			return AccountSecurity::ResultError;
		}

		for (int i = 0; i < 18; i++)
		{
			personal[i] = (char)('0' + random[i] % 10);
		}

		if (gQueryManager.ExecUpdateQuery("INSERT INTO MEMB_INFO (memb___id, memb__pwd, memb_name, mail_addr, sno__numb, AccountLevel, AccountExpireDate, bloc_code, Bloc_Expire) VALUES ('%s', '%s', '%s', '', '%s', 0, NOW(), '0', '1900-01-01 00:00:00')", lpMsg->account, stored, lpMsg->account, personal) == false)
		{
			gQueryManager.Close();

			return AccountSecurity::ResultError;
		}

		gQueryManager.Close();

		gQueryManager.ExecUpdateQuery("INSERT IGNORE INTO MEMB_STAT (memb___id, ConnectStat) VALUES ('%s', 0)", lpMsg->account);

		gQueryManager.Close();

		gQueryManager.ExecUpdateQuery("INSERT IGNORE INTO AccountCharacter (Id) VALUES ('%s')", lpMsg->account);

		gQueryManager.Close();

		// La fila se crea siempre, aunque no haya secundaria: lleva la IP y la
		// fecha del alta, que es con lo que se cuenta el límite por IP.
		gQueryManager.ExecUpdateQuery("REPLACE INTO MEMB_SECURITY (memb___id, mode, secret, totp_step, reg_ip, created_at) VALUES ('%s', %d, '%s', 0, '%s', NOW())", lpMsg->account, (int)lpMsg->mode, secret, lpMsg->IpAddress);

		gQueryManager.Close();

		LogAdd(LOG_GREEN, "[AccountSecurity] Account '%s' created from the client (IpAddress: %s, mode: %d)", lpMsg->account, lpMsg->IpAddress, (int)lpMsg->mode);

		return AccountSecurity::ResultOk;
	}

	BYTE LostPassword(const SDHP_ACCOUNT_SECURITY_RECV* lpMsg)
	{
		if (IsAlnum(lpMsg->account, 1, AccountSecurity::MaxAccount) == false || IsPlainText(lpMsg->newPassword, AccountSecurity::MinPassword, AccountSecurity::MaxPassword) == false)
		{
			return AccountSecurity::ResultBadSyntax;
		}

		if (IsLocked(lpMsg->account) != false)
		{
			return AccountSecurity::ResultTooManyTries;
		}

		if (AccountExists(lpMsg->account) == false)
		{
			return AccountSecurity::ResultNoAccount;
		}

		const SecurityRow row = LoadRow(lpMsg->account);

		if (row.mode == AccountSecurity::ModeNone)
		{
			return AccountSecurity::ResultNoSecondary;
		}

		if (CheckSecondary(lpMsg->account, row, lpMsg->secondary) == false)
		{
			NoteFailure(lpMsg->account);

			return AccountSecurity::ResultWrongSecondary;
		}

		NoteSuccess(lpMsg->account);

		if (AccountPasswordStore(lpMsg->account, lpMsg->newPassword) == false)
		{
			return AccountSecurity::ResultError;
		}

		LogAdd(LOG_GREEN, "[AccountSecurity] Password of '%s' recovered with the secondary (IpAddress: %s)", lpMsg->account, lpMsg->IpAddress);

		return AccountSecurity::ResultOk;
	}

	BYTE ChangePassword(const SDHP_ACCOUNT_SECURITY_RECV* lpMsg)
	{
		if (IsAlnum(lpMsg->account, 1, AccountSecurity::MaxAccount) == false || IsPlainText(lpMsg->newPassword, AccountSecurity::MinPassword, AccountSecurity::MaxPassword) == false)
		{
			return AccountSecurity::ResultBadSyntax;
		}

		if (IsLocked(lpMsg->account) != false)
		{
			return AccountSecurity::ResultTooManyTries;
		}

		bool exists = false;

		if (AccountPasswordCheck(lpMsg->account, lpMsg->password, &exists) == false)
		{
			if (exists == false)
			{
				return AccountSecurity::ResultNoAccount;
			}

			NoteFailure(lpMsg->account);

			return AccountSecurity::ResultWrongPassword;
		}

		const SecurityRow row = LoadRow(lpMsg->account);

		if (row.mode != AccountSecurity::ModeNone && CheckSecondary(lpMsg->account, row, lpMsg->secondary) == false)
		{
			NoteFailure(lpMsg->account);

			return AccountSecurity::ResultWrongSecondary;
		}

		NoteSuccess(lpMsg->account);

		if (AccountPasswordStore(lpMsg->account, lpMsg->newPassword) == false)
		{
			return AccountSecurity::ResultError;
		}

		LogAdd(LOG_GREEN, "[AccountSecurity] Password of '%s' changed from the client (IpAddress: %s)", lpMsg->account, lpMsg->IpAddress);

		return AccountSecurity::ResultOk;
	}

	BYTE Verify(const SDHP_ACCOUNT_SECURITY_RECV* lpMsg)
	{
		if (IsAlnum(lpMsg->account, 1, AccountSecurity::MaxAccount) == false)
		{
			return AccountSecurity::ResultBadSyntax;
		}

		if (IsLocked(lpMsg->account) != false)
		{
			return AccountSecurity::ResultTooManyTries;
		}

		const SecurityRow row = LoadRow(lpMsg->account);

		if (row.mode == AccountSecurity::ModeNone)
		{
			return AccountSecurity::ResultOk;
		}

		if (CheckSecondary(lpMsg->account, row, lpMsg->secondary) == false)
		{
			NoteFailure(lpMsg->account);

			return AccountSecurity::ResultWrongSecondary;
		}

		NoteSuccess(lpMsg->account);

		return AccountSecurity::ResultOk;
	}
}

void AccountSecuritySetup(const char* path)
{
	RegisterEnabled = GetPrivateProfileInt("AccountSecurity", "ClientRegister", 1, path);

	MaxAccountsPerIp = GetPrivateProfileInt("AccountSecurity", "MaxAccountsPerIp", 3, path);

	RegisterWindowHours = GetPrivateProfileInt("AccountSecurity", "RegisterWindowHours", 24, path);

	MaxTries = GetPrivateProfileInt("AccountSecurity", "MaxTries", 5, path);

	LockSeconds = GetPrivateProfileInt("AccountSecurity", "LockSeconds", 300, path);

	HashCost = GetPrivateProfileInt("AccountInfo", "PasswordHashCost", PasswordHash::DefaultCost, path);

	if (HashCost < PasswordHash::MinCost || HashCost > PasswordHash::MaxCost)
	{
		HashCost = PasswordHash::DefaultCost;
	}

	if (RegisterWindowHours < 1)
	{
		RegisterWindowHours = 24;
	}

	if (MaxTries < 1)
	{
		MaxTries = 5;
	}

	gQueryManager.ExecUpdateQuery("CREATE TABLE IF NOT EXISTS MEMB_SECURITY ("
	                              "memb___id VARCHAR(10) NOT NULL,"
	                              "mode TINYINT NOT NULL DEFAULT 0,"
	                              "secret VARCHAR(64) NOT NULL DEFAULT '',"
	                              "totp_step BIGINT NOT NULL DEFAULT 0,"
	                              "reg_ip VARCHAR(45) NOT NULL DEFAULT '',"
	                              "created_at DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP,"
	                              "PRIMARY KEY (memb___id),"
	                              "KEY IX_MEMB_SECURITY_ip (reg_ip, created_at))");

	gQueryManager.Close();

	// Pedidos de quitar la protección, con su vencimiento (los anota la web).
	gQueryManager.ExecUpdateQuery("CREATE TABLE IF NOT EXISTS MEMB_SECURITY_REMOVAL ("
	                              "memb___id VARCHAR(10) NOT NULL,"
	                              "requested_at DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP,"
	                              "due_at DATETIME NOT NULL,"
	                              "PRIMARY KEY (memb___id))");

	gQueryManager.Close();
}

int AccountSecurityGetMode(const char* account)
{
	return LoadRow(account).mode;
}

int AccountSecurityRemovalHours(const char* account)
{
	int hours = 0;

	if (gQueryManager.ExecResultQuery("SELECT CEIL(GREATEST(TIMESTAMPDIFF(SECOND, NOW(), due_at), 1) / 3600) AS hours FROM MEMB_SECURITY_REMOVAL WHERE memb___id='%s'", account) != false && gQueryManager.Fetch() != false)
	{
		hours = gQueryManager.GetAsInteger("hours");
	}

	gQueryManager.Close();

	return (hours < 0) ? 0 : ((hours > 0xFFFF) ? 0xFFFF : hours);
}

void GJAccountSecurityRecv(SDHP_ACCOUNT_SECURITY_RECV* lpMsg, int index)
{
	// Los textos vienen de otro proceso: se cierran acá antes de usarlos.
	lpMsg->account[sizeof(lpMsg->account) - 1] = 0;
	lpMsg->password[sizeof(lpMsg->password) - 1] = 0;
	lpMsg->newPassword[sizeof(lpMsg->newPassword) - 1] = 0;
	lpMsg->secondary[sizeof(lpMsg->secondary) - 1] = 0;
	lpMsg->appSecret[sizeof(lpMsg->appSecret) - 1] = 0;
	lpMsg->IpAddress[sizeof(lpMsg->IpAddress) - 1] = 0;

	SDHP_ACCOUNT_SECURITY_SEND pMsg;

	pMsg.header.set(0x10, sizeof(pMsg));

	pMsg.index = lpMsg->index;

	pMsg.op = lpMsg->op;

	TextField::Copy(pMsg.account, lpMsg->account);

	switch (lpMsg->op)
	{
		case AccountSecurity::OpRegister:
			pMsg.result = Register(lpMsg, false);
			break;

		case AccountSecurity::OpCheckName:
			pMsg.result = Register(lpMsg, true);
			break;

		case AccountSecurity::OpLostPassword:
			pMsg.result = LostPassword(lpMsg);
			break;

		case AccountSecurity::OpChangePassword:
			pMsg.result = ChangePassword(lpMsg);
			break;

		case AccountSecurity::OpVerify:
			pMsg.result = Verify(lpMsg);
			break;

		default:
			pMsg.result = AccountSecurity::ResultError;
			break;
	}

	gSocketManager.DataSend(index, (BYTE*)&pMsg, pMsg.header.size);
}

#else

void AccountSecuritySetup(const char*) {}

int AccountSecurityGetMode(const char*) { return 0; }

int AccountSecurityRemovalHours(const char*) { return 0; }

void GJAccountSecurityRecv(SDHP_ACCOUNT_SECURITY_RECV* lpMsg, int index)
{
	SDHP_ACCOUNT_SECURITY_SEND pMsg;

	pMsg.header.set(0x10, sizeof(pMsg));
	pMsg.index = lpMsg->index;
	pMsg.op = lpMsg->op;
	pMsg.result = AccountSecurity::ResultDisabled;
	TextField::Copy(pMsg.account, lpMsg->account);

	gSocketManager.DataSend(index, (BYTE*)&pMsg, pMsg.header.size);
}

#endif
