#include "stdafx.h"
#include "MuServerInfo.h"
#include "QueryManager.h"
#include "../Common/MuVersion.h"

void MuServerInfo::Write()
{
	gQueryManager.ExecUpdateQuery(
		"CREATE TABLE IF NOT EXISTS `MuServerInfo` ("
		"`Id` tinyint unsigned NOT NULL,"
		"`MuVersion` int unsigned NOT NULL,"
		"`MuVersionName` varchar(16) NOT NULL,"
		"`Updated` datetime NOT NULL,"
		"PRIMARY KEY (`Id`)"
		") ENGINE=InnoDB DEFAULT CHARSET=utf8mb4");

	gQueryManager.Close();

	gQueryManager.ExecUpdateQuery("REPLACE INTO `MuServerInfo` (`Id`, `MuVersion`, `MuVersionName`, `Updated`) VALUES (1, %d, '%s', NOW())", MU_VERSION, MU_VERSION_NAME);

	gQueryManager.Close();
}
