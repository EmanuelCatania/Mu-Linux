#pragma once

// Amigos y correo (0.98).  Ver Common/FriendProtocol.h.

#include "FriendProtocol.h"

class CFriend
{
public:
	// Al conectar con la base: crea las tablas si no están, lee los días que
	// se guarda una carta (DataServer.ini [Friend] MailDays) y borra las viejas.
	void Init(const char* iniPath);

	// Un personaje entró o salió: avisa a quien lo tenga de amigo.
	void CharacterConnected(const char* name, WORD serverCode);
	void CharacterDisconnected(const char* name);

	void GDListRecv(SDHP_FRIEND_LIST_SEND* lpMsg, int index);
	void GDRequestRecv(SDHP_FRIEND_REQUEST_SEND* lpMsg, int index);
	void GDAnswerRecv(SDHP_FRIEND_ANSWER_SEND* lpMsg, int index);
	void GDDeleteRecv(SDHP_FRIEND_DELETE_SEND* lpMsg, int index);
	void GDMailSendRecv(SDHP_FRIEND_MAIL_SEND* lpMsg, int index, int size);
	void GDMailReadRecv(SDHP_FRIEND_MAIL_ID_SEND* lpMsg, int index);
	void GDMailDeleteRecv(SDHP_FRIEND_MAIL_ID_SEND* lpMsg, int index);
	void GDGiftRecv(SDHP_FRIEND_GIFT_SEND* lpMsg, int index);

private:
	void PurgeMail();

public:
	void SavePhoto(const char* name, const BYTE* charSet, int size);

private:
	bool HasColumn(const char* column);
	void NotifyState(const char* name, BYTE server);
	BYTE ServerOf(const char* name);
	bool Exists(const char* query, const char* a, const char* b);
	bool CharacterName(const char* name, char (&out)[CHARACTER_NAME_BUFFER]);
	// Manda `lpMsg` al GameServer donde está conectado `name` y le pone el
	// índice del personaje.  false si no está conectado.
	bool SendToCharacter(const char* name, FRIEND_DB_TARGET& target, BYTE* lpMsg, int size);
	void SendResult(int index, const FRIEND_DB_TARGET& user, const char* target, BYTE result, BYTE server);

	int m_MailDays = 30;
};

extern CFriend gFriend;
