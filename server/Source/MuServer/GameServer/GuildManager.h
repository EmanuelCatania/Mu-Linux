#pragma once

#define MAX_GUILD_MEMBER 40

enum eGuildStatus
{
	GUILD_STATUS_NONE = -1,
	GUILD_STATUS_MEMBER = 0,
	GUILD_STATUS_BATTLE_MASTER = 32, // 0.99
	GUILD_STATUS_SUB_MASTER = 64, // 0.99
	GUILD_STATUS_MASTER = 128,
};

enum eGuildWarState
{
	GUILD_WAR_STATE_NONE = 0,
	GUILD_WAR_STATE_DECLARE = 1,
	GUILD_WAR_STATE_ACTIVE = 2,
};

enum eGuildWarType
{
	GUILD_WAR_TYPE_NORMAL = 0,
	GUILD_WAR_TYPE_SOCCER = 1,
};

struct GUILD_MEMBER_INFO
{
	void Clear()
	{
		memset(this->Name, 0, sizeof(this->Name));
		this->Index = -1;
		this->Use = false;
		this->Server = -1;
		this->GuildStatus = GUILD_STATUS_NONE;
	}

	char Name[CHARACTER_NAME_BUFFER];
	short Index;
	bool Use;
	char Server;
	BYTE GuildStatus;
};

struct GUILD_INFO
{
	GUILD_INFO()
	{
		this->Clear();
	}

	void Clear()
	{
		this->Number = 0;
		this->TargetGuildNode = NULL;
		this->WarDeclareState = 0;
		this->WarState = GUILD_WAR_STATE_NONE;
		this->WarType = GUILD_WAR_TYPE_NORMAL;
		this->BattleGroundIndex = 0;
		this->BattleTeamCode = 0;
		this->PlayScore = 0;
		this->GuildScore = 0;

		this->Union = 0;

		this->Rival = 0;

		memset(this->UnionName, 0, sizeof(this->UnionName));

		memset(this->RivalName, 0, sizeof(this->RivalName));

		this->UnionGuilds.clear();

		memset(this->Name, 0, sizeof(this->Name));

		memset(this->Mark, 0, sizeof(this->Mark));

		memset(this->Notice, 0, sizeof(this->Notice));

		for (int n = 0; n < MAX_GUILD_MEMBER; n++)
		{
			this->Members[n].Clear();
		}
	}

	BYTE GetMemberCount()
	{
		BYTE count = 0;

		for (int n = 0; n < MAX_GUILD_MEMBER; n++)
		{
			if (this->Members[n].Use)
			{
				count++;
			}
		}

		return count;
	}

	int Number;
	int Union; // 0.99: número del guild cabeza de la alianza (0 = sin alianza)
	int Rival; // 0.99: número del guild hostil de la alianza (0 = ninguno)
	char UnionName[GUILD_NAME_BUFFER];
	char RivalName[GUILD_NAME_BUFFER];
	std::vector<std::string> UnionGuilds; // 0.99: los guilds de la alianza, la cabeza primera
	char Name[GUILD_NAME_BUFFER];
	BYTE Mark[32];
	int GuildScore;
	char Notice[CHAT_MESSAGE_SIZE];
	GUILD_INFO* TargetGuildNode;
	BYTE WarDeclareState;
	BYTE WarState;
	BYTE WarType;
	BYTE BattleGroundIndex;
	BYTE BattleTeamCode;
	BYTE PlayScore;
	GUILD_MEMBER_INFO Members[MAX_GUILD_MEMBER];
};

class CGuildManager
{
public:

	CGuildManager();

	~CGuildManager();

	void AllDelete();

	GUILD_INFO* SearchGuild(char* GuildName);

	GUILD_INFO* AddGuild(int GuildNumber, char* GuildName, BYTE* Mark, char* GuildMaster, int score);

	bool DeleteGuild(char* GuildName);

	GUILD_INFO* AddMember(GUILD_INFO* lpGuild, char* Name, int aIndex, int status, int server);

	GUILD_INFO* AddMember(char* GuildName, char* Name, int aIndex, int status, int server);

	bool DelMember(char* GuildName, char* Name);

	bool ConnectUser(GUILD_INFO* lpGuild, char* GuildName, char* Name, int aIndex, int status, int server);

	bool CloseMember(char* GuildName, char* Name);

	bool SetServer(char* GuildName, char* Name, int server);

private:

	std::vector<GUILD_INFO*> vGuildList;
};

extern CGuildManager gGuildManager;