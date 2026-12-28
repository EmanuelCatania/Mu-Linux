#include "stdafx.h"
#include "assets/data/AssetList.h"
#include "platform/UserPath.h"
#include "platform/ContentLayers.h"
#include "assets/model/ModelTypes.h"
#include "net/NetText.h"
#include "render/ResourceTables.h"
#include "render/EquipmentVisuals.h"
#include "render/MeshDraw.h"
#include <algorithm>
#include "platform/Text.h"
#include "platform/ITimer.h"
#include "assets/data/ContentCatalog.h"
#include "assets/data/AssetList.h"
#include "game/item/Item_ServerValue.h"
#include "game/item/ItemOptionTable.h"
#include "game/item/ItemSets.h"
#include "ui/MoveList.h"
#include "game/core/MapManager.h"
#include "app/config/UserSettings.h"
#include "assets/text/ClientText.h"
#include <array>
#include <set>
#include "app/util/Sha256.h"
#include "game/item/ItemDefines.h"
#include "net/Protocol/GameServerProtocol.h"
#include <map>
#include <string>
#include <vector>
#include "net/Network.h"
#include "net/ServerTrust.h"
#include "app/core/Window.h"
#include "platform/IWindow.h"
#include "platform/IFileSystem.h"

extern "C" void DbgLogPublic(const char* msg);

CContentCatalog gContentCatalog;

namespace {
constexpr int MAX_CATALOG_MONSTER = 1024;   // filas de Monster.txt (el server llega a 1000)
constexpr int MAX_CATALOG_MAP = 64;

struct PendingSection
{
    std::vector<BYTE> records;
    int recordSize = 0;
    int received = 0;
    int total = -1;
};

PendingSection s_PendingItems;
PendingSection s_PendingMonsters;
PendingSection s_PendingFog;
PendingSection s_PendingEffects;
PendingSection s_PendingPets;
PendingSection s_PendingTooltips;
PendingSection s_PendingTexts;
PendingSection s_PendingGates;

// Gates del server (F3/F3) sobre la tabla de Gate.bmd, que se guarda para
// volver a ella al desconectar.
constexpr int MAX_CATALOG_GATE = 100;          // GateAttribute: 100 x 9 bytes
GATE_ATTRIBUTE s_VanillaGates[MAX_CATALOG_GATE];
bool s_HasVanillaGates = false;
bool s_HasGates = false;
WORD s_GateLevel[MAX_CATALOG_GATE];

// Skills del server (F3/F4): nombre, daño (+0x21), maná (+0x22), AG (+0x24) y
// rango (+0x26) de cada registro de SkillAttribute.  El catálogo es la única
// fuente de la tabla (ya no se carga skill.bmd): al desconectar queda vacía.
constexpr int MAX_CATALOG_SKILL = MAX_SKILL_TYPES;   // SkillAttribute (0.97k: 64 x 0x28)
constexpr int SKILL_RECORD = 0x28;
int s_SkillDamage[MAX_CATALOG_SKILL];           // -1 = sin dato del server
WORD s_SkillLeadership[MAX_CATALOG_SKILL];      // 0.99: liderazgo que pide el skill
bool s_SkillDamageInit = false;

void ClearSkillDamage()
{
    for (int& damage : s_SkillDamage) damage = -1;
    memset(s_SkillLeadership, 0, sizeof(s_SkillLeadership));
    s_SkillDamageInit = true;
}
PendingSection s_PendingSkills;

// Quests (F3/E4).  quest.bmd: 200 registros de 0x248 bytes desde g_csQuest + 8.
constexpr int MAX_CATALOG_QUEST = 200;
constexpr int QUEST_RECORD = 0x248;
constexpr int QUEST_MAX_ENTRIES = 16;      // +0x26 + 18 * i, antes de las condiciones
constexpr int QUEST_MAX_CONDITIONS = 15;   // +0x14C + 16 * k, dentro del registro
PendingSection s_PendingQuests;
std::vector<BYTE> s_VanillaQuests;          // quest.bmd, para volver a él en Clear()
unsigned char s_VanillaQuestLevels[200][16];   // g_QuestItemLevel de quest.bmd
bool s_HasQuests = false;

BYTE* QuestTable()
{
    return g_csQuest ? (BYTE*)g_csQuest + 8 : nullptr;
}

// Condiciones del registro (16 bytes desde +0x14C; CSQuest::CheckRequestCondition):
// -3 grupo de clases (0xFF = todas), +0 nivel mínimo, +2 nivel máximo, +4 zen,
// +8 diálogo de rechazo.  El zen se pisa en todas; el nivel sólo en las de
// todas las clases: las de un grupo cierran la quest a una clase (nivel 10000).
void ApplyQuestRequirements(BYTE* quest, const Proto::CATALOG_QUEST& row)
{
    const int conditions = (std::min)((int)*(const short*)(quest + 2), QUEST_MAX_CONDITIONS);
    for (int k = 0; k < conditions; ++k) {
        BYTE* const cond = quest + 0x14C + 16 * k;
        std::uint32_t money;
        memcpy(&money, cond + 4, sizeof(money));
        if (money != 0) memcpy(cond + 4, &row.Money, sizeof(row.Money));
        if (cond[-3] != 0xFF) continue;
        std::uint16_t level;
        memcpy(&level, cond, sizeof(level));
        if (level != 0) memcpy(cond, &row.MinLevel, sizeof(row.MinLevel));
        memcpy(&level, cond + 2, sizeof(level));
        if (level != 0) memcpy(cond + 2, &row.MaxLevel, sizeof(row.MaxLevel));
    }
}

// Entradas del registro (18 bytes desde +0x26; sub_403150): +1 pide un item,
// +2 sección, +3 índice, +4 cantidad, +6..+9 clases (0 DW .. 3 MG).  El item
// del server va en la primera entrada de item de una de sus clases.
void ApplyQuestItem(BYTE* quest, const Proto::CATALOG_QUEST& row)
{
    if (row.Item / 32 > 255) return;
    const int entries = (std::min)((int)*(const short*)quest, QUEST_MAX_ENTRIES);
    for (int i = 0; i < entries; ++i) {
        BYTE* const e = quest + 0x26 + 18 * i;
        if (e[1] != 1) continue;
        for (int c = 0; c < 4; ++c) {
            if (e[6 + c] == 0 || (row.ClassMask & (1 << c)) == 0) continue;
            e[2] = (BYTE)(row.Item / 32);
            e[3] = (BYTE)(row.Item % 32);
            e[4] = (BYTE)(std::min)((int)row.Count, 255);
            // El nivel que pide el server (QuestObjective.txt); 0.98: distingue
            // el Ring of Glory (14,23 +1) del Scroll of Emperor.
            if (row.Quest < MAX_CATALOG_QUEST) g_QuestItemLevel[row.Quest][i] = row.ItemLevel;
            break;
        }
    }
}
PendingSection s_PendingMapMusic;
PendingSection s_PendingItemStacks;
PendingSection s_PendingItemValues;
PendingSection s_PendingItemOptions;
PendingSection s_PendingCombatRates;
PendingSection s_PendingItemSets;   // 0.99: sets ancient (F3:DE)
Proto::CATALOG_COMBAT_RATES s_CombatRates = {};
bool s_HasCombatRates = false;
PendingSection s_PendingMoveList;

// Textos traducidos del server (F3/F0).  Los nombres de items y skills se
// escriben en sus tablas, sobre los del catálogo.
constexpr int MAX_SKILL_NAME = MAX_SKILL_TYPES;      // SkillAttribute (0.97k: 64 x 40)
constexpr int SKILL_NAME_SIZE = 32;
// Filas de GlobalText (Text.bmd) que reemplazó el server, con su texto original.
std::map<int, std::string> s_VanillaGlobalText;
// Nombres del server que no entran en las tablas del 0.97k (Name[30] del item y
// los 32 bytes del skill); la tabla queda con el nombre cortado para el resto.
std::map<int, std::string> s_LongItemNames;
// Textos por nivel (CATALOG_TEXT_ITEM_LEVEL): item << 8 | nivel | línea << 4.
std::map<int, std::string> s_ItemLevelTexts;
std::map<int, std::string> s_LongSkillNames;
// Nombres que manda el server en el catálogo de skills (F3:F4).  Van debajo de
// las traducciones (Text/<idioma>/Skill.txt).
std::map<int, std::string> s_CatalogSkillNames;
std::set<int> s_TranslatedSkills;
void WriteSkillName(int index, const std::string& name);
char s_MonsterTexts[MAX_CATALOG_MONSTER][64]; // índice de monstruo -> nombre
std::map<int, std::vector<Proto::CATALOG_TOOLTIP>> s_Tooltips;   // item -> líneas
// Traducciones de las líneas del tooltip: clave = item * 8 + número de línea.
std::map<int, std::string> s_TooltipTexts;
constexpr int TOOLTIP_TEXT_LINES = 8;
std::map<int, Proto::CATALOG_PET> s_Pets;           // item -> pet

// Efecto ya resuelto (textura cargada) de un item.
struct ItemEffect
{
    Proto::CATALOG_EFFECT Data;
    int Bitmap;          // slot de textura a usar
};
std::map<int, std::vector<ItemEffect>> s_Effects;   // item -> efectos
// Modelo -> efectos, para modelos que no son items (skins).  No se borra en
// Clear: los modelos de los skins siguen cargados entre conexiones.
std::map<int, std::vector<ItemEffect>> s_ModelEffects;
std::map<std::string, int> s_LoadedTextures;        // ruta -> slot

struct ItemExtraData
{
    bool  Present = false;
    WORD  Behavior = 0;
    BYTE  Skill = 0;
    bool  HasGlow = false;
    float Glow[3] = {};
    bool  HasPose = false;
    CatalogItemPose Pose = {};
    int   Model = -1;
    bool  HasWing = false;
    CatalogWing Wing = {};
    int   EntityModel = -1;
    int   Slot = -1;
    // 0.99: ITEM_ATTRIBUTE no tiene lugar para la quinta clase ni para el
    // liderazgo (RequireClass es de cuatro y el registro es de tamaño fijo).
    BYTE  RequireClassDL = 0;
    WORD  RequireLeadership = 0;
};

// Piezas puestas: por entidad, modelo lógico -> modelo propio.
constexpr int MAX_ENTITY = 400;
constexpr int ENTITY_STRIDE = CHARACTER_STRIDE;
constexpr int ENTITY_PARTS = 9;
struct EntityPart { short Logic; short Own; };
EntityPart s_EntityParts[MAX_ENTITY][ENTITY_PARTS];
bool s_EntityPartsInit = false;

int EntityIndex(const void* c)
{
    const uintptr_t base = (uintptr_t)CharactersClient;
    const uintptr_t ptr = (uintptr_t)c;
    if (!base || ptr < base) return -1;
    const uintptr_t off = ptr - base;
    if (off % ENTITY_STRIDE != 0 || off / ENTITY_STRIDE >= MAX_ENTITY) return -1;
    return (int)(off / ENTITY_STRIDE);
}

void InitEntityParts()
{
    if (s_EntityPartsInit) return;
    for (EntityPart (&row)[ENTITY_PARTS] : s_EntityParts)
        for (EntityPart& part : row) part = { -1, -1 };
    s_EntityPartsInit = true;
}

std::vector<ItemExtraData> s_Items(ITEM_MAX_EX);
CatalogMonster s_Monsters[MAX_CATALOG_MONSTER] = {};
struct FogEntry { bool Present; float Day[3]; float Night[3]; float Start, End; };
FogEntry s_Fog[MAX_CATALOG_MAP] = {};
std::map<std::string, int> s_LoadedModels;   // ruta -> slot
std::map<int, int> s_DynamicModelItem;        // slot dinámico -> primer item que lo usa
std::map<int, unsigned int> s_TwoSidedMeshes;  // slot -> bits de las mallas de dos caras

// Cuenta los triángulos cuya orientación contradice sus normales.  Un modelo
// hecho para dibujarse de los dos lados los tiene; con el descarte de caras
// del 0.97k esas caras desaparecen y la malla se ve a través.
unsigned int FindTwoSidedMeshes(const BYTE* model)
{
    unsigned int bits = 0;
    const short meshCount = *(const short*)(model + 0x24);
    const BYTE* meshes = (const BYTE*)(uintptr_t)(intptr_t)((BMD*)(uintptr_t)(model))->Meshs;
    if (!meshes) return 0;
    for (int m = 0; m < meshCount && m < 32; ++m) {
        const BYTE* mesh = meshes + m * sizeof(ClothModelMesh);
        const short vCount = *(const short*)(mesh + 4), nCount = *(const short*)(mesh + 6);
        const short fCount = *(const short*)(mesh + 10);
        const BYTE* verts = (const BYTE*)(uintptr_t)(intptr_t)((ClothModelMesh*)(uintptr_t)mesh)->Vertices;
        const BYTE* norms = (const BYTE*)(uintptr_t)(intptr_t)((ClothModelMesh*)(uintptr_t)mesh)->Normals;
        const BYTE* faces = (const BYTE*)(uintptr_t)(intptr_t)((ClothModelMesh*)(uintptr_t)mesh)->Triangles;
        if (!verts || !norms || !faces) continue;
        int inverted = 0;
        for (int f = 0; f < fCount; ++f) {
            const short* vi = (const short*)(faces + f * 0x24 + 2);
            const short* ni = (const short*)(faces + f * 0x24 + 10);
            bool valid = true;
            for (int k = 0; k < 3; ++k)
                if (vi[k] < 0 || vi[k] >= vCount || ni[k] < 0 || ni[k] >= nCount) valid = false;
            if (!valid) continue;
            const float* a = (const float*)(verts + vi[0] * 0x10 + 4);
            const float* b = (const float*)(verts + vi[1] * 0x10 + 4);
            const float* c = (const float*)(verts + vi[2] * 0x10 + 4);
            const float u[3] = { b[0] - a[0], b[1] - a[1], b[2] - a[2] };
            const float v[3] = { c[0] - a[0], c[1] - a[1], c[2] - a[2] };
            const float face[3] = { u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0] };
            float dot = 0.0f;
            for (int k = 0; k < 3; ++k) {
                const float* n = (const float*)(norms + ni[k] * 0x14 + 4);
                dot += face[0] * n[0] + face[1] * n[1] + face[2] * n[2];
            }
            if (dot < 0.0f) ++inverted;
        }
        if (inverted > 0) bits |= 1u << m;
    }
    return bits;
}

ITEM_ATTRIBUTE* Attributes()
{
    const uintptr_t base = ItemAttribute_Base();
    return base ? (ITEM_ATTRIBUTE*)base : nullptr;
}

BYTE ClampByte(int value)
{
    return (BYTE)(value < 0 ? 0 : (value > 255 ? 255 : value));
}

void Log(const char* fmt, ...)
{
    char text[256];
    va_list args;
    va_start(args, fmt);
    Platform::TextVFormatTruncated(text, sizeof(text), Platform::TruncateText, fmt, args);
    va_end(args);
    DbgLogPublic(text);
}

// Una ruta del catálogo: relativa a Data, sin "..", sin unidad ni raíz.  Se
// normalizan las barras dobles que traen los txt del Encoder.
bool NormalizeFolder(const char* in, char* out, size_t size)
{
    size_t n = 0;
    for (const char* p = in; *p && n + 2 < size; ++p) {
        const char ch = (*p == '/') ? '\\' : *p;
        if (ch == '\\' && n > 0 && out[n - 1] == '\\') continue;
        if (!isalnum((unsigned char)ch) && ch != '\\' && ch != '_' && ch != '-' && ch != '.' && ch != ' ')
            return false;
        out[n++] = ch;
    }
    if (n > 0 && out[n - 1] != '\\') out[n++] = '\\';
    out[n] = 0;
    return n > 1 && out[0] != '\\' && strstr(out, "..") == nullptr;
}

bool ValidName(const char* name)
{
    if (!name[0]) return false;
    for (const char* p = name; *p; ++p)
        if (!isalnum((unsigned char)*p) && *p != '_' && *p != '-' && *p != '.') return false;
    return strstr(name, "..") == nullptr;
}

bool ReadSection(PendingSection& section, const BYTE* msg, int size)
{
    if (size < (int)sizeof(Proto::PMSG_CATALOG_HEAD)) return false;
    Proto::PMSG_CATALOG_HEAD head;
    memcpy(&head, msg, sizeof(head));
    if (head.version != Proto::CATALOG_VERSION || head.recordSize == 0) return false;
    const int bytes = head.count * head.recordSize;
    if ((int)sizeof(head) + bytes > size) return false;
    if (head.chunk == 0) {
        section.records.clear();
        section.received = 0;
        section.recordSize = head.recordSize;
        section.total = head.totalChunks;
    }
    if (head.recordSize != section.recordSize || head.chunk != section.received) return false;
    section.records.insert(section.records.end(), msg + sizeof(head), msg + sizeof(head) + bytes);
    ++section.received;
    return true;
}

// Velocidades de animación de un modelo de monstruo del catálogo (DLL
// CustomMonster: OpenMonsterModel / OpenNpcModel).
void SetMonsterSpeeds(int slot, bool npc)
{
    if (slot < 0 || !Models) return;
    BYTE* model = (BYTE*)(uintptr_t)Models + slot * BMD_STRIDE;
    BYTE* actions = *(BYTE**)&((BMD*)(uintptr_t)(model))->Actions;
    const short count = *(short*)(model + 0x26);
    if (!actions || count <= 0) return;
    if (npc) {
        for (int i = 0; i < count; ++i) *(float*)(actions + sizeof(ModelAnimationAction) * i + 4) = 0.25f;
        return;
    }
    static const float speeds[7] = { 0.25f, 0.2f, 0.34f, 0.33f, 0.33f, 0.5f, 0.55f };
    for (int i = 0; i < count && i < 7; ++i) *(float*)(actions + sizeof(ModelAnimationAction) * i + 4) = speeds[i];
    if (count > 6) *(bool*)(actions + sizeof(ModelAnimationAction) * 6) = true;   // MONSTER01_DIE: Loop
}

bool SectionComplete(const PendingSection& section)
{
    return section.total >= 0 && section.received == section.total;
}

// ---- Caché en disco ----------------------------------------------------
// Un archivo por sección: cabecera + los registros tal como llegaron.
struct CacheFileHead
{
    char Magic[4];          // "MUCC"
    std::uint32_t Version;  // 2 (la 1 guardaba un FNV que no se verificaba)
    std::uint8_t Hash[8];   // CatalogSectionHash de los registros
    std::uint16_t RecordSize;
    std::uint16_t Reserved;
    std::uint32_t Bytes;
};
static_assert(sizeof(CacheFileHead) == 24, "cabecera de la caché");

using SectionHash = std::array<std::uint8_t, 8>;

SectionHash HashOf(std::uint16_t recordSize, const std::vector<BYTE>& records)
{
    SectionHash hash;
    CatalogSectionHash(recordSize, records.empty() ? nullptr : records.data(), records.size(), hash.data());
    return hash;
}

const BYTE kCachedSections[] = { 0xE4, 0xE7, 0xE8, 0xE9, 0xEC, 0xEE, 0xEF, 0xF3, 0xF4, 0xF5, 0xF7, 0xF8, 0xF9, 0xFD, 0xFE,
#if MU_VERSION >= MU_VERSION_099
                                 0xDE,   // sets ancient
#endif
};
std::string s_CacheDir;                   // "Cache/<ip>_<puerto>", vacío = sin caché
std::map<int, SectionHash> s_SyncHash;    // hash de cada sección del último F3:F6

std::string CacheFile(BYTE subh)
{
    char name[16];
    Platform::TextFormat(name, "/%02X.bin", subh);
    return s_CacheDir + name;
}

// Lee una sección y verifica que los registros den el hash de la cabecera.  Si
// no (archivo editado, cortado o de otra versión), se borra y devuelve false.
bool CacheRead(BYTE subh, CacheFileHead& head, std::vector<BYTE>& records)
{
    if (s_CacheDir.empty()) return false;
    const std::string path = CacheFile(subh);
    FILE* f = Platform::GetFileSystem().Open(path.c_str(), "rb");
    if (!f) return false;
    bool ok = fread(&head, sizeof(head), 1, f) == 1 && memcmp(head.Magic, "MUCC", 4) == 0 &&
              head.Version == 2 && head.RecordSize > 0 && head.Bytes % head.RecordSize == 0 &&
              head.Bytes <= 8u * 1024 * 1024;
    if (ok) {
        records.resize(head.Bytes);
        ok = head.Bytes == 0 || fread(records.data(), head.Bytes, 1, f) == 1;
    }
    fclose(f);
    if (ok && memcmp(HashOf(head.RecordSize, records).data(), head.Hash, sizeof(head.Hash)) != 0) {
        Log("ContentCatalog: %02X de la caché no coincide con su hash, se descarta", subh);
        ok = false;
    }
    if (!ok) remove(path.c_str());
    return ok;
}

// Guarda una sección recién recibida con el hash que anunció el F3:F6.  Si no
// hubo F3:F6 (server viejo, o una sección que el server reenvía sola al
// recargar) no se guarda: el hash no se conoce.
void CacheStore(BYTE subh, const PendingSection& section)
{
    auto it = s_SyncHash.find(subh);
    if (s_CacheDir.empty() || it == s_SyncHash.end()) return;
    // Sólo se guarda lo que coincide con lo anunciado: una sección que el
    // server reenvía sola al recargar trae otro contenido que el del F3:F6.
    const SectionHash hash = HashOf((std::uint16_t)section.recordSize, section.records);
    if (hash != it->second) return;
    char cacheRoot[64];
    Platform::UserPath(cacheRoot, "Cache");
    Platform::GetFileSystem().EnsureDirectory(cacheRoot);
    Platform::GetFileSystem().EnsureDirectory(s_CacheDir.c_str());
    FILE* f = Platform::GetFileSystem().Open(CacheFile(subh).c_str(), "wb");
    if (!f) return;
    CacheFileHead head = {};
    memcpy(head.Magic, "MUCC", 4);
    head.Version = 2;
    memcpy(head.Hash, hash.data(), sizeof(head.Hash));
    head.RecordSize = (std::uint16_t)section.recordSize;
    head.Bytes = (std::uint32_t)section.records.size();
    bool ok = fwrite(&head, sizeof(head), 1, f) == 1 &&
              (section.records.empty() || fwrite(section.records.data(), section.records.size(), 1, f) == 1);
    fclose(f);
    if (!ok) remove(CacheFile(subh).c_str());
}

// ReadSection + guardar en la caché cuando la sección se completa.
bool ReceiveSection(PendingSection& section, BYTE subh, const BYTE* msg, int size)
{
    if (!ReadSection(section, msg, size)) {
        Log("ContentCatalog: %02X descartado (size=%d)", subh, size);
        return false;
    }
    if (SectionComplete(section)) CacheStore(subh, section);
    return true;
}

PendingSection* PendingFor(BYTE subh)
{
    switch (subh) {
        case 0xE7: return &s_PendingItems;
        case 0xE8: return &s_PendingMonsters;
        case 0xE9: return &s_PendingFog;
        case 0xEC: return &s_PendingEffects;
        case 0xEE: return &s_PendingPets;
        case 0xEF: return &s_PendingTooltips;
        case 0xF3: return &s_PendingGates;
        case 0xF4: return &s_PendingSkills;
        case 0xE4: return &s_PendingQuests;
        case 0xF5: return &s_PendingMoveList;
        case 0xF7: return &s_PendingMapMusic;
        case 0xF8: return &s_PendingItemStacks;
        case 0xF9: return &s_PendingItemValues;
        case 0xFD: return &s_PendingItemOptions;
        case 0xFE: return &s_PendingCombatRates;
        case 0xDE: return &s_PendingItemSets;
        default:   return nullptr;
    }
}
} // namespace

void CContentCatalog::ReceiveItems(const BYTE* msg, int size)
{
    ReceiveSection(s_PendingItems, 0xE7, msg, size);
}

void CContentCatalog::ReceiveMonsters(const BYTE* msg, int size)
{
    ReceiveSection(s_PendingMonsters, 0xE8, msg, size);
}

void CContentCatalog::ReceiveMapFog(const BYTE* msg, int size)
{
    ReceiveSection(s_PendingFog, 0xE9, msg, size);
}

void CContentCatalog::ReceiveEffects(const BYTE* msg, int size)
{
    ReceiveSection(s_PendingEffects, 0xEC, msg, size);
}

void CContentCatalog::ReceivePets(const BYTE* msg, int size)
{
    ReceiveSection(s_PendingPets, 0xEE, msg, size);
}

void CContentCatalog::ReceiveTooltips(const BYTE* msg, int size)
{
    ReceiveSection(s_PendingTooltips, 0xEF, msg, size);
}

void CContentCatalog::ReceiveGates(const BYTE* msg, int size)
{
    if (ReceiveSection(s_PendingGates, 0xF3, msg, size)) ApplyGates();
}

void CContentCatalog::ApplyGates()
{
    if (!SectionComplete(s_PendingGates) || !GateAttribute) return;
    if (!s_HasVanillaGates) {
        memcpy(s_VanillaGates, GateAttribute, sizeof(s_VanillaGates));
        s_HasVanillaGates = true;
    }
    memset(GateAttribute, 0, sizeof(s_VanillaGates));
    memset(s_GateLevel, 0, sizeof(s_GateLevel));
    const int gateSize = s_PendingGates.recordSize;
    int count = 0;
    for (size_t off = 0; gateSize > 0 && off + gateSize <= s_PendingGates.records.size(); off += gateSize) {
        Proto::CATALOG_GATE row = {};
        memcpy(&row, &s_PendingGates.records[off], (std::min)((int)sizeof(row), gateSize));
        if (row.Index >= MAX_CATALOG_GATE) {
            Log("ContentCatalog: gate %u fuera de la tabla (0..%d), se ignora", row.Index, MAX_CATALOG_GATE - 1);
            continue;
        }
        GATE_ATTRIBUTE& gate = GateAttribute[row.Index];
        gate.Flag = row.Flag;
        gate.Map = row.Map;
        gate.StartX = row.X;
        gate.StartY = row.Y;
        gate.EndX = row.TX;
        gate.EndY = row.TY;
        gate.Target = (std::uint8_t)((row.Target < MAX_CATALOG_GATE) ? row.Target : 0);
        gate.Direction = row.Dir;
        gate.RequireLevel = (std::uint8_t)((row.MinLevel > 255) ? 255 : row.MinLevel);
        s_GateLevel[row.Index] = row.MinLevel;
        ++count;
    }
    s_HasGates = true;
    s_PendingGates = PendingSection();
    Log("ContentCatalog: %d gates", count);
}

void CContentCatalog::ReceiveMapMusic(const BYTE* msg, int size)
{
    if (ReceiveSection(s_PendingMapMusic, 0xF7, msg, size)) ApplyMapMusic();
}

void CContentCatalog::ApplyMapMusic()
{
    if (!SectionComplete(s_PendingMapMusic)) return;
    gMapManager.ClearServerMusic();
    const int rowSize = s_PendingMapMusic.recordSize;
    int count = 0;
    for (size_t off = 0; rowSize > 0 && off + rowSize <= s_PendingMapMusic.records.size(); off += rowSize) {
        Proto::CATALOG_MAP_MUSIC row = {};
        memcpy(&row, &s_PendingMapMusic.records[off], (std::min)((int)sizeof(row), rowSize));
        row.Music[sizeof(row.Music) - 1] = 0;
        if (gMapManager.SetServerMusic(row.Map, row.Music)) ++count;
        else Log("ContentCatalog: música '%s' del mapa %u no válida, se ignora", row.Music, row.Map);
    }
    s_PendingMapMusic = PendingSection();
    Log("ContentCatalog: música propia en %d mapas", count);
}

void CContentCatalog::ReceiveItemStacks(const BYTE* msg, int size)
{
    if (ReceiveSection(s_PendingItemStacks, 0xF8, msg, size)) ApplyItemStacks();
}

void CContentCatalog::ReceiveItemValues(const BYTE* msg, int size)
{
    if (ReceiveSection(s_PendingItemValues, 0xF9, msg, size)) ApplyItemValues();
}

void CContentCatalog::ReceiveMoveList(const BYTE* msg, int size)
{
    if (ReceiveSection(s_PendingMoveList, 0xF5, msg, size)) ApplyMoveList();
}

void CContentCatalog::ApplyMoveList()
{
    if (!SectionComplete(s_PendingMoveList)) return;
    const PendingSection& s = s_PendingMoveList;
    const int count = s.recordSize > 0 ? (int)(s.records.size() / s.recordSize) : 0;
    if (!gMoveList.SetCatalog(s.records.empty() ? nullptr : s.records.data(), s.recordSize, count))
        Log("ContentCatalog: lista de /move no válida (registro de %d bytes), se conserva la anterior", s.recordSize);
    else
        Log("ContentCatalog: lista de /move con %d mapas", count);
    s_PendingMoveList = PendingSection();
}

void CContentCatalog::ApplyItemStacks()
{
    if (!SectionComplete(s_PendingItemStacks)) return;
    const PendingSection& s = s_PendingItemStacks;
    const int count = s.recordSize > 0 ? (int)(s.records.size() / s.recordSize) : 0;
    if (!ItemServerValue_SetStacks(s.records.empty() ? nullptr : s.records.data(), s.recordSize, count))
        Log("ContentCatalog: apilado no válido (registro de %d bytes), se conserva el anterior", s.recordSize);
    else
        Log("ContentCatalog: apilado de %d items", count);
    s_PendingItemStacks = PendingSection();
}

void CContentCatalog::ApplyItemValues()
{
    if (!SectionComplete(s_PendingItemValues)) return;
    const PendingSection& s = s_PendingItemValues;
    const int count = s.recordSize > 0 ? (int)(s.records.size() / s.recordSize) : 0;
    if (!ItemServerValue_SetValues(s.records.empty() ? nullptr : s.records.data(), s.recordSize, count))
        Log("ContentCatalog: precios no válidos (registro de %d bytes), se conservan los anteriores", s.recordSize);
    else
        Log("ContentCatalog: precios de %d items", count);
    s_PendingItemValues = PendingSection();
}

void CContentCatalog::ReceiveItemOptions(const BYTE* msg, int size)
{
    if (ReceiveSection(s_PendingItemOptions, 0xFD, msg, size)) ApplyItemOptions();
}

void CContentCatalog::ApplyItemOptions()
{
    if (!SectionComplete(s_PendingItemOptions)) return;
    const PendingSection& s = s_PendingItemOptions;
    const int count = s.recordSize > 0 ? (int)(s.records.size() / s.recordSize) : 0;
    if (!ItemOptionTable_SetCatalog(s.records.empty() ? nullptr : s.records.data(), s.recordSize, count))
        Log("ContentCatalog: opciones de items no válidas (registro de %d bytes), se conservan las anteriores", s.recordSize);
    else
        Log("ContentCatalog: %d opciones de items", count);
    s_PendingItemOptions = PendingSection();
}

void CContentCatalog::ReceiveCombatRates(const BYTE* msg, int size)
{
    if (ReceiveSection(s_PendingCombatRates, 0xFE, msg, size)) ApplyCombatRates();
}

void CContentCatalog::ApplyCombatRates()
{
    if (!SectionComplete(s_PendingCombatRates)) return;
    const PendingSection& s = s_PendingCombatRates;
    if (s.recordSize != (int)sizeof(Proto::CATALOG_COMBAT_RATES) || s.records.size() != sizeof(Proto::CATALOG_COMBAT_RATES)) {
        Log("ContentCatalog: porcentajes de alas y helpers no válidos (registro de %d bytes)", s.recordSize);
    } else {
        memcpy(&s_CombatRates, s.records.data(), sizeof(s_CombatRates));
        s_HasCombatRates = true;
        Log("ContentCatalog: porcentajes de alas y helpers");
    }
    s_PendingCombatRates = PendingSection();
}

// 0.99: sets ancient.  La tabla queda en game/item/ItemSets.
void CContentCatalog::ReceiveItemSets(const BYTE* msg, int size)
{
    if (ReceiveSection(s_PendingItemSets, 0xDE, msg, size)) ApplyItemSets();
}

void CContentCatalog::ApplyItemSets()
{
#if MU_VERSION >= MU_VERSION_099
    if (!SectionComplete(s_PendingItemSets)) return;
    const PendingSection& s = s_PendingItemSets;
    if (s.recordSize != (int)sizeof(Proto::CATALOG_ITEM_SET) || s.records.size() % sizeof(Proto::CATALOG_ITEM_SET) != 0) {
        Log("ContentCatalog: sets ancient no válidos (registro de %d bytes)", s.recordSize);
        ItemSets::Clear();
    } else {
        const int count = (int)(s.records.size() / sizeof(Proto::CATALOG_ITEM_SET));
        ItemSets::Load(s.records.empty() ? nullptr : s.records.data(), s.recordSize, count);
        Log("ContentCatalog: %d sets ancient", count);
    }
#endif
    s_PendingItemSets = PendingSection();
}

const Proto::CATALOG_COMBAT_RATES* CContentCatalog::GetCombatRates() const
{
    return s_HasCombatRates ? &s_CombatRates : nullptr;
}

void CContentCatalog::ReceiveSkills(const BYTE* msg, int size)
{
    if (ReceiveSection(s_PendingSkills, 0xF4, msg, size)) ApplySkills();
}

void CContentCatalog::ApplySkills()
{
    if (!SectionComplete(s_PendingSkills)) return;
    BYTE* const table = (BYTE*)SkillAttribute.Raw;
    const int skillSize = s_PendingSkills.recordSize;
    ClearSkillDamage();
    const bool hasDamage = skillSize >= (int)(offsetof(Proto::CATALOG_SKILL, Damage) + sizeof(std::uint16_t));
    const bool hasName = skillSize >= (int)(offsetof(Proto::CATALOG_SKILL, Name) + sizeof(Proto::CATALOG_SKILL::Name));
    s_CatalogSkillNames.clear();
    int count = 0;
    for (size_t off = 0; skillSize > 0 && off + skillSize <= s_PendingSkills.records.size(); off += skillSize) {
        Proto::CATALOG_SKILL row = {};
        memcpy(&row, &s_PendingSkills.records[off], (std::min)((int)sizeof(row), skillSize));
        if (row.Index >= MAX_CATALOG_SKILL) {
            Log("ContentCatalog: skill %u fuera de la tabla (0..%d), se ignora", row.Index, MAX_CATALOG_SKILL - 1);
            continue;
        }
        BYTE* const entry = table + row.Index * SKILL_RECORD;
        memcpy(entry + 0x22, &row.Mana, sizeof(row.Mana));
        memcpy(entry + 0x24, &row.BP, sizeof(row.BP));
        entry[0x26] = row.Range;
        if (hasDamage) {
            s_SkillLeadership[row.Index] = row.RequireLeadership;   // en 0 con un server anterior
            s_SkillDamage[row.Index] = row.Damage;
            entry[0x21] = (BYTE)(std::min)((int)row.Damage, 255);
        }
        if (hasName && row.Name[0] != 0) {
            const std::string name(row.Name, strnlen(row.Name, sizeof(row.Name)));
            s_CatalogSkillNames[row.Index] = name;
            if (!s_TranslatedSkills.count(row.Index)) WriteSkillName(row.Index, name);
        }
        ++count;
    }
    s_PendingSkills = PendingSection();
    Log("ContentCatalog: %d skills", count);
}

void CContentCatalog::ReceiveQuests(const BYTE* msg, int size)
{
    if (ReceiveSection(s_PendingQuests, 0xE4, msg, size)) ApplyQuests();
}

void CContentCatalog::ApplyQuests()
{
    if (!SectionComplete(s_PendingQuests)) return;
    BYTE* const table = QuestTable();
    if (!table) {
        Log("ContentCatalog: quests del server sin quest.bmd cargado, se ignoran");
        s_PendingQuests = PendingSection();
        return;
    }
    const size_t bytes = (size_t)MAX_CATALOG_QUEST * QUEST_RECORD;
    // El server manda todas las quests juntas: se parte siempre de quest.bmd.
    if (s_VanillaQuests.empty()) {
        s_VanillaQuests.assign(table, table + bytes);
        memcpy(s_VanillaQuestLevels, g_QuestItemLevel, sizeof(s_VanillaQuestLevels));
    } else {
        memcpy(table, s_VanillaQuests.data(), bytes);
        memcpy(g_QuestItemLevel, s_VanillaQuestLevels, sizeof(s_VanillaQuestLevels));
    }
    const int rowSize = s_PendingQuests.recordSize;
    int count = 0;
    for (size_t off = 0; rowSize > 0 && off + rowSize <= s_PendingQuests.records.size(); off += rowSize) {
        Proto::CATALOG_QUEST row = {};
        memcpy(&row, &s_PendingQuests.records[off], (std::min)((int)sizeof(row), rowSize));
        if (row.Quest >= MAX_CATALOG_QUEST) continue;
        BYTE* const quest = table + row.Quest * QUEST_RECORD;
        if (row.Kind == 0) ApplyQuestRequirements(quest, row);
        else if (row.Kind == 1) ApplyQuestItem(quest, row);
        else continue;
        ++count;
    }
    s_HasQuests = true;
    s_PendingQuests = PendingSection();
    Log("ContentCatalog: %d filas de quests", count);
}

std::string CContentCatalog::CacheId(const char* ip, unsigned int port)
{
    std::string id;
    for (const char* p = ip; *p; ++p)
        id += (isalnum((unsigned char)*p) || *p == '.' || *p == '-') ? *p : '_';
    char suffix[16];
    Platform::TextFormat(suffix, "_%u", port);
    return id + suffix;
}

void CContentCatalog::SetServer(const char* ip, unsigned int port)
{
    s_CacheDir.clear();
    Platform::ContentLayers::SetServer("");
    ServerTrust::SetServer("");
    if (!ip || !*ip) return;
    const std::string id = CacheId(ip, port);
    s_CacheDir = std::string(Platform::UserDir()) + "Cache/" + id;   // Fase 5 (E1): User/
    ServerTrust::SetServer(s_CacheDir);   // Fase 5 (C3): ahí va también la clave fijada
    // Fase 5 (E2): el contenido propio del server va en Servers/<mismo id>.
    Platform::ContentLayers::SetServer(id);
}

// El F1/06 sale como C3 (HackPacketCheck: F1 con Encrypt = 1).  En el protocolo
// 15 el C3 lleva el paquete en claro más el serial, con el tamaño en un solo
// byte: entra hasta 20 secciones.  Si no entra va como C4, con la misma lista en
// formato C2.
constexpr int CacheListC3Size(int entries)
{
    return Proto::CATALOG_CACHE_LIST_OFFSET + entries * (int)sizeof(Proto::CATALOG_CACHE_ENTRY) + 1;
}

void CContentCatalog::SendCacheList()
{
    BYTE pkt[Proto::CATALOG_CACHE_LIST_OFFSET + Proto::CATALOG_CACHE_MAX * sizeof(Proto::CATALOG_CACHE_ENTRY)] = {};
    int count = 0;
    for (BYTE subh : kCachedSections) {
        if (count >= Proto::CATALOG_CACHE_MAX) break;
        CacheFileHead head;
        std::vector<BYTE> records;
        if (!CacheRead(subh, head, records)) continue;
        Proto::CATALOG_CACHE_ENTRY entry = {};
        entry.subh = subh;
        memcpy(entry.hash, head.Hash, sizeof(entry.hash));
        memcpy(pkt + Proto::CATALOG_CACHE_LIST_OFFSET + count * sizeof(entry), &entry, sizeof(entry));
        ++count;
    }
    if (count == 0) return;
    const int size = Proto::CATALOG_CACHE_LIST_OFFSET + count * (int)sizeof(Proto::CATALOG_CACHE_ENTRY);
    if (CacheListC3Size(count) <= 0xFF) {
        pkt[0] = 0xC1;
        pkt[1] = (BYTE)size;
        pkt[2] = 0xF1;
        pkt[3] = 0x06;
        pkt[4] = (BYTE)count;
        gNetwork.Send(pkt, size);
    } else {
        pkt[0] = 0xC2;
        pkt[1] = (BYTE)(size >> 8);
        pkt[2] = (BYTE)size;
        pkt[3] = 0xF1;
        pkt[4] = 0x06;
        pkt[5] = (BYTE)count;
        gNetwork.SendFrameC4(pkt, size);
    }
    Log("ContentCatalog: F1/06 con %d secciones en caché, %s (%s)", count,
        CacheListC3Size(count) <= 0xFF ? "C3" : "C4", s_CacheDir.c_str());
}

namespace {

// Firma del manifiesto (F3:FC) pendiente de usar en el F3:F6 que le sigue.
bool s_HasSignature = false;
Proto::PMSG_CATALOG_SIGNATURE_SEND s_Signature;

// true si el F3:F6 viene firmado por el server en el que este cliente confía
// (Fase 5, C3).  Sin esto no se usa la caché ni se sigue con el login.
bool ManifestIsTrusted(const BYTE* msg, int count)
{
    if (!s_HasSignature) {
        Log("ContentCatalog: el F3/F6 llegó sin firma (F3/FC)");
        return false;
    }
    const bool rotation = (s_Signature.flags & Proto::CATALOG_SIGNATURE_HAS_ROTATION) != 0;
    const ServerTrust::Result trust = ServerTrust::Check(
        s_Signature.publicKey,
        rotation ? s_Signature.previousKey : nullptr,
        rotation ? s_Signature.rotationSignature : nullptr);
    if (trust == ServerTrust::Result::Mismatch) {
        Log("ContentCatalog: la clave del server no es la fijada y no trae una rotación válida");
        return false;
    }
    // Mismo mensaje que arma el server: contexto + count + (subh + hash) por sección.
    std::vector<std::uint8_t> message(Proto::CATALOG_SIGNATURE_CONTEXT,
                                      Proto::CATALOG_SIGNATURE_CONTEXT + sizeof(Proto::CATALOG_SIGNATURE_CONTEXT) - 1);
    message.push_back((std::uint8_t)count);
    for (int i = 0; i < count; ++i) {
        Proto::CATALOG_CACHE_ENTRY entry;
        memcpy(&entry, msg + 8 + i * sizeof(entry), sizeof(entry));
        message.push_back(entry.subh);
        message.insert(message.end(), entry.hash, entry.hash + sizeof(entry.hash));
    }
    if (!ServerTrust::Verify(s_Signature.signature, s_Signature.publicKey, message.data(), message.size())) {
        Log("ContentCatalog: la firma del manifiesto no es válida");
        return false;
    }
    if (trust == ServerTrust::Result::FirstUse) Log("ContentCatalog: primer contacto, se fija la clave del server");
    if (trust == ServerTrust::Result::Rotated) Log("ContentCatalog: el server rotó su clave, se fija la nueva");
    return true;
}

} // namespace

void CContentCatalog::ReceiveSignature(const BYTE* msg, int size)
{
    s_HasSignature = false;
    if (size < (int)sizeof(s_Signature)) return;
    memcpy(&s_Signature, msg, sizeof(s_Signature));
    s_HasSignature = true;
}

void CContentCatalog::ReceiveSync(const BYTE* msg, int size)
{
    s_SyncHash.clear();
    if (size < Proto::CATALOG_CACHE_LIST_OFFSET) return;
    // C1: [C1][size][F3][F6][count]...   C2: [C2][hi][lo][F3][F6][count]...
    const int count = (msg[0] == 0xC2) ? msg[5] : msg[4];
    if (count > Proto::CATALOG_CACHE_MAX ||
        Proto::CATALOG_CACHE_LIST_OFFSET + count * (int)sizeof(Proto::CATALOG_CACHE_ENTRY) > size) return;
    const bool trusted = ManifestIsTrusted(msg, count);
    s_HasSignature = false;
    if (!trusted) {
        // No es el server que este cliente conoce (o no lo demostró): no se usa
        // nada de lo que mande y se cierra.
        Platform::GetWindow().ShowError(gClientText.Get(ClientTextId::ServerKeyMismatch), "Mu Online", true, true);
        gWindow.RequestCloseApplication();
        return;
    }
    int loaded = 0;
    bool broken = false;
    for (int i = 0; i < count; ++i) {
        Proto::CATALOG_CACHE_ENTRY entry;
        memcpy(&entry, msg + 8 + i * sizeof(entry), sizeof(entry));
        SectionHash announced;
        memcpy(announced.data(), entry.hash, announced.size());
        s_SyncHash[entry.subh] = announced;
        if (!entry.cached) continue;
        PendingSection* section = PendingFor(entry.subh);
        CacheFileHead head;
        std::vector<BYTE> records;
        if (!section || !CacheRead(entry.subh, head, records) ||
            memcmp(head.Hash, announced.data(), announced.size()) != 0) {
            // El server no la va a mandar y no se puede leer: el catálogo queda
            // incompleto en este login.  Se borra la caché para que el próximo
            // la pida entera.
            Log("ContentCatalog: no se pudo leer %02X de la caché", entry.subh);
            broken = true;
            continue;
        }
        section->records = std::move(records);
        section->recordSize = head.RecordSize;
        section->received = 1;
        section->total = 1;
        if (entry.subh == 0xF3) ApplyGates();
        if (entry.subh == 0xF4) ApplySkills();
        if (entry.subh == 0xE4) ApplyQuests();
        if (entry.subh == 0xF7) ApplyMapMusic();
        if (entry.subh == 0xF5) ApplyMoveList();
        if (entry.subh == 0xF8) ApplyItemStacks();
        if (entry.subh == 0xF9) ApplyItemValues();
        if (entry.subh == 0xFD) ApplyItemOptions();
        if (entry.subh == 0xFE) ApplyCombatRates();
        if (entry.subh == 0xDE) ApplyItemSets();
        ++loaded;
    }
    if (broken) {
        for (BYTE subh : kCachedSections) remove(CacheFile(subh).c_str());
    }
    Log("ContentCatalog: F3/F6 %d secciones, %d desde la caché", count, loaded);
}

int CContentCatalog::GetGateLevel(int index, int fallback) const
{
    if (!s_HasGates || index < 0 || index >= MAX_CATALOG_GATE) return fallback;
    return s_GateLevel[index];
}

namespace {
char* SkillName(char* table, int index) { return table + index * 0x28; }

// Un texto del server saneado entero, sin el corte de las tablas del binario.
std::string LongName(const std::string& text)
{
    std::vector<char> clean(text.size() + 1);
    NetText::FromServer(clean.data(), clean.size(), text.data(), text.size());
    return std::string(clean.data());
}

// Escribe un nombre en las dos tablas de skills.
void WriteSkillName(int index, const std::string& name)
{
    if (index < 0 || index >= MAX_SKILL_NAME) return;
    NetText::FromServer(SkillName(SkillAttribute.Raw, index), SKILL_NAME_SIZE, name.data(), name.size());
    NetText::FromServer(SkillName((char*)DAT_07cf1ff8, index), SKILL_NAME_SIZE, name.data(), name.size());
    if (name.size() >= SKILL_NAME_SIZE) s_LongSkillNames[index] = LongName(name);
}

// Borra los nombres de las dos tablas de skills (los 32 bytes de cada registro).
void ClearSkillNames()
{
    for (int i = 0; i < MAX_SKILL_NAME; ++i) {
        memset(SkillName(SkillAttribute.Raw, i), 0, SKILL_NAME_SIZE);
        if (DAT_07cf1ff8) memset(SkillName((char*)DAT_07cf1ff8, i), 0, SKILL_NAME_SIZE);
    }
}

// Los %d, %s, ... de un formato de printf, en orden (%% no cuenta).
std::vector<std::string> FormatSpecifiers(const char* text)
{
    std::vector<std::string> specs;
    static const char flags[] = "-+ #0123456789.*hlLzjt";
    for (const char* p = text; *p; ++p) {
        if (*p != '%') continue;
        if (p[1] == '%') { ++p; continue; }
        const char* q = p + 1;
        while (*q && strchr(flags, *q)) ++q;
        if (*q) ++q;
        specs.emplace_back(p, q);
        p = q - 1;
    }
    return specs;
}

// Vuelve a las filas de GlobalText del Text.bmd.
void RestoreGlobalText()
{
    for (const auto& row : s_VanillaGlobalText)
        Platform::TextCopySecure(GlobalText[row.first], sizeof(GlobalText[row.first]), row.second.c_str(), sizeof(GlobalText[row.first]) - 1);
    const bool changed = !s_VanillaGlobalText.empty();
    s_VanillaGlobalText.clear();
    if (changed) ComposeGlobalTextLabels();
}

// Reemplaza una fila de GlobalText.  Muchas filas son formatos de printf: la
// traducción tiene que traer los mismos %d/%s, en el mismo orden, que la fila
// del Text.bmd de este idioma, o el printf leería argumentos que no existen.
bool ApplyGlobalText(int index, const std::string& text)
{
    if (index < 0 || index >= GLOBALTEXT_ROWS) return false;
    char row[sizeof(GlobalText[0])];
    NetText::FromServer(row, sizeof(row), text.data(), text.size());
    if (row[0] == 0) return false;
    const char* original = GlobalText[index];
    const auto saved = s_VanillaGlobalText.find(index);
    if (saved != s_VanillaGlobalText.end()) original = saved->second.c_str();
    if (FormatSpecifiers(row) != FormatSpecifiers(original)) {
        Log("ContentCatalog: GlobalText %d descartado (los %% no coinciden con el Text.bmd)", index);
        return false;
    }
    if (saved == s_VanillaGlobalText.end()) s_VanillaGlobalText.emplace(index, GlobalText[index]);
    Platform::TextCopySecure(GlobalText[index], sizeof(GlobalText[index]), row, sizeof(GlobalText[index]) - 1);
    return true;
}

// Aplica los textos recibidos sobre los nombres del catálogo.  Los de items
// los acaba de escribir ApplyItem (Publish); los de skills se vuelven a
// escribir desde el F3:F4 para que no quede la traducción de una conexión
// anterior.
void ApplyTexts(ITEM_ATTRIBUTE* attr)
{
    RestoreGlobalText();
    ClearSkillNames();
    for (const auto& name : s_CatalogSkillNames) WriteSkillName(name.first, name.second);
    s_TranslatedSkills.clear();
    memset(s_MonsterTexts, 0, sizeof(s_MonsterTexts));
    s_TooltipTexts.clear();
    s_LongItemNames.clear();
    s_ItemLevelTexts.clear();
    s_LongSkillNames.clear();

    const int textSize = s_PendingTexts.recordSize;
    if (!SectionComplete(s_PendingTexts) || textSize <= 0) return;
    int applied = 0;
    std::string longText;        // texto partido (CATALOG_TEXT_CONTINUED) que se está juntando
    std::uint32_t longKey = 0;   // 0 = ninguno (las claves llevan el bit 0x80 de Table)
    for (size_t off = 0; off + textSize <= s_PendingTexts.records.size(); off += textSize) {
        Proto::CATALOG_TEXT row = {};
        memcpy(&row, &s_PendingTexts.records[off], (std::min)((int)sizeof(row), textSize));
        const size_t used = strnlen(row.Text, sizeof(row.Text));
        std::string text(row.Text, used);
        if (row.Table & Proto::CATALOG_TEXT_CONTINUED) {
            // Los registros de un texto partido van seguidos y comparten tabla e índice.
            const std::uint32_t key = ((std::uint32_t)row.Table << 24) | ((std::uint32_t)row.Reserved << 16) | row.Index;
            if (key != longKey) { longText.clear(); longKey = key; }
            longText.append(row.Text, used);
            if (used == sizeof(row.Text)) continue;   // sigue en el registro siguiente
            text.swap(longText);
            longText.clear();
            longKey = 0;
            row.Table &= (std::uint8_t)~Proto::CATALOG_TEXT_CONTINUED;
        } else {
            longText.clear();
            longKey = 0;
        }
        // Los campos de las tablas del binario son más cortos que el texto:
        // FromServer corta sin partir un grapheme cluster.
        switch (row.Table) {
        case Proto::CATALOG_TEXT_ITEM:
            if (row.Index >= ITEM_MAX_EX) continue;
            NetText::FromServer(attr[row.Index].Name, sizeof(attr[row.Index].Name), text.data(), text.size());
            if (text.size() >= sizeof(attr[row.Index].Name)) s_LongItemNames[row.Index] = LongName(text);
            break;
        case Proto::CATALOG_TEXT_ITEM_LEVEL:
            if (row.Index >= ITEM_MAX_EX) continue;
            s_ItemLevelTexts[(row.Index << 8) | row.Reserved] = LongName(text);
            break;
        case Proto::CATALOG_TEXT_MONSTER:
            if (row.Index >= MAX_CATALOG_MONSTER) continue;
            NetText::FromServer(s_MonsterTexts[row.Index], sizeof(s_MonsterTexts[row.Index]), text.data(), text.size());
            break;
        case Proto::CATALOG_TEXT_SKILL:
            if (row.Index >= MAX_SKILL_NAME) continue;
            NetText::FromServer(SkillName(SkillAttribute.Raw, row.Index), SKILL_NAME_SIZE, text.data(), text.size());
            NetText::FromServer(SkillName((char*)DAT_07cf1ff8, row.Index), SKILL_NAME_SIZE, text.data(), text.size());
            if (text.size() >= SKILL_NAME_SIZE) s_LongSkillNames[row.Index] = LongName(text);
            s_TranslatedSkills.insert(row.Index);
            break;
        case Proto::CATALOG_TEXT_CLIENT: {
            // Sin máximo: se guarda en un std::string.
            std::vector<char> clean(text.size() + 1);
            NetText::FromServer(clean.data(), clean.size(), text.data(), text.size());
            if (!gClientText.SetServerText(row.Index, clean.data())) continue;
            break;
        }
        case Proto::CATALOG_TEXT_GLOBAL:
            if (!ApplyGlobalText(row.Index, text)) continue;
            break;
        case Proto::CATALOG_TEXT_TOOLTIP: {
            // Reemplaza el texto de esa línea del tooltip (el color y el orden son los del JSON).
            if (row.Index >= ITEM_MAX_EX || row.Reserved >= TOOLTIP_TEXT_LINES) continue;
            char line[sizeof(Proto::CATALOG_TOOLTIP::Text)];
            NetText::FromServer(line, sizeof(line), text.data(), text.size());
            if (line[0] == 0) continue;
            s_TooltipTexts[row.Index * TOOLTIP_TEXT_LINES + row.Reserved] = line;
            break;
        }
        default:
            continue;
        }
        ++applied;
    }
    if (!s_VanillaGlobalText.empty()) ComposeGlobalTextLabels();
    Log("ContentCatalog: %d textos traducidos", applied);
}
} // namespace

void CContentCatalog::ReceiveEnd(const BYTE* msg, int size)
{
    if (size < (int)sizeof(Proto::PMSG_CATALOG_END_SEND)) return;
    Proto::PMSG_CATALOG_END_SEND end;
    memcpy(&end, msg, sizeof(end));
    const int items = SectionComplete(s_PendingItems) ? (int)(s_PendingItems.records.size() / s_PendingItems.recordSize) : -1;
    const int monsters = SectionComplete(s_PendingMonsters) ? (int)(s_PendingMonsters.records.size() / s_PendingMonsters.recordSize) : -1;
    if (items != end.itemCount || monsters != end.monsterCount || !SectionComplete(s_PendingFog)) {
        // 0.97.50: sin el catálogo el cliente no coincide con el server (items y
        // monstruos agregados, requisitos, precios): no se entra al juego.  Si
        // faltó algo de la caché, el F3/F6 ya la borró y el próximo login la
        // pide entera.
        Log("ContentCatalog: catálogo incompleto (items %d/%d, monstruos %d/%d); se cierra",
            items, end.itemCount, monsters, end.monsterCount);
        Platform::GetWindow().ShowError(gClientText.Get(ClientTextId::CatalogIncomplete), "Mu Online", true, true);
        gWindow.RequestCloseApplication();
        return;
    }
    Publish();
    s_SyncHash.clear();
    Log("ContentCatalog: %d items, %d monstruos, hash %08X", items, monsters, end.hash);
}

void CContentCatalog::Clear()
{
    // Sin catálogo no hay tabla de items ni de skills: la llena sólo el server.
    if (ITEM_ATTRIBUTE* attr = Attributes()) memset(attr, 0, ITEM_MAX_EX * sizeof(ITEM_ATTRIBUTE));
    memset(SkillAttribute.Raw, 0, (size_t)MAX_CATALOG_SKILL * SKILL_RECORD);
    if (DAT_07cf1ff8) memset(DAT_07cf1ff8, 0, (size_t)MAX_CATALOG_SKILL * SKILL_RECORD);
    for (ItemExtraData& item : s_Items) item = ItemExtraData();
    memset(s_Monsters, 0, sizeof(s_Monsters));
    memset(s_Fog, 0, sizeof(s_Fog));
    s_PendingItems = PendingSection();
    s_PendingMonsters = PendingSection();
    s_PendingFog = PendingSection();
    s_PendingEffects = PendingSection();
    s_Effects.clear();
    s_PendingPets = PendingSection();
    s_Pets.clear();
    s_PendingTooltips = PendingSection();
    s_Tooltips.clear();
    s_PendingTexts = PendingSection();
    s_LongItemNames.clear();
    s_ItemLevelTexts.clear();
    s_LongSkillNames.clear();
    s_SyncHash.clear();
    s_PendingGates = PendingSection();
    if (s_HasGates && s_HasVanillaGates && GateAttribute)
        memcpy(GateAttribute, s_VanillaGates, sizeof(s_VanillaGates));
    s_HasGates = false;
    s_PendingSkills = PendingSection();
    ClearSkillDamage();
    s_PendingQuests = PendingSection();
    if (s_HasQuests && !s_VanillaQuests.empty()) {
        if (BYTE* const table = QuestTable()) memcpy(table, s_VanillaQuests.data(), s_VanillaQuests.size());
        memcpy(g_QuestItemLevel, s_VanillaQuestLevels, sizeof(s_VanillaQuestLevels));
    }
    s_HasQuests = false;
    s_PendingMapMusic = PendingSection();
    s_PendingItemOptions = PendingSection();
    s_PendingCombatRates = PendingSection();
    s_HasCombatRates = false;
    s_PendingItemSets = PendingSection();
#if MU_VERSION >= MU_VERSION_099
    ItemSets::Clear();
#endif
    gMapManager.ClearServerMusic();
    gClientText.ClearServerTexts();
    RestoreGlobalText();
    s_TooltipTexts.clear();
    memset(s_MonsterTexts, 0, sizeof(s_MonsterTexts));
    s_CatalogSkillNames.clear();
    s_TranslatedSkills.clear();
    // Los modelos y texturas ya cargados se conservan: si el server vuelve a
    // mandar las mismas rutas se reusan sin volver a leer el disco.
    m_Loaded = false;
    m_HasFog = false;
}

namespace {
// Tooltips del catálogo, con la traducción de cada línea si el server la mandó.
void BuildTooltips()
{
    // Tooltips: sección opcional.
    s_Tooltips.clear();
    const int tooltipSize = s_PendingTooltips.recordSize;
    if (SectionComplete(s_PendingTooltips) && tooltipSize > 0) {
        for (size_t off = 0; off + tooltipSize <= s_PendingTooltips.records.size(); off += tooltipSize) {
            Proto::CATALOG_TOOLTIP line = {};
            memcpy(&line, &s_PendingTooltips.records[off], (std::min)((int)sizeof(line), tooltipSize));
            // 0.97.40: el server manda el tooltip en UTF-8; sólo se sanea.
            char text[sizeof(line.Text)];
            NetText::FromServer(text, sizeof(text), line.Text, sizeof(line.Text));
            memcpy(line.Text, text, sizeof(line.Text));
            if (line.Item < ITEM_MAX_EX && line.Color <= 8) {
                std::vector<Proto::CATALOG_TOOLTIP>& lines = s_Tooltips[line.Item];
                // La traducción de esta línea (por su número dentro del item), si el server la mandó.
                const std::map<int, std::string>::const_iterator translated =
                    s_TooltipTexts.find(line.Item * TOOLTIP_TEXT_LINES + (int)lines.size());
                if (translated != s_TooltipTexts.end()) {
                    memset(line.Text, 0, sizeof(line.Text));
                    memcpy(line.Text, translated->second.c_str(), (std::min)(translated->second.size(), sizeof(line.Text) - 1));
                }
                lines.push_back(line);
            }
        }
    }
}

// Los nombres del Item.txt del server, antes de volver a aplicar una traducción.
void RestoreItemNames(ITEM_ATTRIBUTE* attr)
{
    const int itemSize = s_PendingItems.recordSize;
    if (!SectionComplete(s_PendingItems) || itemSize <= 0) return;
    for (size_t off = 0; off + itemSize <= s_PendingItems.records.size(); off += itemSize) {
        Proto::CATALOG_ITEM row = {};
        memcpy(&row, &s_PendingItems.records[off], (std::min)((int)sizeof(row), itemSize));
        if (row.Index >= ITEM_MAX_EX) continue;
        memset(attr[row.Index].Name, 0, sizeof(attr[row.Index].Name));
        NetText::FromServer(attr[row.Index].Name, sizeof(attr[row.Index].Name), row.Name, sizeof(row.Name));
    }
}
} // namespace

// El GlobalText se acaba de leer en otro idioma: las filas guardadas son del
// idioma anterior y no hay que reponerlas.  Los textos del server tampoco
// valen: hasta que llegue su reenvío se ven los propios del cliente.
void CContentCatalog::LanguageChanged()
{
    s_VanillaGlobalText.clear();
    gClientText.ClearServerTexts();
}

void CContentCatalog::ReceiveTexts(const BYTE* msg, int size)
{
    if (!ReadSection(s_PendingTexts, msg, size)) { Log("ContentCatalog: F0 descartado (size=%d)", size); return; }
    // Con el catálogo ya publicado es el reenvío por cambio de idioma: se
    // aplica apenas llega completo, sin esperar un F3/EA.
    if (!m_Loaded || !SectionComplete(s_PendingTexts)) return;
    ITEM_ATTRIBUTE* attr = Attributes();
    if (!attr) return;
    RestoreItemNames(attr);
    gClientText.ClearServerTexts();
    ApplyTexts(attr);
    s_PendingTexts = PendingSection();
    BuildTooltips();
}

void CContentCatalog::Publish()
{
    ITEM_ATTRIBUTE* attr = Attributes();
    if (!attr) return;
    // La tabla entera sale del catálogo: un item que el server ya no manda no
    // queda con los datos de una conexión anterior.
    memset(attr, 0, ITEM_MAX_EX * sizeof(ITEM_ATTRIBUTE));
    for (ItemExtraData& item : s_Items) item = ItemExtraData();
    s_DynamicModelItem.clear();
    s_TwoSidedMeshes.clear();

    const int itemSize = s_PendingItems.recordSize;
    for (size_t off = 0; off + itemSize <= s_PendingItems.records.size(); off += itemSize)
        ApplyItem(&s_PendingItems.records[off], itemSize);

    memset(s_Monsters, 0, sizeof(s_Monsters));
    const int monsterSize = s_PendingMonsters.recordSize;
    // Si la conexión se cierra mientras se cargan los modelos de los items,
    // Clear() ya vació esta sección y monsterSize vale 0.
    for (size_t off = 0; monsterSize > 0 && off + monsterSize <= s_PendingMonsters.records.size(); off += monsterSize) {
        Proto::CATALOG_MONSTER row = {};
        memcpy(&row, &s_PendingMonsters.records[off], (std::min)((int)sizeof(row), monsterSize));
        if (row.Index >= MAX_CATALOG_MONSTER) continue;
        CatalogMonster& monster = s_Monsters[row.Index];
        monster.Present = true;
        monster.Kind = row.Kind;
        monster.Golden = row.Golden != 0;
        monster.Scale = row.Scale;
        monster.Model = -1;
        NetText::FromServer(monster.Name, sizeof(monster.Name), row.Name, sizeof(row.Name));
        if (row.Flags & Proto::CATALOG_MONSTER_HAS_MODEL) {
            row.ModelFolder[sizeof(row.ModelFolder) - 1] = 0;
            row.ModelName[sizeof(row.ModelName) - 1] = 0;
            monster.Model = LoadModel(row.ModelFolder, row.ModelName, -1);
            SetMonsterSpeeds(monster.Model, row.Kind == 0);
        }
    }

    memset(s_Fog, 0, sizeof(s_Fog));
    const int fogSize = s_PendingFog.recordSize;
    for (size_t off = 0; fogSize > 0 && off + fogSize <= s_PendingFog.records.size(); off += fogSize) {
        Proto::CATALOG_MAP_FOG row = {};
        memcpy(&row, &s_PendingFog.records[off], (std::min)((int)sizeof(row), fogSize));
        if (row.Map >= MAX_CATALOG_MAP) continue;
        FogEntry& fog = s_Fog[row.Map];
        fog.Present = true;
        for (int c = 0; c < 3; ++c) {
            fog.Day[c] = row.DayRGB[c] / 255.0f;
            fog.Night[c] = row.NightRGB[c] / 255.0f;
        }
        // Sin distancias (server viejo), las fijas del DLL.
        const bool range = row.Start > 0 && row.End > row.Start;
        fog.Start = range ? row.Start : 2000.0f;
        fog.End = range ? row.End : 2700.0f;
    }
    m_HasFog = false;
    for (const FogEntry& fog : s_Fog) m_HasFog = m_HasFog || fog.Present;

    // Textos traducidos: sección opcional.
    ApplyTexts(attr);
    s_PendingTexts = PendingSection();

    BuildTooltips();

    // Pets: sección opcional, igual que los efectos.
    s_Pets.clear();
    const int petSize = s_PendingPets.recordSize;
    if (SectionComplete(s_PendingPets) && petSize > 0) {
        for (size_t off = 0; off + petSize <= s_PendingPets.records.size(); off += petSize) {
            Proto::CATALOG_PET pet = {};
            memcpy(&pet, &s_PendingPets.records[off], (std::min)((int)sizeof(pet), petSize));
            if (pet.Item < ITEM_MAX_EX) s_Pets[pet.Item] = pet;
        }
    }

    // Efectos: sección opcional (un server sin Data/Custom/Items no la manda
    // completa y el resto del catálogo vale igual).
    s_Effects.clear();
    const int effectSize = s_PendingEffects.recordSize;
    if (SectionComplete(s_PendingEffects) && effectSize > 0) {
        for (size_t off = 0; off + effectSize <= s_PendingEffects.records.size(); off += effectSize) {
            ItemEffect effect = {};
            memcpy(&effect.Data, &s_PendingEffects.records[off], (std::min)((int)sizeof(effect.Data), effectSize));
            Proto::CATALOG_EFFECT& data = effect.Data;
            if (data.Item >= ITEM_MAX_EX || data.BoneCount == 0 || data.BoneCount > Proto::CATALOG_EFFECT_MAX_BONES) continue;
            data.Texture[sizeof(data.Texture) - 1] = 0;
            effect.Bitmap = (data.Texture[0] != 0) ? LoadTexture(data.Texture) : (data.Bitmap != 0xFFFF ? (int)data.Bitmap : -1);
            if (data.Type == Proto::CATALOG_EFFECT_SPRITE && effect.Bitmap < 0) continue;
            s_Effects[data.Item].push_back(effect);
        }
    }
    m_FogMap = -1;
    m_Loaded = true;
}

void CContentCatalog::ApplyItem(const BYTE* record, int recordSize)
{
    // Registros más largos: se ignora lo que no se conoce.  Más cortos: el
    // resto queda en 0 (formato tolerante, ver el diseño).
    Proto::CATALOG_ITEM row = {};
    memcpy(&row, record, (std::min)((int)sizeof(row), recordSize));
    if (row.Index >= ITEM_MAX_EX) return;

    ITEM_ATTRIBUTE* attr = Attributes() + row.Index;
    // El nombre es el del Item.txt del server; la traducción (F3:F0) lo pisa
    // después en ApplyTexts.
    memset(attr->Name, 0, sizeof(attr->Name));
    NetText::FromServer(attr->Name, sizeof(attr->Name), row.Name, sizeof(row.Name));
    attr->TwoHand = row.TwoHand != 0;
    attr->Level = ClampByte(row.Level);
    attr->Width = row.Width;
    attr->Height = row.Height;
    attr->DamageMin = ClampByte(row.DamageMin);
    attr->DamageMax = ClampByte(row.DamageMax);
    attr->DefenseRate = ClampByte(row.DefenseSuccessRate);
    attr->Defense = ClampByte(row.Defense);
    attr->MagicDefense = ClampByte(row.MagicDefense);
    attr->AttackSpeed = ClampByte(row.AttackSpeed);
    attr->WalkSpeed = ClampByte(row.WalkSpeed);
    attr->Durability = row.Durability;
    attr->MagicDurability = row.MagicDurability;
    attr->MagicPower = ClampByte(row.MagicDamageRate);
    attr->RequireStrength = row.RequireStrength;
    attr->RequireAgility = row.RequireDexterity;
    attr->RequireEnergy = ClampByte(row.RequireEnergy);
    attr->RequireLevel = ClampByte(row.RequireLevel);
    attr->Value = ClampByte((int)row.Value);
    attr->Money = (int)row.BuyMoney;
    memcpy(attr->RequireClass, row.RequireClass, sizeof(attr->RequireClass));
    memcpy(attr->Resistance, row.Resistance, sizeof(attr->Resistance));

    ItemExtraData& extra = s_Items[row.Index];
    extra.Present = true;
    extra.Skill = row.Skill;
    extra.Behavior = (row.Behavior < ITEM_MAX_EX) ? row.Behavior : row.Index;
    extra.Slot = (row.Slot < 12) ? row.Slot : -1;
    extra.RequireClassDL = row.RequireClassDL;
#if MU_VERSION >= MU_VERSION_099
    extra.RequireLeadership = row.RequireLeadership;
#endif
    if (row.Flags & Proto::CATALOG_ITEM_HAS_GLOW) {
        extra.HasGlow = true;
        extra.Glow[0] = ((row.GlowColor >> 16) & 0xFF) / 255.0f;
        extra.Glow[1] = ((row.GlowColor >> 8) & 0xFF) / 255.0f;
        extra.Glow[2] = (row.GlowColor & 0xFF) / 255.0f;
    }
    if (row.Flags & Proto::CATALOG_ITEM_HAS_POSE) {
        extra.HasPose = true;
        extra.Pose = { row.PositionX, row.PositionY, row.RotationX, row.RotationY, row.RotationZ, row.Scale };
    }
    if (row.CustomWing != 0) {
        extra.HasWing = true;
        extra.Wing = { (BYTE)(row.CustomWing - 1), row.WingDefenseConstA, row.WingIncDamageConstA,
                       row.WingIncDamageConstB, row.WingDecDamageConstA, row.WingDecDamageConstB };
    }
    if (row.Flags & Proto::CATALOG_ITEM_HAS_ENTITY) {
        row.EntityFolder[sizeof(row.EntityFolder) - 1] = 0;
        row.EntityName[sizeof(row.EntityName) - 1] = 0;
        extra.EntityModel = LoadItemModel(row.Index, row.EntityFolder, row.EntityName, -1);
        if (extra.EntityModel >= MODEL_MAX_VANILLA && !s_DynamicModelItem.count(extra.EntityModel))
            s_DynamicModelItem[extra.EntityModel] = row.Index;
    }
    if (row.Flags & Proto::CATALOG_ITEM_HAS_MODEL) {
        row.ModelFolder[sizeof(row.ModelFolder) - 1] = 0;
        row.ModelName[sizeof(row.ModelName) - 1] = 0;
        // Un vanilla (o un índice libre por debajo de 512) usa su slot de
        // siempre, type + 400: así lo dibujan todos los caminos del binario.
        const int fixedSlot = (row.Index < ITEM_MAX_VANILLA) ? row.Index + ITEM_MODEL_BASE : -1;
        extra.Model = LoadItemModel(row.Index, row.ModelFolder, row.ModelName, fixedSlot);
        if (extra.Model >= MODEL_MAX_VANILLA && !s_DynamicModelItem.count(extra.Model))
            s_DynamicModelItem[extra.Model] = row.Index;
    }
}

// Carpeta por defecto del modelo de un item: Item\NN-sección\III\ (la misma
// que usa el server cuando el TOML no da `folder`).  Sirve de respaldo para un
// server con datos viejos que todavía manda la ruta anterior (Item\Custom\...),
// que ya no existe en el cliente.
static bool DefaultItemFolder(int index, char* out, size_t size)
{
    static const char* const kSections[16] = {
        "swords", "axes", "maces", "spears", "bows", "staffs", "shields", "helms",
        "armors", "pants", "gloves", "boots", "wings", "helpers", "potions", "scrolls",
    };
    int section, sub;
    if (index < 512) { section = index / 32; sub = index % 32; }
    else             { section = (index - 512) / 480; sub = (index - 512) % 480 + 32; }
    if (section < 0 || section >= 16) return false;
    Platform::TextFormatTruncated(out, size, Platform::TruncateText, "Item\\%02d-%s\\%03d\\", section, kSections[section], sub);
    return true;
}

int CContentCatalog::LoadItemModel(int index, const char* folder, const char* name, int fixedSlot)
{
    int slot = LoadModel(folder, name, fixedSlot);
    char def[64];
    if (slot < 0 && DefaultItemFolder(index, def, sizeof(def)) && Platform::TextCompareIgnoreCase(def, folder) != 0) {
        slot = LoadModel(def, name, fixedSlot);
        if (slot >= 0) Log("ContentCatalog: %s%s.bmd no está, se usó %s", folder, name, def);
    }
    return slot;
}

// Carga un BMD del catálogo.  `fixedSlot` >= 0 lo pone en ese slot; si no, va
// a un slot dinámico (una sola vez por ruta).  Las texturas van a la región
// del catálogo (>= BITMAP_CATALOG_BEGIN), que los mapas no reciclan.
int CContentCatalog::LoadModel(const char* folder, const char* name, int fixedSlot)
{
    char sub[96];
    if (!Models || !NormalizeFolder(folder, sub, sizeof(sub)) || !ValidName(name)) {
        Log("ContentCatalog: ruta de modelo inválida '%s' '%s'", folder, name);
        return -1;
    }
    const std::string key = std::string(sub) + name + "#" + std::to_string(fixedSlot);
    std::map<std::string, int>::iterator it = s_LoadedModels.find(key);
    if (it != s_LoadedModels.end()) return it->second;

    int slot = fixedSlot;
    if (slot < 0) {
        slot = MODEL_CLIENT_FIXED_END + m_NextDynamicModel++;
    }

    ResourceTables::EnsureModels(std::size_t(slot)+1);
    // Un slot fijo puede tener cargado el modelo vanilla del item.  AccessModel
    // no lo libera: sus tablas quedaban huérfanas y sus texturas con una
    // referencia que nadie devolvía.  Se libera como en el cambio de fondo del
    // char-select (Scene_RefreshCharSelectBackdrop): primero las mallas
    // residentes, que guardan punteros a la topología.
    if (fixedSlot >= 0) {
        BMD* previous = AsModel(Models) + slot;
        if (previous->NumBones > 0) {
            MeshDraw::Release();
            BMD__Release(previous);
        }
    }
    char dir[128];
    Platform::TextFormatTruncated(dir, sizeof(dir), Platform::TruncateText, "Data\\%s", sub);
    AccessModel(slot, dir, name, -1);
    const BYTE* model = (const BYTE*)(uintptr_t)Models + slot * BMD_STRIDE;
    if (*(const short*)(model + 0x24) <= 0) {
        Log("ContentCatalog: no se pudo cargar %s%s.bmd", dir, name);
        s_LoadedModels[key] = -1;
        return -1;
    }

    if (m_NextTexture == 0) m_NextTexture = BITMAP_CATALOG_BEGIN;
    const DWORD savedBegin = TextureBegin;
    const DWORD savedCurrent = TextureCurrent;
    TextureBegin = BITMAP_CATALOG_BEGIN;
    TextureCurrent = m_NextTexture;
    OpenTexture(slot, sub, 0x2600, '\x01');
    m_NextTexture = (int)TextureCurrent;
    TextureBegin = savedBegin;
    TextureCurrent = savedCurrent;

    if (const unsigned int twoSided = FindTwoSidedMeshes(model)) {
        s_TwoSidedMeshes[slot] = twoSided;
        Log("ContentCatalog: %s%s.bmd tiene caras invertidas, se dibuja de los dos lados (mallas 0x%x)", dir, name, twoSided);
    }
    s_LoadedModels[key] = slot;
    return slot;
}

void CContentCatalog::OpenClientModelTextures(int slot, const char* folder)
{
    if (m_NextTexture == 0) m_NextTexture = BITMAP_CATALOG_BEGIN;
    const DWORD savedBegin = TextureBegin;
    const DWORD savedCurrent = TextureCurrent;
    TextureBegin = BITMAP_CATALOG_BEGIN;
    TextureCurrent = m_NextTexture;
    OpenTexture(slot, folder, 0x2600, 1);
    m_NextTexture = (int)TextureCurrent;
    TextureBegin = savedBegin;
    TextureCurrent = savedCurrent;
}

void AssetList_OpenModelTexturesBounded(int slot, const char* folder, int textureEnd)
{
    // Las texturas nuevas del modelo, como mucho una por malla.
    const short meshes = *(const short*)((const char*)(uintptr_t)Models + (std::size_t)slot * BMD_STRIDE + 0x24);
    if ((int)TextureCurrent + meshes > textureEnd)
        gContentCatalog.OpenClientModelTextures(slot, folder);
    else
        OpenTexture(slot, folder, 0x2600, 1);
}

// Textura suelta de un efecto, en la región del catálogo.  Una vez por ruta.
int CContentCatalog::LoadTexture(const char* path)
{
    char sub[64];
    size_t n = 0;
    for (const char* p = path; *p && n + 1 < sizeof(sub); ++p) sub[n++] = (*p == '/') ? '\\' : *p;
    sub[n] = 0;
    if (n < 5 || sub[0] == '\\' || strstr(sub, "..") || strchr(sub, ':')) {
        Log("ContentCatalog: ruta de textura inválida '%s'", path);
        return -1;
    }
    std::map<std::string, int>::iterator it = s_LoadedTextures.find(sub);
    if (it != s_LoadedTextures.end()) return it->second;

    if (m_NextTexture == 0) m_NextTexture = BITMAP_CATALOG_BEGIN;
    const int slot = m_NextTexture++;
    ResourceTables::EnsureTextures(std::size_t(slot)+1);
    const char* ext = strrchr(sub, '.');
    const bool tga = ext && (Platform::TextCompareIgnoreCase(ext, ".tga") == 0);
    if (tga) OpenTGA(sub, slot, 0x2601, 0x2900, 0, '\x01');
    else     OpenJPG(sub, slot, 0x2601, 0x2900, 0, '\x01');
    s_LoadedTextures[sub] = slot;
    return slot;
}

namespace {
// Cómo sale cada efecto según dónde está el item.
enum class EffectPlace { Equipped, Ground, Inventory };
}

static void RunItemEffects(const std::map<int, std::vector<ItemEffect>>& effects, int itemType,
                           EffectPlace place, const void* c, void* modelPtr, float gridScale)
{
    if (itemType < 0 || !modelPtr) return;
    std::map<int, std::vector<ItemEffect>>::const_iterator it = effects.find(itemType);
    if (it == effects.end()) return;
    const std::uint8_t on = (place == EffectPlace::Equipped) ? Proto::CATALOG_EFFECT_ON_EQUIPPED
                          : (place == EffectPlace::Ground)   ? Proto::CATALOG_EFFECT_ON_GROUND
                                                             : Proto::CATALOG_EFFECT_ON_INVENTORY;
    if (place == EffectPlace::Inventory && gUserSettings.GetAntilag(ANTILAG_STATIC_EFFECTS)) return;
    bool blendSet = false;

    for (const ItemEffect& effect : it->second) {
        const Proto::CATALOG_EFFECT& data = effect.Data;
        if (!(data.On & on)) continue;
        const float pulse = (data.PulseSpeed != 0.0f) ? fabsf(sinf(WorldTime * data.PulseSpeed)) : 0.0f;
        const float scale = data.Scale + pulse * data.PulseScale;
        float light[3] = { data.Color[0] + pulse * data.PulseColor,
                           data.Color[1] + pulse * data.PulseColor,
                           data.Color[2] + pulse * data.PulseColor };
        float offset[3] = { data.Offset[0], data.Offset[1], data.Offset[2] };
        for (int b = 0; b < data.BoneCount; ++b) {
            if (data.Chance > 1 && rand() % data.Chance != 0) continue;
            float position[3];
            BMD_TransformPosition(modelPtr, (float*)(g_BoneScratch + data.Bones[b] * 0x30), offset, position, '\x01');
            if (data.Type == Proto::CATALOG_EFFECT_SPRITE) {
                if (place == EffectPlace::Equipped) {
                    Equipment_AddSprite((unsigned short)effect.Bitmap, position, scale, light, (intptr_t)c, 0.0f, 0);
                } else if (place == EffectPlace::Ground) {
                    CreateSprite((unsigned short)effect.Bitmap, position, scale, light, (intptr_t)c, 0.0f, 0);
                } else {
                    // Como RenderSprite (0x479670), pero en el momento: el pool
                    // de sprites se dibuja después, con la cámara del mundo.
                    if (!blendSet) { GL_SetBlendAdditive(); blendSet = true; }
                    const char* bitmap = (const char*)&DAT_083a7cc0 + effect.Bitmap * TEXTURE_STRIDE;
                    const float size = scale * gridScale;
                    RenderSprite_0(effect.Bitmap, position, size * *(const float*)bitmap,
                                   size * *(const float*)(bitmap + 4), light, 0.0f, 0.0f, 0.0f, 1.0f, 1.0f);
                }
            } else if (data.Type == Proto::CATALOG_EFFECT_PARTICLE && place != EffectPlace::Inventory) {
                Particle_Spawn(data.Particle, position, (float*)((BYTE*)c + 28), light, data.SubType, scale, 0);
            }
        }
    }
}

void CContentCatalog::RunEquippedEffects(const void* c, int model, void* modelPtr) const
{
    if (s_ModelEffects.count(model)) {
        RunItemEffects(s_ModelEffects, model, EffectPlace::Equipped, c, modelPtr, 1.0f);
        return;
    }
    if (s_Effects.empty()) return;
    RunItemEffects(s_Effects, GetModelItemType(model), EffectPlace::Equipped, c, modelPtr, 1.0f);
}

void CContentCatalog::SetModelEffects(int model, const std::vector<Proto::CATALOG_EFFECT>& effects)
{
    if (model < 0) return;
    std::vector<ItemEffect>& out = s_ModelEffects[model];
    out.clear();
    for (const Proto::CATALOG_EFFECT& data : effects) {
        if (data.BoneCount == 0 || data.BoneCount > Proto::CATALOG_EFFECT_MAX_BONES) continue;
        ItemEffect effect = {};
        effect.Data = data;
        effect.Bitmap = data.Bitmap;
        out.push_back(effect);
    }
    if (out.empty()) s_ModelEffects.erase(model);
}

void CContentCatalog::RunGroundEffects(const void* object, int model, void* modelPtr) const
{
    if (s_Effects.empty()) return;
    RunItemEffects(s_Effects, GetModelItemType(model), EffectPlace::Ground, object, modelPtr, 1.0f);
}

void CContentCatalog::RunInventoryEffects(int model, void* modelPtr, float scale) const
{
    if (s_ModelEffects.count(model)) {
        RunItemEffects(s_ModelEffects, model, EffectPlace::Inventory, nullptr, modelPtr, scale);
        return;
    }
    if (s_Effects.empty()) return;
    RunItemEffects(s_Effects, GetModelItemType(model), EffectPlace::Inventory, nullptr, modelPtr, scale);
}

int CContentCatalog::GetItemSkill(int type) const
{
    if (type < 0 || type >= ITEM_MAX_EX || !s_Items[type].Present) return -1;
    return s_Items[type].Skill;
}

int CContentCatalog::GetItemBehavior(int type) const
{
    if (type < 0 || type >= ITEM_MAX_EX || !s_Items[type].Present) return type;
    return s_Items[type].Behavior;
}

int CContentCatalog::GetItemModel(int type) const
{
    if (type < 0 || type >= ITEM_MAX_EX) return type + ITEM_MODEL_BASE;
    const ItemExtraData& extra = s_Items[type];
    if (extra.Model >= 0) return extra.Model;
    if (type < ITEM_MAX_VANILLA) return type + ITEM_MODEL_BASE;
    // Agregado sin modelo propio: el de su comportamiento, o el primero de
    // su sección.
    const int behavior = extra.Present ? extra.Behavior : type;
    if (behavior != type && behavior >= 0 && behavior < ITEM_MAX_EX) return GetItemModel(behavior);
    return GetItemSection(type) * ITEM_MAX_TYPE_VANILLA + ITEM_MODEL_BASE;
}

bool CContentCatalog::IsTwoSidedMesh(int model, int mesh) const
{
    if (mesh < 0 || mesh >= 32) return false;
    std::map<int, unsigned int>::const_iterator it = s_TwoSidedMeshes.find(model);
    return it != s_TwoSidedMeshes.end() && (it->second & (1u << mesh)) != 0;
}

int CContentCatalog::GetModelItemType(int model) const
{
    if (model >= ITEM_MODEL_BASE && model < ITEM_MODEL_BASE + ITEM_MAX_VANILLA) return model - ITEM_MODEL_BASE;
    std::map<int, int>::const_iterator it = s_DynamicModelItem.find(model);
    return (it == s_DynamicModelItem.end()) ? -1 : it->second;
}

bool CContentCatalog::GetItemGlow(int type, float rgb[3]) const
{
    if (type < 0 || type >= ITEM_MAX_EX || !s_Items[type].HasGlow) return false;
    memcpy(rgb, s_Items[type].Glow, sizeof(float) * 3);
    return true;
}

const CatalogItemPose* CContentCatalog::GetItemPose(int type) const
{
    if (type < 0 || type >= ITEM_MAX_EX || !s_Items[type].HasPose) return nullptr;
    return &s_Items[type].Pose;
}

const char* CContentCatalog::GetLongItemName(int type) const
{
    const std::map<int, std::string>::const_iterator it = s_LongItemNames.find(type);
    return it != s_LongItemNames.end() ? it->second.c_str() : nullptr;
}

const char* CContentCatalog::GetItemLevelName(int type, int level) const
{
    return GetItemLevelTooltip(type, level, -1);
}

const char* CContentCatalog::GetItemLevelTooltip(int type, int level, int line) const
{
    if (type < 0 || level < 0 || level > 15 || line < -1 || line > 14) return nullptr;
    const std::map<int, std::string>::const_iterator it = s_ItemLevelTexts.find((type << 8) | ((line + 1) << 4) | level);
    return it != s_ItemLevelTexts.end() ? it->second.c_str() : nullptr;
}

const char* CContentCatalog::GetLongSkillName(int index) const
{
    const std::map<int, std::string>::const_iterator it = s_LongSkillNames.find(index);
    return it != s_LongSkillNames.end() ? it->second.c_str() : nullptr;
}

int CContentCatalog::GetSkillDamage(int index) const
{
    if (!s_SkillDamageInit || index < 0 || index >= MAX_CATALOG_SKILL) return -1;
    return s_SkillDamage[index];
}

int CContentCatalog::GetSkillRequireLeadership(int index) const
{
    if (index < 0 || index >= MAX_CATALOG_SKILL) return 0;
    return s_SkillLeadership[index];
}

const char* CContentCatalog::GetItemName(int type) const
{
    if (const char* name = GetLongItemName(type)) return name;
    const ITEM_ATTRIBUTE* attr = Attributes();
    if (!attr || type < 0 || type >= ITEM_MAX_EX) return "";
    // Name[30] puede venir sin el 0 de un item.bmd ajeno.
    return memchr(attr[type].Name, 0, sizeof(attr[type].Name)) ? attr[type].Name : "";
}

const char* CContentCatalog::GetSkillName(int index) const
{
    if (const char* name = GetLongSkillName(index)) return name;
    if (index < 0 || index >= MAX_SKILL_NAME) return "";
    const char* name = SkillName(SkillAttribute.Raw, index);
    return memchr(name, 0, SKILL_NAME_SIZE) ? name : "";
}

char* CContentCatalog::GetMonsterText(int index) const
{
    if (index < 0 || index >= MAX_CATALOG_MONSTER || s_MonsterTexts[index][0] == 0) return nullptr;
    return s_MonsterTexts[index];
}

const CatalogMonster* CContentCatalog::GetMonster(int index) const
{
    if (index < 0 || index >= MAX_CATALOG_MONSTER || !s_Monsters[index].Present) return nullptr;
    return &s_Monsters[index];
}

bool CContentCatalog::GetMapFog(int map, float day[3], float night[3]) const
{
    if (map < 0 || map >= MAX_CATALOG_MAP || !s_Fog[map].Present) return false;
    memcpy(day, s_Fog[map].Day, sizeof(float) * 3);
    memcpy(night, s_Fog[map].Night, sizeof(float) * 3);
    return true;
}

void CContentCatalog::GetFogRange(int map, float& start, float& end) const
{
    start = 2000.0f; end = 2700.0f;   // MapFog.h del DLL
    if (map < 0 || map >= MAX_CATALOG_MAP || !s_Fog[map].Present) return;
    start = s_Fog[map].Start; end = s_Fog[map].End;
}

void CContentCatalog::GetFogColor(int map, float rgba[4])
{
    const DWORD now = Platform::GetTimer().Ticks();
    if (map != m_FogMap || now - m_FogTick >= 10000) {
        m_FogMap = map;
        m_FogTick = now;
        float day[3] = { 127 / 255.0f, 178 / 255.0f, 1.0f };   // MapFog.h del DLL
        float night[3] = { 51 / 255.0f, 51 / 255.0f, 51 / 255.0f };
        GetMapFog(map, day, night);
        const auto time = Platform::GetTimer().LocalTime();
        const float minute = time.wMinute / 60.0f;
        float t = 0.0f;
        if (time.wHour == 7) t = minute;
        else if (time.wHour > 7 && time.wHour < 20) t = 1.0f;
        else if (time.wHour == 20) t = 1.0f - minute;
        for (int i = 0; i < 3; ++i) m_FogColor[i] = (1.0f - t) * night[i] + t * day[i];
        m_FogColor[3] = 1.0f;
    }
    memcpy(rgba, m_FogColor, sizeof(m_FogColor));
}

const CatalogWing* CContentCatalog::GetItemWing(int type) const
{
    if (type < 0 || type >= ITEM_MAX_EX || !s_Items[type].HasWing) return nullptr;
    return &s_Items[type].Wing;
}

int CContentCatalog::GetWingItem(int index) const
{
    for (int type = 0; type < ITEM_MAX_EX; ++type)
        if (s_Items[type].HasWing && s_Items[type].Wing.Index == index) return type;
    return -1;
}

bool CContentCatalog::HasOwnModel(int type) const
{
    return type >= 0 && type < ITEM_MAX_EX && s_Items[type].Model >= 0;
}

void CContentCatalog::SetEntityPart(const void* c, int part, int itemType)
{
    InitEntityParts();
    const int idx = EntityIndex(c);
    if (idx < 0 || part < 0 || part >= ENTITY_PARTS) return;
    EntityPart& entry = s_EntityParts[idx][part];
    entry = { -1, -1 };
    if (itemType < 0 || itemType >= ITEM_MAX_EX) return;
    const ItemExtraData& extra = s_Items[itemType];
    const int own = (extra.EntityModel >= 0) ? extra.EntityModel : extra.Model;
    if (own < 0) return;
    // El helper guarda el pet vanilla (816..819); el resto, el modelo lógico.
    const int logic = (part == 8) ? ItemModel(GetItemBehavior(itemType)) : ItemEntityModel(itemType);
    if (logic == own) return;
    entry = { (short)logic, (short)own };
}

void CContentCatalog::ClearEntityParts(const void* c)
{
    InitEntityParts();
    const int idx = EntityIndex(c);
    if (idx < 0) return;
    for (EntityPart& part : s_EntityParts[idx]) part = { -1, -1 };
}

void CContentCatalog::GetEntityPartModels(const void* c, int part, short& logic, short& own) const
{
    logic = own = -1;
    const int idx = EntityIndex(c);
    if (!s_EntityPartsInit || idx < 0 || part < 0 || part >= ENTITY_PARTS) return;
    logic = s_EntityParts[idx][part].Logic;
    own = s_EntityParts[idx][part].Own;
}

void CContentCatalog::SetEntityPartModels(const void* c, int part, short logic, short own)
{
    InitEntityParts();
    const int idx = EntityIndex(c);
    if (idx < 0 || part < 0 || part >= ENTITY_PARTS) return;
    s_EntityParts[idx][part] = { logic, own };
}

int CContentCatalog::EntityDrawModel(const void* c, int model) const
{
    if (!s_EntityPartsInit || model < 0) return model;
    const int idx = EntityIndex(c);
    if (idx < 0) return model;
    for (const EntityPart& part : s_EntityParts[idx])
        if (part.Logic == model && part.Own >= 0) return part.Own;
    return model;
}

int CContentCatalog::EntityHelperModel(const void* c) const
{
    if (!s_EntityPartsInit) return -1;
    const int idx = EntityIndex(c);
    return (idx < 0) ? -1 : s_EntityParts[idx][8].Own;
}

int CContentCatalog::LogicModel(int model) const
{
    if (model < MODEL_MAX_VANILLA) return model;
    const int itemType = GetModelItemType(model);
    if (itemType < 0) return model;
    const int behavior = GetItemBehavior(itemType);
    return (behavior >= 0 && behavior < ITEM_MAX_VANILLA) ? ItemModel(behavior) : model;
}

int CContentCatalog::GetItemSlot(int type) const
{
    if (type < 0 || type >= ITEM_MAX_EX || !s_Items[type].Present) return -1;
    return s_Items[type].Slot;
}

int CContentCatalog::GetItemRequireClassDL(int type) const
{
    if (type < 0 || type >= ITEM_MAX_EX || !s_Items[type].Present) return 0;
    return s_Items[type].RequireClassDL;
}

int CContentCatalog::GetItemRequireLeadership(int type) const
{
    if (type < 0 || type >= ITEM_MAX_EX || !s_Items[type].Present) return 0;
    return s_Items[type].RequireLeadership;
}

const Proto::CATALOG_PET* CContentCatalog::GetPet(int itemType) const
{
    std::map<int, Proto::CATALOG_PET>::const_iterator it = s_Pets.find(itemType);
    return (it == s_Pets.end()) ? nullptr : &it->second;
}

const Proto::CATALOG_PET* CContentCatalog::GetPetByModel(int model) const
{
    if (s_Pets.empty()) return nullptr;
    const int itemType = GetModelItemType(model);
    return (itemType < 0) ? nullptr : GetPet(itemType);
}

int CContentCatalog::GetTooltipCount(int itemType) const
{
    std::map<int, std::vector<Proto::CATALOG_TOOLTIP>>::const_iterator it = s_Tooltips.find(itemType);
    return (it == s_Tooltips.end()) ? 0 : (int)it->second.size();
}

const Proto::CATALOG_TOOLTIP* CContentCatalog::GetTooltipLine(int itemType, int index) const
{
    std::map<int, std::vector<Proto::CATALOG_TOOLTIP>>::const_iterator it = s_Tooltips.find(itemType);
    if (it == s_Tooltips.end() || index < 0 || index >= (int)it->second.size()) return nullptr;
    return &it->second[index];
}
