#pragma once

#include "DataServerProtocol.h"

#define WAREHOUSE_SIZE 120

// 0.99: el baul temporal de la cuenta (GameServer/EquipRescue.h).  Es un baul
// mas de ExtWarehouse, con este numero y con vencimiento (ExpireDate).  No se
// crea al abrirlo sino al guardarle algo, y se borra cuando queda vacio o
// cuando vence.
#define TEMP_WAREHOUSE_NUMBER 255

//**********************************************//
//********** GameServer -> DataServer **********//
//**********************************************//

struct SDHP_WAREHOUSE_ITEM_RECV
{
	PSBMSG_HEAD header; // C1:02:02
	WORD index;
	char account[11];
	UINT WarehouseNumber;
};

struct SDHP_WAREHOUSE_ITEM_SAVE_RECV
{
	PSWMSG_HEAD header; // C2:02:04
	WORD index;
	char account[11];
	BYTE WarehouseItem[WAREHOUSE_SIZE][ITEM_BYTE_SIZE];
	UINT WarehouseMoney;
	UINT WarehousePassword;
	UINT WarehouseNumber;
#if MU_VERSION >= MU_VERSION_099
	UINT TempWarehouseDays; // lo que dura el baul temporal si este guardado lo crea
#endif
};

// C1:02:05 - la cuenta pregunta por su baul temporal (al entrar al mundo).
struct SDHP_TEMP_WAREHOUSE_INFO_RECV
{
	PSBMSG_HEAD header;
	WORD index;
	char account[11];
};

//**********************************************//
//********** DataServer -> GameServer **********//
//**********************************************//

struct SDHP_WAREHOUSE_ITEM_SEND
{
	PSWMSG_HEAD header; // C2:02:02
	WORD index;
	char account[11];
	BYTE WarehouseItem[WAREHOUSE_SIZE][ITEM_BYTE_SIZE];
	UINT WarehouseMoney;
	WORD WarehousePassword;
#if MU_VERSION >= MU_VERSION_099
	UINT WarehouseNumber; // de que baul es la respuesta
#endif
};

struct SDHP_WAREHOUSE_FREE_SEND
{
	PSBMSG_HEAD header; // C1:02:03
	WORD index;
	char account[11];
#if MU_VERSION >= MU_VERSION_099
	UINT WarehouseNumber; // de que baul es la respuesta
#endif
};

// C1:02:05 - days: los que le quedan al baul temporal (-1: no tiene).
// notice: 1 si toca la carta de "faltan 7 dias", 2 la de "faltan 2".
struct SDHP_TEMP_WAREHOUSE_INFO_SEND
{
	PSBMSG_HEAD header;
	WORD index;
	char account[11];
	int days;
	BYTE notice;
};

//**********************************************//
//**********************************************//
//**********************************************//

class CWarehouse
{
public:

	CWarehouse();

	~CWarehouse();

	void GDWarehouseItemRecv(SDHP_WAREHOUSE_ITEM_RECV* lpMsg, int index);

	void GDWarehouseItemSaveRecv(SDHP_WAREHOUSE_ITEM_SAVE_RECV* lpMsg);

	void DGWarehouseFreeSend(int ServerIndex, WORD index, char* account, UINT number);
#if MU_VERSION >= MU_VERSION_099 && defined(MYSQL)
	void GDTempWarehouseInfoRecv(SDHP_TEMP_WAREHOUSE_INFO_RECV* lpMsg, int index);
	// Borra los baules temporales vencidos (de una cuenta, o de todas con 0) y
	// deja en el log cada item que se pierde.
	void PurgeExpiredTemp(const char* account);
private:
	bool TempExists(const char* account);
	bool SaveTemp(SDHP_WAREHOUSE_ITEM_SAVE_RECV* lpMsg);
#endif
};

extern CWarehouse gWarehouse;