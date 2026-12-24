#pragma once

// Amigos y correo (0.98, Webzen 0.97.26).  Opcodes del cliente 0xC0..0xC8 con
// los de Webzen (5.2 WSclient.cpp), pero con nombres UTF-8 de
// CHARACTER_NAME_SIZE bytes y el id de carta de 32 bits.  El estado vive en el
// DataServer (Common/FriendProtocol.h, DataServer/Friend.cpp); acá sólo se
// valida, se cobra la carta y se reenvía.

#include "FriendProtocol.h"
#include "ProtocolDefines.h"

#define FRIEND_MAIL_COST 1000              // zen por carta (5.2 g_cdwLetterCost)

#pragma pack(push, 1)

//**********************************************//
//************ Client -> GameServer ************//
//**********************************************//

struct PMSG_FRIEND_NAME_RECV
{
	PBMSG_HEAD header; // C1:C1 pedir amistad | C1:C3 borrar
	char name[CHARACTER_NAME_SIZE];
};

struct PMSG_FRIEND_ANSWER_RECV
{
	PBMSG_HEAD header; // C1:C2
	BYTE accept;
	char name[CHARACTER_NAME_SIZE];
};

struct PMSG_FRIEND_MAIL_RECV
{
	PWMSG_HEAD header; // C4:C5
	DWORD window;
	char name[CHARACTER_NAME_SIZE];
	char subject[FRIEND_MAIL_SUBJECT_SIZE];
	BYTE photoDir;                         // la foto que eligió (FRIEND_MAIL_PHOTO)
	BYTE photoAction;
	WORD size;
	char body[FRIEND_MAIL_BODY_SIZE];
};

struct PMSG_FRIEND_MAIL_ID_RECV
{
	PBMSG_HEAD header; // C1:C7 leer | C1:C8 borrar | C1:C9 recibir el regalo
	DWORD id;
};

//**********************************************//
//************ GameServer -> Client ************//
//**********************************************//

struct PMSG_FRIEND_LIST_SEND
{
	PWMSG_HEAD header; // C2:C0
	WORD mailUnread;
	WORD mailTotal;
	BYTE count;
};

struct PMSG_FRIEND_LIST
{
	char name[CHARACTER_NAME_SIZE];
	BYTE server;
};

struct PMSG_FRIEND_RESULT_SEND
{
	PBMSG_HEAD header; // C1:C1
	BYTE result;
	char name[CHARACTER_NAME_SIZE];
	BYTE server;
};

struct PMSG_FRIEND_INCOMING_SEND
{
	PBMSG_HEAD header; // C1:C2
	char name[CHARACTER_NAME_SIZE];
};

struct PMSG_FRIEND_DELETE_SEND
{
	PBMSG_HEAD header; // C1:C3
	BYTE result;
	char name[CHARACTER_NAME_SIZE];
};

struct PMSG_FRIEND_STATE_SEND
{
	PBMSG_HEAD header; // C1:C4
	char name[CHARACTER_NAME_SIZE];
	BYTE server;
};

struct PMSG_FRIEND_MAIL_RESULT_SEND
{
	PBMSG_HEAD header; // C1:C5
	BYTE result;
	DWORD window;
};

struct PMSG_FRIEND_MAIL_ENTRY_SEND
{
	PBMSG_HEAD header; // C1:C6
	DWORD id;
	char name[CHARACTER_NAME_SIZE];
	char date[FRIEND_MAIL_DATE_SIZE];
	char subject[FRIEND_MAIL_SUBJECT_SIZE];
	BYTE state;
	BYTE gift;                             // 1 = trae un regalo sin recibir
};

struct PMSG_FRIEND_MAIL_READ_SEND
{
	PWMSG_HEAD header; // C2:C7
	DWORD id;
	FRIEND_MAIL_PHOTO photo;
	FRIEND_MAIL_GIFT gift;
	WORD size;
	char body[FRIEND_MAIL_BODY_SIZE];
};

struct PMSG_FRIEND_GIFT_SEND
{
	PBMSG_HEAD header; // C1:C9
	BYTE result;                           // FRIEND_GIFT_RESULT
	DWORD id;
	FRIEND_MAIL_GIFT gift;
};

struct PMSG_FRIEND_MAIL_DELETE_SEND
{
	PBMSG_HEAD header; // C1:C8
	BYTE result;
	DWORD id;
};

#pragma pack(pop)

class CFriend
{
public:
	// Cliente -> GameServer.
	void CGListRecv(int aIndex);
	void CGRequestRecv(PMSG_FRIEND_NAME_RECV* lpMsg, int aIndex);
	void CGAnswerRecv(PMSG_FRIEND_ANSWER_RECV* lpMsg, int aIndex);
	void CGDeleteRecv(PMSG_FRIEND_NAME_RECV* lpMsg, int aIndex);
	void CGMailRecv(PMSG_FRIEND_MAIL_RECV* lpMsg, int aIndex, int size);
	void CGMailReadRecv(PMSG_FRIEND_MAIL_ID_RECV* lpMsg, int aIndex);
	void CGMailDeleteRecv(PMSG_FRIEND_MAIL_ID_RECV* lpMsg, int aIndex);
	void CGGiftRecv(PMSG_FRIEND_MAIL_ID_RECV* lpMsg, int aIndex);
	void GDPhotoSend(const char* name, const BYTE* charSet);

	// Carta del sistema, sin costo ni foto, con el remitente de las cartas del
	// admin.  El cuerpo va en UTF-8 y se corta a FRIEND_MAIL_BODY_SIZE.
	void SendSystemMail(const char* target, const char* subject, const char* body);

	// DataServer -> GameServer (cabecera 0x09).
	void DGRecv(BYTE* lpMsg, int size);

private:
	int Target(const FRIEND_DB_TARGET& target);
	void Fill(FRIEND_DB_TARGET& target, int aIndex);
	void DGListRecv(SDHP_FRIEND_LIST_RECV* lpMsg, int size);
	void DGMailResultRecv(SDHP_FRIEND_MAIL_RESULT_RECV* lpMsg);
	void DGGiftRecv(SDHP_FRIEND_GIFT_RECV* lpMsg);
};

extern CFriend gFriend;
