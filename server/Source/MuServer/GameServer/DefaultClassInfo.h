#pragma once

// 0.99: quinta clase, el Dark Lord.  Los archivos de datos siguen trayendo
// cuatro columnas de clase (DW DK FE MG); la del Dark Lord es una columna
// opcional con nombre al final de la fila, `DL=1` (ver ReadClassColumns).
#if MU_VERSION >= MU_VERSION_099
#define MAX_CLASS 5
#else
#define MAX_CLASS 4
#endif

// Columnas de clase fijas de los archivos de datos y de los paquetes que no
// cambiaron de forma.
#define MAX_CLASS_COLUMNS 4

enum eClassNumber
{
	CLASS_DW = 0,
	CLASS_DK = 1,
	CLASS_FE = 2,
	CLASS_MG = 3,
	CLASS_DL = 4,
};

enum eDBClassNumber
{
	DB_CLASS_DW = 0,
	DB_CLASS_SM = 1,
	DB_CLASS_DK = 16,
	DB_CLASS_BK = 17,
	DB_CLASS_FE = 32,
	DB_CLASS_ME = 33,
	DB_CLASS_MG = 48,
	DB_CLASS_DL = 64,
};

// Bits de OBJECTSTRUCT::ClassCode, lo que la cuenta puede crear (C1:DE).
#define CLASS_CODE_MAGIC_GLADIATOR 0x01
#define CLASS_CODE_DARK_LORD 0x04

struct DEFAULT_CLASS_INFO
{
	int Class;
	int Strength;
	int Dexterity;
	int Vitality;
	int Energy;
	int Leadership; // 0.99: columna con nombre `Lead=` al final de la fila
	float MaxLife;
	float MaxMana;
	float LevelLife;
	float LevelMana;
	float VitalityToLife;
	float EnergyToMana;
};

class CDefaultClassInfo
{
public:

	CDefaultClassInfo();

	~CDefaultClassInfo();

	void Init();

	void Load(const char* path);

	void SetInfo(DEFAULT_CLASS_INFO info);

	int GetCharacterDefaultStat(int Class, int stat);

public:

	DEFAULT_CLASS_INFO m_DefaultClassInfo[MAX_CLASS];
};

extern CDefaultClassInfo gDefaultClassInfo;

class CReadScript;

// Columnas de clase de una fila: las cuatro fijas y, al final de la línea, las
// opcionales con nombre.  `rest` recibe lo que queda de la línea sin esas
// columnas, para el archivo que tenga más columnas posicionales después.
// Si la fila no trae `DL=`, el Dark Lord queda en 0, o con `openToAll`, en el
// valor común de las cuatro (una sección de bolsa abierta a todas las clases
// también lo está para él).  Las versiones anteriores leen y descartan la
// columna, así comparten los mismos archivos.
void ReadClassColumns(CReadScript* lpReadScript, int* RequireClass, char* rest, int restSize, bool openToAll = false);
