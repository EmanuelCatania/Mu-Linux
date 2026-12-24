#include "stdafx.h"
#include "Friend.h"
#include "DSProtocol.h"
#include "GameMain.h"
#include "ItemManager.h"
#include "Log.h"
#include "Protocol.h"
#include "TextField.h"
#include "TextName.h"
#include "User.h"
#include "Util.h"

CFriend gFriend;

void CFriend::Fill(FRIEND_DB_TARGET& target, int aIndex)
{
	target.index = (WORD)aIndex;

	TextField::CopyString(target.name, gObj[aIndex].Name);
}

// El índice del personaje al que va un mensaje del DataServer, o -1 si en ese
// índice ya hay otro (se desconectó en el medio).
int CFriend::Target(const FRIEND_DB_TARGET& target)
{
	const int aIndex = target.index;

	if (OBJECT_RANGE(aIndex) == 0 || gObjIsConnectedGP(aIndex) == 0)
	{
		return -1;
	}

	char name[CHARACTER_NAME_BUFFER] = {};

	TextField::Copy(name, target.name);

	return TextName::Equals(gObj[aIndex].Name, name) ? aIndex : -1;
}

//**********************************************//
//************ Client -> GameServer ************//
//**********************************************//

void CFriend::CGListRecv(int aIndex)
{
	if (gObjIsConnectedGP(aIndex) == 0)
	{
		return;
	}

	SDHP_FRIEND_LIST_SEND pMsg;

	pMsg.header.set(0x09, 0x00, sizeof(pMsg));

	this->Fill(pMsg.user, aIndex);

	gDataServerConnection.DataSend((BYTE*)&pMsg, pMsg.header.size);
}

static void CGFriendNameCopy(char (&dst)[CHARACTER_NAME_BUFFER], const char (&src)[CHARACTER_NAME_SIZE])
{
	memset(dst, 0, sizeof(dst));

	TextField::CopyBounded(dst, sizeof(dst), src, sizeof(src));
}

void CFriend::CGRequestRecv(PMSG_FRIEND_NAME_RECV* lpMsg, int aIndex)
{
	if (gObjIsConnectedGP(aIndex) == 0)
	{
		return;
	}

	SDHP_FRIEND_REQUEST_SEND pMsg;

	pMsg.header.set(0x09, 0x01, sizeof(pMsg));

	this->Fill(pMsg.user, aIndex);

	CGFriendNameCopy(pMsg.target, lpMsg->name);

	if (pMsg.target[0] == 0)
	{
		return;
	}

	gDataServerConnection.DataSend((BYTE*)&pMsg, pMsg.header.size);
}

void CFriend::CGAnswerRecv(PMSG_FRIEND_ANSWER_RECV* lpMsg, int aIndex)
{
	if (gObjIsConnectedGP(aIndex) == 0)
	{
		return;
	}

	SDHP_FRIEND_ANSWER_SEND pMsg;

	pMsg.header.set(0x09, 0x02, sizeof(pMsg));

	this->Fill(pMsg.user, aIndex);

	CGFriendNameCopy(pMsg.target, lpMsg->name);

	pMsg.accept = (lpMsg->accept != 0) ? 1 : 0;

	if (pMsg.target[0] == 0)
	{
		return;
	}

	gDataServerConnection.DataSend((BYTE*)&pMsg, pMsg.header.size);
}

void CFriend::CGDeleteRecv(PMSG_FRIEND_NAME_RECV* lpMsg, int aIndex)
{
	if (gObjIsConnectedGP(aIndex) == 0)
	{
		return;
	}

	SDHP_FRIEND_DELETE_SEND pMsg;

	pMsg.header.set(0x09, 0x03, sizeof(pMsg));

	this->Fill(pMsg.user, aIndex);

	CGFriendNameCopy(pMsg.target, lpMsg->name);

	if (pMsg.target[0] == 0)
	{
		return;
	}

	gDataServerConnection.DataSend((BYTE*)&pMsg, pMsg.header.size);
}

void CFriend::CGMailRecv(PMSG_FRIEND_MAIL_RECV* lpMsg, int aIndex, int size)
{
	if (gObjIsConnectedGP(aIndex) == 0)
	{
		return;
	}

	LPOBJ lpObj = &gObj[aIndex];

	PMSG_FRIEND_MAIL_RESULT_SEND pResult;

	pResult.header.set(0xC5, sizeof(pResult));

	pResult.window = lpMsg->window;

	const int headerSize = (int)(sizeof(PMSG_FRIEND_MAIL_RECV) - sizeof(lpMsg->body));

	if (size < headerSize || lpMsg->size > FRIEND_MAIL_BODY_SIZE || headerSize + lpMsg->size > size)
	{
		pResult.result = FRIEND_MAIL_FAILED;

		DataSend(aIndex, (BYTE*)&pResult, pResult.header.size);

		return;
	}

	if (lpObj->Money < FRIEND_MAIL_COST)
	{
		pResult.result = FRIEND_MAIL_NO_MONEY;

		DataSend(aIndex, (BYTE*)&pResult, pResult.header.size);

		return;
	}

	SDHP_FRIEND_MAIL_SEND pMsg;

	memset(&pMsg, 0, sizeof(pMsg));

	this->Fill(pMsg.user, aIndex);

	pMsg.window = lpMsg->window;

	pMsg.cost = FRIEND_MAIL_COST;

	CGFriendNameCopy(pMsg.target, lpMsg->name);

	TextField::CopyBounded(pMsg.subject, sizeof(pMsg.subject), lpMsg->subject, sizeof(lpMsg->subject));

	// La foto: el remitente como está vestido ahora, con la pose que eligió.
	memcpy(pMsg.photo.charSet, lpObj->CharSet, sizeof(pMsg.photo.charSet));

	pMsg.photo.dir = lpMsg->photoDir;

	pMsg.photo.action = lpMsg->photoAction;

	pMsg.size = lpMsg->size;

	memcpy(pMsg.body, lpMsg->body, lpMsg->size);

	if (pMsg.target[0] == 0)
	{
		pResult.result = FRIEND_MAIL_NOT_FOUND;

		DataSend(aIndex, (BYTE*)&pResult, pResult.header.size);

		return;
	}

	// Se cobra al mandar; si el DataServer no la guarda, DGMailResultRecv
	// devuelve el zen.
	lpObj->Money -= FRIEND_MAIL_COST;

	GCMoneySend(aIndex, lpObj->Money);

	const int sendSize = (int)(sizeof(pMsg) - sizeof(pMsg.body)) + pMsg.size;

	pMsg.header.set(0x09, 0x05, sendSize);

	gDataServerConnection.DataSend((BYTE*)&pMsg, sendSize);
}

void CFriend::SendSystemMail(const char* target, const char* subject, const char* body)
{
	SDHP_FRIEND_MAIL_SEND pMsg;

	memset(&pMsg, 0, sizeof(pMsg));

	// Sin personaje que espere el resultado: el índice no es de nadie y
	// DGMailResultRecv lo descarta.
	pMsg.user.index = 0xFFFF;

	TextField::CopyString(pMsg.user.name, "Admin");

	TextField::CopyString(pMsg.target, target);

	strncpy(pMsg.subject, subject, sizeof(pMsg.subject));

	size_t size = strlen(body);

	if (size > FRIEND_MAIL_BODY_SIZE)
	{
		size = FRIEND_MAIL_BODY_SIZE;

		// No cortar un carácter UTF-8 por la mitad.
		while (size > 0 && ((BYTE)body[size] & 0xC0) == 0x80)
		{
			size--;
		}
	}

	pMsg.size = (WORD)size;

	memcpy(pMsg.body, body, size);

	const int sendSize = (int)(sizeof(pMsg) - sizeof(pMsg.body)) + pMsg.size;

	pMsg.header.set(0x09, 0x05, sendSize);

	gDataServerConnection.DataSend((BYTE*)&pMsg, sendSize);
}

void CFriend::CGMailReadRecv(PMSG_FRIEND_MAIL_ID_RECV* lpMsg, int aIndex)
{
	if (gObjIsConnectedGP(aIndex) == 0)
	{
		return;
	}

	SDHP_FRIEND_MAIL_ID_SEND pMsg;

	pMsg.header.set(0x09, 0x06, sizeof(pMsg));

	this->Fill(pMsg.user, aIndex);

	pMsg.id = lpMsg->id;

	gDataServerConnection.DataSend((BYTE*)&pMsg, pMsg.header.size);
}

void CFriend::CGMailDeleteRecv(PMSG_FRIEND_MAIL_ID_RECV* lpMsg, int aIndex)
{
	if (gObjIsConnectedGP(aIndex) == 0)
	{
		return;
	}

	SDHP_FRIEND_MAIL_ID_SEND pMsg;

	pMsg.header.set(0x09, 0x07, sizeof(pMsg));

	this->Fill(pMsg.user, aIndex);

	pMsg.id = lpMsg->id;

	gDataServerConnection.DataSend((BYTE*)&pMsg, pMsg.header.size);
}

void CFriend::CGGiftRecv(PMSG_FRIEND_MAIL_ID_RECV* lpMsg, int aIndex)
{
	if (gObjIsConnectedGP(aIndex) == 0)
	{
		return;
	}

	LPOBJ lpObj = &gObj[aIndex];

	// Con el trade, el baúl o la caja de chaos abiertos el inventario está en
	// juego: el regalo espera.
	if (lpObj->Interface.use != 0)
	{
		PMSG_FRIEND_GIFT_SEND pMsg = {};

		pMsg.header.set(0xC9, sizeof(pMsg));

		pMsg.result = FRIEND_GIFT_BUSY;

		pMsg.id = lpMsg->id;

		pMsg.gift.section = FRIEND_GIFT_NO_ITEM;

		DataSend(aIndex, (BYTE*)&pMsg, pMsg.header.size);

		return;
	}

	SDHP_FRIEND_GIFT_SEND pMsg;

	pMsg.header.set(0x09, 0x08, sizeof(pMsg));

	this->Fill(pMsg.user, aIndex);

	pMsg.id = lpMsg->id;

	pMsg.money = lpObj->Money;

	pMsg.space = gItemManager.CheckItemInventorySpace(lpObj, 1, 1) ? 1 : 0;

	gDataServerConnection.DataSend((BYTE*)&pMsg, pMsg.header.size);
}

// La foto de cada personaje de la cuenta al armar la selección de personaje:
// así la web la tiene aunque el personaje no haya entrado al mundo con el
// server nuevo.  Al grabar el personaje se pisa con la de adentro del juego.
void CFriend::GDPhotoSend(const char* name, const BYTE* charSet)
{
	SDHP_FRIEND_PHOTO_SEND pMsg;

	memset(&pMsg, 0, sizeof(pMsg));

	pMsg.header.set(0x09, 0x0A, sizeof(pMsg));

	TextField::CopyString(pMsg.name, name);

	memcpy(pMsg.charSet, charSet, sizeof(pMsg.charSet));

	gDataServerConnection.DataSend((BYTE*)&pMsg, pMsg.header.size);
}

//**********************************************//
//************ DataServer -> GameServer ********//
//**********************************************//

void CFriend::DGRecv(BYTE* lpMsg, int size)
{
	const BYTE sub = (lpMsg[0] == 0xC1) ? lpMsg[3] : lpMsg[4];

	switch (sub)
	{
		case 0x00:
		{
			if (size >= (int)sizeof(SDHP_FRIEND_LIST_RECV))
			{
				this->DGListRecv((SDHP_FRIEND_LIST_RECV*)lpMsg, size);
			}

			break;
		}

		case 0x01:
		{
			SDHP_FRIEND_INCOMING_RECV* lpData = (SDHP_FRIEND_INCOMING_RECV*)lpMsg;

			int aIndex;

			if (size < (int)sizeof(*lpData) || (aIndex = this->Target(lpData->user)) < 0)
			{
				break;
			}

			PMSG_FRIEND_INCOMING_SEND pMsg;

			pMsg.header.set(0xC2, sizeof(pMsg));

			TextField::CopyBounded(pMsg.name, sizeof(pMsg.name), lpData->from, sizeof(lpData->from));

			DataSend(aIndex, (BYTE*)&pMsg, pMsg.header.size);

			break;
		}

		case 0x02:
		{
			SDHP_FRIEND_RESULT_RECV* lpData = (SDHP_FRIEND_RESULT_RECV*)lpMsg;

			int aIndex;

			if (size < (int)sizeof(*lpData) || (aIndex = this->Target(lpData->user)) < 0)
			{
				break;
			}

			PMSG_FRIEND_RESULT_SEND pMsg;

			pMsg.header.set(0xC1, sizeof(pMsg));

			pMsg.result = lpData->result;

			TextField::CopyBounded(pMsg.name, sizeof(pMsg.name), lpData->target, sizeof(lpData->target));

			pMsg.server = lpData->server;

			DataSend(aIndex, (BYTE*)&pMsg, pMsg.header.size);

			break;
		}

		case 0x03:
		{
			SDHP_FRIEND_DELETE_RECV* lpData = (SDHP_FRIEND_DELETE_RECV*)lpMsg;

			int aIndex;

			if (size < (int)sizeof(*lpData) || (aIndex = this->Target(lpData->user)) < 0)
			{
				break;
			}

			PMSG_FRIEND_DELETE_SEND pMsg;

			pMsg.header.set(0xC3, sizeof(pMsg));

			pMsg.result = lpData->result;

			TextField::CopyBounded(pMsg.name, sizeof(pMsg.name), lpData->target, sizeof(lpData->target));

			DataSend(aIndex, (BYTE*)&pMsg, pMsg.header.size);

			break;
		}

		case 0x04:
		{
			SDHP_FRIEND_STATE_RECV* lpData = (SDHP_FRIEND_STATE_RECV*)lpMsg;

			int aIndex;

			if (size < (int)sizeof(*lpData) || (aIndex = this->Target(lpData->user)) < 0)
			{
				break;
			}

			PMSG_FRIEND_STATE_SEND pMsg;

			pMsg.header.set(0xC4, sizeof(pMsg));

			TextField::CopyBounded(pMsg.name, sizeof(pMsg.name), lpData->target, sizeof(lpData->target));

			pMsg.server = lpData->server;

			DataSend(aIndex, (BYTE*)&pMsg, pMsg.header.size);

			break;
		}

		case 0x05:
		{
			SDHP_FRIEND_MAIL_ENTRY_RECV* lpData = (SDHP_FRIEND_MAIL_ENTRY_RECV*)lpMsg;

			int aIndex;

			if (size < (int)sizeof(*lpData) || (aIndex = this->Target(lpData->user)) < 0)
			{
				break;
			}

			PMSG_FRIEND_MAIL_ENTRY_SEND pMsg;

			pMsg.header.set(0xC6, sizeof(pMsg));

			pMsg.id = lpData->id;

			TextField::CopyBounded(pMsg.name, sizeof(pMsg.name), lpData->sender, sizeof(lpData->sender));

			memcpy(pMsg.date, lpData->date, sizeof(pMsg.date));

			memcpy(pMsg.subject, lpData->subject, sizeof(pMsg.subject));

			pMsg.state = lpData->state;

			pMsg.gift = lpData->gift;

			DataSend(aIndex, (BYTE*)&pMsg, pMsg.header.size);

			break;
		}

		case 0x06:
		{
			if (size >= (int)sizeof(SDHP_FRIEND_MAIL_RESULT_RECV))
			{
				this->DGMailResultRecv((SDHP_FRIEND_MAIL_RESULT_RECV*)lpMsg);
			}

			break;
		}

		case 0x07:
		{
			SDHP_FRIEND_MAIL_READ_RECV* lpData = (SDHP_FRIEND_MAIL_READ_RECV*)lpMsg;

			const int headerSize = (int)(sizeof(*lpData) - sizeof(lpData->body));

			int aIndex;

			if (size < headerSize || lpData->size > FRIEND_MAIL_BODY_SIZE || headerSize + lpData->size > size || (aIndex = this->Target(lpData->user)) < 0)
			{
				break;
			}

			PMSG_FRIEND_MAIL_READ_SEND pMsg;

			pMsg.id = lpData->id;

			pMsg.photo = lpData->photo;

			pMsg.gift = lpData->gift;

			pMsg.size = lpData->size;

			memcpy(pMsg.body, lpData->body, lpData->size);

			const int sendSize = (int)(sizeof(pMsg) - sizeof(pMsg.body)) + pMsg.size;

			pMsg.header.set(0xC7, sendSize);

			DataSend(aIndex, (BYTE*)&pMsg, sendSize);

			break;
		}

		case 0x09:
		{
			if (size >= (int)sizeof(SDHP_FRIEND_GIFT_RECV))
			{
				this->DGGiftRecv((SDHP_FRIEND_GIFT_RECV*)lpMsg);
			}

			break;
		}

		case 0x08:
		{
			SDHP_FRIEND_MAIL_DELETE_RECV* lpData = (SDHP_FRIEND_MAIL_DELETE_RECV*)lpMsg;

			int aIndex;

			if (size < (int)sizeof(*lpData) || (aIndex = this->Target(lpData->user)) < 0)
			{
				break;
			}

			PMSG_FRIEND_MAIL_DELETE_SEND pMsg;

			pMsg.header.set(0xC8, sizeof(pMsg));

			pMsg.result = lpData->result;

			pMsg.id = lpData->id;

			DataSend(aIndex, (BYTE*)&pMsg, pMsg.header.size);

			break;
		}
	}
}

void CFriend::DGListRecv(SDHP_FRIEND_LIST_RECV* lpMsg, int size)
{
	const int aIndex = this->Target(lpMsg->user);

	if (aIndex < 0)
	{
		return;
	}

	BYTE send[sizeof(PMSG_FRIEND_LIST_SEND) + FRIEND_MAX_COUNT * sizeof(PMSG_FRIEND_LIST)];

	PMSG_FRIEND_LIST_SEND pMsg;

	pMsg.mailUnread = lpMsg->mailUnread;

	pMsg.mailTotal = lpMsg->mailTotal;

	pMsg.count = 0;

	int sendSize = sizeof(pMsg);

	const FRIEND_DB_ENTRY* entries = (const FRIEND_DB_ENTRY*)((BYTE*)lpMsg + sizeof(SDHP_FRIEND_LIST_RECV));

	for (int n = 0; n < lpMsg->count && n < FRIEND_MAX_COUNT; n++)
	{
		if ((int)(sizeof(SDHP_FRIEND_LIST_RECV) + (n + 1) * sizeof(FRIEND_DB_ENTRY)) > size)
		{
			break;
		}

		PMSG_FRIEND_LIST info;

		TextField::CopyBounded(info.name, sizeof(info.name), entries[n].name, sizeof(entries[n].name));

		info.server = entries[n].server;

		memcpy(&send[sendSize], &info, sizeof(info));

		sendSize += sizeof(info);

		pMsg.count++;
	}

	pMsg.header.set(0xC0, sendSize);

	memcpy(send, &pMsg, sizeof(pMsg));

	DataSend(aIndex, send, sendSize);
}

void CFriend::DGMailResultRecv(SDHP_FRIEND_MAIL_RESULT_RECV* lpMsg)
{
	const int aIndex = this->Target(lpMsg->user);

	if (aIndex < 0)
	{
		return;
	}

	if (lpMsg->result != FRIEND_MAIL_SENT && lpMsg->cost != 0)
	{
		gObj[aIndex].Money += lpMsg->cost;

		GCMoneySend(aIndex, gObj[aIndex].Money);
	}

	PMSG_FRIEND_MAIL_RESULT_SEND pMsg;

	pMsg.header.set(0xC5, sizeof(pMsg));

	pMsg.result = lpMsg->result;

	pMsg.window = lpMsg->window;

	DataSend(aIndex, (BYTE*)&pMsg, pMsg.header.size);
}

void CFriend::DGGiftRecv(SDHP_FRIEND_GIFT_RECV* lpMsg)
{
	const int aIndex = this->Target(lpMsg->user);

	if (aIndex < 0)
	{
		return;
	}

	LPOBJ lpObj = &gObj[aIndex];

	if (lpMsg->result == FRIEND_GIFT_RECEIVED)
	{
		if (lpMsg->gift.money != 0)
		{
			// El DataServer ya chequeó el tope con el zen de cuando se pidió.
			const unsigned long long money = (unsigned long long)lpObj->Money + lpMsg->gift.money;

			lpObj->Money = (DWORD)((money > MAX_MONEY) ? MAX_MONEY : money);

			GCMoneySend(aIndex, lpObj->Money);
		}

		if (lpMsg->gift.section < MAX_ITEM_SECTION)
		{
			const int index = GET_ITEM(lpMsg->gift.section, lpMsg->gift.index);

			const BYTE dur = (BYTE)gItemManager.GetItemDurability(index, lpMsg->gift.level, 0);

			// Si en el medio se llenó el inventario, el ítem cae a los pies.
			if (gItemManager.CheckItemInventorySpace(lpObj, index))
			{
				GDCreateItemSend(aIndex, 0xEB, 0, 0, index, lpMsg->gift.level, dur, 0, 0, 0, -1, 0);
			}
			else
			{
				GDCreateItemSend(aIndex, lpObj->Map, (BYTE)lpObj->X, (BYTE)lpObj->Y, index, lpMsg->gift.level, dur, 0, 0, 0, aIndex, 0);
			}
		}

		LogAdd(LOG_BLACK, "[Friend] %s recibió el regalo de la carta %u: %u zen, ítem %d/%d +%d", lpObj->Name, lpMsg->id, lpMsg->gift.money, lpMsg->gift.section, lpMsg->gift.index, lpMsg->gift.level);
	}

	PMSG_FRIEND_GIFT_SEND pMsg;

	pMsg.header.set(0xC9, sizeof(pMsg));

	pMsg.result = lpMsg->result;

	pMsg.id = lpMsg->id;

	pMsg.gift = lpMsg->gift;

	DataSend(aIndex, (BYTE*)&pMsg, pMsg.header.size);
}
