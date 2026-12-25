#include "stdafx.h"
#include "game/item/ItemSets.h"

#if MU_VERSION >= MU_VERSION_099

#include <map>
#include <vector>
#include "globals.h"
#include "functions.h"
#include "structs.h"
#include "assets/data/ContentCatalog.h"
#include "assets/text/ClientText.h"
#include "game/item/ItemDefines.h"
#include "game/item/ItemTypes.h"
#include "net/Protocol/GameServerProtocol.h"
#include "render/Gfx.h"
#include "app/core/Font.h"
#include "app/core/Window.h"
#include "platform/Text.h"

void Item_FormatName(const ITEM* ip, char* name);   // ui/RenderItemInfo.cpp

namespace ItemSets
{
namespace
{
std::vector<Set> s_Sets;
// tipo de ítem -> (índice del set, lugar de la pieza)
std::map<int, std::pair<int, int>> s_Items;

// Números de opción del server (Common/ItemSets.h, eItemSetOption), que son
// los de Webzen.
enum
{
    OptionStrength = 0, OptionAgility = 1, OptionEnergy = 2, OptionVitality = 3,
    OptionMinDamage = 5, OptionMaxDamage = 6, OptionMagicDamage = 7, OptionAttackRate = 9,
    OptionDefense = 10, OptionMaxLife = 11, OptionMaxMana = 12, OptionMaxAG = 13,
    OptionAGRecovery = 14, OptionCritRate = 15, OptionCritDamage = 16, OptionExcRate = 17,
    OptionExcDamage = 18, OptionSkillDamage = 19, OptionDoubleDamage = 20,
    OptionIgnoreDefense = 21, OptionShieldDefense = 22,
};

// Nombre del stat en GlobalText: 166 fuerza, 167 agilidad, 168 energía, 169
// vitalidad (los mismos que usa el resultado de las frutas).
const char* StatName(int stat)
{
    static const int kText[StatCount] = { 166, 167, 168, 169 };
    return (stat >= 0 && stat < StatCount) ? GlobalText[kText[stat]] : "";
}

bool OptionText(int id, ClientTextId& text)
{
    switch (id) {
    case OptionMinDamage:     text = ClientTextId::SetOptMinDamage; return true;
    case OptionMaxDamage:     text = ClientTextId::SetOptMaxDamage; return true;
    case OptionMagicDamage:   text = ClientTextId::SetOptMagicDamage; return true;
    case OptionAttackRate:    text = ClientTextId::SetOptAttackRate; return true;
    case OptionDefense:       text = ClientTextId::SetOptDefense; return true;
    case OptionMaxLife:       text = ClientTextId::SetOptMaxLife; return true;
    case OptionMaxMana:       text = ClientTextId::SetOptMaxMana; return true;
    case OptionMaxAG:         text = ClientTextId::SetOptMaxAG; return true;
    case OptionAGRecovery:    text = ClientTextId::SetOptAGRecovery; return true;
    case OptionCritRate:      text = ClientTextId::SetOptCritRate; return true;
    case OptionCritDamage:    text = ClientTextId::SetOptCritDamage; return true;
    case OptionExcRate:       text = ClientTextId::SetOptExcRate; return true;
    case OptionExcDamage:     text = ClientTextId::SetOptExcDamage; return true;
    case OptionSkillDamage:   text = ClientTextId::SetOptSkillDamage; return true;
    case OptionDoubleDamage:  text = ClientTextId::SetOptDoubleDamage; return true;
    case OptionIgnoreDefense: text = ClientTextId::SetOptIgnoreDefense; return true;
    case OptionShieldDefense: text = ClientTextId::SetOptShieldDefense; return true;
    default: return false;
    }
}

const ITEM* WearSlot(int slot)
{
    if (!CharacterMachine) return nullptr;
    return reinterpret_cast<const ITEM*>(static_cast<const BYTE*>(CharacterMachine) + 536 + slot * sizeof(ITEM));
}

// Escribe una línea de la lista de texto del tooltip.
void PutLine(int line, int color, int bold, const char* text)
{
    if (line < 0 || line >= 30) return;
    snprintf(TextList + line * 100, 100, "%s", text);
    TextListColor[line] = color;
    TextBold[line] = bold;
}
} // namespace

void Clear()
{
    s_Sets.clear();
    s_Items.clear();
}

void Load(const BYTE* records, int recordSize, int count)
{
    Clear();
    if (!records || recordSize != (int)sizeof(Proto::CATALOG_ITEM_SET) || count <= 0) return;
    for (int n = 0; n < count; ++n) {
        Proto::CATALOG_ITEM_SET row;
        memcpy(&row, records + (size_t)n * sizeof(row), sizeof(row));
        Set set;
        set.Id = row.Id;
        memcpy(set.Name, row.Name, sizeof(row.Name));
        set.Name[sizeof(set.Name) - 1] = 0;
        for (int i = 0; i < MaxPieces && i < row.PieceCount; ++i) {
            if (row.Piece[i].Item == 0xFFFF || row.Piece[i].Item >= ITEM_MAX_EX) continue;
            set.Piece[set.PieceCount] = row.Piece[i].Item;
            set.PieceStat[set.PieceCount] = (row.Piece[i].Stat < StatCount) ? row.Piece[i].Stat : -1;
            ++set.PieceCount;
        }
        set.TierCount = (row.TierCount < MaxTiers) ? row.TierCount : MaxTiers;
        for (int tier = 0; tier < set.TierCount; ++tier)
            for (int i = 0; i < TierOptions; ++i)
                if (row.Tier[tier][i].Option != 0xFF) set.Tier[tier][i] = Option{ row.Tier[tier][i].Option, row.Tier[tier][i].Value };
        for (int i = 0; i < FullOptions && i < row.FullCount; ++i)
            if (row.Full[i].Option != 0xFF) set.Full[set.FullCount++] = Option{ row.Full[i].Option, row.Full[i].Value };
        const int index = (int)s_Sets.size();
        for (int i = 0; i < set.PieceCount; ++i)
            s_Items.emplace(set.Piece[i], std::make_pair(index, i));   // un ítem va en un solo set
        s_Sets.push_back(set);
    }
}

bool IsOption(int ext)
{
    const int kind = ext & 3, bonus = (ext >> 2) & 3;
    return (kind == 1 || kind == 2) && (bonus == 1 || bonus == 2);
}

int OptionOf(const ITEM* item)
{
    return (item && IsOption(item->byColorState)) ? item->byColorState : 0;
}

const Set* Find(int itemType)
{
    const auto it = s_Items.find(itemType);
    return (it != s_Items.end()) ? &s_Sets[it->second.first] : nullptr;
}

const Set* SetOf(const ITEM* item)
{
    if (!item || item->Type < 0 || !IsOption(item->byColorState)) return nullptr;
    return Find(item->Type);
}

int StatBonus(const ITEM* item, int* stat)
{
    if (stat) *stat = -1;
    if (!item || item->Type < 0 || !IsOption(item->byColorState)) return 0;
    const auto it = s_Items.find(item->Type);
    if (it == s_Items.end()) return 0;
    const int pieceStat = s_Sets[it->second.first].PieceStat[it->second.second];
    if (pieceStat < 0) return 0;
    if (stat) *stat = pieceStat;
    return ((item->byColorState >> 2) & 3) * 5;
}

int CountEquipped(const Set& set)
{
    int count = 0;
    for (int piece = 0; piece < set.PieceCount; ++piece) {
        for (int slot = 0; slot < 12; ++slot) {
            const ITEM* item = WearSlot(slot);
            // Como el server: una pieza rota no cuenta.
            if (item && item->Type == set.Piece[piece] && item->Durability > 0 && IsOption(item->byColorState)) {
                ++count;
                break;
            }
        }
    }
    return count;
}

bool HeroWearsAny()
{
    for (int slot = 0; slot < 12; ++slot)
        if (IsAncient(WearSlot(slot))) return true;
    return false;
}

// Mismas cuentas que CItem::Convert del server para un ancient: lo que suma un
// excelente y además lo propio del set, sobre el nivel de ítem + 30.  El ítem
// llega de ItemConvert_Local con la base y el bono por +N ya puestos.
void ApplyItemBonus(ITEM* ip)
{
    if (!IsAncient(ip) || ip->Type >= ITEM_MAX_EX) return;
    const std::uintptr_t base = ItemAttribute_Base();
    if (!base) return;
    const ITEM_ATTRIBUTE* p = &reinterpret_cast<const ITEM_ATTRIBUTE*>(base)[ip->Type];
    const int level = p->Level;
    const int setLevel = level + 30;
    const int type = ItemBehaviorType(ip->Type);
    // Un ancient no es excelente; si igual llegara con excelente, esa parte ya
    // la sumó ItemConvert_Local.
    const bool excellent = (ip->Option1 & 0x3F) != 0;

    if (level != 0) {
        const int damage = (excellent ? 0 : 25 * p->DamageMin / level + 5) + setLevel / 40 + 5;
        if (p->DamageMin) ip->DamageMin = (WORD)(ip->DamageMin + damage);
        if (p->DamageMax) ip->DamageMax = (WORD)(ip->DamageMax + damage);
        if (p->DefenseRate)
            ip->SuccessfulBlocking = (BYTE)(ip->SuccessfulBlocking + (excellent ? 0 : 25 * p->DefenseRate / level + 5) + setLevel / 40 + 5);
    }
    if (p->Defense) {
        if (type >= ITEM_SHIELD_BASE && type < ITEM_HELM_BASE) {
            ip->Defense = (WORD)(ip->Defense + ip->Defense * 20 / setLevel + 2);
        } else if (level != 0) {
            if (excellent) {
                ip->Defense = (WORD)(ip->Defense + ip->Defense * 3 / setLevel + setLevel / 30 + 2);
            } else {
                // El server suma el bono por +N al final: se separa para aplicar
                // las dos cuentas sobre la defensa de la tabla.
                const int plus = ip->Defense - p->Defense;
                int defense = p->Defense;
                defense += defense * 12 / level + level / 5 + 4;
                defense += defense * 3 / setLevel + setLevel / 30 + 2;
                ip->Defense = (WORD)(defense + plus);
            }
        }
    }
}

bool FormatOption(const Option& option, char* out, size_t capacity)
{
    if (!out || capacity == 0) return false;
    out[0] = 0;
    if (option.Id >= OptionStrength && option.Id <= OptionVitality) {
        FormatStatBonus(option.Id, option.Value, out, capacity);
        return true;
    }
    ClientTextId text;
    if (!OptionText(option.Id, text)) return false;
    snprintf(out, capacity, gClientText.Get(text), option.Value);
    return true;
}

void FormatStatBonus(int stat, int value, char* out, size_t capacity)
{
    snprintf(out, capacity, gClientText.Get(ClientTextId::SetStatBonus), StatName(stat), value);
}

int AppendSetLines(const Set& set, int line, int maxLines)
{
    if (maxLines > 30) maxLines = 30;
    const int worn = CountEquipped(set);
    char text[100];
    if (line < maxLines) {
        snprintf(text, sizeof(text), gClientText.Get(ClientTextId::SetHeader), set.Name, worn, set.PieceCount);
        PutLine(line++, 3, 1, text);
    }
    // Con N piezas valen los escalones de 2 a N (Tier[0] = 2 piezas).
    for (int tier = 0; tier < set.TierCount; ++tier) {
        const bool active = worn >= tier + 2;
        for (int i = 0; i < TierOptions; ++i) {
            if (set.Tier[tier][i].Id < 0 || line >= maxLines) continue;
            if (FormatOption(set.Tier[tier][i], text, sizeof(text))) PutLine(line++, active ? 1 : 10, 0, text);
        }
    }
    const bool full = set.PieceCount > 0 && worn >= set.PieceCount;
    for (int i = 0; i < set.FullCount; ++i) {
        if (line >= maxLines) break;
        if (FormatOption(set.Full[i], text, sizeof(text))) PutLine(line++, full ? 1 : 10, 0, text);
    }
    return line;
}

bool RenderGroundName(const ITEM_t* ground, bool sort)
{
    if (!ground || !SetOf(&ground->Item)) return false;
    char name[100];
    Item_FormatName(&ground->Item, name);   // ya trae el nombre del set y el +N
    // Skill, suerte y opción, como en RenderItemName.
    const int level = ground->Item.Level;   // byte de opciones crudo
    char text[256];
    snprintf(text, sizeof(text), "%s%s%s%s", name,
             (level & 0x80) != 0 ? GlobalText[176] : "",
             ((level & 3) != 0 || (ground->Item.Option1 & 0x40) != 0) ? GlobalText[177] : "",
             (level & 4) != 0 ? GlobalText[178] : "");

    gFont.SelectFont(gFont.GetTextDC(), gFont.GetFont(FONT_BOLD));
    // El texto sale como m_dwTextColor x glColor y el fondo también se modula:
    // el color va en m_dwTextColor y el glColor queda en blanco.
    Gfx::Color3f(1.0f, 1.0f, 1.0f);
    const auto back = m_dwBackColor;
    const auto fore = m_dwTextColor;
    m_dwTextColor = 0xFF00FF00u;            // verde
    m_dwBackColor = 0xFFC83C3Cu;            // (60, 60, 200)
    SIZE sz = { 0, 0 };
    gFont.MeasureText(gFont.GetTextDC(), text, Platform::TextLength(text), &sz);
    const int half = 640 * (sz.cx / 2) / (int)gWindow.GetWidth();
    const BYTE* o = reinterpret_cast<const BYTE*>(&ground->Object);
    // Posición de pantalla del ítem: Object + 0x5c / 0x5e, como RenderItemName.
    const int x = (sort ? (int)*(const short*)(o + 0x5c) : (int)MouseX) - half;
    const int y = (sort ? (int)*(const short*)(o + 0x5e) : (int)MouseY) - 15;
    RenderText(x, y, text, 0, 0, (SIZE*)3);
    m_dwBackColor = back;
    m_dwTextColor = fore;
    return true;
}

void RenderInventoryBar(int startX, int startY)
{
    // Los sets distintos que lleva el héroe, en el orden de los lugares de equipo.
    const Set* worn[12] = {};
    int count = 0;
    for (int slot = 0; slot < 12; ++slot) {
        const Set* set = SetOf(WearSlot(slot));
        if (!set) continue;
        bool seen = false;
        for (int i = 0; i < count; ++i) seen = seen || worn[i] == set;
        if (!seen) worn[count++] = set;
    }
    if (count == 0) return;

    // La textura es la barra sola (162 x 20, en una de 256 x 32); el texto va encima.
    constexpr int kBarW = 162, kBarH = 20;
    static int texture = -1;
    if (texture < 0) texture = gContentCatalog.LoadClientTexture("Interface/setitem.jpg");
    const int x = startX + 14, y = startY + 22;
    Gfx::Color3f(1.0f, 1.0f, 1.0f);
    EnableAlphaTest(true);
    if (texture >= 0)
        GL_DrawTexture(texture, (float)x, (float)y, (float)kBarW, (float)kBarH, 0.0f, 0.0f, kBarW / 256.0f, kBarH / 32.0f, 1, 1);
    gFont.SelectFont(gFont.GetTextDC(), gFont.GetFont(FONT_BOLD));
    m_dwBackColor = 0;
    m_dwTextColor = 0xFF00FF00u;       // verde, como el nombre de un ancient
    RenderText(x, y + 5, const_cast<char*>(gClientText.Get(ClientTextId::SetOptionBar)), kBarW * (int)gWindow.GetWidth() / 640, 1, nullptr);
    m_dwTextColor = 0xFFFFFFFFu;
    gFont.SelectFont(gFont.GetTextDC(), gFont.GetFont(FONT_NORMAL));

    if ((int)MouseX < x || (int)MouseX >= x + kBarW || (int)MouseY < y || (int)MouseY >= y + kBarH) return;
    int line = 0;
    PutLine(line++, 3, 1, gClientText.Get(ClientTextId::SetOptionInfo));
    for (int i = 0; i < count && line < 29; ++i) {
        PutLine(line++, 0, 0, "\n");
        line = AppendSetLines(*worn[i], line, 30);
    }
    CharMenu_RenderTextList(startX + 95, y + kBarH + 4, line, 0, 2, 1);
}
} // namespace ItemSets

#endif
