#include "stdafx.h"
#include "Warehouse.h"
#include "QueryManager.h"
#include "SocketManager.h"
#include "Log.h"

#include <string>
#include <vector>

static bool WarehouseSlotEmpty(const BYTE* item)
{
	return item[0] == 0xFF && (item[7] & 0x80) == 0x80 && (item[9] & 0xF0) == 0xF0;
}

CWarehouse gWarehouse;

CWarehouse::CWarehouse()
{

}

CWarehouse::~CWarehouse()
{

}

void CWarehouse::GDWarehouseItemRecv(SDHP_WAREHOUSE_ITEM_RECV* lpMsg, int index)
{
	SDHP_WAREHOUSE_ITEM_SEND pMsg;

	pMsg.header.set(0x02, 0x02, sizeof(pMsg));

	pMsg.index = lpMsg->index;

	TextField::Copy(pMsg.account, lpMsg->account);

#if MU_VERSION >= MU_VERSION_099
	pMsg.WarehouseNumber = lpMsg->WarehouseNumber;
#endif

#if MU_VERSION >= MU_VERSION_099 && defined(MYSQL)

	// El baul temporal no se crea al abrirlo: si no existe (o ya vencio), va
	// vacio.
	if (lpMsg->WarehouseNumber == TEMP_WAREHOUSE_NUMBER)
	{
		this->PurgeExpiredTemp(lpMsg->account);

		if (this->TempExists(lpMsg->account) == false)
		{
			this->DGWarehouseFreeSend(index, lpMsg->index, lpMsg->account, lpMsg->WarehouseNumber);

			return;
		}
	}

#endif

	if (lpMsg->WarehouseNumber == 0)
	{
	#ifndef MYSQL
		if (gQueryManager.ExecQuery("SELECT AccountID FROM warehouse WHERE AccountID='%s'", lpMsg->account) == false || gQueryManager.Fetch() == SQL_NO_DATA)
	#else
		if (gQueryManager.ExecResultQuery("SELECT AccountID FROM warehouse WHERE AccountID='%s'", lpMsg->account) == false || gQueryManager.Fetch() == false)
	#endif
		{
			gQueryManager.Close();

		#ifndef MYSQL

			gQueryManager.ExecQuery("INSERT INTO warehouse (AccountID,Money) VALUES ('%s',0)", lpMsg->account);

		#else

			gQueryManager.ExecUpdateQuery("INSERT INTO warehouse (AccountID, Money) VALUES ('%s', 0)", lpMsg->account);

		#endif

			gQueryManager.Close();

		#ifndef MYSQL

			gQueryManager.ExecQuery("UPDATE warehouse SET Items=CONVERT(varbinary(%d),REPLICATE(char(0xFF),%d)) WHERE AccountID='%s'", sizeof(pMsg.WarehouseItem), sizeof(pMsg.WarehouseItem), lpMsg->account);

		#else

			gQueryManager.ExecUpdateQuery("UPDATE warehouse SET Items=REPEAT(char(0xFF), %d) WHERE AccountID='%s'", sizeof(pMsg.WarehouseItem), lpMsg->account);

		#endif

			gQueryManager.Close();

			this->DGWarehouseFreeSend(index, lpMsg->index, lpMsg->account, lpMsg->WarehouseNumber);

			return;
		}
		else
		{
			gQueryManager.Close();

		#ifndef MYSQL
			if (gQueryManager.ExecQuery("SELECT Items,Money,pw FROM warehouse WHERE AccountID='%s'", lpMsg->account) == false || gQueryManager.Fetch() == SQL_NO_DATA)
		#else
			if (gQueryManager.ExecResultQuery("SELECT Items, Money, pw FROM warehouse WHERE AccountID='%s'", lpMsg->account) == false || gQueryManager.Fetch() == false)
		#endif
			{
				gQueryManager.Close();

				memset(pMsg.WarehouseItem, 0xFF, sizeof(pMsg.WarehouseItem));

				pMsg.WarehouseMoney = 0;

				pMsg.WarehousePassword = 0;
			}
			else
			{
				gQueryManager.GetAsBinary("Items", pMsg.WarehouseItem[0], sizeof(pMsg.WarehouseItem));

				pMsg.WarehouseMoney = gQueryManager.GetAsInteger("Money");

				pMsg.WarehousePassword = gQueryManager.GetAsInteger("pw");

				gQueryManager.Close();
			}
		}
	}
	else
	{
	#ifndef MYSQL
		if (gQueryManager.ExecQuery("SELECT AccountID FROM ExtWarehouse WHERE AccountID='%s' AND Number=%d", lpMsg->account, lpMsg->WarehouseNumber) == false || gQueryManager.Fetch() == SQL_NO_DATA)
	#else
		if (gQueryManager.ExecResultQuery("SELECT AccountID FROM ExtWarehouse WHERE AccountID='%s' AND Number=%d", lpMsg->account, lpMsg->WarehouseNumber) == false || gQueryManager.Fetch() == false)
	#endif
		{
			gQueryManager.Close();

		#ifndef MYSQL

			gQueryManager.ExecQuery("INSERT INTO ExtWarehouse (AccountID,Money,Number) VALUES ('%s',0,%d)", lpMsg->account, lpMsg->WarehouseNumber);

		#else

			gQueryManager.ExecUpdateQuery("INSERT INTO ExtWarehouse (AccountID, Money, Number) VALUES ('%s', 0, %d)", lpMsg->account, lpMsg->WarehouseNumber);

		#endif

			gQueryManager.Close();

		#ifndef MYSQL

			gQueryManager.ExecQuery("UPDATE ExtWarehouse SET Items=CONVERT(varbinary(%d),REPLICATE(char(0xFF),%d)) WHERE AccountID='%s' AND Number=%d", sizeof(pMsg.WarehouseItem), sizeof(pMsg.WarehouseItem), lpMsg->account, lpMsg->WarehouseNumber);

		#else

			gQueryManager.ExecUpdateQuery("UPDATE ExtWarehouse SET Items=REPEAT(char(0xFF), %d) WHERE AccountID='%s' AND Number=%d", sizeof(pMsg.WarehouseItem), lpMsg->account, lpMsg->WarehouseNumber);

		#endif

			gQueryManager.Close();

			this->DGWarehouseFreeSend(index, lpMsg->index, lpMsg->account, lpMsg->WarehouseNumber);

			return;
		}
		else
		{
			gQueryManager.Close();

		#ifndef MYSQL
			if (gQueryManager.ExecQuery("SELECT Items,Money FROM ExtWarehouse WHERE AccountID='%s' AND Number=%d", lpMsg->account, lpMsg->WarehouseNumber) == false || gQueryManager.Fetch() == SQL_NO_DATA)
		#else
			if (gQueryManager.ExecResultQuery("SELECT Items, Money FROM ExtWarehouse WHERE AccountID='%s' AND Number=%d", lpMsg->account, lpMsg->WarehouseNumber) == false || gQueryManager.Fetch() == false)
		#endif
			{
				gQueryManager.Close();

				memset(pMsg.WarehouseItem, 0xFF, sizeof(pMsg.WarehouseItem));

				pMsg.WarehouseMoney = 0;
			}
			else
			{
				gQueryManager.GetAsBinary("Items", pMsg.WarehouseItem[0], sizeof(pMsg.WarehouseItem));

				pMsg.WarehouseMoney = gQueryManager.GetAsInteger("Money");

				gQueryManager.Close();

			#ifndef MYSQL
				if (gQueryManager.ExecQuery("SELECT pw FROM warehouse WHERE AccountID='%s'", lpMsg->account) == false || gQueryManager.Fetch() == SQL_NO_DATA)
			#else
				if (gQueryManager.ExecResultQuery("SELECT pw FROM warehouse WHERE AccountID='%s'", lpMsg->account) == false || gQueryManager.Fetch() == false)
			#endif
				{
					gQueryManager.Close();

					pMsg.WarehousePassword = 0;
				}
				else
				{
					pMsg.WarehousePassword = gQueryManager.GetAsInteger("pw");

					gQueryManager.Close();
				}
			}
		}
	}

	gSocketManager.DataSend(index, (BYTE*)&pMsg, sizeof(pMsg));
}

void CWarehouse::GDWarehouseItemSaveRecv(SDHP_WAREHOUSE_ITEM_SAVE_RECV* lpMsg)
{
#ifndef MYSQL

	if (lpMsg->WarehouseNumber == 0)
	{
		gQueryManager.BindParameterAsBinary(1, lpMsg->WarehouseItem[0], sizeof(lpMsg->WarehouseItem));

		gQueryManager.ExecQuery("UPDATE warehouse SET Items=?,Money=%d WHERE AccountID='%s'", lpMsg->WarehouseMoney, lpMsg->account);

		gQueryManager.Close();

		gQueryManager.ExecQuery("UPDATE warehouse SET pw=%d WHERE AccountID='%s'", lpMsg->WarehousePassword, lpMsg->account);

		gQueryManager.Close();
	}
	else
	{
		gQueryManager.BindParameterAsBinary(1, lpMsg->WarehouseItem[0], sizeof(lpMsg->WarehouseItem));

		gQueryManager.ExecQuery("UPDATE ExtWarehouse SET Items=?,Money=%d WHERE AccountID='%s' AND Number=%d", lpMsg->WarehouseMoney, lpMsg->account, lpMsg->WarehouseNumber);

		gQueryManager.Close();

		gQueryManager.ExecQuery("UPDATE warehouse SET pw=%d WHERE AccountID='%s'", lpMsg->WarehousePassword, lpMsg->account);

		gQueryManager.Close();
	}

#else

	if (lpMsg->WarehouseNumber == 0)
	{
		gQueryManager.PrepareQuery("UPDATE warehouse SET Items=?, Money=%d WHERE AccountID='%s'", lpMsg->WarehouseMoney, lpMsg->account);

		gQueryManager.SetAsBinary(1, lpMsg->WarehouseItem[0], sizeof(lpMsg->WarehouseItem));

		gQueryManager.ExecPreparedUpdateQuery();

		gQueryManager.Close();

		gQueryManager.ExecUpdateQuery("UPDATE warehouse SET pw=%d WHERE AccountID='%s'", lpMsg->WarehousePassword, lpMsg->account);

		gQueryManager.Close();
	}
	else
	{
#if MU_VERSION >= MU_VERSION_099

		// Baul temporal: vacio se borra; si no existe, se crea con su vencimiento.
		if (lpMsg->WarehouseNumber == TEMP_WAREHOUSE_NUMBER && this->SaveTemp(lpMsg) == false)
		{
			return;
		}

#endif

		gQueryManager.PrepareQuery("UPDATE ExtWarehouse SET Items=?, Money=%d WHERE AccountID='%s' AND Number=%d", lpMsg->WarehouseMoney, lpMsg->account, lpMsg->WarehouseNumber);

		gQueryManager.SetAsBinary(1, lpMsg->WarehouseItem[0], sizeof(lpMsg->WarehouseItem));

		gQueryManager.ExecPreparedUpdateQuery();

		gQueryManager.Close();

		gQueryManager.ExecUpdateQuery("UPDATE warehouse SET pw=%d WHERE AccountID='%s'", lpMsg->WarehousePassword, lpMsg->account);

		gQueryManager.Close();
	}

#endif
}

void CWarehouse::DGWarehouseFreeSend(int ServerIndex, WORD index, char* account, UINT number)
{
	SDHP_WAREHOUSE_FREE_SEND pMsg;

	pMsg.header.set(0x02, 0x03, sizeof(pMsg));

	pMsg.index = index;

#if MU_VERSION >= MU_VERSION_099
	pMsg.WarehouseNumber = number;
#else
	(void)number;
#endif

	TextField::CopyString(pMsg.account, account);

	gSocketManager.DataSend(ServerIndex, (BYTE*)&pMsg, pMsg.header.size);
}

#if MU_VERSION >= MU_VERSION_099 && defined(MYSQL)

bool CWarehouse::TempExists(const char* account)
{
	const bool found = (gQueryManager.ExecResultQuery("SELECT AccountID FROM ExtWarehouse WHERE AccountID='%s' AND Number=%d", account, TEMP_WAREHOUSE_NUMBER) && gQueryManager.Fetch());

	gQueryManager.Close();

	return found;
}

// Guardado del baul temporal.  false: quedo vacio y se borro (no hay nada mas
// que guardar).
bool CWarehouse::SaveTemp(SDHP_WAREHOUSE_ITEM_SAVE_RECV* lpMsg)
{
	bool empty = (lpMsg->WarehouseMoney == 0);

	for (int n = 0; n < WAREHOUSE_SIZE && empty; n++)
	{
		empty = WarehouseSlotEmpty(lpMsg->WarehouseItem[n]);
	}

	if (empty)
	{
		gQueryManager.ExecUpdateQuery("DELETE FROM ExtWarehouse WHERE AccountID='%s' AND Number=%d", lpMsg->account, TEMP_WAREHOUSE_NUMBER);

		gQueryManager.Close();

		return false;
	}

	if (this->TempExists(lpMsg->account) == false)
	{
		int days = (int)lpMsg->TempWarehouseDays;

		if (days < 1 || days > 3650)
		{
			days = 30;
		}

		gQueryManager.ExecUpdateQuery("INSERT INTO ExtWarehouse (AccountID, Money, Number, ExpireDate, ExpireNotice) VALUES ('%s', 0, %d, DATE_ADD(NOW(), INTERVAL %d DAY), 0)", lpMsg->account, TEMP_WAREHOUSE_NUMBER, days);

		gQueryManager.Close();

		gLog.Output(LOG_GENERAL, "[TempWarehouse][%s] creado: vence en %d dias", lpMsg->account, days);
	}

	return true;
}

void CWarehouse::PurgeExpiredTemp(const char* account)
{
	std::vector<std::string> accounts;

	bool ok;

	if (account != 0)
	{
		ok = gQueryManager.ExecResultQuery("SELECT AccountID FROM ExtWarehouse WHERE Number=%d AND ExpireDate IS NOT NULL AND ExpireDate < NOW() AND AccountID='%s'", TEMP_WAREHOUSE_NUMBER, account);
	}
	else
	{
		ok = gQueryManager.ExecResultQuery("SELECT AccountID FROM ExtWarehouse WHERE Number=%d AND ExpireDate IS NOT NULL AND ExpireDate < NOW()", TEMP_WAREHOUSE_NUMBER);
	}

	while (ok && gQueryManager.Fetch())
	{
		char name[11] = {};

		gQueryManager.GetAsString("AccountID", name, sizeof(name));

		accounts.push_back(name);
	}

	gQueryManager.Close();

	for (const std::string& name : accounts)
	{
		BYTE items[WAREHOUSE_SIZE][ITEM_BYTE_SIZE];

		memset(items, 0xFF, sizeof(items));

		if (gQueryManager.ExecResultQuery("SELECT Items FROM ExtWarehouse WHERE AccountID='%s' AND Number=%d", name.c_str(), TEMP_WAREHOUSE_NUMBER) && gQueryManager.Fetch())
		{
			gQueryManager.GetAsBinary("Items", items[0], sizeof(items));
		}

		gQueryManager.Close();

		int count = 0;

		// El borrado es definitivo: queda cada item en el log, con su serial,
		// para poder responder un reclamo.
		for (int n = 0; n < WAREHOUSE_SIZE; n++)
		{
			const BYTE* item = items[n];

			if (WarehouseSlotEmpty(item))
			{
				continue;
			}

			char hex[ITEM_BYTE_SIZE * 2 + 1] = {};

			for (int b = 0; b < ITEM_BYTE_SIZE; b++)
			{
				snprintf(&hex[b * 2], 3, "%02X", item[b]);
			}

			const int index = item[0] + ((item[7] & 0x80) * 2) + ((item[9] & 0xF0) * 32);

			const unsigned int serial = ((unsigned int)item[3] << 24) | ((unsigned int)item[4] << 16) | ((unsigned int)item[5] << 8) | item[6];

			gLog.Output(LOG_GENERAL, "[TempWarehouse][%s] vencido: se borra el item %d (seccion %d) nivel %d serial %08X, casillero %d [%s]", name.c_str(), index, item[9] & 0x0F, (item[1] >> 3) & 0x0F, serial, n, hex);

			count++;
		}

		gQueryManager.ExecUpdateQuery("DELETE FROM ExtWarehouse WHERE AccountID='%s' AND Number=%d", name.c_str(), TEMP_WAREHOUSE_NUMBER);

		gQueryManager.Close();

		gLog.Output(LOG_GENERAL, "[TempWarehouse][%s] vencido: borrado con %d item(s)", name.c_str(), count);
	}
}

void CWarehouse::GDTempWarehouseInfoRecv(SDHP_TEMP_WAREHOUSE_INFO_RECV* lpMsg, int index)
{
	SDHP_TEMP_WAREHOUSE_INFO_SEND pMsg;

	pMsg.header.set(0x02, 0x05, sizeof(pMsg));

	pMsg.index = lpMsg->index;

	TextField::Copy(pMsg.account, lpMsg->account);

	pMsg.days = -1;

	pMsg.notice = 0;

	char account[11] = {};

	TextField::Copy(account, lpMsg->account);

	this->PurgeExpiredTemp(account);

	int flags = 0;

	// Dias que quedan, redondeando para arriba: el ultimo dia dice 1, no 0.
	if (gQueryManager.ExecResultQuery("SELECT CEIL(TIMESTAMPDIFF(MINUTE, NOW(), ExpireDate) / 1440) AS Days, ExpireNotice FROM ExtWarehouse WHERE AccountID='%s' AND Number=%d AND ExpireDate IS NOT NULL", account, TEMP_WAREHOUSE_NUMBER) && gQueryManager.Fetch())
	{
		pMsg.days = gQueryManager.GetAsInteger("Days");

		flags = gQueryManager.GetAsInteger("ExpireNotice");

		if (pMsg.days < 0)
		{
			pMsg.days = 0;
		}
	}

	gQueryManager.Close();

	if (pMsg.days >= 0)
	{
		int add = 0;

		if (pMsg.days <= 2 && (flags & 2) == 0)
		{
			pMsg.notice = 2;

			add = 3;
		}
		else if (pMsg.days <= 7 && (flags & 1) == 0)
		{
			pMsg.notice = 1;

			add = 1;
		}

		if (add != 0)
		{
			gQueryManager.ExecUpdateQuery("UPDATE ExtWarehouse SET ExpireNotice = ExpireNotice | %d WHERE AccountID='%s' AND Number=%d", add, account, TEMP_WAREHOUSE_NUMBER);

			gQueryManager.Close();
		}
	}

	gSocketManager.DataSend(index, (BYTE*)&pMsg, pMsg.header.size);
}

#endif
