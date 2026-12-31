// Ventana de guild de la 0.99.  Ver GuildWindow.h.  La distribución sigue la
// ventana clásica de la 5.2 (UIGuildInfo.cpp) sobre el fondo del panel de
// guild; los paquetes son los de nuestro server (GuildUnion.h), con los
// tamaños de nombre de la 0.97.40.
#include "stdafx.h"
#include "ui/GuildWindow.h"

#if MU_VERSION >= MU_VERSION_099

#include "ui/GameSkin.h"
#include "ui/PanelAnchor.h"
#include "game/entity/EntityTypes.h"
#include "game/entity/EntityName.h"
#include "assets/text/ClientText.h"
#include "render/Gfx.h"
#include "net/Network.h"
#include "net/NetText.h"
#include "net/Recv/NetRecv.h"
#include "app/core/Font.h"
#include "app/core/Window.h"
#include "structs.h"
#include "globals.h"
#include "functions.h"
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

extern "C" const char* Guild_GetMarkName(int row);
extern "C" const BYTE* Guild_GetMarkPixels(int row);
extern "C" void __cdecl CreateGuildMark(int nMarkIndex, bool blend);
extern "C" const char* GetGuildNoticeText();
void GuildList_OpenDeleteDialog(int memberIndex);

namespace GuildWindow {
namespace {

constexpr int kEntities = 400;
constexpr int kCharName = (int)NetText::CharacterNameSize;
constexpr int kGuildName = (int)NetText::GuildNameSize;

// ── Datos del viewport ──────────────────────────────────────────────────────
char s_UnionName[kGuildMarkRecordCount][NetText::GuildNameSize + 1] = {};
std::map<std::string, std::vector<std::string>> s_UnionGuilds;   // por el nombre de la alianza
BYTE s_EntityStatus[kEntities] = {};
BYTE s_EntityRelation[kEntities] = {};

// ── Datos de la ventana ─────────────────────────────────────────────────────
struct Member { char name[NetText::CharacterNameSize + 1]; bool online; BYTE status; };
struct Ally { char name[NetText::GuildNameSize + 1]; int members; };

std::vector<Member> s_Members;
std::vector<Ally> s_Allies;
char s_Rival[NetText::GuildNameSize + 1] = {};
int s_MaxMembers = 0;
int s_AllianceMax = 0, s_AllianceMin = 0;
bool s_AllianceAsked = false;

enum Tab { TabGuild, TabMembers, TabAlliance, TabCount };
int s_Tab = TabMembers;
int s_Selected = -1;      // miembro elegido
int s_SelectedAlly = -1;  // guild elegido en la alianza
int s_Scroll = 0;

// ── Cuadro modal ────────────────────────────────────────────────────────────
enum ModalKind { ModalNone, ModalAskRelation, ModalAskRank, ModalAskRemoveRank, ModalAskKickGuild, ModalAskLeaveAlliance };
struct Modal
{
    int kind = ModalNone;
    std::string lines[3];
    int relation = 0, request = 0;
    WORD key = 0;
    std::string name;
};
Modal s_Modal;

constexpr int ModalW = 250, ModalH = 112, ModalX = (640 - ModalW) / 2, ModalY = 150;
constexpr int RowH = 13, ListTop = 62, ListRows = 21;

const char* T(ClientTextId id) { return gClientText.Get(id); }

bool Inside(int x, int y, int w, int h)
{
    return Ui::Rect{x, y, w, h}.Contains((int)MouseX, (int)MouseY);
}

void Notice(const char* text, int type = 1) { UIChatLogWindow_AddText("", text, type); }

void Fill(int x, int y, int w, int h, DWORD abgr)
{
    EnableAlphaTest(true);
    Gfx::Color4f((abgr & 0xFF) / 255.0f, ((abgr >> 8) & 0xFF) / 255.0f, ((abgr >> 16) & 0xFF) / 255.0f, (abgr >> 24) / 255.0f);
    GL_DrawRect((float)x, (float)y, (float)w, (float)h);
    Gfx::Color4f(1.0f, 1.0f, 1.0f, 1.0f);
    GL_ResetState();
    EnableAlphaTest(true);
}

void Label(int x, int y, const char* text, DWORD color)
{
    m_dwBackColor = 0;
    m_dwTextColor = color;
    RenderText(x, y, const_cast<char*>(text), 0, 0, nullptr);
}

void Centered(int x, int y, int width, const char* text, DWORD color)
{
    m_dwBackColor = 0;
    m_dwTextColor = color;
    RenderText(x, y, const_cast<char*>(text), width * (int)gWindow.GetWidth() / 640, 1, nullptr);
}

// Texto centrado en alto dentro de una fila: a más resolución la letra ocupa
// menos de la fila de 640x480 y pegada arriba quedaba corrida del fondo.
int RowText(int y, int h)
{
    const int font = gFont.GetHeight() * 480 / (int)gWindow.GetHeight();
    return y + (h > font ? (h - font + 1) / 2 : 0);
}

bool Button(int x, int y, int w, int h, const char* text, bool enabled = true)
{
    Ui::Skin::Button(Ui::Rect{x, y, w, h}, text, false);
    if (!enabled) Fill(x, y, w, h, 0x90000000u);
    return enabled && Inside(x, y, w, h) && IsClickPushed();
}

int Slot(const CHARACTER* c)
{
    if (!c || !CharactersClient) return -1;
    const std::ptrdiff_t offset = (const BYTE*)c - (const BYTE*)(uintptr_t)CharactersClient;
    if (offset < 0 || offset % CHARACTER_STRIDE != 0) return -1;
    const int slot = (int)(offset / CHARACTER_STRIDE);
    return slot < kEntities ? slot : -1;
}

const char* RankName(int status)
{
    switch (status) {
    case StatusMaster: return T(ClientTextId::GwRankMaster);
    case StatusSubMaster: return T(ClientTextId::GwRankSub);
    case StatusBattleMaster: return T(ClientTextId::GwRankBattle);
    default: return T(ClientTextId::GwRankMember);
    }
}

const CHARACTER* HeroCharacter() { return (const CHARACTER*)(uintptr_t)Hero; }

int HeroMemberIndex()
{
    const char* hero = Hero ? EntityName::Get(Hero) : "";
    for (size_t i = 0; i < s_Members.size(); ++i)
        if (strcmp(s_Members[i].name, hero) == 0) return (int)i;
    return -1;
}

bool HeroIsMaster()
{
    const int index = HeroMemberIndex();
    if (index >= 0) return s_Members[index].status == StatusMaster;
    return EntityStatus(HeroCharacter()) == StatusMaster;
}

const char* HeroUnion()
{
    const CHARACTER* hero = HeroCharacter();
    return (hero && hero->GuildMarkIndex >= 0) ? UnionName(hero->GuildMarkIndex) : "";
}

bool HeroIsUnionHead()
{
    const CHARACTER* hero = HeroCharacter();
    if (!hero || hero->GuildMarkIndex < 0) return false;
    const char* unionName = UnionName(hero->GuildMarkIndex);
    return unionName[0] && strcmp(unionName, Guild_GetMarkName(hero->GuildMarkIndex)) == 0;
}

void SendUnionListRequest()
{
    BYTE packet[3] = { 0xC1, 0x03, 0xE9 };
    gNetwork.SendC1(packet, sizeof(packet));
    s_AllianceAsked = true;
}

void SendGuildListRequest()
{
    BYTE packet[3] = { 0xC1, 0x03, 0x52 };
    gNetwork.SendC1(packet, sizeof(packet));
}

void SendAssign(int type, int status, const char* name)
{
    BYTE packet[5 + NetText::CharacterNameSize] = { 0xC1, (BYTE)sizeof(packet), 0xE1, (BYTE)type, (BYTE)status };
    NetText::ToServer(packet + 5, kCharName, name);
    gNetwork.SendC1(packet, sizeof(packet));
}

void SendRelation(int relation, int request, WORD key)
{
    BYTE packet[7] = { 0xC1, 0x07, 0xE5, (BYTE)relation, (BYTE)request, (BYTE)(key >> 8), (BYTE)key };
    gNetwork.SendC1(packet, sizeof(packet));
}

void SendRelationAnswer(int relation, int request, bool accept, WORD key)
{
    BYTE packet[8] = { 0xC1, 0x08, 0xE6, (BYTE)relation, (BYTE)request, (BYTE)(accept ? 1 : 0), (BYTE)(key >> 8), (BYTE)key };
    gNetwork.SendC1(packet, sizeof(packet));
}

void SendUnionKick(const char* guild)
{
    BYTE packet[4 + NetText::GuildNameSize] = { 0xC1, (BYTE)sizeof(packet), 0xEB, 0x01 };
    NetText::ToServer(packet + 4, kGuildName, guild);
    gNetwork.SendC1(packet, sizeof(packet));
}

std::string Format(ClientTextId id, const char* text)
{
    char buffer[256];
    snprintf(buffer, sizeof(buffer), T(id), text);
    return buffer;
}

void CloseModal() { s_Modal = Modal(); }

const char* ResultText(int relation, int request, int result)
{
    switch (result) {
    case 0x01:
        if (relation == RelationUnion) return T(request == 1 ? ClientTextId::GwResAllianceJoined : ClientTextId::GwResAllianceLeft);
        return T(request == 1 ? ClientTextId::GwResRivalOn : ClientTextId::GwResRivalOff);
    case 0x10: return T(ClientTextId::GwResNoGuild);
    case 0x11: return T(ClientTextId::GwResNoAuthority);
    case 0x15: return T(ClientTextId::GwResIsUnion);
    case 0x16: return T(ClientTextId::GwResIsRival);
    case 0x17: return T(ClientTextId::GwResUnionExists);
    case 0x18: return T(ClientTextId::GwResRivalExists);
    case 0x19: return T(ClientTextId::GwResNoUnion);
    case 0x1A: return T(ClientTextId::GwResNoRival);
    case 0x1B: return T(ClientTextId::GwResNotUnionMaster);
    case 0x1C: return T(ClientTextId::GwResNotRival);
        case 0x1E: return T(ClientTextId::GwResUnionFull);
    case 0x20: return T(ClientTextId::GwResRefused);
    case 0x21: return T(ClientTextId::GwResBusy);
    default: return T(ClientTextId::GwResFail);
    }
}

// ── Pestañas ────────────────────────────────────────────────────────────────

void RenderTabGuild(int x, int y)
{
    const CHARACTER* hero = HeroCharacter();
    const int mark = hero ? hero->GuildMarkIndex : -1;
    if (mark >= 0 && Guild_GetMarkPixels(mark)) {
        Gfx::Color4f(1.0f, 1.0f, 1.0f, 1.0f);
        CreateGuildMark(mark, false);
        RenderBitmap(0x22, (float)(x + 71), (float)(y + 64), 48.0f, 48.0f, 0.0f, 0.0f, 1.0f, 1.0f, true, true);
    }

    char line[160];
    snprintf(line, sizeof(line), T(ClientTextId::GwScore), GuildTotalScore);
    Label(x + 20, y + 122, line, 0xFFE6E6E6u);
    if (s_MaxMembers > 0) snprintf(line, sizeof(line), T(ClientTextId::GwMembers), (int)s_Members.size(), s_MaxMembers);
    else snprintf(line, sizeof(line), T(ClientTextId::GwMembersShort), (int)s_Members.size());
    Label(x + 20, y + 136, line, 0xFFE6E6E6u);
    snprintf(line, sizeof(line), T(ClientTextId::GwRival), s_Rival[0] ? s_Rival : T(ClientTextId::GwNone));
    Label(x + 20, y + 150, line, s_Rival[0] ? 0xFF3C3CFFu : 0xFFE6E6E6u);
    const char* unionName = HeroUnion();
    snprintf(line, sizeof(line), T(ClientTextId::GwAllianceName), unionName[0] ? unionName : T(ClientTextId::GwNone));
    Label(x + 20, y + 164, line, unionName[0] ? 0xFF00FFC8u : 0xFFE6E6E6u);

    // Aviso del guild (lo escribe el maestro con "@>" en el chat).
    Centered(x + 10, y + 190, 170, T(ClientTextId::GwNotice), Ui::Skin::TitleColor);
    Fill(x + 12, y + 204, 166, 60, 0x60000000u);
    const char* notice = GetGuildNoticeText();
    if (notice && notice[0]) {
        // Partido a mano: la caja admite unas 30 letras por línea.
        std::string text = notice;
        int row = 0;
        while (!text.empty() && row < 4) {
            size_t take = text.size() > 30 ? 30 : text.size();
            while (take < text.size() && take > 0 && ((unsigned char)text[take] & 0xC0) == 0x80) --take;
            Centered(x + 12, y + 208 + row * 13, 166, text.substr(0, take).c_str(), 0xFF64FFC8u);
            text.erase(0, take);
            ++row;
        }
    } else if (HeroIsMaster()) {
        Centered(x + 12, y + 222, 166, T(ClientTextId::GwNoticeHint), 0xFFA0A0A0u);
    }

    Button(x + 55, y + 350, 80, 22, GlobalText[HeroIsMaster() ? 188 : 189]);
}

void UpdateTabGuild(int x, int y)
{
    if (!Inside(x + 55, y + 350, 80, 22) || !IsClickPushed()) return;
    MouseLButtonPush = 0;
    PlayBuffer(25, 0, 0);
    // Disolver (maestro) o salir: los dos pasan por el cuadro de la clave
    // personal, con el propio nombre.
    const int index = HeroMemberIndex();
    if (index >= 0) GuildList_OpenDeleteDialog(index);
}

void RenderTabMembers(int x, int y)
{
    const int count = (int)s_Members.size();
    const int maxScroll = count > ListRows ? count - ListRows : 0;
    if (s_Scroll > maxScroll) s_Scroll = maxScroll;
    if (s_Scroll < 0) s_Scroll = 0;

    for (int row = 0; row < ListRows && s_Scroll + row < count; ++row) {
        const int index = s_Scroll + row;
        const Member& member = s_Members[index];
        const int ry = y + ListTop + row * RowH;
        // Fondo por cargo (5.2): maestro, sub-maestro, maestro de batalla.
        if (member.status == StatusMaster) Fill(x + 12, ry, 158, RowH, 0x7F3264FFu);
        else if (member.status == StatusSubMaster) Fill(x + 12, ry, 158, RowH, 0x7F5096FFu);
        else if (member.status == StatusBattleMaster) Fill(x + 12, ry, 158, RowH, 0x7F64C8FFu);
        if (index == s_Selected) Fill(x + 12, ry, 158, RowH, 0x60FFFFFFu);
        const DWORD color = member.online ? 0xFFFFFFFFu : 0xFF909090u;
        Label(x + 15, RowText(ry, RowH), member.name, color);
        if (member.status != StatusMember) Label(x + 108, RowText(ry, RowH), RankName(member.status), color);
    }

    // Barra: dos flechas y el recorrido.
    if (maxScroll > 0) {
        Fill(x + 172, y + ListTop, 10, ListRows * RowH, 0x60000000u);
        const int track = ListRows * RowH - 24;
        const int thumb = y + ListTop + 12 + (track - 20) * s_Scroll / maxScroll;
        Fill(x + 172, y + ListTop, 10, 11, 0xC0606060u);
        Fill(x + 172, y + ListTop + ListRows * RowH - 11, 10, 11, 0xC0606060u);
        Fill(x + 173, thumb, 8, 20, 0xC0B0B0B0u);
    }

    if (HeroIsMaster()) {
        const bool pick = s_Selected >= 0 && s_Selected < count && s_Selected != HeroMemberIndex();
        const bool ranked = pick && s_Members[s_Selected].status != StatusMember;
        Button(x + 12, y + 345, 54, 20, T(ClientTextId::GwBtnRank), pick);
        Button(x + 68, y + 345, 54, 20, T(ClientTextId::GwBtnRemoveRank), ranked);
        Button(x + 124, y + 345, 54, 20, T(ClientTextId::GwBtnKick), pick);
    }
}

void UpdateTabMembers(int x, int y)
{
    const int count = (int)s_Members.size();
    const int maxScroll = count > ListRows ? count - ListRows : 0;
    if (!IsClickPushed()) return;

    if (maxScroll > 0 && Inside(x + 172, y + ListTop, 10, ListRows * RowH)) {
        MouseLButtonPush = 0;
        const bool up = (int)MouseY < y + ListTop + (ListRows * RowH) / 2;
        s_Scroll += up ? -3 : 3;
        if (s_Scroll < 0) s_Scroll = 0;
        if (s_Scroll > maxScroll) s_Scroll = maxScroll;
        return;
    }

    if (Inside(x + 10, y + ListTop, 160, ListRows * RowH)) {
        const int index = s_Scroll + ((int)MouseY - (y + ListTop)) / RowH;
        MouseLButtonPush = 0;
        s_Selected = (index < count) ? index : -1;
        PlayBuffer(25, 0, 0);
        return;
    }

    if (!HeroIsMaster()) return;
    const bool pick = s_Selected >= 0 && s_Selected < count && s_Selected != HeroMemberIndex();
    if (!pick) return;
    const Member& member = s_Members[s_Selected];

    if (Inside(x + 12, y + 345, 54, 20)) {
        MouseLButtonPush = 0;
        PlayBuffer(25, 0, 0);
        s_Modal = Modal();
        s_Modal.kind = ModalAskRank;
        s_Modal.name = member.name;
        s_Modal.lines[0] = Format(ClientTextId::GwAskRank, member.name);
    } else if (Inside(x + 68, y + 345, 54, 20) && member.status != StatusMember) {
        MouseLButtonPush = 0;
        PlayBuffer(25, 0, 0);
        s_Modal = Modal();
        s_Modal.kind = ModalAskRemoveRank;
        s_Modal.name = member.name;
        s_Modal.lines[0] = Format(ClientTextId::GwAskRemoveRank, member.name);
    } else if (Inside(x + 124, y + 345, 54, 20)) {
        MouseLButtonPush = 0;
        PlayBuffer(25, 0, 0);
        GuildList_OpenDeleteDialog(s_Selected);
    }
}

void RenderTabAlliance(int x, int y)
{
    const char* unionName = HeroUnion();
    if (!unionName[0]) {
        Centered(x + 10, y + 70, 170, T(ClientTextId::GwAllianceHelp1), 0xFFE6E6E6u);
        Centered(x + 10, y + 96, 170, T(ClientTextId::GwAllianceHelp2), 0xFFC8C8C8u);
        Centered(x + 10, y + 110, 170, T(ClientTextId::GwAllianceHelp3), 0xFFC8C8C8u);
        Centered(x + 10, y + 124, 170, T(ClientTextId::GwAllianceHelp4), 0xFFC8C8C8u);
        if (s_AllianceMax > 0) {
            char line[160];
            snprintf(line, sizeof(line), T(ClientTextId::GwAllianceHelp5), s_AllianceMin, s_AllianceMax);
            Centered(x + 10, y + 150, 170, line, 0xFFA0A0A0u);
        }
        return;
    }

    char line[160];
    snprintf(line, sizeof(line), T(ClientTextId::GwAllianceName), unionName);
    Centered(x + 10, y + 66, 170, line, 0xFF00FFC8u);
    if (s_AllianceMax > 0) {
        snprintf(line, sizeof(line), T(ClientTextId::GwAllianceCount), (int)s_Allies.size(), s_AllianceMax);
        Centered(x + 10, y + 80, 170, line, 0xFFA0A0A0u);
    }

    for (size_t i = 0; i < s_Allies.size() && i < 14; ++i) {
        const int ry = y + 100 + (int)i * 16;
        if ((int)i == s_SelectedAlly) Fill(x + 12, ry, 166, 15, 0x60FFFFFFu);
        Label(x + 15, RowText(ry, 15), s_Allies[i].name, strcmp(s_Allies[i].name, unionName) == 0 ? 0xFF64FFFFu : 0xFFFFFFFFu);
        snprintf(line, sizeof(line), "%d", s_Allies[i].members);
        Label(x + 158, RowText(ry, 15), line, 0xFFC8C8C8u);
    }

    if (!HeroIsMaster()) return;
    if (HeroIsUnionHead()) {
        const bool pick = s_SelectedAlly >= 0 && s_SelectedAlly < (int)s_Allies.size() &&
                          strcmp(s_Allies[s_SelectedAlly].name, unionName) != 0;
        Button(x + 35, y + 345, 120, 20, T(ClientTextId::GwBtnKickGuild), pick);
    } else {
        Button(x + 35, y + 345, 120, 20, T(ClientTextId::GwBtnLeaveAlliance));
    }
}

void UpdateTabAlliance(int x, int y)
{
    const char* unionName = HeroUnion();
    if (!unionName[0] || !IsClickPushed()) return;

    for (size_t i = 0; i < s_Allies.size() && i < 14; ++i) {
        if (!Inside(x + 10, y + 100 + (int)i * 16, 170, 15)) continue;
        MouseLButtonPush = 0;
        s_SelectedAlly = (int)i;
        PlayBuffer(25, 0, 0);
        return;
    }

    if (!HeroIsMaster() || !Inside(x + 35, y + 345, 120, 20)) return;
    MouseLButtonPush = 0;
    PlayBuffer(25, 0, 0);
    if (HeroIsUnionHead()) {
        if (s_SelectedAlly < 0 || s_SelectedAlly >= (int)s_Allies.size()) return;
        const char* guild = s_Allies[s_SelectedAlly].name;
        if (strcmp(guild, unionName) == 0) return;
        s_Modal = Modal();
        s_Modal.kind = ModalAskKickGuild;
        s_Modal.name = guild;
        s_Modal.lines[0] = Format(ClientTextId::GwAskKickGuild, guild);
    } else {
        s_Modal = Modal();
        s_Modal.kind = ModalAskLeaveAlliance;
        s_Modal.lines[0] = T(ClientTextId::GwAskLeaveAlliance);
    }
}

} // namespace

// ── Datos del viewport ──────────────────────────────────────────────────────

void SetUnionName(int markRow, const unsigned char* serverName)
{
    if (markRow < 0 || markRow >= kGuildMarkRecordCount) return;
    NetText::FromServer(s_UnionName[markRow], sizeof(s_UnionName[markRow]), serverName, NetText::GuildNameSize);
}

const char* UnionName(int markRow)
{
    return (markRow >= 0 && markRow < kGuildMarkRecordCount) ? s_UnionName[markRow] : "";
}

void SetUnionGuilds(const unsigned char* unionName, const unsigned char* names, int count)
{
    char text[NetText::GuildNameSize + 1];
    NetText::FromServer(text, sizeof(text), unionName, NetText::GuildNameSize);
    if (!text[0]) return;
    std::vector<std::string>& guilds = s_UnionGuilds[text];
    guilds.clear();
    for (int i = 0; i < count; ++i) {
        NetText::FromServer(text, sizeof(text), names + i * NetText::GuildNameSize, NetText::GuildNameSize);
        if (text[0]) guilds.push_back(text);
    }
}

void SetEntity(int slot, unsigned char status, unsigned char relation)
{
    if (slot < 0 || slot >= kEntities) return;
    s_EntityStatus[slot] = status;
    s_EntityRelation[slot] = relation;
}

void ClearEntity(int slot) { SetEntity(slot, 0, 0); }

int EntityStatus(const CHARACTER* c)
{
    const int slot = Slot(c);
    if (slot < 0 || c->GuildMarkIndex < 0) return StatusNone;
    return s_EntityStatus[slot];
}

int EntityRelation(const CHARACTER* c)
{
    const int slot = Slot(c);
    if (slot < 0 || c->GuildMarkIndex < 0) return RelationNone;
    return s_EntityRelation[slot];
}

bool IsRival(const CHARACTER* c)
{
    return (EntityRelation(c) & 3) == RelationRival;
}

static const char* RankLabel(const CHARACTER* c)
{
    switch (EntityStatus(c)) {
    case StatusMaster: return T(ClientTextId::GwRankMaster);
    case StatusSubMaster: return T(ClientTextId::GwRankSub);
    case StatusBattleMaster: return T(ClientTextId::GwRankBattle);
    default: return "";
    }
}

static int TextWidth(const std::string& text)
{
    SIZE size = {0, 0};
    gFont.MeasureText32(gFont.GetTextDC(), text.c_str(), (int)text.size(), &size);
    return size.cx;
}

// DESVIACION: la 5.2 pone "<cabeza> Alianza"; acá van todos los gremios.
static int AllianceLines(const CHARACTER* c, char (&out)[kLabelLines][kLabelLine])
{
    const char* unionName = UnionName(c->GuildMarkIndex);
    if (!unionName[0]) return 0;
    const auto found = s_UnionGuilds.find(unionName);
    std::vector<std::string> names;
    if (found != s_UnionGuilds.end()) names = found->second;
    if (names.empty()) names.push_back(unionName);

    // El hostil lo sigue diciendo: el aliado se reconoce por el color.
    std::string suffix;
    if ((EntityRelation(c) & 3) == RelationRival)
        suffix = std::string(" ") + T(EntityStatus(c) == StatusMaster ? ClientTextId::GwTagHostileMaster : ClientTextId::GwTagHostile);

    // Ancho útil del bitmap de texto de las burbujas (256 px).
    constexpr int kMaxWidth = 245;
    std::string lines[kUnionLines];
    int line = 0;
    for (size_t i = 0; i < names.size(); ++i) {
        const std::string name = "<" + names[i] + ">";
        // Lo que tiene que entrar detrás: el sufijo, o el "+N" si no hay más renglones.
        const bool last = i + 1 == names.size();
        std::string tail = last ? suffix : "";
        if (!last && line == kUnionLines - 1) tail = "+" + std::to_string(names.size() - i - 1) + suffix;
        const std::string whole = lines[line] + name;
        const bool fits = (int)(whole + tail).size() < kLabelLine && TextWidth(whole + tail) <= kMaxWidth;
        if (fits || lines[line].empty()) {
            lines[line] = whole;
        } else if (line < kUnionLines - 1) {
            lines[++line] = name;
        } else {
            lines[line] += "+" + std::to_string(names.size() - i);
            break;
        }
    }
    lines[line] += suffix;
    for (int i = 0; i <= line; ++i) TextEngine::CopyTruncated(out[i], kLabelLine, lines[i]);
    return line + 1;
}

int LabelLines(const CHARACTER* c, char (&out)[kLabelLines][kLabelLine])
{
    if (!c || c->Object.Kind != 1 || c->GuildMarkIndex < 0) return 0;
    const int count = AllianceLines(c, out);
    const char* rank = RankLabel(c);
    snprintf(out[count], kLabelLine, rank[0] ? "[%s] %s" : "[%s]", Guild_GetMarkName(c->GuildMarkIndex), rank);
    return count + 1;
}

// ── Paquetes ────────────────────────────────────────────────────────────────

void OnGuildList(const unsigned char* Msg, int Size)
{
    // PMSG_GUILD_LIST_SEND de la 0.99: cabecera de 48 (maxMembers en +13, el
    // hostil en +14) y entradas de 43 (nombre[40], server, conectado, cargo).
    constexpr int kHeader = 48, kEntry = kCharName + 3;
    if (Size < kHeader) return;
    const int count = Msg[5];
    if (Size < kHeader + count * kEntry) return;

    GuildTotalScore = *(const int*)(Msg + 8);
    if (GuildTotalScore < 0) GuildTotalScore = 0;
    s_MaxMembers = Msg[13];
    NetText::FromServer(s_Rival, sizeof(s_Rival), Msg + 14, NetText::GuildNameSize);

    std::string selected = (s_Selected >= 0 && s_Selected < (int)s_Members.size()) ? s_Members[s_Selected].name : "";
    s_Members.clear();
    s_Selected = -1;

    const int kept = count < kGuildMemberRecordCount ? count : kGuildMemberRecordCount;
    g_nGuildMemberCount = kept;
    // La tabla del 0.97k sigue llena: el cuadro de la clave personal saca de
    // ahí el nombre para el paquete de salir / expulsar / disolver.
    memset(byte_7E91790, 0, kGuildMemberRecordCount * kGuildMemberRecordSize);
    for (int i = 0; i < kept; ++i) {
        const BYTE* src = Msg + kHeader + i * kEntry;
        Member member = {};
        NetText::FromServer(member.name, sizeof(member.name), src, NetText::CharacterNameSize);
        member.online = (src[kCharName + 1] & 0x80) != 0;
        member.status = src[kCharName + 2];
        char* record = &byte_7E91790[i * kGuildMemberRecordSize];
        memcpy(record, member.name, sizeof(member.name));
        record[kCharName + 1] = (char)src[kCharName];
        if (!selected.empty() && selected == member.name) s_Selected = i;
        s_Members.push_back(member);
    }
}

void OnAssignStatus(const unsigned char* Msg, int Size)
{
    if (Size < 5) return;
    const int result = Msg[4];
    if (result == 0x01) {
        Notice(T(ClientTextId::GwRankDone));
        SendGuildListRequest();
    } else if (result == 0x12) Notice(T(ClientTextId::GwRankNoSlot));
    else if (result == 0x13) Notice(T(ClientTextId::GwRankWrong));
    else if (result == 0x10) Notice(T(ClientTextId::GwResNoGuild));
    else if (result == 0x11) Notice(T(ClientTextId::GwResNoAuthority));
    else Notice(T(ClientTextId::GwResFail));
}

void OnRelationRequest(const unsigned char* Msg, int Size)
{
    if (Size < 7) return;
    const int relation = Msg[3], request = Msg[4];
    const WORD key = (WORD)((Msg[5] << 8) | Msg[6]);

    // Con otro cuadro abierto se rechaza solo (como la 5.2).
    if (s_Modal.kind != ModalNone || ErrorMessage != 0) {
        SendRelationAnswer(relation, request, false, key);
        return;
    }

    const char* name = "?";
    const int slot = FindCharacterIndex(key);
    if (slot >= 0 && slot < kEntities && CharactersClient)
        name = EntityName::Get((CHARACTER*)(uintptr_t)CharactersClient + slot);

    s_Modal = Modal();
    s_Modal.kind = ModalAskRelation;
    s_Modal.relation = relation;
    s_Modal.request = request;
    s_Modal.key = key;
    const ClientTextId ask = (relation == RelationUnion) ? ClientTextId::GwAskAlliance
                           : (request == 1 ? ClientTextId::GwAskRival : ClientTextId::GwAskRivalEnd);
    s_Modal.lines[0] = Format(ask, name);
    s_Modal.lines[1] = T(ClientTextId::GwAskAccept);
    PlayBuffer(25, 0, 0);
}

void OnRelationResult(const unsigned char* Msg, int Size)
{
    if (Size < 6) return;
    const int relation = Msg[3], request = Msg[4], result = Msg[5];
    if (result == 0x1D && s_AllianceMin > 0) {
        char line[160];
        snprintf(line, sizeof(line), T(ClientTextId::GwResMinMembers), s_AllianceMin);
        Notice(line);
    } else Notice(ResultText(relation, request, result));
    if (result == 0x01) {
        s_Allies.clear();
        s_SelectedAlly = -1;
        s_AllianceAsked = false;
        if (GuildOpened) SendGuildListRequest();
    }
}

void OnUnionList(const unsigned char* Msg, int Size)
{
    // PMSG_GUILD_UNION_LIST_SEND: cabecera de 8, entradas de 1 + 32 + 32.
    constexpr int kHeader = 8, kEntry = 33 + kGuildName;
    if (Size < kHeader) return;
    const int count = Msg[4];
    s_AllianceMax = Msg[6];
    s_AllianceMin = Msg[7];
    s_Allies.clear();
    s_SelectedAlly = -1;
    if (Msg[5] != 1 || Size < kHeader + count * kEntry) return;
    for (int i = 0; i < count; ++i) {
        const BYTE* src = Msg + kHeader + i * kEntry;
        Ally ally = {};
        ally.members = src[0];
        NetText::FromServer(ally.name, sizeof(ally.name), src + 33, NetText::GuildNameSize);
        s_Allies.push_back(ally);
    }
}

void OnUnionKick(const unsigned char* Msg, int Size)
{
    if (Size < 5) return;
    if (Msg[4] == 0x01) {
        Notice(T(ClientTextId::GwGuildExpelled));
        SendUnionListRequest();
    } else {
        Notice(ResultText(RelationUnion, 2, Msg[4]));
    }
}

void RequestRelation(int relation, int request, const CHARACTER* target)
{
    const CHARACTER* hero = HeroCharacter();
    if (!hero || !target || target == hero) {
        Notice(T(ClientTextId::GwNoTarget));
        return;
    }
    if (hero->GuildMarkIndex < 0) {
        Notice(T(ClientTextId::GwResNoGuild));
        return;
    }
    if (EntityStatus(hero) != StatusMaster) {
        Notice(T(ClientTextId::GwResNoAuthority));
        return;
    }
    if (EntityStatus(target) != StatusMaster) {
        Notice(T(ClientTextId::GwTargetNotMaster));
        return;
    }
    // El mínimo de miembros, para poder decirlo si el pedido se rechaza por eso.
    if (relation == RelationUnion && s_AllianceMin == 0) SendUnionListRequest();
    SendRelation(relation, request, target->Key);
    Notice(Format(ClientTextId::GwResSent, EntityName::Get(target)).c_str());
}

// ── Panel ───────────────────────────────────────────────────────────────────

void Render(int x, int y)
{
    Gfx::Color3f(1.0f, 1.0f, 1.0f);
    GL_ResetState();
    GL_DrawTexture(260, (float)x, (float)y, 190.0f, 256.0f, 0.0f, 0.0f, 0.7421875f, 1.0f, 1, 1);
    GL_DrawTexture(261, (float)x, (float)y + 256.0f, 190.0f, 177.0f, 0.0f, 0.0f, 0.7421875f, 0.69140625f, 1, 1);
    EnableAlphaTest(true);

    const CHARACTER* hero = HeroCharacter();
    const int mark = hero ? hero->GuildMarkIndex : -1;

    char title[160];
    gFont.SelectFont(gFont.GetTextDC(), gFont.GetFont(FONT_BOLD));
    m_dwBackColor = 0xFF141414u;
    m_dwTextColor = 0xFFDCDCDCu;
    snprintf(title, sizeof(title), "%s", mark < 0 ? GlobalText[180] : Guild_GetMarkName(mark));
    RenderText(x + 35, y + 12, title, 120 * (int)gWindow.GetWidth() / 640, 1, nullptr);
    gFont.SelectFont(gFont.GetTextDC(), gFont.GetFont(FONT_NORMAL));
    m_dwBackColor = 0;

    if (mark < 0 || g_nGuildMemberCount == 0) {
        Label(x + 20, y + 50, GlobalText[185], 0xFFE6E6E6u);
        Label(x + 20, y + 65, GlobalText[186], 0xFFE6E6E6u);
        Label(x + 20, y + 80, GlobalText[187], 0xFFE6E6E6u);
        return;
    }

    // Pestañas (5.2: 52x16 en x+15 / +69 / +123).
    static const ClientTextId kTabs[TabCount] = { ClientTextId::GwTabGuild, ClientTextId::GwTabMembers, ClientTextId::GwTabAlliance };
    for (int tab = 0; tab < TabCount; ++tab) {
        const int tx = x + 14 + tab * 54;
        Fill(tx, y + 40, 52, 16, tab == s_Tab ? 0xC0505A78u : 0xA0202430u);
        Centered(tx, y + 43, 52, T(kTabs[tab]), tab == s_Tab ? 0xFFFFFFFFu : 0xFFB0B0B0u);
    }

    if (s_Tab == TabGuild) RenderTabGuild(x, y);
    else if (s_Tab == TabMembers) RenderTabMembers(x, y);
    else RenderTabAlliance(x, y);
    m_dwBackColor = 0;
}

void UpdatePanel(int x, int y)
{
    if (s_Modal.kind != ModalNone) return;
    const CHARACTER* hero = HeroCharacter();
    if (!hero || hero->GuildMarkIndex < 0 || g_nGuildMemberCount <= 0) return;

    if (IsClickPushed()) {
        for (int tab = 0; tab < TabCount; ++tab) {
            if (!Inside(x + 14 + tab * 54, y + 40, 52, 16)) continue;
            MouseLButtonPush = 0;
            PlayBuffer(25, 0, 0);
            s_Tab = tab;
            if (tab == TabMembers) SendGuildListRequest();
            if (tab == TabAlliance && !s_AllianceAsked) SendUnionListRequest();
            return;
        }
    }

    if (s_Tab == TabGuild) UpdateTabGuild(x, y);
    else if (s_Tab == TabMembers) UpdateTabMembers(x, y);
    else UpdateTabAlliance(x, y);
}

bool Wheel(int notches)
{
    if (!GuildOpened || s_Tab != TabMembers || notches == 0) return false;
    const int x = gWindow.PanelOrigin(Ui::Guild);
    if (!Inside(x, 0, 190, 433)) return false;
    s_Scroll -= notches * 3;
    if (s_Scroll < 0) s_Scroll = 0;
    return true;
}

// ── Cuadro modal ────────────────────────────────────────────────────────────

bool ModalContains(int x, int y)
{
    return s_Modal.kind != ModalNone && Ui::Rect{ModalX, ModalY, ModalW, ModalH}.Contains(x, y);
}

void RenderModal()
{
    if (s_Modal.kind == ModalNone) return;
    Gfx::Color3f(1.0f, 1.0f, 1.0f);
    EnableAlphaTest(true);
    Ui::Skin::Box(ModalX, ModalY, ModalW, ModalH);
    gFont.SelectFont(gFont.GetTextDC(), gFont.GetFont(FONT_NORMAL));
    for (int i = 0; i < 3; ++i)
        if (!s_Modal.lines[i].empty())
            Centered(ModalX + 10, ModalY + 22 + i * 16, ModalW - 20, s_Modal.lines[i].c_str(), 0xFFFFFFFFu);

    const int by = ModalY + ModalH - 34;
    if (s_Modal.kind == ModalAskRank) {
        Button(ModalX + 12, by, 74, 22, T(ClientTextId::GwRankSub));
        Button(ModalX + 88, by, 74, 22, T(ClientTextId::GwRankBattle));
        Button(ModalX + 164, by, 74, 22, T(ClientTextId::GwCancel));
    } else {
        Button(ModalX + 40, by, 78, 22, T(ClientTextId::GwYes));
        Button(ModalX + 132, by, 78, 22, T(ClientTextId::GwNo));
    }
    m_dwBackColor = 0;
}

void UpdateModal()
{
    // Datos de la alianza: se vuelven a pedir en la próxima apertura.
    if (!GuildOpened) s_AllianceAsked = false;

    if (s_Modal.kind == ModalNone) return;
    if (Inside(ModalX, ModalY, ModalW, ModalH)) MouseOnWindow = 1;
    if (!IsClickPushed()) return;

    const int by = ModalY + ModalH - 34;
    const Modal modal = s_Modal;
    int choice = -1;   // 0, 1, 2 = botón
    if (modal.kind == ModalAskRank) {
        for (int i = 0; i < 3; ++i)
            if (Inside(ModalX + 12 + i * 76, by, 74, 22)) choice = i;
    } else {
        if (Inside(ModalX + 40, by, 78, 22)) choice = 0;
        if (Inside(ModalX + 132, by, 78, 22)) choice = 1;
    }
    // El cuadro se come el click aunque no caiga en un botón.
    MouseLButtonPush = 0;
    if (choice < 0) return;
    PlayBuffer(25, 0, 0);
    CloseModal();

    switch (modal.kind) {
    case ModalAskRelation:
        SendRelationAnswer(modal.relation, modal.request, choice == 0, modal.key);
        break;
    case ModalAskRank:
        if (choice == 0) SendAssign(1, StatusSubMaster, modal.name.c_str());
        else if (choice == 1) SendAssign(1, StatusBattleMaster, modal.name.c_str());
        break;
    case ModalAskRemoveRank:
        if (choice == 0) SendAssign(3, StatusMember, modal.name.c_str());
        break;
    case ModalAskKickGuild:
        if (choice == 0) SendUnionKick(modal.name.c_str());
        break;
    case ModalAskLeaveAlliance:
        if (choice == 0 && Hero) SendRelation(RelationUnion, 2, HeroCharacter()->Key);
        break;
    default:
        break;
    }
}

void Reset()
{
    memset(s_UnionName, 0, sizeof(s_UnionName));
    s_UnionGuilds.clear();
    memset(s_EntityStatus, 0, sizeof(s_EntityStatus));
    memset(s_EntityRelation, 0, sizeof(s_EntityRelation));
    s_Members.clear();
    s_Allies.clear();
    s_Rival[0] = 0;
    s_MaxMembers = 0;
    s_AllianceAsked = false;
    s_Tab = TabMembers;
    s_Selected = -1;
    s_SelectedAlly = -1;
    s_Scroll = 0;
    CloseModal();
}

} // namespace GuildWindow

#endif
