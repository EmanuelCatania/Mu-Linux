#pragma once

#include "ProtocolDefines.h"
#include "User.h"

#define MAX_WAREHOUSE_MONEY 2000000000

//**********************************************//
//************ Client -> GameServer ************//
//**********************************************//

struct PMSG_WAREHOUSE_MONEY_RECV
{
	PBMSG_HEAD header; // C1:81
	BYTE type;
	DWORD money;
};

// C1:F3:DD — con el baúl abierto, pasar a otro (los del comando /ware).
struct PMSG_WAREHOUSE_NUMBER_RECV
{
	PSBMSG_HEAD header; // C1:F3:DD
	BYTE number;
};

struct PMSG_WAREHOUSE_PASSWORD_RECV
{
	PBMSG_HEAD header; // C1:83
	BYTE type;
	WORD password;
	char PersonalCode[10];
};

//**********************************************//
//************ GameServer -> Client ************//
//**********************************************//

struct PMSG_WAREHOUSE_MONEY_SEND
{
	PBMSG_HEAD header; // C1:81
	BYTE result;
	DWORD WarehouseMoney;
	DWORD InventoryMoney;
};

struct PMSG_WAREHOUSE_STATE_SEND
{
	PBMSG_HEAD header; // C1:83
	BYTE state;
};

// C1:F3:E3 — lo que cobra el server por sacar zen del baúl (GetWarehouseTaxMoney).
// Va junto con el zen del baúl y con el estado del candado: el cliente lo
// muestra en vez de calcularlo.
struct PMSG_WAREHOUSE_TAX_SEND
{
	PSBMSG_HEAD header; // C1:F3:E3
	DWORD tax;
};

// C1:F3:DD — qué baúl está abierto y cuántos tiene la cuenta (los del
// comando /ware, CommandWareNumber_AL*).  Con uno solo el cliente no muestra
// las flechas para cambiar.
struct PMSG_WAREHOUSE_NUMBER_SEND
{
	PSBMSG_HEAD header; // C1:F3:DD
	BYTE number;
	BYTE count;
#if MU_VERSION >= MU_VERSION_099
	// Baúl temporal de la cuenta (EquipRescue.h): 0 si no tiene; si no, los
	// días que le quedan + 1.  Es el número 255 y sólo deja retirar.
	BYTE temp;
#endif
};

//**********************************************//
//********** DataServer -> GameServer **********//
//**********************************************//

struct SDHP_WAREHOUSE_ITEM_RECV
{
	PSWMSG_HEAD header; // C2:02:02
	WORD index;
	char account[11];
	BYTE WarehouseItem[WAREHOUSE_SIZE][MAX_ITEM_BYTE_SIZE];
	UINT WarehouseMoney;
	WORD WarehousePassword;
#if MU_VERSION >= MU_VERSION_099
	UINT WarehouseNumber; // de qué baúl es la respuesta
#endif
};

struct SDHP_WAREHOUSE_FREE_RECV
{
	PSBMSG_HEAD header; // C1:02:03
	WORD index;
	char account[11];
#if MU_VERSION >= MU_VERSION_099
	UINT WarehouseNumber; // de qué baúl es la respuesta
#endif
};

//**********************************************//
//********** GameServer -> DataServer **********//
//**********************************************//

struct SDHP_WAREHOUSE_ITEM_SEND
{
	PSBMSG_HEAD header; // C1:02:02
	WORD index;
	char account[11];
	UINT WarehouseNumber;
};

struct SDHP_WAREHOUSE_ITEM_SAVE_SEND
{
	PSWMSG_HEAD header; // C2:02:04
	WORD index;
	char account[11];
	BYTE WarehouseItem[WAREHOUSE_SIZE][MAX_ITEM_BYTE_SIZE];
	UINT WarehouseMoney;
	UINT WarehousePassword;
	UINT WarehouseNumber;
#if MU_VERSION >= MU_VERSION_099
	UINT TempWarehouseDays; // lo que dura el baúl temporal si este guardado lo crea
#endif
};

//**********************************************//
//**********************************************//
//**********************************************//

class CWarehouse
{
public:

	CWarehouse();

	~CWarehouse();

	int GetWarehouseTaxMoney(int level, int lock);

	void CGWarehouseMoneyRecv(PMSG_WAREHOUSE_MONEY_RECV* lpMsg, int aIndex);

	void CGWarehouseClose(int aIndex);

	void CGWarehousePasswordRecv(PMSG_WAREHOUSE_PASSWORD_RECV* lpMsg, int aIndex);

	void CGWarehouseNumberRecv(PMSG_WAREHOUSE_NUMBER_RECV* lpMsg, int aIndex);

	// Cuántos baúles tiene la cuenta: los que deja usar /ware (al menos 1).
	int GetWarehouseCount(LPOBJ lpObj);

	void GCWarehouseListSend(LPOBJ lpObj);

	void GCWarehouseMoneySend(int aIndex, BYTE result, int InventoryMoney, int WarehouseMoney);

	void GCWarehouseStateSend(int aIndex, BYTE state);

	void GCWarehouseTaxSend(int aIndex);

	void GCWarehouseNumberSend(int aIndex);

	void DGWarehouseItemRecv(SDHP_WAREHOUSE_ITEM_RECV* lpMsg);

	void DGWarehouseFreeRecv(SDHP_WAREHOUSE_FREE_RECV* lpMsg);

	void GDWarehouseItemSend(int aIndex, char* account);

	void GDWarehouseItemSaveSend(int aIndex);
};

extern CWarehouse gWarehouse;