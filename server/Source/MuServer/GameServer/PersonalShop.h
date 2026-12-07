#pragma once

// Tienda personal (0.98, Webzen 0.98.06/0.98.10).  Lógica del server 5.2
// (PersonalShop.cpp, sin lo de la Season 4: sin pago en joyas ni búsqueda).
// Los ítems viven en los slots 76..107 del inventario (INVENTORY_SHOP_RANGE) y
// el precio en CItem::m_PShopValue, sólo en memoria.
// Los nombres van en CHARACTER_NAME_SIZE bytes UTF-8, como el resto del
// protocolo de Mu-Linux.

#include "ItemManager.h"
#include "ProtocolDefines.h"
#include "TextLimits.h"

#if MU_VERSION >= MU_VERSION_098

#define PSHOP_TEXT_SIZE 36
#define MAX_PERSONAL_SHOP_MONEY 999999999

#pragma pack(push, 1)

//**********************************************//
//************ Client -> GameServer ************//
//**********************************************//

struct PMSG_PSHOP_SET_ITEM_PRICE_RECV
{
	PSBMSG_HEAD header; // C3:3F:01
	BYTE slot;
	BYTE price[4];      // little endian, como el 5.2
};

struct PMSG_PSHOP_OPEN_RECV
{
	PSBMSG_HEAD header; // C3:3F:02
	char text[PSHOP_TEXT_SIZE];
};

struct PMSG_PSHOP_ITEM_LIST_RECV
{
	PSBMSG_HEAD header; // C3:3F:05
	BYTE index[2];
	char name[CHARACTER_NAME_SIZE];
};

struct PMSG_PSHOP_BUY_ITEM_RECV
{
	PSBMSG_HEAD header; // C3:3F:06
	BYTE index[2];
	char name[CHARACTER_NAME_SIZE];
	BYTE slot;
};

struct PMSG_PSHOP_LEAVE_RECV
{
	PSBMSG_HEAD header; // C3:3F:07
	BYTE index[2];
	char name[CHARACTER_NAME_SIZE];
};

//**********************************************//
//************ GameServer -> Client ************//
//**********************************************//

struct PMSG_PSHOP_VIEWPORT_SEND
{
	PSWMSG_HEAD header; // C2:3F:00
	BYTE count;
};

struct PMSG_PSHOP_VIEWPORT
{
	BYTE index[2];
	char text[PSHOP_TEXT_SIZE];
};

struct PMSG_PSHOP_SET_ITEM_PRICE_SEND
{
	PSBMSG_HEAD header; // C1:3F:01
	BYTE result;        // 1 ok, 2 slot, 3 vacío, 4 precio, 5 nivel
	BYTE slot;
};

struct PMSG_PSHOP_OPEN_SEND
{
	PSBMSG_HEAD header; // C1:3F:02
	BYTE result;        // 1 ok, 0 no se puede, 2 nivel
};

struct PMSG_PSHOP_CLOSE_SEND
{
	PSBMSG_HEAD header; // C1:3F:03
	BYTE result;
	BYTE index[2];
};

struct PMSG_PSHOP_ITEM_LIST_SEND
{
	PSWMSG_HEAD header; // C2:3F:05 (abrir) | C2:3F:13 (refresco)
	BYTE result;        // 1 ok, 2 nombre, 3 cerrada
	BYTE index[2];
	char name[CHARACTER_NAME_SIZE];
	char text[PSHOP_TEXT_SIZE];
	BYTE count;
};

struct PMSG_PSHOP_ITEM_LIST
{
	BYTE slot;
	BYTE ItemInfo[MAX_ITEM_INFO];
	DWORD value;
};

struct PMSG_PSHOP_BUY_ITEM_SEND
{
	PSBMSG_HEAD header; // C1:3F:06
	BYTE result;        // 1 ok; 3 cerrada, 4 ocupada, 5/6 slot, 7 zen, 8 sin lugar
	BYTE index[2];
	BYTE ItemInfo[MAX_ITEM_INFO];
	BYTE slot;
};

struct PMSG_PSHOP_SELL_ITEM_SEND
{
	PSBMSG_HEAD header; // C1:3F:08
	BYTE slot;
	char name[CHARACTER_NAME_SIZE];
};

struct PMSG_PSHOP_TEXT_CHANGE_SEND
{
	PSBMSG_HEAD header; // C1:3F:10
	BYTE index[2];
	char text[PSHOP_TEXT_SIZE];
	char name[CHARACTER_NAME_SIZE];
};

struct PMSG_PSHOP_LEAVE_SEND
{
	PSBMSG_HEAD header; // C1:3F:12
	BYTE index[2];
};

#pragma pack(pop)

class CPersonalShop
{
public:
	bool IsEmpty(int aIndex);
	bool CanOpen(int aIndex);
	void Close(int aIndex);

	void CGPShopSetItemPriceRecv(PMSG_PSHOP_SET_ITEM_PRICE_RECV* lpMsg, int aIndex);
	void CGPShopOpenRecv(PMSG_PSHOP_OPEN_RECV* lpMsg, int aIndex);
	void CGPShopCloseRecv(int aIndex);
	void CGPShopItemListRecv(PMSG_PSHOP_ITEM_LIST_RECV* lpMsg, int aIndex);
	void CGPShopBuyItemRecv(PMSG_PSHOP_BUY_ITEM_RECV* lpMsg, int aIndex);
	void CGPShopLeaveRecv(PMSG_PSHOP_LEAVE_RECV* lpMsg, int aIndex);

	void GCPShopViewportSend(int aIndex);
	void GCPShopSetItemPriceSend(int aIndex, BYTE result, BYTE slot);
	void GCPShopOpenSend(int aIndex, BYTE result);
	void GCPShopCloseSend(int aIndex, BYTE result);
	void GCPShopItemListSend(int aIndex, int bIndex, BYTE result, BYTE type);
	void GCPShopBuyItemSend(int aIndex, int bIndex, int slot, BYTE result);
	void GCPShopSellItemSend(int aIndex, int bIndex, int slot);
	void GCPShopTextChangeSend(int aIndex);
	void GCPShopLeaveSend(int aIndex, int bIndex);

private:
	bool CheckViewport(int aIndex, int bIndex);
};

extern CPersonalShop gPersonalShop;

#endif
