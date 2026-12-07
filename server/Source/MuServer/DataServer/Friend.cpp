#include "stdafx.h"
#include "Friend.h"
#include "CharacterManager.h"
#include "QueryManager.h"
#include "ServerManagerServer.h"
#include "SocketManager.h"
#include "TextField.h"
#include "Util.h"

#include <string>
#include <vector>

CFriend gFriend;

void CFriend::Init(const char* iniPath)
{
	m_MailDays = GetPrivateProfileInt("Friend", "MailDays", 30, iniPath);

	gQueryManager.ExecUpdateQuery(
		"CREATE TABLE IF NOT EXISTS `Friend` ("
		"`Name` varchar(40) NOT NULL,"
		"`FriendName` varchar(40) NOT NULL,"
		"PRIMARY KEY (`Name`, `FriendName`),"
		"KEY `FriendName` (`FriendName`)"
		") ENGINE=InnoDB DEFAULT CHARSET=utf8mb4");

	gQueryManager.Close();

	gQueryManager.ExecUpdateQuery(
		"CREATE TABLE IF NOT EXISTS `FriendRequest` ("
		"`Name` varchar(40) NOT NULL,"
		"`FromName` varchar(40) NOT NULL,"
		"`Created` datetime NOT NULL,"
		"PRIMARY KEY (`Name`, `FromName`)"
		") ENGINE=InnoDB DEFAULT CHARSET=utf8mb4");

	gQueryManager.Close();

	// El cuerpo va con su largo real (VARBINARY), no los 1000 bytes fijos de
	// SSeMU: una carta corta ocupa poco.
	gQueryManager.ExecUpdateQuery(
		"CREATE TABLE IF NOT EXISTS `FriendMail` ("
		"`Id` int unsigned NOT NULL AUTO_INCREMENT,"
		"`Recipient` varchar(40) NOT NULL,"
		"`Sender` varchar(40) NOT NULL,"
		"`Subject` varchar(64) NOT NULL,"
		"`Body` varbinary(1000) NOT NULL,"
		"`Photo` varbinary(13) NULL,"
		"`SentAt` datetime NOT NULL,"
		"`IsRead` tinyint unsigned NOT NULL DEFAULT 0,"
		"PRIMARY KEY (`Id`),"
		"KEY `Recipient` (`Recipient`)"
		") ENGINE=InnoDB DEFAULT CHARSET=utf8mb4");

	gQueryManager.Close();

	// Las tablas de antes de la foto de la carta (FRIEND_MAIL_PHOTO).
	if (this->HasColumn("Photo") == false)
	{
		gQueryManager.ExecUpdateQuery("ALTER TABLE FriendMail ADD COLUMN `Photo` varbinary(13) NULL AFTER `Body`");

		gQueryManager.Close();
	}

	// El regalo de las cartas del admin (FRIEND_MAIL_GIFT).  GiftSection 255 =
	// sin ítem.
	if (this->HasColumn("GiftMoney") == false)
	{
		gQueryManager.ExecUpdateQuery(
			"ALTER TABLE FriendMail"
			" ADD COLUMN `GiftMoney` int unsigned NOT NULL DEFAULT 0 AFTER `IsRead`,"
			" ADD COLUMN `GiftSection` tinyint unsigned NOT NULL DEFAULT 255 AFTER `GiftMoney`,"
			" ADD COLUMN `GiftIndex` smallint unsigned NOT NULL DEFAULT 0 AFTER `GiftSection`,"
			" ADD COLUMN `GiftLevel` tinyint unsigned NOT NULL DEFAULT 0 AFTER `GiftIndex`,"
			" ADD COLUMN `GiftClaimed` tinyint unsigned NOT NULL DEFAULT 0 AFTER `GiftLevel`");

		gQueryManager.Close();
	}

	// Cómo se ve cada personaje la última vez que se grabó (el CharSet del
	// GameServer).  Lo usa la web para la foto de las cartas del admin: el
	// panel no puede armar el CharSet, que depende de los datos de ítems.
	gQueryManager.ExecUpdateQuery(
		"CREATE TABLE IF NOT EXISTS FriendPhoto ("
		"`Name` varchar(40) NOT NULL,"
		"`CharSet` varbinary(11) NOT NULL,"
		"`UpdatedAt` datetime NOT NULL,"
		"PRIMARY KEY (`Name`)"
		") ENGINE=InnoDB DEFAULT CHARSET=utf8mb4");

	gQueryManager.Close();

	this->PurgeMail();
}

void CFriend::SavePhoto(const char* name, const BYTE* charSet, int size)
{
	if (size != FRIEND_PHOTO_CHARSET_SIZE)
	{
		return;
	}

	gQueryManager.PrepareQuery("REPLACE INTO FriendPhoto (Name, CharSet, UpdatedAt) VALUES ('%s', ?, NOW())", name);

	gQueryManager.SetAsBinary(1, (unsigned char*)charSet, size);

	gQueryManager.ExecPreparedUpdateQuery();

	gQueryManager.Close();
}

bool CFriend::HasColumn(const char* column)
{
	bool found = false;

	if (gQueryManager.ExecResultQuery("SELECT 1 AS found FROM information_schema.COLUMNS WHERE TABLE_SCHEMA = DATABASE() AND TABLE_NAME = 'FriendMail' AND COLUMN_NAME = '%s'", column))
	{
		found = gQueryManager.Fetch();
	}

	gQueryManager.Close();

	return found;
}

void CFriend::PurgeMail()
{
	if (m_MailDays <= 0)
	{
		return;
	}

	gQueryManager.ExecUpdateQuery("DELETE FROM FriendMail WHERE SentAt < NOW() - INTERVAL %d DAY", m_MailDays);

	gQueryManager.Close();
}

bool CFriend::Exists(const char* query, const char* a, const char* b)
{
	bool found = false;

	if (gQueryManager.ExecResultQuery(query, a, b))
	{
		found = gQueryManager.Fetch();
	}

	gQueryManager.Close();

	return found;
}

// El nombre tal como está guardado (la comparación de MySQL no distingue
// mayúsculas).
bool CFriend::CharacterName(const char* name, char (&out)[CHARACTER_NAME_BUFFER])
{
	bool found = false;

	if (gQueryManager.ExecResultQuery("SELECT Name FROM `Character` WHERE Name = '%s'", name) && gQueryManager.Fetch())
	{
		gQueryManager.GetAsString("Name", out, sizeof(out));

		found = true;
	}

	gQueryManager.Close();

	return found;
}

BYTE CFriend::ServerOf(const char* name)
{
	CHARACTER_INFO CharacterInfo;

	if (gCharacterManager.GetCharacterInfo(&CharacterInfo, (char*)name) == false)
	{
		return FRIEND_SERVER_OFFLINE;
	}

	return (BYTE)((CharacterInfo.GameServerCode < FRIEND_SERVER_OFFLINE) ? CharacterInfo.GameServerCode : (FRIEND_SERVER_OFFLINE - 1));
}

bool CFriend::SendToCharacter(const char* name, FRIEND_DB_TARGET& target, BYTE* lpMsg, int size)
{
	CHARACTER_INFO CharacterInfo;

	if (gCharacterManager.GetCharacterInfo(&CharacterInfo, (char*)name) == false)
	{
		return false;
	}

	CServerManager* lpServerManager = FindServerByCode(CharacterInfo.GameServerCode);

	if (lpServerManager == 0)
	{
		return false;
	}

	target.index = CharacterInfo.UserIndex;

	TextField::CopyString(target.name, CharacterInfo.Name);

	gSocketManager.DataSend(lpServerManager->m_index, lpMsg, size);

	return true;
}

void CFriend::SendResult(int index, const FRIEND_DB_TARGET& user, const char* target, BYTE result, BYTE server)
{
	SDHP_FRIEND_RESULT_RECV pMsg;

	pMsg.header.set(0x09, 0x02, sizeof(pMsg));

	pMsg.user = user;

	TextField::CopyString(pMsg.target, target);

	pMsg.result = result;

	pMsg.server = server;

	gSocketManager.DataSend(index, (BYTE*)&pMsg, sizeof(pMsg));
}

void CFriend::NotifyState(const char* name, BYTE server)
{
	std::vector<std::string> owners;

	if (gQueryManager.ExecResultQuery("SELECT Name FROM Friend WHERE FriendName = '%s'", name))
	{
		while (gQueryManager.Fetch())
		{
			char owner[CHARACTER_NAME_BUFFER] = {};

			gQueryManager.GetAsString("Name", owner, sizeof(owner));

			owners.push_back(owner);
		}
	}

	gQueryManager.Close();

	for (const std::string& owner : owners)
	{
		SDHP_FRIEND_STATE_RECV pMsg;

		pMsg.header.set(0x09, 0x04, sizeof(pMsg));

		TextField::CopyString(pMsg.target, name);

		pMsg.server = server;

		this->SendToCharacter(owner.c_str(), pMsg.user, (BYTE*)&pMsg, sizeof(pMsg));
	}
}

void CFriend::CharacterConnected(const char* name, WORD serverCode)
{
	this->NotifyState(name, (BYTE)((serverCode < FRIEND_SERVER_OFFLINE) ? serverCode : (FRIEND_SERVER_OFFLINE - 1)));
}

void CFriend::CharacterDisconnected(const char* name)
{
	this->NotifyState(name, FRIEND_SERVER_OFFLINE);
}

void CFriend::GDListRecv(SDHP_FRIEND_LIST_SEND* lpMsg, int index)
{
	char name[CHARACTER_NAME_BUFFER] = {};

	TextField::Copy(name, lpMsg->user.name);

	this->PurgeMail();

	BYTE send[sizeof(SDHP_FRIEND_LIST_RECV) + FRIEND_MAX_COUNT * sizeof(FRIEND_DB_ENTRY)];

	SDHP_FRIEND_LIST_RECV pMsg;

	pMsg.user = lpMsg->user;

	pMsg.mailUnread = 0;

	pMsg.mailTotal = 0;

	pMsg.count = 0;

	int size = sizeof(pMsg);

	if (gQueryManager.ExecResultQuery("SELECT FriendName FROM Friend WHERE Name = '%s' ORDER BY FriendName", name))
	{
		while (gQueryManager.Fetch() && pMsg.count < FRIEND_MAX_COUNT)
		{
			FRIEND_DB_ENTRY entry = {};

			gQueryManager.GetAsString("FriendName", entry.name, sizeof(entry.name));

			memcpy(&send[size], &entry, sizeof(entry));

			size += sizeof(entry);

			pMsg.count++;
		}
	}

	gQueryManager.Close();

	// El estado se completa fuera de la consulta: CharacterManager tiene su
	// propio lock.
	for (int n = 0; n < pMsg.count; n++)
	{
		FRIEND_DB_ENTRY* entry = (FRIEND_DB_ENTRY*)&send[sizeof(pMsg) + n * sizeof(FRIEND_DB_ENTRY)];

		entry->server = this->ServerOf(entry->name);
	}

	if (gQueryManager.ExecResultQuery("SELECT COUNT(*) AS Total, COALESCE(SUM(IsRead = 0), 0) AS Unread FROM FriendMail WHERE Recipient = '%s'", name) && gQueryManager.Fetch())
	{
		pMsg.mailTotal = (WORD)gQueryManager.GetAsInteger("Total");

		pMsg.mailUnread = (WORD)gQueryManager.GetAsInteger("Unread");
	}

	gQueryManager.Close();

	pMsg.header.set(0x09, 0x00, size);

	memcpy(send, &pMsg, sizeof(pMsg));

	gSocketManager.DataSend(index, send, size);

	// Pedidos que llegaron mientras estaba desconectado.
	std::vector<std::string> requests;

	if (gQueryManager.ExecResultQuery("SELECT FromName FROM FriendRequest WHERE Name = '%s' ORDER BY Created", name))
	{
		while (gQueryManager.Fetch())
		{
			char from[CHARACTER_NAME_BUFFER] = {};

			gQueryManager.GetAsString("FromName", from, sizeof(from));

			requests.push_back(from);
		}
	}

	gQueryManager.Close();

	for (const std::string& from : requests)
	{
		SDHP_FRIEND_INCOMING_RECV pRequest;

		pRequest.header.set(0x09, 0x01, sizeof(pRequest));

		pRequest.user = lpMsg->user;

		TextField::CopyString(pRequest.from, from.c_str());

		gSocketManager.DataSend(index, (BYTE*)&pRequest, sizeof(pRequest));
	}

	// Las cartas.
	std::vector<SDHP_FRIEND_MAIL_ENTRY_RECV> mails;

	if (gQueryManager.ExecResultQuery("SELECT Id, Sender, SentAt, Subject, IsRead, (GiftClaimed = 0 AND (GiftMoney > 0 OR GiftSection <> %d)) AS Gift FROM FriendMail WHERE Recipient = '%s' ORDER BY Id", FRIEND_GIFT_NO_ITEM, name))
	{
		while (gQueryManager.Fetch())
		{
			SDHP_FRIEND_MAIL_ENTRY_RECV pMail = {};

			pMail.header.set(0x09, 0x05, sizeof(pMail));

			pMail.user = lpMsg->user;

			pMail.id = (DWORD)gQueryManager.GetAsInteger("Id");

			gQueryManager.GetAsString("Sender", pMail.sender, sizeof(pMail.sender));

			gQueryManager.GetAsString("SentAt", pMail.date, sizeof(pMail.date));

			gQueryManager.GetAsString("Subject", pMail.subject, sizeof(pMail.subject));

			pMail.state = (gQueryManager.GetAsInteger("IsRead") != 0) ? 1 : 0;

			pMail.gift = (gQueryManager.GetAsInteger("Gift") != 0) ? 1 : 0;

			mails.push_back(pMail);
		}
	}

	gQueryManager.Close();

	for (SDHP_FRIEND_MAIL_ENTRY_RECV& pMail : mails)
	{
		gSocketManager.DataSend(index, (BYTE*)&pMail, sizeof(pMail));
	}
}

void CFriend::GDRequestRecv(SDHP_FRIEND_REQUEST_SEND* lpMsg, int index)
{
	char name[CHARACTER_NAME_BUFFER] = {};

	char target[CHARACTER_NAME_BUFFER] = {};

	TextField::Copy(name, lpMsg->user.name);

	if (this->CharacterName(lpMsg->target, target) == false)
	{
		this->SendResult(index, lpMsg->user, lpMsg->target, FRIEND_REQUEST_NOT_FOUND, FRIEND_SERVER_OFFLINE);

		return;
	}

	if (this->Exists("SELECT 1 AS found FROM `Character` WHERE Name = '%s' AND Name = '%s'", name, target))
	{
		this->SendResult(index, lpMsg->user, target, FRIEND_REQUEST_SELF, FRIEND_SERVER_OFFLINE);

		return;
	}

	if (this->Exists("SELECT 1 AS found FROM Friend WHERE Name = '%s' AND FriendName = '%s'", name, target))
	{
		this->SendResult(index, lpMsg->user, target, FRIEND_REQUEST_ALREADY, FRIEND_SERVER_OFFLINE);

		return;
	}

	int count = 0;

	if (gQueryManager.ExecResultQuery("SELECT COUNT(*) AS Total FROM Friend WHERE Name = '%s'", name) && gQueryManager.Fetch())
	{
		count = gQueryManager.GetAsInteger("Total");
	}

	gQueryManager.Close();

	if (count >= FRIEND_MAX_COUNT)
	{
		this->SendResult(index, lpMsg->user, target, FRIEND_REQUEST_FULL, FRIEND_SERVER_OFFLINE);

		return;
	}

	// El otro ya lo había pedido: aceptar pedir es aceptar.
	if (this->Exists("SELECT 1 AS found FROM FriendRequest WHERE Name = '%s' AND FromName = '%s'", name, target))
	{
		SDHP_FRIEND_ANSWER_SEND answer;

		answer.user = lpMsg->user;

		TextField::CopyString(answer.target, target);

		answer.accept = 1;

		this->GDAnswerRecv(&answer, index);

		return;
	}

	if (this->Exists("SELECT 1 AS found FROM FriendRequest WHERE Name = '%s' AND FromName = '%s'", target, name))
	{
		this->SendResult(index, lpMsg->user, target, FRIEND_REQUEST_PENDING, FRIEND_SERVER_OFFLINE);

		return;
	}

	gQueryManager.ExecUpdateQuery("INSERT INTO FriendRequest (Name, FromName, Created) VALUES ('%s', '%s', NOW())", target, name);

	gQueryManager.Close();

	this->SendResult(index, lpMsg->user, target, FRIEND_REQUEST_SENT, FRIEND_SERVER_OFFLINE);

	SDHP_FRIEND_INCOMING_RECV pMsg;

	pMsg.header.set(0x09, 0x01, sizeof(pMsg));

	TextField::CopyString(pMsg.from, name);

	this->SendToCharacter(target, pMsg.user, (BYTE*)&pMsg, sizeof(pMsg));
}

void CFriend::GDAnswerRecv(SDHP_FRIEND_ANSWER_SEND* lpMsg, int index)
{
	char name[CHARACTER_NAME_BUFFER] = {};

	char target[CHARACTER_NAME_BUFFER] = {};

	TextField::Copy(name, lpMsg->user.name);

	if (this->CharacterName(lpMsg->target, target) == false)
	{
		gQueryManager.ExecUpdateQuery("DELETE FROM FriendRequest WHERE Name = '%s' AND FromName = '%s'", name, lpMsg->target);

		gQueryManager.Close();

		return;
	}

	if (this->Exists("SELECT 1 AS found FROM FriendRequest WHERE Name = '%s' AND FromName = '%s'", name, target) == false)
	{
		return;
	}

	gQueryManager.ExecUpdateQuery("DELETE FROM FriendRequest WHERE (Name = '%s' AND FromName = '%s') OR (Name = '%s' AND FromName = '%s')", name, target, target, name);

	gQueryManager.Close();

	SDHP_FRIEND_RESULT_RECV pMsg;

	pMsg.header.set(0x09, 0x02, sizeof(pMsg));

	TextField::CopyString(pMsg.target, name);

	if (lpMsg->accept == 0)
	{
		pMsg.result = FRIEND_REQUEST_REJECTED;

		pMsg.server = FRIEND_SERVER_OFFLINE;

		this->SendToCharacter(target, pMsg.user, (BYTE*)&pMsg, sizeof(pMsg));

		return;
	}

	int count = 0;

	if (gQueryManager.ExecResultQuery("SELECT COUNT(*) AS Total FROM Friend WHERE Name = '%s'", name) && gQueryManager.Fetch())
	{
		count = gQueryManager.GetAsInteger("Total");
	}

	gQueryManager.Close();

	if (count >= FRIEND_MAX_COUNT)
	{
		this->SendResult(index, lpMsg->user, target, FRIEND_REQUEST_FULL, FRIEND_SERVER_OFFLINE);

		return;
	}

	gQueryManager.ExecUpdateQuery("INSERT IGNORE INTO Friend (Name, FriendName) VALUES ('%s', '%s'), ('%s', '%s')", name, target, target, name);

	gQueryManager.Close();

	this->SendResult(index, lpMsg->user, target, FRIEND_REQUEST_ADDED, this->ServerOf(target));

	pMsg.result = FRIEND_REQUEST_ADDED;

	pMsg.server = this->ServerOf(name);

	this->SendToCharacter(target, pMsg.user, (BYTE*)&pMsg, sizeof(pMsg));
}

void CFriend::GDDeleteRecv(SDHP_FRIEND_DELETE_SEND* lpMsg, int index)
{
	char name[CHARACTER_NAME_BUFFER] = {};

	char target[CHARACTER_NAME_BUFFER] = {};

	TextField::Copy(name, lpMsg->user.name);

	TextField::Copy(target, lpMsg->target);

	if (gQueryManager.ExecResultQuery("SELECT FriendName FROM Friend WHERE Name = '%s' AND FriendName = '%s'", name, target) && gQueryManager.Fetch())
	{
		gQueryManager.GetAsString("FriendName", target, sizeof(target));
	}
	else
	{
		target[0] = 0;
	}

	gQueryManager.Close();

	SDHP_FRIEND_DELETE_RECV pMsg;

	pMsg.header.set(0x09, 0x03, sizeof(pMsg));

	pMsg.user = lpMsg->user;

	TextField::Copy(pMsg.target, lpMsg->target);

	pMsg.result = (target[0] != 0) ? 1 : 0;

	if (pMsg.result == 0)
	{
		gSocketManager.DataSend(index, (BYTE*)&pMsg, sizeof(pMsg));

		return;
	}

	gQueryManager.ExecUpdateQuery("DELETE FROM Friend WHERE (Name = '%s' AND FriendName = '%s') OR (Name = '%s' AND FriendName = '%s')", name, target, target, name);

	gQueryManager.Close();

	TextField::CopyString(pMsg.target, target);

	gSocketManager.DataSend(index, (BYTE*)&pMsg, sizeof(pMsg));

	TextField::CopyString(pMsg.target, name);

	this->SendToCharacter(target, pMsg.user, (BYTE*)&pMsg, sizeof(pMsg));
}

void CFriend::GDMailSendRecv(SDHP_FRIEND_MAIL_SEND* lpMsg, int index, int size)
{
	SDHP_FRIEND_MAIL_RESULT_RECV pMsg;

	pMsg.header.set(0x09, 0x06, sizeof(pMsg));

	pMsg.user = lpMsg->user;

	pMsg.window = lpMsg->window;

	pMsg.cost = lpMsg->cost;

	pMsg.result = FRIEND_MAIL_FAILED;

	const int headerSize = (int)(sizeof(SDHP_FRIEND_MAIL_SEND) - sizeof(lpMsg->body));

	if (size < headerSize || lpMsg->size > FRIEND_MAIL_BODY_SIZE || headerSize + lpMsg->size > size)
	{
		gSocketManager.DataSend(index, (BYTE*)&pMsg, sizeof(pMsg));

		return;
	}

	char name[CHARACTER_NAME_BUFFER] = {};

	char target[CHARACTER_NAME_BUFFER] = {};

	char subject[FRIEND_MAIL_SUBJECT_SIZE + 1] = {};

	TextField::Copy(name, lpMsg->user.name);

	memcpy(subject, lpMsg->subject, FRIEND_MAIL_SUBJECT_SIZE);

	if (this->CharacterName(lpMsg->target, target) == false)
	{
		pMsg.result = FRIEND_MAIL_NOT_FOUND;
	}
	else if (this->Exists("SELECT 1 AS found FROM `Character` WHERE Name = '%s' AND Name = '%s'", name, target))
	{
		pMsg.result = FRIEND_MAIL_SELF;
	}
	else
	{
		gQueryManager.PrepareQuery("INSERT INTO FriendMail (Recipient, Sender, Subject, Body, Photo, SentAt, IsRead) VALUES ('%s', '%s', ?, ?, ?, NOW(), 0)", target, name);

		gQueryManager.SetAsString(1, subject, (int)strlen(subject));

		gQueryManager.SetAsBinary(2, (unsigned char*)lpMsg->body, lpMsg->size);

		gQueryManager.SetAsBinary(3, (unsigned char*)&lpMsg->photo, sizeof(lpMsg->photo));

		if (gQueryManager.ExecPreparedUpdateQuery())
		{
			pMsg.result = FRIEND_MAIL_SENT;
		}

		gQueryManager.Close();
	}

	gSocketManager.DataSend(index, (BYTE*)&pMsg, sizeof(pMsg));

	if (pMsg.result != FRIEND_MAIL_SENT)
	{
		return;
	}

	// Aviso al destinatario si está conectado.
	SDHP_FRIEND_MAIL_ENTRY_RECV pMail = {};

	if (gQueryManager.ExecResultQuery("SELECT Id, SentAt FROM FriendMail WHERE Recipient = '%s' AND Sender = '%s' ORDER BY Id DESC LIMIT 1", target, name) && gQueryManager.Fetch())
	{
		pMail.id = (DWORD)gQueryManager.GetAsInteger("Id");

		gQueryManager.GetAsString("SentAt", pMail.date, sizeof(pMail.date));
	}

	gQueryManager.Close();

	if (pMail.id == 0)
	{
		return;
	}

	pMail.header.set(0x09, 0x05, sizeof(pMail));

	TextField::CopyString(pMail.sender, name);

	memcpy(pMail.subject, lpMsg->subject, sizeof(pMail.subject));

	pMail.state = 2;

	this->SendToCharacter(target, pMail.user, (BYTE*)&pMail, sizeof(pMail));
}

void CFriend::GDMailReadRecv(SDHP_FRIEND_MAIL_ID_SEND* lpMsg, int index)
{
	char name[CHARACTER_NAME_BUFFER] = {};

	TextField::Copy(name, lpMsg->user.name);

	SDHP_FRIEND_MAIL_READ_RECV pMsg = {};

	pMsg.user = lpMsg->user;

	pMsg.id = lpMsg->id;

	bool found = false;

	pMsg.gift.section = FRIEND_GIFT_NO_ITEM;

	if (gQueryManager.ExecResultQuery("SELECT Body, LENGTH(Body) AS Size, Photo, COALESCE(LENGTH(Photo), 0) AS PhotoSize, GiftMoney, GiftSection, GiftIndex, GiftLevel, GiftClaimed FROM FriendMail WHERE Id = %u AND Recipient = '%s'", lpMsg->id, name) && gQueryManager.Fetch())
	{
		pMsg.gift.money = (DWORD)gQueryManager.GetAsInteger64("GiftMoney");

		pMsg.gift.section = (BYTE)gQueryManager.GetAsInteger("GiftSection");

		pMsg.gift.index = (WORD)gQueryManager.GetAsInteger("GiftIndex");

		pMsg.gift.level = (BYTE)gQueryManager.GetAsInteger("GiftLevel");

		pMsg.gift.claimed = (BYTE)(gQueryManager.GetAsInteger("GiftClaimed") != 0);

		int length = gQueryManager.GetAsInteger("Size");

		pMsg.size = (WORD)((length > 0 && length <= FRIEND_MAIL_BODY_SIZE) ? length : 0);

		gQueryManager.GetAsBinary("Body", (unsigned char*)pMsg.body, pMsg.size);

		// Las cartas de antes de la foto quedan sin ella (charSet en cero: el
		// cliente no la dibuja).
		if (gQueryManager.GetAsInteger("PhotoSize") == (int)sizeof(pMsg.photo))
		{
			gQueryManager.GetAsBinary("Photo", (unsigned char*)&pMsg.photo, sizeof(pMsg.photo));
		}

		found = true;
	}

	gQueryManager.Close();

	if (found == false)
	{
		return;
	}

	gQueryManager.ExecUpdateQuery("UPDATE FriendMail SET IsRead = 1 WHERE Id = %u AND Recipient = '%s'", lpMsg->id, name);

	gQueryManager.Close();

	const int size = (int)(sizeof(pMsg) - sizeof(pMsg.body)) + pMsg.size;

	pMsg.header.set(0x09, 0x07, size);

	gSocketManager.DataSend(index, (BYTE*)&pMsg, size);
}

void CFriend::GDMailDeleteRecv(SDHP_FRIEND_MAIL_ID_SEND* lpMsg, int index)
{
	char name[CHARACTER_NAME_BUFFER] = {};

	TextField::Copy(name, lpMsg->user.name);

	SDHP_FRIEND_MAIL_DELETE_RECV pMsg;

	pMsg.header.set(0x09, 0x08, sizeof(pMsg));

	pMsg.user = lpMsg->user;

	pMsg.id = lpMsg->id;

	pMsg.result = 0;

	if (gQueryManager.ExecResultQuery("SELECT 1 AS found FROM FriendMail WHERE Id = %u AND Recipient = '%s'", lpMsg->id, name) && gQueryManager.Fetch())
	{
		pMsg.result = 1;
	}

	gQueryManager.Close();

	if (pMsg.result != 0)
	{
		gQueryManager.ExecUpdateQuery("DELETE FROM FriendMail WHERE Id = %u AND Recipient = '%s'", lpMsg->id, name);

		gQueryManager.Close();
	}

	gSocketManager.DataSend(index, (BYTE*)&pMsg, sizeof(pMsg));
}

// Recibir el regalo de una carta.  El DataServer atiende los mensajes de a uno,
// así que entre el SELECT y el UPDATE nadie más lo puede recibir.
void CFriend::GDGiftRecv(SDHP_FRIEND_GIFT_SEND* lpMsg, int index)
{
	char name[CHARACTER_NAME_BUFFER] = {};

	TextField::Copy(name, lpMsg->user.name);

	SDHP_FRIEND_GIFT_RECV pMsg = {};

	pMsg.header.set(0x09, 0x09, sizeof(pMsg));

	pMsg.user = lpMsg->user;

	pMsg.id = lpMsg->id;

	pMsg.result = FRIEND_GIFT_FAILED;

	pMsg.gift.section = FRIEND_GIFT_NO_ITEM;

	bool found = false;

	if (gQueryManager.ExecResultQuery("SELECT GiftMoney, GiftSection, GiftIndex, GiftLevel FROM FriendMail WHERE Id = %u AND Recipient = '%s' AND GiftClaimed = 0 AND (GiftMoney > 0 OR GiftSection <> %d)", lpMsg->id, name, FRIEND_GIFT_NO_ITEM) && gQueryManager.Fetch())
	{
		pMsg.gift.money = (DWORD)gQueryManager.GetAsInteger64("GiftMoney");

		pMsg.gift.section = (BYTE)gQueryManager.GetAsInteger("GiftSection");

		pMsg.gift.index = (WORD)gQueryManager.GetAsInteger("GiftIndex");

		pMsg.gift.level = (BYTE)gQueryManager.GetAsInteger("GiftLevel");

		found = true;
	}

	gQueryManager.Close();

	if (found == false)
	{
		// FRIEND_GIFT_FAILED
	}
	else if (pMsg.gift.section != FRIEND_GIFT_NO_ITEM && lpMsg->space == 0)
	{
		pMsg.result = FRIEND_GIFT_NO_SPACE;
	}
	else if ((unsigned long long)lpMsg->money + pMsg.gift.money > FRIEND_GIFT_MAX_MONEY)
	{
		pMsg.result = FRIEND_GIFT_TOO_MUCH_MONEY;
	}
	else if (gQueryManager.ExecUpdateQuery("UPDATE FriendMail SET GiftClaimed = 1, IsRead = 1 WHERE Id = %u AND Recipient = '%s' AND GiftClaimed = 0", lpMsg->id, name))
	{
		gQueryManager.Close();

		pMsg.gift.claimed = 1;

		pMsg.result = FRIEND_GIFT_RECEIVED;
	}
	else
	{
		gQueryManager.Close();
	}

	gSocketManager.DataSend(index, (BYTE*)&pMsg, sizeof(pMsg));
}
