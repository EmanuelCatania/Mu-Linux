#include "stdafx.h"
#include "AllowableIpList.h"
#include "BadSyntax.h"
#include "DataServerProtocol.h"
#include "GuildManager.h"
#include "Skin.h"
#include "MuServerInfo.h"
#include "Friend.h"
#include "PetItem.h"
#include "../Common/MuVersion.h"
#include "DataServerProtocol.h"
#include "MiniDump.h"
#include "QueryManager.h"
#include "ServerDisplayer.h"
#include "SocketManager.h"
#include "Util.h"

int main()
{
	setlocale(LC_ALL, "C");

	CMiniDump::Start();

	gServerDisplayer.Init(nullptr);

	WSADATA wsa {};

	if (WSAStartup(MAKEWORD(2, 2), &wsa) == 0)
	{
#ifndef MYSQL
		char DataBaseODBC[64] = { 0 };
		char DataBaseUser[32] = { 0 };
		char DataBasePass[32] = { 0 };

		GetPrivateProfileString("DataBaseInfo", "DataBaseODBC", "", DataBaseODBC, sizeof(DataBaseODBC), "./DataServer.ini");
		GetPrivateProfileString("DataBaseInfo", "DataBaseUser", "", DataBaseUser, sizeof(DataBaseUser), "./DataServer.ini");
		GetPrivateProfileString("DataBaseInfo", "DataBasePass", "", DataBasePass, sizeof(DataBasePass), "./DataServer.ini");
#else
		char DataBaseHost[64] = { 0 };
		WORD DataBasePort = 3306;
		char DataBaseUser[32] = { 0 };
		char DataBasePass[32] = { 0 };
		char DataBaseName[32] = { 0 };

		GetPrivateProfileString("DataBaseInfo", "DataBaseHost", "", DataBaseHost, sizeof(DataBaseHost), "./DataServer.ini");
		DataBasePort = GetPrivateProfileInt("DataBaseInfo", "DataBasePort", 3306, "./DataServer.ini");
		GetPrivateProfileString("DataBaseInfo", "DataBaseUser", "", DataBaseUser, sizeof(DataBaseUser), "./DataServer.ini");
		GetPrivateProfileString("DataBaseInfo", "DataBasePass", "", DataBasePass, sizeof(DataBasePass), "./DataServer.ini");
		GetPrivateProfileString("DataBaseInfo", "DataBaseName", "", DataBaseName, sizeof(DataBaseName), "./DataServer.ini");
#endif

		WORD DS_TCP_Port = GetPrivateProfileInt("DataServerInfo", "DS_TCP_Port", 55960, "./DataServer.ini");

#ifndef MYSQL
		if (gQueryManager.Connect(DataBaseODBC, DataBaseUser, DataBasePass) == false)
#else
		if (gQueryManager.Init(DataBaseHost, DataBasePort, DataBaseUser, DataBasePass, DataBaseName) == false)
#endif
		{
			LogAdd(LOG_RED, "Could not connect to database");
		}
		else
		{
			// Antes de escuchar: el accept consulta la lista.
			gAllowableIpList.Load("AllowableIpList.txt");

			gBadSyntax.Load("BadSyntax.txt");

			// Precargar los gremios ANTES de abrir el puerto: si el socket escucha
			// primero, un cliente que conecta en ese instante consulta datos de
			// gremio que todavia no se cargaron.
			gGuildManager.Init();

			// Skins (0.97.51): sus tablas, si la base todavía no las tiene.
			gSkin.CreateTables();

#if MU_VERSION >= MU_VERSION_098
			// Inventario de 108 slots (tienda personal).
			DataServerMigrateInventory();
#endif

#if MU_VERSION >= MU_VERSION_099
			// Stat Liderazgo (0.99): columna en Character y DefaultClassType.
			DataServerMigrateLeadership();

			// Baúl temporal (0.99): columnas de vencimiento en ExtWarehouse y
			// borrado de los que vencieron con el server apagado.
			DataServerMigrateTempWarehouse();

			// Mascotas del Dark Lord (0.99): nivel y experiencia por serial.
			PetItemCreateTable();
#endif

			// Versión de MU de este server, para la web y el editor (0.98).
			MuServerInfo::Write();

#if MU_VERSION >= MU_VERSION_098
			// Amigos y correo (0.98): sus tablas y las cartas vencidas.
			gFriend.Init("./DataServer.ini");
#endif
			RankingDuelCreateTable();

			if (gSocketManager.Start(DS_TCP_Port) == false)
			{
				gQueryManager.Disconnect();
			}
		}
	}
	else
	{
		LogAdd(LOG_RED, "WSAStartup() failed with error: %d", WSAGetLastError());
	}

	while (true)
	{
		Sleep(1);
	}

	CMiniDump::Clean();

	return 0;
}
