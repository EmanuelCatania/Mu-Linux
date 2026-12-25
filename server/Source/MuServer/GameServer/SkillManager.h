#pragma once
#include <cstddef>

#include "DefaultClassInfo.h"
#include "ProtocolDefines.h"
#include "User.h"

// Índices de skill (SkillDelay, Skill.txt).  0.97k: 57; desde la 0.98, 256
// (Infinity Arrow es el 77 y la 0.99 llega a 255).
#if MU_VERSION >= MU_VERSION_098
#define MAX_SKILL 256
#else
#define MAX_SKILL 57
#endif
#define MAX_SKILL_LIST 60
// Cupo de reportes de impacto (0x1D) de los skills de área: cada casteo (0x1E)
// suma HITS_PER_CAST, acumulable hasta HITS_MAX (ver MultiSkillAttack).
#define MULTI_SKILL_HITS_PER_CAST 5
#define MULTI_SKILL_HITS_MAX 20
// Ventana para reportar impactos después del último casteo (ms).  Medido con
// Evil Spirit: los espíritus siguen pegando ~2,1 s después del último 0x1E.
#define MULTI_SKILL_HIT_WINDOW 3000

#define CHECK_SKILL_ATTACK_EXTENDED_COUNT(x) (((++x)>=20)?false:true)

enum eSkillNumber
{
	SKILL_NONE = 0,
	SKILL_POISON = 1,
	SKILL_METEORITE = 2,
	SKILL_LIGHTNING = 3,
	SKILL_FIRE_BALL = 4,
	SKILL_FLAME = 5,
	SKILL_TELEPORT = 6,
	SKILL_ICE = 7,
	SKILL_TWISTER = 8,
	SKILL_EVIL_SPIRIT = 9,
	SKILL_HELL_FIRE = 10,
	SKILL_POWER_WAVE = 11,
	SKILL_AQUA_BEAM = 12,
	SKILL_BLAST = 13,
	SKILL_INFERNO = 14,
	SKILL_TELEPORT_ALLY = 15,
	SKILL_MANA_SHIELD = 16,
	SKILL_ENERGY_BALL = 17,
	SKILL_DEFENSE = 18,
	SKILL_FALLING_SLASH = 19,
	SKILL_LUNGE = 20,
	SKILL_UPPERCUT = 21,
	SKILL_CYCLONE = 22,
	SKILL_SLASH = 23,
	SKILL_TRIPLE_SHOT = 24,
	SKILL_HEAL = 26,
	SKILL_GREATER_DEFENSE = 27,
	SKILL_GREATER_DAMAGE = 28,
	SKILL_SUMMON1 = 30,
	SKILL_SUMMON2 = 31,
	SKILL_SUMMON3 = 32,
	SKILL_SUMMON4 = 33,
	SKILL_SUMMON5 = 34,
	SKILL_SUMMON6 = 35,
	SKILL_SUMMON7 = 36,
#if MU_VERSION >= MU_VERSION_098
	// 0.97.12: Decay, Ice Storm y Nova ocupan 38..40.  Nova se carga con 58
	// (no tiene fila propia: GetSkill lo resuelve a 40).
	SKILL_DECAY = 38,
	SKILL_ICE_STORM = 39,
	SKILL_NOVA = 40,
	SKILL_NOVA_START = 58,
	// Combo del Dark Knight: no es un skill aprendible; el server lo manda en
	// el 0x19 para que el cliente dibuje el efecto (5.2 AT_SKILL_COMBO).
	SKILL_COMBO = 59,
	// Infinity Arrow de la elfa (5.2): premio de la quest 2 de Marlon.
	SKILL_INFINITY_ARROW = 77,
	// Mu-Linux: orbe de invocación +7..+10.  En la 0.97 vivían en 37..40;
	// LegacySkillIndex migra los que vienen guardados así.
	SKILL_SUMMON8 = 160,
	SKILL_SUMMON9 = 161,
	SKILL_SUMMON10 = 162,
	SKILL_SUMMON11 = 163,
#else
	// Mu-Linux: orbe de invocación +7..+10 (las skills 37..40 estaban libres).
	SKILL_SUMMON8 = 37,
	SKILL_SUMMON9 = 38,
	SKILL_SUMMON10 = 39,
	SKILL_SUMMON11 = 40,
#endif
	SKILL_TWISTING_SLASH = 41,
	SKILL_RAGEFUL_BLOW = 42,
	SKILL_DEATH_STAB = 43,
	SKILL_IMPALE = 47,
	SKILL_GREATER_LIFE = 48,
	SKILL_FIRE_BREATH = 49,
	SKILL_MONSTER_AREA_ATTACK = 50,
	SKILL_ICE_ARROW = 51,
	SKILL_PENETRATION = 52,
	SKILL_FIRE_SLASH = 55,
	SKILL_POWER_SLASH = 56,
#if MU_VERSION >= MU_VERSION_099
	// Dark Lord (DarkLordSkill.h).  Force lo trae la clase; Force Wave lo da
	// el cetro y Earthshake el Dark Horse; el resto, pergaminos 12,21 a 12,24.
	SKILL_FORCE = 60,
	SKILL_FIRE_BURST = 61,
	SKILL_EARTHSHAKE = 62,
	SKILL_SUMMON_PARTY = 63,
	SKILL_CRITICAL_DAMAGE = 64,
	SKILL_ELECTRIC_SPIKE = 65,
	SKILL_FORCE_WAVE = 66,
#endif
};

//**********************************************//
//************ Client -> GameServer ************//
//**********************************************//

struct PMSG_MULTI_SKILL_ATTACK_RECV
{
	PBMSG_HEAD header; // C3:[PROTOCOL_CODE4]
	BYTE skill;
	BYTE x;
	BYTE y;
	BYTE serial;
	BYTE count;
};

struct PMSG_MULTI_SKILL_ATTACK
{
	BYTE index[2];
};

struct PMSG_SKILL_ATTACK_RECV
{
	PBMSG_HEAD header; // C3:19
	BYTE skill;
	BYTE index[2];
};

struct PMSG_SKILL_CANCEL_RECV
{
	PBMSG_HEAD header; // C3:1B
	BYTE skill;
	BYTE index[2];
};

struct PMSG_DURATION_SKILL_ATTACK_RECV
{
	PBMSG_HEAD header; // C3:1E
	BYTE skill;
	BYTE x;
	BYTE y;
	BYTE dir;
	BYTE dis;
	BYTE angle;
	BYTE index[2];
};

// C3:B0 usa siete bytes también en GCC; el empaquetado debe rodear la declaración.
#pragma pack(push, 1)
struct PMSG_SKILL_TELEPORT_ALLY_RECV
{
	PBMSG_HEAD header; // C3:B0
	WORD index;
	BYTE x;
	BYTE y;
};
#pragma pack(pop)
static_assert(sizeof(PMSG_SKILL_TELEPORT_ALLY_RECV) == 7, "C3:B0: tamaño del protocolo 0.97k");
static_assert(offsetof(PMSG_SKILL_TELEPORT_ALLY_RECV, index) == 3, "C3:B0: índice LE16");
static_assert(offsetof(PMSG_SKILL_TELEPORT_ALLY_RECV, x) == 5, "C3:B0: coordenada X");
static_assert(offsetof(PMSG_SKILL_TELEPORT_ALLY_RECV, y) == 6, "C3:B0: coordenada Y");

//**********************************************//
//************ GameServer -> Client ************//
//**********************************************//

struct PMSG_SKILL_ATTACK_SEND
{
	PBMSG_HEAD header; // C3:19
	BYTE skill;
	BYTE index[2];
	BYTE target[2];
};

struct PMSG_SKILL_CANCEL_SEND
{
	PBMSG_HEAD header; // C1:1B
	BYTE skill;
	BYTE index[2];
};

struct PMSG_DURATION_SKILL_ATTACK_SEND
{
	PBMSG_HEAD header; // C3:1E
	BYTE skill;
	BYTE index[2];
	BYTE x;
	BYTE y;
	BYTE dir;
};

struct PMSG_SKILL_NOVA_SEND
{
	PBMSG_HEAD header; // C1:BA
	BYTE index[2];
	BYTE type;
	BYTE count;
};

struct PMSG_SKILL_LIST_SEND
{
	PSBMSG_HEAD header; // C1:F3:11
	BYTE count;
};

struct PMSG_SKILL_LIST
{
	BYTE slot;
	BYTE skill;
	BYTE level;
};

//**********************************************//
//**********************************************//
//**********************************************//

struct SKILL_INFO
{
	int Index;
	char Name[32];
	int Damage;
	int Mana;
	int BP;
	int Range;
	int Radio;
	int Delay;
	int Type;
	int Effect;
	int RequireLevel;
	int RequireEnergy;
	int RequireLeadership; // 0.99: columna opcional ReqLead= de Skill.txt
	int RequireClass[MAX_CLASS];
};

// Skills que resuelven sus blancos dentro del 0x1E (Triple Shot con el cono
// del angulo; Twisting Slash, Rageful Blow y Death Stab con el radio).  El
// 0x1D que manda el cliente por cada impacto de esos skills sobra: el server
// lo descarta (CGMultiSkillAttackRecv) y tampoco lo cuenta para el limite de
// paquetes por segundo (CHackPacketCheck::CheckPacketRate).
inline bool SkillResolvesTargetsInDurationAttack(int skill)
{
	return skill == SKILL_TRIPLE_SHOT || skill == SKILL_TWISTING_SLASH || skill == SKILL_RAGEFUL_BLOW || skill == SKILL_DEATH_STAB;
}

class CSkillManager
{
public:

	CSkillManager();

	~CSkillManager();

	void Load(const char* path);

	bool GetInfo(int index, SKILL_INFO* lpInfo);

	const std::map<int, SKILL_INFO>& GetAll() const { return this->m_SkillInfo; }

	int GetSkillDamage(int index);

	int GetSkillMana(int index);

	int GetSkillBP(int index);

	int GetSkillType(int index);

	int GetSkillEffect(int index);

	int GetEffectSkill(int effect);

	int GetSkillAngle(int x, int y, int tx, int ty);

	int GetSkillFrustrum(int* SkillFrustrumX, int* SkillFrustrumY, BYTE angle, int x, int y, float sx, float sy);

	int GetSkillNumber(int index, int level);

	bool CheckSkillMana(LPOBJ lpObj, int index);

	bool CheckSkillBP(LPOBJ lpObj, int index);

	bool CheckSkillRange(int index, int x, int y, int tx, int ty);

	bool CheckSkillRadio(int index, int x, int y, int tx, int ty);
	static int SummonSkillFromOrbLevel(int level);
	static int SummonSlotFromSkill(int skill);
	static int LegacySkillIndex(int Class, int skill);
	int GetSkillRadio(int index);

	bool CheckSkillFrustrum(int* SkillFrustrumX, int* SkillFrustrumY, int x, int y);

	bool CheckSkillDelay(LPOBJ lpObj, int index);

	bool CheckSkillTarget(LPOBJ lpObj, int aIndex, int bIndex, int type);

	bool CheckSkillRequireLevel(LPOBJ lpObj, int index);

	bool CheckSkillRequireEnergy(LPOBJ lpObj, int index);

	bool CheckSkillRequireLeadership(LPOBJ lpObj, int index);

	bool CheckSkillRequireClass(LPOBJ lpObj, int index);

	bool CheckSkillRequireWeapon(LPOBJ lpObj, int index);

	int AddSkillWeapon(LPOBJ lpObj, int index, int level);

	int DelSkillWeapon(LPOBJ lpObj, int index, int level);

	int AddSkill(LPOBJ lpObj, int index, int level);

	int DelSkill(LPOBJ lpObj, int index);

	CSkill* GetSkill(LPOBJ lpObj, int index);

	bool ConvertSkillByte(CSkill* lpSkill, BYTE* lpMsg);

	void SkillByteConvert(BYTE* lpMsg, CSkill* lpSkill);

	void UseAttackSkill(int aIndex, int bIndex, CSkill* lpSkill);

	void UseDurationSkillAttack(int aIndex, int bIndex, CSkill* lpSkill, BYTE x, BYTE y, BYTE dir, BYTE angle);

	bool RunningSkill(int aIndex, int bIndex, CSkill* lpSkill, BYTE x, BYTE y, BYTE angle);

	bool BasicSkillAttack(int aIndex, int bIndex, CSkill* lpSkill);

	bool MultiSkillAttack(int aIndex, int bIndex, CSkill* lpSkill);

	bool SkillChangeUse(int aIndex);

	bool SkillEvilSpirit(int aIndex, int bIndex, CSkill* lpSkill);

	bool SkillManaShield(int aIndex, int bIndex, CSkill* lpSkill);

	bool SkillDefense(int aIndex, int bIndex, CSkill* lpSkill);

	bool SkillTripleShot(int aIndex, int bIndex, CSkill* lpSkill, BYTE angle);

	bool SkillHeal(int aIndex, int bIndex, CSkill* lpSkill);

	bool SkillGreaterDefense(int aIndex, int bIndex, CSkill* lpSkill);

	bool SkillGreaterDamage(int aIndex, int bIndex, CSkill* lpSkill);

	bool SkillSummon(int aIndex, int bIndex, CSkill* lpSkill);

#if MU_VERSION >= MU_VERSION_098
	bool SkillDecay(int aIndex, int bIndex, CSkill* lpSkill, BYTE x, BYTE y);

	bool SkillInfinityArrow(int aIndex, int bIndex, CSkill* lpSkill);

	bool SkillIceStorm(int aIndex, int bIndex, CSkill* lpSkill, BYTE x, BYTE y);

	bool SkillNovaStart(int aIndex, CSkill* lpSkill);

	bool SkillNova(int aIndex, int bIndex, CSkill* lpSkill);

	void SkillNovaCheckTime(LPOBJ lpObj);

	bool CheckCombo(LPOBJ lpObj, int skill);
#endif

	bool SkillTwistingSlash(int aIndex, int bIndex, CSkill* lpSkill);

	bool SkillRagefulBlow(int aIndex, int bIndex, CSkill* lpSkill);

	bool SkillDeathStab(int aIndex, int bIndex, CSkill* lpSkill);

	bool SkillGreaterLife(int aIndex, int bIndex, CSkill* lpSkill);

	bool SkillMonsterAreaAttack(int aIndex, int bIndex, CSkill* lpSkill);

	bool SkillFireSlash(int aIndex, int bIndex, CSkill* lpSkill);

	bool SkillPowerSlash(int aIndex, int bIndex, CSkill* lpSkill, BYTE angle);

	void ApplyFireSlashEffect(LPOBJ lpObj, LPOBJ lpTarget, int skill, int damage);

	void CGMultiSkillAttackRecv(PMSG_MULTI_SKILL_ATTACK_RECV* lpMsg, int aIndex, bool type);

	void CGSkillAttackRecv(PMSG_SKILL_ATTACK_RECV* lpMsg, int aIndex);

	void CGDurationSkillAttackRecv(PMSG_DURATION_SKILL_ATTACK_RECV* lpMsg, int aIndex);

	void CGSkillCancelRecv(PMSG_SKILL_CANCEL_RECV* lpMsg, int aIndex);

	void CGSkillTeleportAllyRecv(PMSG_SKILL_TELEPORT_ALLY_RECV* lpMsg, int aIndex);

	void GCSkillAttackSend(LPOBJ lpObj, int skill, int aIndex, BYTE type);

	void GCSkillCancelSend(LPOBJ lpObj, int skill);

	void GCDurationSkillAttackSend(LPOBJ lpObj, int skill, BYTE x, BYTE y, BYTE dir);

	void GCSkillAddSend(int aIndex, BYTE slot, int skill, BYTE level);

	void GCSkillDelSend(int aIndex, BYTE slot, int skill, BYTE level);

	void GCSkillListSend(LPOBJ lpObj);

private:

	std::map<int, SKILL_INFO> m_SkillInfo;
};

extern CSkillManager gSkillManager;
