#include "stdafx.h"
#include "PetItem.h"
#include "QueryManager.h"
#include "SocketManager.h"
#include "../Common/MuVersion.h"

#if MU_VERSION >= MU_VERSION_099

void PetItemCreateTable()
{
#ifdef MYSQL
	gQueryManager.ExecUpdateQuery("CREATE TABLE IF NOT EXISTS `PetItemInfo` ("
	                              "`ItemSerial` INT UNSIGNED NOT NULL,"
	                              "`PetLevel` SMALLINT UNSIGNED NOT NULL DEFAULT 1,"
	                              "`PetExp` INT UNSIGNED NOT NULL DEFAULT 0,"
	                              "PRIMARY KEY (`ItemSerial`)"
	                              ") ENGINE=InnoDB DEFAULT CHARSET=utf8mb4");

	gQueryManager.Close();
#endif
}

void GDPetItemInfoRecv(SDHP_PET_INFO* lpMsg, int index, int size)
{
	const int headSize = (int)(sizeof(SDHP_PET_INFO) - sizeof(lpMsg->entry));

	if (size < headSize || lpMsg->count > PET_INFO_MAX_ENTRIES || size < (headSize + ((int)lpMsg->count * (int)sizeof(SDHP_PET_INFO_ENTRY))))
	{
		return;
	}

	SDHP_PET_INFO pMsg;

	memset(&pMsg, 0, sizeof(pMsg));

	pMsg.index = lpMsg->index;

	memcpy(pMsg.account, lpMsg->account, sizeof(pMsg.account));

	pMsg.count = lpMsg->count;

	for (int n = 0; n < lpMsg->count; n++)
	{
		SDHP_PET_INFO_ENTRY& entry = pMsg.entry[n];

		entry = lpMsg->entry[n];

		// Sin fila la mascota es nueva: nivel 1, sin experiencia.  La fila
		// aparece la primera vez que el GameServer la guarda.
		entry.level = 1;

		entry.exp = 0;

#ifdef MYSQL
		if (PetSerialIsValid(entry.serial) != 0)
		{
			if (gQueryManager.ExecResultQuery("SELECT PetLevel, PetExp FROM PetItemInfo WHERE ItemSerial=%u", entry.serial) != 0 && gQueryManager.Fetch() != 0)
			{
				int level = gQueryManager.GetAsInteger("PetLevel");

				__int64 exp = gQueryManager.GetAsInteger64("PetExp");

				entry.level = (BYTE)((level < 1) ? 1 : ((level > PET_MAX_LEVEL) ? PET_MAX_LEVEL : level));

				entry.exp = (DWORD)((exp < 0) ? 0 : exp);
			}

			gQueryManager.Close();
		}
#endif
	}

	const int sendSize = headSize + ((int)pMsg.count * (int)sizeof(SDHP_PET_INFO_ENTRY));

	pMsg.header.set(PET_PROTOCOL_HEAD, PET_PROTOCOL_INFO, (BYTE)sendSize);

	gSocketManager.DataSend(index, (BYTE*)&pMsg, sendSize);
}

void GDPetItemSaveRecv(SDHP_PET_SAVE* lpMsg, int size)
{
	const int headSize = (int)(sizeof(SDHP_PET_SAVE) - sizeof(lpMsg->entry));

	if (size < headSize || lpMsg->count > PET_SAVE_MAX_ENTRIES || size < (headSize + ((int)lpMsg->count * (int)sizeof(SDHP_PET_SAVE_ENTRY))))
	{
		return;
	}

#ifdef MYSQL
	for (int n = 0; n < lpMsg->count; n++)
	{
		const SDHP_PET_SAVE_ENTRY& entry = lpMsg->entry[n];

		if (PetSerialIsValid(entry.serial) == 0)
		{
			continue;
		}

		int level = ((entry.level < 1) ? 1 : ((entry.level > PET_MAX_LEVEL) ? PET_MAX_LEVEL : entry.level));

		gQueryManager.ExecUpdateQuery("INSERT INTO PetItemInfo (ItemSerial, PetLevel, PetExp) VALUES (%u, %d, %u) ON DUPLICATE KEY UPDATE PetLevel = VALUES(PetLevel), PetExp = VALUES(PetExp)", entry.serial, level, entry.exp);

		gQueryManager.Close();
	}
#endif
}

#endif
