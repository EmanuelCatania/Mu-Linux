#include "stdafx.h"
#include "GuildManager.h"
#include "Guild.h"
#include "QueryManager.h"
#include "Util.h"

#include <algorithm>

CGuildManager gGuildManager;

CGuildManager::CGuildManager()
{
	this->vGuildList.clear();
}

CGuildManager::~CGuildManager()
{
	this->AllDelete();
}

void CGuildManager::AllDelete()
{
	for (std::vector<GUILD_INFO*>::iterator it = this->vGuildList.begin(); it != this->vGuildList.end(); it++)
	{
		delete (*it);
	}

	this->vGuildList.clear();
}

void CGuildManager::Init()
{
	this->vGuildList.clear();

#if MU_VERSION >= MU_VERSION_099

	// Las columnas de alianza tienen que existir antes de leer la tabla.
	this->MigrateRelations();

#endif

#ifndef MYSQL
	if (gQueryManager.ExecQuery("SELECT * FROM Guild") != false)
#else
	if (gQueryManager.ExecResultQuery("SELECT * FROM Guild") != false)
#endif
	{
		GUILD_INFO* GuildInfo;

	#ifndef MYSQL
		while (gQueryManager.Fetch() != SQL_NO_DATA)
	#else
		while (gQueryManager.Fetch() != false)
	#endif
		{
			GuildInfo = new GUILD_INFO();

			gQueryManager.GetAsString("G_Name", GuildInfo->szName, sizeof(GuildInfo->szName));

			gQueryManager.GetAsBinary("G_Mark", GuildInfo->arMark, sizeof(GuildInfo->arMark));

			GuildInfo->dwScore = gQueryManager.GetAsInteger("G_Score");

			gQueryManager.GetAsString("G_Master", GuildInfo->szMaster, sizeof(GuildInfo->szMaster));

			gQueryManager.GetAsString("G_Notice", GuildInfo->szNotice, sizeof(GuildInfo->szNotice));

			GuildInfo->dwNumber = gQueryManager.GetAsInteger("Number");

#if MU_VERSION >= MU_VERSION_099

			GuildInfo->dwUnion = gQueryManager.GetAsInteger("G_Union");

			GuildInfo->dwRival = gQueryManager.GetAsInteger("G_Rival");

#endif

			this->vGuildList.push_back(GuildInfo);
		}
	}

	gQueryManager.Close();

#ifndef MYSQL
	if (gQueryManager.ExecQuery("SELECT * FROM GuildMember") != false)
#else
	if (gQueryManager.ExecResultQuery("SELECT * FROM GuildMember") != false)
#endif
	{
	#ifndef MYSQL
		while (gQueryManager.Fetch() != SQL_NO_DATA)
	#else
		while (gQueryManager.Fetch() != false)
	#endif
		{
			char GuildName[GUILD_NAME_BUFFER] = { 0 };

			GUILD_MEMBER_INFO GuildMemberInfo;

			GuildMemberInfo.Clear();

			gQueryManager.GetAsString("Name", GuildMemberInfo.szGuildMember, sizeof(GuildMemberInfo.szGuildMember));

			gQueryManager.GetAsString("G_Name", GuildName, sizeof(GuildName));

			GuildMemberInfo.btStatus = gQueryManager.GetAsInteger("G_Status");

			GUILD_INFO* lpGuildInfo = this->GetGuildInfo(GuildName);

			if (lpGuildInfo != 0)
			{
				if (TextName::Equals(lpGuildInfo->szMaster, GuildMemberInfo.szGuildMember))
				{
					lpGuildInfo->arGuildMember[0] = GuildMemberInfo;
				}
				else
				{
					for (int n = 1; n < MAX_GUILD_MEMBER; n++)
					{
						if (lpGuildInfo->arGuildMember[n].IsEmpty() != false)
						{
							lpGuildInfo->arGuildMember[n] = GuildMemberInfo;

							break;
						}
					}
				}
			}
		}
	}

	gQueryManager.Close();
}

GUILD_INFO* CGuildManager::GetGuildInfo(char* szName)
{
	for (std::vector<GUILD_INFO*>::iterator it = this->vGuildList.begin(); it != this->vGuildList.end(); it++)
	{
		if ((*it)->szName[0] == szName[0])
		{
			if (TextName::Equals((*it)->szName, szName))
			{
				return (*it);
			}
		}
	}

	return 0;
}

GUILD_INFO* CGuildManager::GetGuildInfo(DWORD dwNumber)
{
	for (std::vector<GUILD_INFO*>::iterator it = this->vGuildList.begin(); it != this->vGuildList.end(); it++)
	{
		if ((*it)->dwNumber == dwNumber)
		{
			return (*it);
		}
	}

	return 0;
}

GUILD_INFO* CGuildManager::GetMemberGuildInfo(char* szGuildMember)
{
	for (std::vector<GUILD_INFO*>::iterator it = this->vGuildList.begin(); it != this->vGuildList.end(); it++)
	{
		for (int n = 0; n < MAX_GUILD_MEMBER; n++)
		{
			if ((*it)->arGuildMember[n].szGuildMember[0] == szGuildMember[0])
			{
				if (TextName::Equals((*it)->arGuildMember[n].szGuildMember, szGuildMember))
				{
					return (*it);
				}
			}
		}
	}

	return 0;
}

GUILD_MEMBER_INFO* CGuildManager::GetGuildMemberInfo(char* szGuildMember)
{
	for (std::vector<GUILD_INFO*>::iterator it = this->vGuildList.begin(); it != this->vGuildList.end(); it++)
	{
		for (int n = 0; n < MAX_GUILD_MEMBER; n++)
		{
			if ((*it)->arGuildMember[n].szGuildMember[0] == szGuildMember[0])
			{
				if (TextName::Equals((*it)->arGuildMember[n].szGuildMember, szGuildMember))
				{
					return &(*it)->arGuildMember[n];
				}
			}
		}
	}

	return 0;
}

void CGuildManager::ConnectMember(char* szGuildMember, WORD btServer)
{
	GUILD_MEMBER_INFO* lpGuildMemberInfo = this->GetGuildMemberInfo(szGuildMember);

	if (lpGuildMemberInfo != 0)
	{
		lpGuildMemberInfo->btServer = btServer;
	}
}

void CGuildManager::DisconnectMember(char* szGuildMember)
{
	GUILD_MEMBER_INFO* lpGuildMemberInfo = this->GetGuildMemberInfo(szGuildMember);

	if (lpGuildMemberInfo != 0)
	{
		lpGuildMemberInfo->btServer = 0xFFFF;
	}
}

BYTE CGuildManager::AddGuild(int index, char* szGuildName, char* szMasterName, BYTE* lpMark)
{
	GUILD_INFO* lpGuildInfo = this->GetGuildInfo(szGuildName);

	if (lpGuildInfo != 0)
	{
		return 0;
	}

	if (TextName::IsValid(szGuildName, strlen(szGuildName), GUILD_NAME_CLUSTERS, EnableSpecialCharacters != 0) == false)
	{
		return 5;
	}

#ifndef MYSQL
	if (gQueryManager.ExecQuery("WZ_GuildCreate '%s','%s'", szGuildName, szMasterName) == false || gQueryManager.Fetch() == SQL_NO_DATA)
#else
	if (gQueryManager.ExecResultQuery("CALL WZ_GuildCreate('%s', '%s')", szGuildName, szMasterName) == false || gQueryManager.Fetch() == false)
#endif
	{
		gQueryManager.Close();

		return 6;
	}
	else
	{
	#ifndef MYSQL
		int result = gQueryManager.GetResult(0);
	#else
		int result = gQueryManager.GetAsInteger("Result");
	#endif

		if (result == 1)
		{
			gQueryManager.Close();

		#ifndef MYSQL

			gQueryManager.BindParameterAsBinary(1, lpMark, 32);

			gQueryManager.ExecQuery("UPDATE Guild SET G_Mark=? WHERE G_Name='%s'", szGuildName);

		#else

			gQueryManager.PrepareQuery("UPDATE Guild SET G_Mark=? WHERE G_Name='%s'", szGuildName);

			gQueryManager.SetAsBinary(1, lpMark, 32);

			gQueryManager.ExecPreparedUpdateQuery();

		#endif

			gQueryManager.Close();

		#ifndef MYSQL

			gQueryManager.ExecQuery("UPDATE GuildMember SET G_Status=%d WHERE Name='%s'", 0x80, szMasterName);

		#else

			gQueryManager.ExecUpdateQuery("UPDATE GuildMember SET G_Status=%d WHERE Name='%s'", 0x80, szMasterName);

		#endif

			gQueryManager.Close();

			GUILD_INFO* GuildInfo = new GUILD_INFO();

		#ifndef MYSQL

			gQueryManager.ExecQuery("SELECT Number FROM Guild WHERE G_Name='%s'", szGuildName);

		#else

			gQueryManager.ExecResultQuery("SELECT Number FROM Guild WHERE G_Name='%s'", szGuildName);

		#endif

			gQueryManager.Fetch();

			GuildInfo->dwNumber = gQueryManager.GetAsInteger("Number");

			gQueryManager.Close();

			TextField::CopyString(GuildInfo->szName, szGuildName);

			TextField::CopyString(GuildInfo->szMaster, szMasterName);

			memcpy(GuildInfo->arMark, lpMark, sizeof(GuildInfo->arMark));

			TextField::CopyString(GuildInfo->arGuildMember[0].szGuildMember, szMasterName);

			GuildInfo->arGuildMember[0].btStatus = 0x80;

			GuildInfo->arGuildMember[0].btServer = 0xFFFF;

			this->vGuildList.push_back(GuildInfo);

			return 1;
		}
		else
		{
			gQueryManager.Close();

			return result;
		}
	}
}

BYTE CGuildManager::DelGuild(int index, char* szGuildName)
{
	GUILD_INFO* lpGuildInfo = this->GetGuildInfo(szGuildName);

	if (lpGuildInfo == 0)
	{
		return 3;
	}

#ifndef MYSQL
	if (gQueryManager.ExecQuery("WZ_SetGuildDelete '%s'", szGuildName) == false || gQueryManager.Fetch() == SQL_NO_DATA)
	#else
	if (gQueryManager.ExecResultQuery("CALL WZ_SetGuildDelete('%s')", szGuildName) == false || gQueryManager.Fetch() == false)
	#endif
	{
		gQueryManager.Close();

		return 3;
	}
	else
	{
	#ifndef MYSQL

		int result = gQueryManager.GetResult(0);

	#else

		int result = gQueryManager.GetAsInteger("Result");

	#endif

		gQueryManager.Close();

		if (result == 1)
		{
			lpGuildInfo->Clear();
		}

		return result;
	}
}

BYTE CGuildManager::AddGuildMember(int index, char* szGuildName, char* szGuildMember, BYTE btStatus, WORD btServer)
{
	GUILD_INFO* lpGuildInfo = this->GetGuildInfo(szGuildName);

	if (lpGuildInfo == 0)
	{
		return 0;
	}

	if (this->GetGuildMemberInfo(szGuildMember) != 0)
	{
		return 3;
	}

#ifndef MYSQL
	if (gQueryManager.ExecQuery("INSERT INTO GuildMember (Name,G_Name,G_Status) VALUES ('%s','%s',%d)", szGuildMember, szGuildName, btStatus) == false)
#else
	if (gQueryManager.ExecUpdateQuery("INSERT INTO GuildMember (Name, G_Name, G_Status) VALUES ('%s', '%s', %d)", szGuildMember, szGuildName, btStatus) == false)
#endif
	{
		gQueryManager.Close();

		return 5;
	}
	else
	{
		gQueryManager.Close();

		GUILD_MEMBER_INFO GuildMemberInfo;

		GuildMemberInfo.Clear();

		TextField::CopyString(GuildMemberInfo.szGuildMember, szGuildMember);

		GuildMemberInfo.btStatus = btStatus;

		GuildMemberInfo.btServer = btServer;

		for (int n = 1; n < MAX_GUILD_MEMBER; n++)
		{
			if (lpGuildInfo->arGuildMember[n].IsEmpty() != false)
			{
				lpGuildInfo->arGuildMember[n] = GuildMemberInfo;

				return 1;
			}
		}

		return 2;
	}
}

BYTE CGuildManager::DelGuildMember(int index, char* szGuildMember)
{
	GUILD_MEMBER_INFO* lpGuildMemberInfo = this->GetGuildMemberInfo(szGuildMember);

	if (lpGuildMemberInfo == 0)
	{
		return 3;
	}

#ifndef MYSQL

	gQueryManager.ExecQuery("DELETE FROM GuildMember WHERE Name='%s'", szGuildMember);

#else

	gQueryManager.ExecUpdateQuery("DELETE FROM GuildMember WHERE Name='%s'", szGuildMember);

#endif

	gQueryManager.Close();

	lpGuildMemberInfo->Clear();

	return 1;
}

BYTE CGuildManager::SetGuildScore(char* szGuildName, DWORD dwScore)
{
	GUILD_INFO* lpGuildInfo = this->GetGuildInfo(szGuildName);

	if (lpGuildInfo == 0)
	{
		return 0;
	}

#ifndef MYSQL
	if (gQueryManager.ExecQuery("UPDATE Guild SET G_Score=%d WHERE G_Name='%s'", dwScore, szGuildName) == false)
#else
	if (gQueryManager.ExecUpdateQuery("UPDATE Guild SET G_Score=%d WHERE G_Name='%s'", dwScore, szGuildName) == false)
#endif
	{
		gQueryManager.Close();

		return 0;
	}
	else
	{
		gQueryManager.Close();

		lpGuildInfo->dwScore = dwScore;

		return 1;
	}
}

BYTE CGuildManager::SetGuildNotice(char* szGuildName, char* szNotice)
{
	GUILD_INFO* lpGuildInfo = this->GetGuildInfo(szGuildName);

	if (lpGuildInfo == 0)
	{
		return 0;
	}

#ifndef MYSQL

	gQueryManager.BindParameterAsString(1, szNotice, sizeof(lpGuildInfo->szNotice));

	if (gQueryManager.ExecQuery("UPDATE Guild SET G_Notice=? WHERE G_Name='%s'", szGuildName) == false)
#else

	gQueryManager.PrepareQuery("UPDATE Guild SET G_Notice=? WHERE G_Name='%s'", szGuildName);

	gQueryManager.SetAsString(1, szNotice, sizeof(lpGuildInfo->szNotice));

	if (gQueryManager.ExecPreparedUpdateQuery() == false)
#endif
	{
		gQueryManager.Close();

		return 0;
	}
	else
	{
		gQueryManager.Close();

		TextField::CopyString(lpGuildInfo->szNotice, szNotice);

		return 1;
	}
}


#if MU_VERSION >= MU_VERSION_099

// --------------------------------------------------------------------------
// 0.99: cargos, alianza y guild hostil.
//
// En la base no hay tabla aparte (igual que Webzen): Guild.G_Union guarda el
// número del guild cabeza de la alianza (la cabeza se apunta a sí misma) y
// Guild.G_Rival el número del guild hostil, siempre mutuo.  La hostilidad sólo
// se declara entre cabezas o guilds sueltos y vale para toda la alianza.
// --------------------------------------------------------------------------

void CGuildManager::MigrateRelations()
{
#ifdef MYSQL

	// Consultas literales: el QueryManager no deja nombres de tabla con %s.
	struct Migration { const char* check; const char* alter; };

	static const Migration kColumns[] =
	{
		{
			"SELECT 1 AS found FROM information_schema.COLUMNS WHERE TABLE_SCHEMA = DATABASE() AND TABLE_NAME = 'Guild' AND COLUMN_NAME = 'G_Type'",
			"ALTER TABLE `Guild` ADD COLUMN `G_Type` INT NOT NULL DEFAULT 0",
		},
		{
			"SELECT 1 AS found FROM information_schema.COLUMNS WHERE TABLE_SCHEMA = DATABASE() AND TABLE_NAME = 'Guild' AND COLUMN_NAME = 'G_Union'",
			"ALTER TABLE `Guild` ADD COLUMN `G_Union` INT UNSIGNED NOT NULL DEFAULT 0",
		},
		{
			"SELECT 1 AS found FROM information_schema.COLUMNS WHERE TABLE_SCHEMA = DATABASE() AND TABLE_NAME = 'Guild' AND COLUMN_NAME = 'G_Rival'",
			"ALTER TABLE `Guild` ADD COLUMN `G_Rival` INT UNSIGNED NOT NULL DEFAULT 0",
		},
	};

	for (const Migration& column : kColumns)
	{
		bool found = (gQueryManager.ExecResultQuery(column.check) && gQueryManager.Fetch());

		gQueryManager.Close();

		if (!found)
		{
			gQueryManager.ExecUpdateQuery(column.alter);

			gQueryManager.Close();
		}
	}

#endif
}

DWORD CGuildManager::UnionHead(GUILD_INFO* lpGuildInfo)
{
	return ((lpGuildInfo->dwUnion != 0) ? lpGuildInfo->dwUnion : lpGuildInfo->dwNumber);
}

int CGuildManager::UnionCount(DWORD dwHead)
{
	int count = 0;

	if (dwHead == 0)
	{
		return 0;
	}

	for (std::vector<GUILD_INFO*>::iterator it = this->vGuildList.begin(); it != this->vGuildList.end(); it++)
	{
		if ((*it)->dwNumber != 0 && (*it)->dwUnion == dwHead)
		{
			count++;
		}
	}

	return count;
}

DWORD CGuildManager::EffectiveRival(GUILD_INFO* lpGuildInfo)
{
	// El hostil de un guild es el de la cabeza de su alianza.
	GUILD_INFO* lpHead = ((lpGuildInfo->dwUnion != 0) ? this->GetGuildInfo(lpGuildInfo->dwUnion) : lpGuildInfo);

	return ((lpHead != 0) ? lpHead->dwRival : 0);
}

void CGuildManager::CollectUnion(DWORD dwHead, std::vector<DWORD>* affected)
{
	// El guild y, si encabeza una alianza, todos los que la integran.
	if (dwHead == 0)
	{
		return;
	}

	for (std::vector<GUILD_INFO*>::iterator it = this->vGuildList.begin(); it != this->vGuildList.end(); it++)
	{
		if ((*it)->dwNumber != 0 && ((*it)->dwNumber == dwHead || (*it)->dwUnion == dwHead))
		{
			if (std::find(affected->begin(), affected->end(), (*it)->dwNumber) == affected->end())
			{
				affected->push_back((*it)->dwNumber);
			}
		}
	}
}

bool CGuildManager::SaveRelations(GUILD_INFO* lpGuildInfo)
{
#ifndef MYSQL
	bool result = gQueryManager.ExecQuery("UPDATE Guild SET G_Union=%d, G_Rival=%d WHERE Number=%d", lpGuildInfo->dwUnion, lpGuildInfo->dwRival, lpGuildInfo->dwNumber);
#else
	bool result = gQueryManager.ExecUpdateQuery("UPDATE Guild SET G_Union=%d, G_Rival=%d WHERE Number=%d", lpGuildInfo->dwUnion, lpGuildInfo->dwRival, lpGuildInfo->dwNumber);
#endif

	gQueryManager.Close();

	return result;
}

BYTE CGuildManager::SetMemberStatus(char* szGuildName, char* szGuildMember, BYTE btStatus)
{
	GUILD_INFO* lpGuildInfo = this->GetGuildInfo(szGuildName);

	GUILD_MEMBER_INFO* lpGuildMemberInfo = this->GetGuildMemberInfo(szGuildMember);

	// El cargo sólo se toca dentro del propio guild (Webzen no lo miraba).
	if (lpGuildInfo == 0 || lpGuildMemberInfo == 0 || this->GetMemberGuildInfo(szGuildMember) != lpGuildInfo)
	{
		return 0;
	}

#ifndef MYSQL
	if (gQueryManager.ExecQuery("UPDATE GuildMember SET G_Status=%d WHERE Name='%s'", btStatus, szGuildMember) == false)
#else
	if (gQueryManager.ExecUpdateQuery("UPDATE GuildMember SET G_Status=%d WHERE Name='%s'", btStatus, szGuildMember) == false)
#endif
	{
		gQueryManager.Close();

		return 0;
	}

	gQueryManager.Close();

	lpGuildMemberInfo->btStatus = btStatus;

	return 1;
}

BYTE CGuildManager::SetRelation(BYTE relation, BYTE request, DWORD dwGuildA, DWORD dwGuildB, int maxCount, std::vector<DWORD>* affected)
{
	GUILD_INFO* lpA = ((dwGuildA != 0) ? this->GetGuildInfo(dwGuildA) : 0);

	GUILD_INFO* lpB = ((dwGuildB != 0) ? this->GetGuildInfo(dwGuildB) : 0);

	if (lpA == 0)
	{
		return 0;
	}

	if (relation == 1 && request == 2)
	{
		// Salir de la alianza.  La cabeza no se va: expulsa.
		if (lpA->dwUnion == 0)
		{
			return 0x19;
		}

		if (lpA->dwUnion == lpA->dwNumber)
		{
			return 0x1B;
		}

		GUILD_INFO* lpHead = this->GetGuildInfo(lpA->dwUnion);

		lpA->dwUnion = 0;

		this->SaveRelations(lpA);

		affected->push_back(lpA->dwNumber);

		if (lpHead != 0)
		{
			// Una alianza de un solo guild se disuelve sola.
			if (this->UnionCount(lpHead->dwNumber) <= 1)
			{
				lpHead->dwUnion = 0;

				this->SaveRelations(lpHead);
			}

			this->CollectUnion(lpHead->dwNumber, affected);
		}

		return 1;
	}

	if (lpB == 0 || lpA == lpB)
	{
		return 0;
	}

	if (relation == 1 && request == 1)
	{
		// A entra a la alianza de B, que es (o pasa a ser) la cabeza.
		if (lpA->dwUnion != 0)
		{
			return 0x17;
		}

		if (this->EffectiveRival(lpB) == lpA->dwNumber)
		{
			return 0x16;
		}

		if (lpA->dwRival != 0)
		{
			return 0x18;
		}

		if (lpB->dwUnion != 0 && lpB->dwUnion != lpB->dwNumber)
		{
			return 0x1B;
		}

		if (((lpB->dwUnion != 0) ? this->UnionCount(lpB->dwNumber) : 1) >= maxCount)
		{
			return 0x1E;
		}

		lpB->dwUnion = lpB->dwNumber;

		lpA->dwUnion = lpB->dwNumber;

		this->SaveRelations(lpB);

		this->SaveRelations(lpA);

		this->CollectUnion(lpB->dwNumber, affected);

		return 1;
	}

	if (relation == 1 && request == 3)
	{
		// La cabeza A expulsa a B.
		if (lpA->dwUnion == 0)
		{
			return 0x19;
		}

		if (lpA->dwUnion != lpA->dwNumber)
		{
			return 0x11;
		}

		if (lpB->dwUnion != lpA->dwNumber)
		{
			return 0x19;
		}

		lpB->dwUnion = 0;

		this->SaveRelations(lpB);

		if (this->UnionCount(lpA->dwNumber) <= 1)
		{
			lpA->dwUnion = 0;

			this->SaveRelations(lpA);
		}

		affected->push_back(lpB->dwNumber);

		this->CollectUnion(lpA->dwNumber, affected);

		return 1;
	}

	if (relation == 2)
	{
		// La hostilidad es de la alianza: la maneja la cabeza.
		if ((lpA->dwUnion != 0 && lpA->dwUnion != lpA->dwNumber) || (lpB->dwUnion != 0 && lpB->dwUnion != lpB->dwNumber))
		{
			return 0x1B;
		}

		if (request == 1)
		{
			if (lpA->dwRival != 0 || lpB->dwRival != 0)
			{
				return 0x18;
			}

			lpA->dwRival = lpB->dwNumber;

			lpB->dwRival = lpA->dwNumber;
		}
		else if (request == 2)
		{
			if (lpA->dwRival == 0 || lpB->dwRival == 0)
			{
				return 0x19;
			}

			if (lpA->dwRival != lpB->dwNumber || lpB->dwRival != lpA->dwNumber)
			{
				return 0x1C;
			}

			lpA->dwRival = 0;

			lpB->dwRival = 0;
		}
		else
		{
			return 0;
		}

		this->SaveRelations(lpA);

		this->SaveRelations(lpB);

		this->CollectUnion(lpA->dwNumber, affected);

		this->CollectUnion(lpB->dwNumber, affected);

		return 1;
	}

	return 0;
}

void CGuildManager::ClearRelations(GUILD_INFO* lpGuildInfo, std::vector<DWORD>* affected)
{
	// El guild se va a borrar: suelta al hostil y a la alianza.  Los números
	// que quedan en `affected` son los de los otros guilds, no el suyo.
	const DWORD dwNumber = lpGuildInfo->dwNumber;

	if (lpGuildInfo->dwRival != 0)
	{
		GUILD_INFO* lpRival = this->GetGuildInfo(lpGuildInfo->dwRival);

		if (lpRival != 0)
		{
			lpRival->dwRival = 0;

			this->SaveRelations(lpRival);

			this->CollectUnion(lpRival->dwNumber, affected);
		}

		lpGuildInfo->dwRival = 0;
	}

	if (lpGuildInfo->dwUnion == dwNumber)
	{
		// Era la cabeza: la alianza entera se disuelve.
		for (std::vector<GUILD_INFO*>::iterator it = this->vGuildList.begin(); it != this->vGuildList.end(); it++)
		{
			if ((*it)->dwNumber != 0 && (*it) != lpGuildInfo && (*it)->dwUnion == dwNumber)
			{
				(*it)->dwUnion = 0;

				this->SaveRelations(*it);

				affected->push_back((*it)->dwNumber);
			}
		}
	}
	else if (lpGuildInfo->dwUnion != 0)
	{
		GUILD_INFO* lpHead = this->GetGuildInfo(lpGuildInfo->dwUnion);

		lpGuildInfo->dwUnion = 0;

		if (lpHead != 0)
		{
			if (this->UnionCount(lpHead->dwNumber) <= 1)
			{
				lpHead->dwUnion = 0;

				this->SaveRelations(lpHead);
			}

			this->CollectUnion(lpHead->dwNumber, affected);
		}
	}

	lpGuildInfo->dwUnion = 0;

	affected->erase(std::remove(affected->begin(), affected->end(), dwNumber), affected->end());
}

#endif
