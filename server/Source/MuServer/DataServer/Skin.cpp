#include "stdafx.h"
#include "Skin.h"
#include "QueryManager.h"
#include "SocketManager.h"
#include "TextField.h"

CSkin gSkin;

void CSkin::CreateTables()
{
	gQueryManager.ExecUpdateQuery(
		"CREATE TABLE IF NOT EXISTS `AccountSkin` ("
		"`AccountID` varchar(10) NOT NULL,"
		"`SkinKey` varchar(23) NOT NULL,"
		"`Level` tinyint unsigned NOT NULL DEFAULT 0,"
		"`GlowMask` int unsigned NOT NULL DEFAULT 0,"
		"PRIMARY KEY (`AccountID`, `SkinKey`)"
		") ENGINE=InnoDB DEFAULT CHARSET=utf8mb4");

	gQueryManager.Close();

	gQueryManager.ExecUpdateQuery(
		"CREATE TABLE IF NOT EXISTS `AccountSkinCode` ("
		"`AccountID` varchar(10) NOT NULL,"
		"`Code` varchar(23) NOT NULL,"
		"PRIMARY KEY (`AccountID`, `Code`)"
		") ENGINE=InnoDB DEFAULT CHARSET=utf8mb4");

	gQueryManager.Close();

	gQueryManager.ExecUpdateQuery(
		"CREATE TABLE IF NOT EXISTS `CharacterSkin` ("
		"`Name` varchar(10) NOT NULL,"
		"`SetKey` varchar(23) NOT NULL DEFAULT '',"
		"`SetLevel` tinyint unsigned NOT NULL DEFAULT 0,"
		"`SetGlow` tinyint unsigned NOT NULL DEFAULT 0,"
		"`WingKey` varchar(23) NOT NULL DEFAULT '',"
		"`PetKey` varchar(23) NOT NULL DEFAULT '',"
		"`WeaponKey` varchar(23) NOT NULL DEFAULT '',"
		"`WeaponLevel` tinyint unsigned NOT NULL DEFAULT 0,"
		"`SetExcellent` tinyint unsigned NOT NULL DEFAULT 0,"
		"`GameWeapon1` smallint unsigned NOT NULL DEFAULT 0,"
		"`GameWeaponLevel1` tinyint unsigned NOT NULL DEFAULT 0,"
		"`GameWeaponExcellent1` tinyint unsigned NOT NULL DEFAULT 0,"
		"`GameWeapon2` smallint unsigned NOT NULL DEFAULT 0,"
		"`GameWeaponLevel2` tinyint unsigned NOT NULL DEFAULT 0,"
		"`GameWeaponExcellent2` tinyint unsigned NOT NULL DEFAULT 0,"
		"PRIMARY KEY (`Name`)"
		") ENGINE=InnoDB DEFAULT CHARSET=utf8mb4");

	gQueryManager.Close();

	// La tabla de la primera versión no tenía las skins de pet y de arma.  El
	// nombre de la columna va literal: la consulta no acepta %s fuera de
	// comillas.
	static const struct { const char* name; const char* alter; } kColumns[] =
	{
		{ "PetKey", "ALTER TABLE `CharacterSkin` ADD COLUMN `PetKey` varchar(23) NOT NULL DEFAULT ''" },
		{ "WeaponKey", "ALTER TABLE `CharacterSkin` ADD COLUMN `WeaponKey` varchar(23) NOT NULL DEFAULT ''" },
		{ "WeaponLevel", "ALTER TABLE `CharacterSkin` ADD COLUMN `WeaponLevel` tinyint unsigned NOT NULL DEFAULT 0" },
		{ "SetExcellent", "ALTER TABLE `CharacterSkin` ADD COLUMN `SetExcellent` tinyint unsigned NOT NULL DEFAULT 0" },
		{ "GameWeapon1", "ALTER TABLE `CharacterSkin` ADD COLUMN `GameWeapon1` smallint unsigned NOT NULL DEFAULT 0" },
		{ "GameWeaponLevel1", "ALTER TABLE `CharacterSkin` ADD COLUMN `GameWeaponLevel1` tinyint unsigned NOT NULL DEFAULT 0" },
		{ "GameWeaponExcellent1", "ALTER TABLE `CharacterSkin` ADD COLUMN `GameWeaponExcellent1` tinyint unsigned NOT NULL DEFAULT 0" },
		{ "GameWeapon2", "ALTER TABLE `CharacterSkin` ADD COLUMN `GameWeapon2` smallint unsigned NOT NULL DEFAULT 0" },
		{ "GameWeaponLevel2", "ALTER TABLE `CharacterSkin` ADD COLUMN `GameWeaponLevel2` tinyint unsigned NOT NULL DEFAULT 0" },
		{ "GameWeaponExcellent2", "ALTER TABLE `CharacterSkin` ADD COLUMN `GameWeaponExcellent2` tinyint unsigned NOT NULL DEFAULT 0" },
	};

	for (const auto& column : kColumns)
	{
		bool found = false;

		if (gQueryManager.ExecResultQuery("SELECT 1 AS found FROM information_schema.COLUMNS WHERE TABLE_SCHEMA = DATABASE() AND TABLE_NAME = 'CharacterSkin' AND COLUMN_NAME = '%s'", column.name))
		{
			found = gQueryManager.Fetch();
		}

		gQueryManager.Close();

		if (!found)
		{
			gQueryManager.ExecUpdateQuery(column.alter);

			gQueryManager.Close();
		}
	}
}

void CSkin::GDSkinGetRecv(SDHP_SKIN_GET_SEND* lpMsg, int index)
{
	BYTE send[sizeof(SDHP_SKIN_GET_RECV) + SKIN_DB_MAX_UNLOCKS * sizeof(SKIN_DB_UNLOCK) + SKIN_DB_MAX_CODES * sizeof(SKIN_DB_CODE)];

	SDHP_SKIN_GET_RECV pMsg;

	memset(&pMsg, 0, sizeof(pMsg));

	pMsg.index = lpMsg->index;

	TextField::Copy(pMsg.account, lpMsg->account);

	TextField::Copy(pMsg.name, lpMsg->name);

	int size = sizeof(pMsg);

	if (gQueryManager.ExecResultQuery("SELECT SetKey, SetLevel, SetGlow, WingKey, PetKey, WeaponKey, WeaponLevel, SetExcellent, GameWeapon1, GameWeaponLevel1, GameWeaponExcellent1, GameWeapon2, GameWeaponLevel2, GameWeaponExcellent2 FROM CharacterSkin WHERE Name = '%s'", lpMsg->name) && gQueryManager.Fetch())
	{
		gQueryManager.GetAsString("SetKey", pMsg.selection.setKey, sizeof(pMsg.selection.setKey));

		pMsg.selection.setLevel = (BYTE)gQueryManager.GetAsInteger("SetLevel");

		pMsg.selection.setGlow = (BYTE)gQueryManager.GetAsInteger("SetGlow");

		gQueryManager.GetAsString("WingKey", pMsg.selection.wingKey, sizeof(pMsg.selection.wingKey));

		gQueryManager.GetAsString("PetKey", pMsg.selection.petKey, sizeof(pMsg.selection.petKey));

		gQueryManager.GetAsString("WeaponKey", pMsg.selection.weaponKey, sizeof(pMsg.selection.weaponKey));

		pMsg.selection.weaponLevel = (BYTE)gQueryManager.GetAsInteger("WeaponLevel");
		pMsg.selection.setExcellent = (BYTE)gQueryManager.GetAsInteger("SetExcellent");

		pMsg.selection.gameWeapon[0] = (WORD)gQueryManager.GetAsInteger("GameWeapon1");

		pMsg.selection.gameWeaponLevel[0] = (BYTE)gQueryManager.GetAsInteger("GameWeaponLevel1");

		pMsg.selection.gameWeaponExcellent[0] = (BYTE)gQueryManager.GetAsInteger("GameWeaponExcellent1");

		pMsg.selection.gameWeapon[1] = (WORD)gQueryManager.GetAsInteger("GameWeapon2");

		pMsg.selection.gameWeaponLevel[1] = (BYTE)gQueryManager.GetAsInteger("GameWeaponLevel2");

		pMsg.selection.gameWeaponExcellent[1] = (BYTE)gQueryManager.GetAsInteger("GameWeaponExcellent2");
	}

	gQueryManager.Close();

	if (gQueryManager.ExecResultQuery("SELECT SkinKey, Level, GlowMask FROM AccountSkin WHERE AccountID = '%s'", lpMsg->account))
	{
		while (gQueryManager.Fetch() && pMsg.unlocks < SKIN_DB_MAX_UNLOCKS)
		{
			SKIN_DB_UNLOCK info;

			memset(&info, 0, sizeof(info));

			gQueryManager.GetAsString("SkinKey", info.key, sizeof(info.key));

			info.level = (BYTE)gQueryManager.GetAsInteger("Level");

			info.glowMask = (DWORD)gQueryManager.GetAsInteger64("GlowMask");

			memcpy(&send[size], &info, sizeof(info));

			size += sizeof(info);

			pMsg.unlocks++;
		}
	}

	gQueryManager.Close();

	if (gQueryManager.ExecResultQuery("SELECT Code FROM AccountSkinCode WHERE AccountID = '%s'", lpMsg->account))
	{
		while (gQueryManager.Fetch() && pMsg.codes < SKIN_DB_MAX_CODES)
		{
			SKIN_DB_CODE info;

			memset(&info, 0, sizeof(info));

			gQueryManager.GetAsString("Code", info.code, sizeof(info.code));

			memcpy(&send[size], &info, sizeof(info));

			size += sizeof(info);

			pMsg.codes++;
		}
	}

	gQueryManager.Close();

	pMsg.header.set(0x08, 0x00, size);

	memcpy(send, &pMsg, sizeof(pMsg));

	gSocketManager.DataSend(index, send, size);
}

void CSkin::GDSkinUnlockSaveRecv(SDHP_SKIN_UNLOCK_SAVE_SEND* lpMsg)
{
	char account[11];

	char key[SKIN_DB_KEY_SIZE];

	TextField::Copy(account, lpMsg->account);

	TextField::Copy(key, lpMsg->unlock.key);

	// Un desbloqueo sólo mejora: el nivel más alto y la suma de los colores.
	gQueryManager.ExecUpdateQuery(
		"INSERT INTO AccountSkin (AccountID, SkinKey, Level, GlowMask) VALUES ('%s', '%s', %d, %u) "
		"ON DUPLICATE KEY UPDATE Level = GREATEST(Level, VALUES(Level)), GlowMask = GlowMask | VALUES(GlowMask)",
		account, key, (int)lpMsg->unlock.level, (unsigned int)lpMsg->unlock.glowMask);

	gQueryManager.Close();
}

void CSkin::GDSkinSelectSaveRecv(SDHP_SKIN_SELECT_SAVE_SEND* lpMsg)
{
	char name[11];

	char setKey[SKIN_DB_KEY_SIZE];

	char wingKey[SKIN_DB_KEY_SIZE];

	char petKey[SKIN_DB_KEY_SIZE];

	char weaponKey[SKIN_DB_KEY_SIZE];

	TextField::Copy(name, lpMsg->name);

	TextField::Copy(setKey, lpMsg->selection.setKey);

	TextField::Copy(wingKey, lpMsg->selection.wingKey);

	TextField::Copy(petKey, lpMsg->selection.petKey);

	TextField::Copy(weaponKey, lpMsg->selection.weaponKey);

	gQueryManager.ExecUpdateQuery(
		"INSERT INTO CharacterSkin (Name, SetKey, SetLevel, SetGlow, WingKey, PetKey, WeaponKey, WeaponLevel, SetExcellent, "
		"GameWeapon1, GameWeaponLevel1, GameWeaponExcellent1, GameWeapon2, GameWeaponLevel2, GameWeaponExcellent2) "
		"VALUES ('%s', '%s', %d, %d, '%s', '%s', '%s', %d, %d, %d, %d, %d, %d, %d, %d) "
		"ON DUPLICATE KEY UPDATE SetKey = VALUES(SetKey), SetLevel = VALUES(SetLevel), SetGlow = VALUES(SetGlow), "
		"WingKey = VALUES(WingKey), PetKey = VALUES(PetKey), WeaponKey = VALUES(WeaponKey), WeaponLevel = VALUES(WeaponLevel), "
		"SetExcellent = VALUES(SetExcellent), GameWeapon1 = VALUES(GameWeapon1), GameWeaponLevel1 = VALUES(GameWeaponLevel1), "
		"GameWeaponExcellent1 = VALUES(GameWeaponExcellent1), GameWeapon2 = VALUES(GameWeapon2), "
		"GameWeaponLevel2 = VALUES(GameWeaponLevel2), GameWeaponExcellent2 = VALUES(GameWeaponExcellent2)",
		name, setKey, (int)lpMsg->selection.setLevel, (int)lpMsg->selection.setGlow, wingKey, petKey, weaponKey,
		(int)lpMsg->selection.weaponLevel, (int)lpMsg->selection.setExcellent,
		(int)lpMsg->selection.gameWeapon[0], (int)lpMsg->selection.gameWeaponLevel[0], (int)lpMsg->selection.gameWeaponExcellent[0],
		(int)lpMsg->selection.gameWeapon[1], (int)lpMsg->selection.gameWeaponLevel[1], (int)lpMsg->selection.gameWeaponExcellent[1]);

	gQueryManager.Close();
}

void CSkin::GDSkinCodeSaveRecv(SDHP_SKIN_CODE_SAVE_SEND* lpMsg)
{
	char account[11];

	char code[SKIN_DB_KEY_SIZE];

	TextField::Copy(account, lpMsg->account);

	TextField::Copy(code, lpMsg->code.code);

	gQueryManager.ExecUpdateQuery("INSERT IGNORE INTO AccountSkinCode (AccountID, Code) VALUES ('%s', '%s')", account, code);

	gQueryManager.Close();
}
