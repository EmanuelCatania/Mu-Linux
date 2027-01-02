#include "stdafx.h"
#include "JoinServerProtocol.h"
#include "MD5.h"
#include "AccountManager.h"
#include "Log.h"
#include "QueryManager.h"
#include "ServerManager.h"
#include "SocketManager.h"
#include "SocketManagerUdp.h"
#include "Util.h"
#include <cctype>
#include <cstring>
#include <ctime>
#include "../Common/PasswordHash.h"
#include "AccountSecurity.h"

// Contraseñas con bcrypt (Fase 5). Lo que ya está guardado como hash se
// verifica con bcrypt; lo viejo (texto o MD5, según MD5Encryption) se verifica
// como siempre y, si entra, se reemplaza por el hash en ese mismo login.
static int PasswordHashEnabled = 1;
static int PasswordHashCost = PasswordHash::DefaultCost;
static bool PasswordColumnWide = false;

// La contraseña global entra a cualquier cuenta: vacía queda apagada. Antes
// venía con un valor por defecto conocido, y con la global vacía una
// contraseña vacía habría entrado a todas.
static bool IsGlobalPassword(const char* password)
{
	return GlobalPassword[0] != 0 && strcmp(password, GlobalPassword) == 0;
}

void PasswordHashSetup(const char* path)
{
	PasswordHashEnabled = GetPrivateProfileInt("AccountInfo", "PasswordHash", 1, path);

	PasswordHashCost = GetPrivateProfileInt("AccountInfo", "PasswordHashCost", PasswordHash::DefaultCost, path);

	if (PasswordHashCost < PasswordHash::MinCost || PasswordHashCost > PasswordHash::MaxCost)
	{
		PasswordHashCost = PasswordHash::DefaultCost;
	}

	int length = 0;

#ifndef MYSQL
	if (gQueryManager.ExecQuery("SELECT COL_LENGTH('MEMB_INFO', 'memb__pwd') AS len") != false && gQueryManager.Fetch() != SQL_NO_DATA)
#else
	if (gQueryManager.ExecResultQuery("SELECT CHARACTER_OCTET_LENGTH AS len FROM information_schema.COLUMNS WHERE TABLE_SCHEMA = DATABASE() AND TABLE_NAME = 'MEMB_INFO' AND COLUMN_NAME = 'memb__pwd'") != false && gQueryManager.Fetch() != false)
#endif
	{
		length = gQueryManager.GetAsInteger("len");
	}

	gQueryManager.Close();

	// Sin lugar para los 60 caracteres el hash quedaría cortado y la cuenta sin
	// poder entrar: en ese caso no se migra nada.
	PasswordColumnWide = length >= PasswordHash::HashLength;

	if (PasswordHashEnabled != 0 && PasswordColumnWide == false)
	{
		LogAdd(LOG_RED, "[PasswordHash] memb__pwd has %d bytes, 60 needed: run Migrate-password-hash.sql. Passwords are not migrated until then.", length);
	}
}

// Reemplaza la contraseña vieja por el hash bcrypt. Si falla, la cuenta sigue
// entrando con la contraseña vieja y se reintenta en el próximo login.
static void PasswordHashUpgrade(const char* account, const char* password)
{
	if (PasswordHashEnabled == 0 || PasswordColumnWide == false)
	{
		return;
	}

	char hash[PasswordHash::HashLength + 1];

	if (PasswordHash::Make(password, PasswordHashCost, hash, sizeof(hash)) == false)
	{
		LogAdd(LOG_RED, "[PasswordHash] Could not hash the password of '%s'", account);

		return;
	}

	// El hash sólo tiene [./$0-9A-Za-z]: no hace falta escaparlo.
#ifndef MYSQL
	gQueryManager.ExecQuery("UPDATE MEMB_INFO SET memb__pwd = CONVERT(VARBINARY(60), '%s') WHERE memb___id = '%s'", hash, account);
#else
	gQueryManager.ExecUpdateQuery("UPDATE MEMB_INFO SET memb__pwd = '%s' WHERE memb___id = '%s'", hash, account);
#endif

	gQueryManager.Close();
}

// Pase de un solo uso de la web (web/lib/play-ticket.js): el jugador que inició
// sesión en el sitio entra al juego desde /jugar sin escribir la contraseña.
// La página manda el pase en el campo de contraseña; acá se acepta una sola
// vez, mientras esté vigente, y se borra.  En la tabla está su SHA-256.
//
// Sólo MySQL: es la base de todos los builds del server.
// La tabla la crea el panel web.  Si no está (server sin panel, o el panel
// todavía no arrancó) no se consulta; se vuelve a mirar cada minuto.
static bool WebTicketTableExists()
{
	static bool exists = false;
	static time_t checked = 0;

	if (exists != false)
	{
		return true;
	}

	const time_t now = time(NULL);

	if (checked != 0 && now - checked < 60)
	{
		return false;
	}

	checked = now;

	if (gQueryManager.ExecResultQuery("SELECT 1 AS found FROM information_schema.TABLES WHERE TABLE_SCHEMA = DATABASE() AND TABLE_NAME = 'web_play_ticket'") != false && gQueryManager.Fetch() != false)
	{
		exists = true;
	}

	gQueryManager.Close();

	return exists;
}

// account ya pasó CheckTextSyntax.  El pase son 10 caracteres [0-9A-Za-z]:
// cualquier otra cosa no es un pase y no llega a la consulta.
static bool WebTicketConsume(const char* account, const char* password)
{
	if (strlen(password) != 10)
	{
		return false;
	}

	for (int n = 0; n < 10; n++)
	{
		if (isalnum((unsigned char)password[n]) == 0)
		{
			return false;
		}
	}

	if (WebTicketTableExists() == false)
	{
		return false;
	}

	bool found = false;

	if (gQueryManager.ExecResultQuery("SELECT account_id FROM web_play_ticket WHERE account_id = '%s' AND token_hash = SHA2('%s', 256) AND expires_at > NOW()", account, password) != false && gQueryManager.Fetch() != false)
	{
		found = true;
	}

	gQueryManager.Close();

	if (found == false)
	{
		return false;
	}

	gQueryManager.ExecUpdateQuery("DELETE FROM web_play_ticket WHERE account_id = '%s'", account);

	gQueryManager.Close();

	return true;
}

void JoinServerProtocolCore(int index, BYTE head, BYTE* lpMsg, int size)
{
	ConsoleProtocolLog(CON_PROTO_TCP_RECV, lpMsg, size);

	gServerManager[index].m_PacketTime = GetTickCount();

	switch (head)
	{
		case 0x00:
		{
			GJServerInfoRecv((SDHP_SERVER_INFO_RECV*)lpMsg, index);

			break;
		}

		case 0x01:
		{
			GJConnectAccountRecv((SDHP_CONNECT_ACCOUNT_RECV*)lpMsg, index, size);

			break;
		}

		case 0x02:
		{
			GJDisconnectAccountRecv((SDHP_DISCONNECT_ACCOUNT_RECV*)lpMsg, index);

			break;
		}

		case 0x03:
		{
			GJAccountLevelRecv((SDHP_ACCOUNT_LEVEL_RECV*)lpMsg, index);

			break;
		}

		case 0x04:
		{
			GJAccountLevelSaveRecv((SDHP_ACCOUNT_LEVEL_SAVE_RECV*)lpMsg, index);

			break;
		}

		case 0x06:
		{
			GJServerUserInfoRecv((SDHP_SERVER_USER_INFO_RECV*)lpMsg, index);

			break;
		}

		case 0x07:
		{
			GJAccountCountRecv((SDHP_COUNT_ONLINE_USER_RECV*)lpMsg, index);

			break;
		}

		case 0x10:
		{
			if (size >= (int)sizeof(SDHP_ACCOUNT_SECURITY_RECV))
			{
				GJAccountSecurityRecv((SDHP_ACCOUNT_SECURITY_RECV*)lpMsg, index);
			}

			break;
		}
	}
}

void JoinServerLiveProc()
{
	SDHP_JOIN_SERVER_LIVE_SEND pMsg;

	pMsg.header.set(0x02, sizeof(pMsg));

	pMsg.QueueSize = gSocketManager.GetQueueSize();

	gSocketManagerUdp.DataSend((BYTE*)&pMsg, pMsg.header.size);
}

void GJServerInfoRecv(SDHP_SERVER_INFO_RECV* lpMsg, int index)
{
	gServerManager[index].SetServerInfo(lpMsg->ServerName, lpMsg->ServerPort, lpMsg->ServerCode);
}

// Máquinas desde las que entró cada cuenta.  El HWID lo manda el cliente
// (F1:05) y hasta acá sólo vivía en la memoria del GameServer y en su log;
// guardado sirve para ver qué cuentas comparten equipo aunque cambien de IP.
//   AccountMachine        una fila por (cuenta, máquina): primer y último
//                         ingreso, última IP y cantidad de ingresos
//   MEMB_STAT.HardwareID  la máquina del último ingreso
void AccountMachineSetup()
{
#ifdef MYSQL
	gQueryManager.ExecUpdateQuery("CREATE TABLE IF NOT EXISTS AccountMachine ("
	                              "memb___id VARCHAR(10) NOT NULL,"
	                              "HardwareID VARCHAR(35) NOT NULL,"
	                              "FirstSeen DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP,"
	                              "LastSeen DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP,"
	                              "LastIP VARCHAR(15) NOT NULL DEFAULT '',"
	                              "Logins INT UNSIGNED NOT NULL DEFAULT 0,"
	                              "PRIMARY KEY (memb___id, HardwareID),"
	                              "KEY IX_AccountMachine_hwid (HardwareID))");

	gQueryManager.Close();

	bool column = false;

	if (gQueryManager.ExecResultQuery("SELECT 1 AS found FROM information_schema.COLUMNS WHERE TABLE_SCHEMA = DATABASE() AND TABLE_NAME = 'MEMB_STAT' AND COLUMN_NAME = 'HardwareID'") != false && gQueryManager.Fetch() != false)
	{
		column = true;
	}

	gQueryManager.Close();

	if (column == false)
	{
		gQueryManager.ExecUpdateQuery("ALTER TABLE MEMB_STAT ADD COLUMN HardwareID VARCHAR(35) NULL");

		gQueryManager.Close();
	}
#endif
}

// El HWID viene del cliente y va a una consulta: sólo hexadecimales y guiones
// ("XXXXXXXX-XXXXXXXX-XXXXXXXX-XXXXXXXX").  Cualquier otra cosa no se guarda.
static bool HardwareIdCopy(const SDHP_CONNECT_ACCOUNT_RECV* lpMsg, int size, char* out, size_t capacity)
{
	out[0] = 0;

	if (size < (int)sizeof(SDHP_CONNECT_ACCOUNT_RECV))
	{
		return false;
	}

	size_t length = 0;

	while (length < sizeof(lpMsg->HardwareId) && lpMsg->HardwareId[length] != 0)
	{
		const char c = lpMsg->HardwareId[length];

		if (!((c >= '0' && c <= '9') || (c >= 'A' && c <= 'F') || (c >= 'a' && c <= 'f') || c == '-'))
		{
			return false;
		}

		length++;
	}

	if (length == 0 || length >= sizeof(lpMsg->HardwareId) || length >= capacity)
	{
		return false;
	}

	memcpy(out, lpMsg->HardwareId, length);

	out[length] = 0;

	return true;
}

void GJConnectAccountRecv(SDHP_CONNECT_ACCOUNT_RECV* lpMsg, int index, int size)
{
	SDHP_CONNECT_ACCOUNT_SEND pMsg;

	pMsg.header.set(0x01, sizeof(pMsg));

	pMsg.index = lpMsg->index;

	TextField::Copy(pMsg.account, lpMsg->account);

	pMsg.result = 1;

	pMsg.SecurityMode = 0;

	pMsg.SecurityRemovalHours = 0;

	if (CheckTextSyntax(lpMsg->account, sizeof(lpMsg->account)) == false)
	{
		pMsg.result = 2;

		gSocketManager.DataSend(index, (BYTE*)&pMsg, pMsg.header.size);

		return;
	}

	ACCOUNT_INFO AccountInfo;

	if (gAccountManager.GetAccountInfo(&AccountInfo, lpMsg->account) != false)
	{
		pMsg.result = 3;

		gSocketManager.DataSend(index, (BYTE*)&pMsg, pMsg.header.size);

		JGAccountAlreadyConnectedSend(AccountInfo.GameServerCode, AccountInfo.UserIndex, AccountInfo.Account);

		return;
	}

	if (gAccountManager.GetAccountCount() >= MAX_ACCOUNT)
	{
		pMsg.result = 4;

		gSocketManager.DataSend(index, (BYTE*)&pMsg, pMsg.header.size);

		return;
	}

	if (MD5Encryption == 0)
	{
	#ifndef MYSQL
		if (gQueryManager.ExecQuery("SELECT memb__pwd FROM MEMB_INFO WHERE memb___id='%s' COLLATE Latin1_General_BIN", lpMsg->account) == false || gQueryManager.Fetch() == SQL_NO_DATA)
	#else
		if (gQueryManager.ExecResultQuery("SELECT memb__pwd FROM MEMB_INFO WHERE memb___id='%s'", lpMsg->account) == false || gQueryManager.Fetch() == false)
	#endif
		{
			gQueryManager.Close();

			pMsg.result = 2;

			gSocketManager.DataSend(index, (BYTE*)&pMsg, pMsg.header.size);

			return;
		}

		char stored[PasswordHash::HashLength + 4] = { 0 };

		gQueryManager.GetAsString("memb__pwd", stored, sizeof(stored));

		const bool hashed = PasswordHash::IsHash((const BYTE*)stored, sizeof(stored));

		const bool valid = (hashed != false) ? PasswordHash::Check(lpMsg->password, stored) : (strcmp(lpMsg->password, stored) == 0);

		// La contraseña no coincide: puede ser un pase de la web.
		bool ticket = false;

		if (valid == false && IsGlobalPassword(lpMsg->password) == false)
		{
			gQueryManager.Close();

			ticket = WebTicketConsume(lpMsg->account, lpMsg->password);
		}

		if (valid == false && ticket == false && IsGlobalPassword(lpMsg->password) == false)
		{
			gQueryManager.Close();

			pMsg.result = 0;

			gSocketManager.DataSend(index, (BYTE*)&pMsg, pMsg.header.size);

			return;
		}

		gQueryManager.Close();

		if (valid != false && hashed == false)
		{
			PasswordHashUpgrade(lpMsg->account, lpMsg->password);
		}

		if (valid == false && ticket == false)
		{
			LogAdd(LOG_RED, "IP [%s] has logged in '%s' account with global password!", lpMsg->IpAddress, lpMsg->account);
		}
	}
	else
	{
	#ifndef MYSQL
		if (gQueryManager.ExecQuery("SELECT memb__pwd FROM MEMB_INFO WHERE memb___id='%s' COLLATE Latin1_General_BIN", lpMsg->account) == false || gQueryManager.Fetch() == SQL_NO_DATA)
	#else
		if (gQueryManager.ExecResultQuery("SELECT memb__pwd FROM MEMB_INFO WHERE memb___id='%s'", lpMsg->account) == false || gQueryManager.Fetch() == false)
	#endif
		{
			gQueryManager.Close();

			pMsg.result = 2;

			gSocketManager.DataSend(index, (BYTE*)&pMsg, pMsg.header.size);

			return;
		}

		BYTE password[PasswordHash::HashLength + 4] = { 0 };

		gQueryManager.GetAsBinary("memb__pwd", password, sizeof(password));

		const bool hashed = PasswordHash::IsHash(password, sizeof(password));

		MD5 MD5Hash;

		bool valid;

		if (hashed != false)
		{
			valid = PasswordHash::Check(lpMsg->password, (const char*)password);
		}
		else
		{
			valid = (MD5Encryption == 1)
			    ? MD5Hash.MD5_CheckValue(lpMsg->password, (char*)password, MakeAccountKey(lpMsg->account))
			    : MD5Hash.MD5_CheckValue(lpMsg->password, (char*)password);
		}

		// La contraseña no coincide: puede ser un pase de la web.
		bool ticket = false;

		if (valid == false && IsGlobalPassword(lpMsg->password) == false)
		{
			gQueryManager.Close();

			ticket = WebTicketConsume(lpMsg->account, lpMsg->password);
		}

		if (valid == false && ticket == false && IsGlobalPassword(lpMsg->password) == false)
		{
			gQueryManager.Close();

			pMsg.result = 0;

			gSocketManager.DataSend(index, (BYTE*)&pMsg, pMsg.header.size);

			return;
		}

		gQueryManager.Close();

		if (valid != false && hashed == false)
		{
			PasswordHashUpgrade(lpMsg->account, lpMsg->password);
		}

		if (valid == false && ticket == false)
		{
			LogAdd(LOG_RED, "IP [%s] has logged in '%s' account with global password!", lpMsg->IpAddress, lpMsg->account);
		}
	}

#ifndef MYSQL

	gQueryManager.ExecQuery("EXEC WZ_DesblocAccount '%s'", lpMsg->account);

	gQueryManager.Close();

	gQueryManager.ExecQuery("EXEC WZ_DesblocCharacters '%s'", lpMsg->account);

	gQueryManager.Close();

#else

	gQueryManager.ExecUpdateQuery("CALL WZ_DesblocAccount('%s')", lpMsg->account);

	gQueryManager.Close();

	gQueryManager.ExecUpdateQuery("CALL WZ_DesblocCharacters('%s')", lpMsg->account);

	gQueryManager.Close();

#endif

#ifndef MYSQL
	if (gQueryManager.ExecQuery("SELECT sno__numb, bloc_code FROM MEMB_INFO WHERE memb___id='%s'", lpMsg->account) == false || gQueryManager.Fetch() == SQL_NO_DATA)
	#else
	if (gQueryManager.ExecResultQuery("SELECT sno__numb, bloc_code FROM MEMB_INFO WHERE memb___id='%s'", lpMsg->account) == false || gQueryManager.Fetch() == false)
#endif
	{
		gQueryManager.Close();

		pMsg.result = 2;

		gSocketManager.DataSend(index, (BYTE*)&pMsg, pMsg.header.size);

		return;
	}

	gQueryManager.GetAsString("sno__numb", pMsg.PersonalCode, sizeof(pMsg.PersonalCode));

	pMsg.BlockCode = (BYTE)gQueryManager.GetAsInteger("bloc_code");

	gQueryManager.Close();

#ifndef MYSQL
	if (gQueryManager.ExecQuery("EXEC WZ_GetAccountLevel '%s'", lpMsg->account) == false || gQueryManager.Fetch() == SQL_NO_DATA)
#else
	if (gQueryManager.ExecResultQuery("CALL WZ_GetAccountLevel('%s')", lpMsg->account) == false || gQueryManager.Fetch() == false)
#endif
	{
		gQueryManager.Close();

		pMsg.result = 2;

		gSocketManager.DataSend(index, (BYTE*)&pMsg, pMsg.header.size);

		return;
	}

	pMsg.AccountLevel = gQueryManager.GetAsInteger("AccountLevel");

	gQueryManager.GetAsString("AccountExpireDate", pMsg.AccountExpireDate, sizeof(pMsg.AccountExpireDate));

	gQueryManager.Close();

	pMsg.SecurityMode = (BYTE)AccountSecurityGetMode(lpMsg->account);

	pMsg.SecurityRemovalHours = (WORD)((pMsg.SecurityMode != 0) ? AccountSecurityRemovalHours(lpMsg->account) : 0);

#ifndef MYSQL
	gQueryManager.ExecQuery("EXEC WZ_CONNECT_MEMB '%s','%s','%s'", lpMsg->account, gServerManager[index].m_ServerName, lpMsg->IpAddress);
#else
	gQueryManager.ExecUpdateQuery("CALL WZ_CONNECT_MEMB('%s', '%s', '%s')", lpMsg->account, gServerManager[index].m_ServerName, lpMsg->IpAddress);
#endif

	gQueryManager.Close();

#ifdef MYSQL
	char hardwareId[36];

	if (HardwareIdCopy(lpMsg, size, hardwareId, sizeof(hardwareId)) != false)
	{
		gQueryManager.ExecUpdateQuery("INSERT INTO AccountMachine (memb___id, HardwareID, LastIP, Logins) VALUES ('%s', '%s', '%s', 1) "
		                              "ON DUPLICATE KEY UPDATE LastSeen = NOW(), LastIP = VALUES(LastIP), Logins = Logins + 1",
		                              lpMsg->account, hardwareId, lpMsg->IpAddress);

		gQueryManager.Close();

		gQueryManager.ExecUpdateQuery("UPDATE MEMB_STAT SET HardwareID = '%s' WHERE memb___id = '%s'", hardwareId, lpMsg->account);

		gQueryManager.Close();
	}
#endif

	gSocketManager.DataSend(index, (BYTE*)&pMsg, pMsg.header.size);

	strcpy_s(AccountInfo.Account, lpMsg->account);

	strcpy_s(AccountInfo.IpAddress, lpMsg->IpAddress);

	AccountInfo.UserIndex = lpMsg->index;

	AccountInfo.GameServerCode = gServerManager[index].m_ServerCode;

	gAccountManager.InsertAccountInfo(AccountInfo);

	gLog.Output(LOG_ACCOUNT, "[AccountInfo] Account connected (Account: %s, IpAddress: %s, GameServerCode: %d)", AccountInfo.Account, AccountInfo.IpAddress, AccountInfo.GameServerCode);
}

void GJDisconnectAccountRecv(SDHP_DISCONNECT_ACCOUNT_RECV* lpMsg, int index)
{
	SDHP_DISCONNECT_ACCOUNT_SEND pMsg;

	pMsg.header.set(0x02, sizeof(pMsg));

	pMsg.index = lpMsg->index;

	TextField::Copy(pMsg.account, lpMsg->account);

	pMsg.result = 1;

	ACCOUNT_INFO AccountInfo;

	if (gAccountManager.GetAccountInfo(&AccountInfo, lpMsg->account) == false)
	{
		pMsg.result = 0;

		gSocketManager.DataSend(index, (BYTE*)&pMsg, pMsg.header.size);

		return;
	}

	if (AccountInfo.UserIndex != lpMsg->index)
	{
		pMsg.result = 0;

		gSocketManager.DataSend(index, (BYTE*)&pMsg, pMsg.header.size);

		return;
	}

	if (AccountInfo.GameServerCode != gServerManager[index].m_ServerCode)
	{
		pMsg.result = 0;

		gSocketManager.DataSend(index, (BYTE*)&pMsg, pMsg.header.size);

		return;
	}

#ifndef MYSQL
	gQueryManager.ExecQuery("EXEC WZ_DISCONNECT_MEMB '%s'", lpMsg->account);
#else
	gQueryManager.ExecUpdateQuery("CALL WZ_DISCONNECT_MEMB('%s')", lpMsg->account);
#endif

	gQueryManager.Close();

	gSocketManager.DataSend(index, (BYTE*)&pMsg, pMsg.header.size);

	gAccountManager.RemoveAccountInfo(AccountInfo);

	gLog.Output(LOG_ACCOUNT, "[AccountInfo] Account disconnected (Account: %s, IpAddress: %s, GameServerCode: %d)", AccountInfo.Account, AccountInfo.IpAddress, AccountInfo.GameServerCode);
}

void GJAccountLevelRecv(SDHP_ACCOUNT_LEVEL_RECV* lpMsg, int index)
{
	ACCOUNT_INFO AccountInfo;

	if (gAccountManager.GetAccountInfo(&AccountInfo, lpMsg->account) == false)
	{
		return;
	}

	SDHP_ACCOUNT_LEVEL_SEND pMsg;

	pMsg.header.set(0x03, sizeof(pMsg));

	pMsg.index = lpMsg->index;

	TextField::Copy(pMsg.account, lpMsg->account);

#ifndef MYSQL
	if (gQueryManager.ExecQuery("EXEC WZ_GetAccountLevel '%s'", lpMsg->account) == false || gQueryManager.Fetch() == SQL_NO_DATA)
#else
	if (gQueryManager.ExecResultQuery("CALL WZ_GetAccountLevel('%s')", lpMsg->account) == false || gQueryManager.Fetch() == false)
#endif
	{
		gQueryManager.Close();

		pMsg.AccountLevel = 0;
	}
	else
	{
		pMsg.AccountLevel = gQueryManager.GetAsInteger("AccountLevel");

		gQueryManager.GetAsString("AccountExpireDate", pMsg.AccountExpireDate, sizeof(pMsg.AccountExpireDate));

		gQueryManager.Close();
	}

	gSocketManager.DataSend(index, (BYTE*)&pMsg, pMsg.header.size);
}

void GJAccountLevelSaveRecv(SDHP_ACCOUNT_LEVEL_SAVE_RECV* lpMsg, int index)
{
#ifndef MYSQL

	gQueryManager.ExecQuery("EXEC WZ_SetAccountLevel '%s','%d','%d'", lpMsg->account, lpMsg->AccountLevel, lpMsg->AccountExpireTime);

	gQueryManager.Fetch();

#else

	gQueryManager.ExecUpdateQuery("CALL WZ_SetAccountLevel('%s', '%d', '%d')", lpMsg->account, lpMsg->AccountLevel, lpMsg->AccountExpireTime);

#endif

	gQueryManager.Close();
}

void GJServerUserInfoRecv(SDHP_SERVER_USER_INFO_RECV* lpMsg, int index)
{
	gServerManager[index].m_CurUserCount = lpMsg->CurUserCount;

	gServerManager[index].m_MaxUserCount = lpMsg->MaxUserCount;
}

void JGAccountAlreadyConnectedSend(int GameServerCode, int UserIndex, char* account)
{
	CServerManager* lpServerManager = FindServerByCode(GameServerCode);

	if (lpServerManager == 0)
	{
		return;
	}

	SDHP_ACCOUNT_ALREADY_CONNECTED_SEND pMsg;

	pMsg.header.set(0x05, sizeof(pMsg));

	pMsg.index = UserIndex;

	TextField::CopyString(pMsg.account, account);

	gSocketManager.DataSend(lpServerManager->m_index, (BYTE*)&pMsg, pMsg.header.size);
}

void GJAccountCountRecv(SDHP_COUNT_ONLINE_USER_RECV* lpMsg, int index)
{
	SDHP_COUNT_ONLINE_USER_SEND pMsg;

	pMsg.header.set(0x07, sizeof(pMsg));

	pMsg.index = lpMsg->index;

	pMsg.count = (int)gAccountManager.GetAccountCount();

	gSocketManager.DataSend(index, (BYTE*)&pMsg, pMsg.header.size);
}
// --- Contraseña de la cuenta, para AccountSecurity.cpp ----------------------

// La contraseña escrita coincide con la guardada (hash bcrypt, MD5 o texto,
// según cómo esté la fila).  *exists dice si la cuenta existe.  No acepta la
// contraseña global ni los pases de la web: es para cambiar la contraseña.
bool AccountPasswordCheck(const char* account, const char* password, bool* exists)
{
	*exists = false;

#ifdef MYSQL
	if (gQueryManager.ExecResultQuery("SELECT memb__pwd FROM MEMB_INFO WHERE memb___id='%s'", account) == false || gQueryManager.Fetch() == false)
	{
		gQueryManager.Close();

		return false;
	}

	*exists = true;

	BYTE stored[PasswordHash::HashLength + 4] = { 0 };

	gQueryManager.GetAsBinary("memb__pwd", stored, sizeof(stored) - 1);

	gQueryManager.Close();

	if (PasswordHash::IsHash(stored, sizeof(stored)) != false)
	{
		return PasswordHash::Check(password, (const char*)stored);
	}

	if (MD5Encryption == 0)
	{
		return strcmp(password, (const char*)stored) == 0;
	}

	MD5 MD5Hash;

	return (MD5Encryption == 1)
	    ? MD5Hash.MD5_CheckValue((char*)password, (char*)stored, MakeAccountKey((char*)account))
	    : MD5Hash.MD5_CheckValue((char*)password, (char*)stored);
#else
	return false;
#endif
}

// Lo que se guarda en memb__pwd para una contraseña nueva: el hash bcrypt, o
// el texto si el server todavía no migró a hashes y usa contraseñas en claro.
// `out` necesita PasswordHash::HashLength + 1 bytes.
bool AccountPasswordEncode(const char* password, char* out, int outSize)
{
	if (PasswordHashEnabled != 0 && PasswordColumnWide != false)
	{
		return PasswordHash::Make(password, PasswordHashCost, out, outSize);
	}

	// En claro va directo a la consulta: sólo ASCII, sin comillas ni barras.
	if (MD5Encryption == 0 && (int)strlen(password) <= 10)
	{
		for (const char* p = password; *p != 0; p++)
		{
			if (*p < 0x21 || *p > 0x7E || *p == '\'' || *p == '"' || *p == '\\' || *p == '`' || *p == '%')
			{
				return false;
			}
		}

		strcpy_s(out, outSize, password);

		return true;
	}

	LogAdd(LOG_RED, "[AccountSecurity] Passwords cannot be written: enable PasswordHash and run Migrate-password-hash.sql");

	return false;
}

bool AccountPasswordStore(const char* account, const char* password)
{
#ifdef MYSQL
	char stored[PasswordHash::HashLength + 1] = { 0 };

	if (AccountPasswordEncode(password, stored, sizeof(stored)) == false)
	{
		return false;
	}

	// El hash sólo tiene [./$0-9A-Za-z], y AccountPasswordEncode filtra el texto en claro.
	const bool done = gQueryManager.ExecUpdateQuery("UPDATE MEMB_INFO SET memb__pwd = '%s' WHERE memb___id = '%s'", stored, account);

	gQueryManager.Close();

	return done;
#else
	return false;
#endif
}
