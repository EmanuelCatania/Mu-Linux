#include "stdafx.h"
#include "ui/SkinWindow.h"
#include "ui/PanelAnchor.h"
#include "ui/UIState.h"
#include "game/item/Skins.h"
#include "game/item/ItemGlow.h"
#include "game/entity/EntityTypes.h"
#include "assets/model/ModelTypes.h"
#include "assets/data/ContentCatalog.h"
#include "assets/text/ClientText.h"
#include "render/Gfx.h"
#include "render/RenderState.h"
#include "render/MaterialVisuals.h"
#include "platform/Text.h"
#include "app/core/Font.h"
#include "app/core/Window.h"
#include "globals.h"
#include "functions.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <cstring>
#include <string>
#include <vector>

namespace SkinWindow {
namespace {

// Una ventana flotante como la de amigos/correo de la 0.99: barra de título
// para moverla, el personaje a la izquierda, la lista a la derecha y abajo el
// campo para canjear un código.  Coordenadas lógicas (640x480) relativas a la
// ventana.
constexpr int Width = 290, Height = 268;
constexpr int TitleHeight = 18;
constexpr int CloseSize = 14;
constexpr int PreviewX = 8, PreviewY = 24, PreviewWidth = 100, PreviewHeight = 204;
constexpr int ListX = 114, ListWidth = 170;
constexpr int TabsY = 24, TabHeight = 16;
constexpr int RowsY = 44, RowStep = 15, RowsPerPage = 7;
constexpr int PagesY = 152;
constexpr int LevelY = 172, ColorY = 190, ExcellentY = 208;
constexpr int ArrowWidth = 18;
constexpr int CodeY = 240, CodeX = 8, CodeWidth = 196, CodeHeight = 18;
constexpr int RedeemX = 210, RedeemWidth = 74;
constexpr int MaxCode = Proto::SKIN_KEY_SIZE - 1;

// Vista previa: el cuerpo entero con la escala de las piezas del inventario.
constexpr float PreviewScale = 0.0036f;
constexpr float PreviewBodyHeight = -90.0f;
constexpr int WingBone = 47;                  // donde se cuelgan las alas
constexpr int WeaponBone[2] = { 33, 42 };     // las manos (LinkBone de Weapon[0] y [1])

bool s_Open = false;
bool s_Placed = false;
int s_X = 0, s_Y = 0;                         // esquina de la ventana
bool s_Moving = false;
int s_MoveDX = 0, s_MoveDY = 0;
int s_Tab = 0;                                // 0 sets, 1 alas, 2 pets, 3 armas
constexpr int kTabs = 4;
int s_Page = 0;
float s_Rotation = 0.0f;
bool s_Dragging = false;
int s_DragX = 0;
bool s_Focus = false;                         // el campo del código
std::string s_Code;
Proto::PMSG_SKIN_LOOK s_Look{};               // lo que se ve y se manda
int s_WeaponPick = -1;                        // pestaña de armas: el arma del juego (0/1) a la que van el +N y el excelente

int s_TexTitle = -1, s_TexHFrame = -1, s_TexButton = -1;

void LoadTextures()
{
    if (s_TexTitle >= 0) return;
    s_TexTitle = gContentCatalog.LoadClientTexture("Interface/win_titlebar.jpg");
    s_TexHFrame = gContentCatalog.LoadClientTexture("Interface/nis_hframe.jpg");
    s_TexButton = gContentCatalog.LoadClientTexture("Interface/text_button.jpg");
}

int Left() { return -gWindow.GetRightShift(); }
int Right() { return 640 + gWindow.GetRightShift(); }

void Clamp()
{
    s_X = (std::max)(Left(), (std::min)(s_X, Right() - Width));
    s_Y = (std::max)(0, (std::min)(s_Y, 480 - 48 - Height));
}

bool Inside(int x, int y, int w, int h)
{
    return Ui::Rect{x, y, w, h}.Contains((int)MouseX, (int)MouseY);
}

void Centered(int x, int y, const char* text, int width)
{
    RenderText(x, y, const_cast<char*>(text), (int)(width * gWindow.GetWidth() / 640), 1, nullptr);
}

void LeftText(int x, int y, const char* text)
{
    RenderText(x, y, const_cast<char*>(text), 0, 0, nullptr);
}

void Rect(float x, float y, float w, float h, float r, float g, float b, float a)
{
    EnableAlphaTest(true);
    Gfx::Color4f(r, g, b, a);
    GL_DrawRect(x, y, w, h);
    Gfx::Color4f(1.0f, 1.0f, 1.0f, 1.0f);
    GL_ResetState();
}

std::string KeyOf(const char (&text)[Proto::SKIN_KEY_SIZE])
{
    return std::string(text, strnlen(text, sizeof(text)));
}

void SetKey(char (&dst)[Proto::SKIN_KEY_SIZE], const std::string& key)
{
    memset(dst, 0, sizeof(dst));
    memcpy(dst, key.data(), (std::min)(key.size(), sizeof(dst) - 1));
}

bool InTab(const Skins::Entry& entry)
{
    switch (s_Tab) {
    case 0: return entry.kind == Skins::KindGameSet || entry.kind == Skins::KindSet;
    case 1: return entry.kind == Skins::KindWings;
    case 2: return entry.kind == Skins::KindPet;
    default: return entry.kind == Skins::KindWeapon || entry.kind == Skins::KindGameWeapon;
    }
}

// El campo del look de las pestañas de una sola clave (alas, pet, arma).
char (&TabKey())[Proto::SKIN_KEY_SIZE]
{
    if (s_Tab == 2) return s_Look.petKey;
    if (s_Tab == 3) return s_Look.weaponKey;
    return s_Look.wingKey;
}

// Una fila de título (los pets se agrupan por lo que reemplazan): no se elige.
constexpr int HeaderRow = -100;
bool IsHeader(int row) { return row <= HeaderRow; }
int HeaderTarget(int row) { return HeaderRow - row; }   // el bit de Skins::PetTarget

const char* HeaderName(int target)
{
    switch (target) {
    case Skins::PetUniria: return "Uniria";
    case Skins::PetDinorant: return "Dinorant";
    case Skins::PetAngel: return "Angel";
    case Skins::PetImp: return "Imp";
    default: return gClientText.Get(ClientTextId::SkinPets);
    }
}

// Las filas de la pestaña: -1 = "Ninguna", HeaderRow - bit = un título, el
// resto índices de Skins::List().  Primero las que la clase del héroe puede
// usar; las de otras clases van al final.  Los pets van agrupados bajo lo que
// reemplazan (un pet que sirve para el Angel y el Imp sale en los dos).
std::vector<int> Rows()
{
    std::vector<int> rows{ -1 };
    const std::vector<Skins::Entry>& list = Skins::List();
    std::vector<int> usable, other;
    for (int i = 0; i < (int)list.size(); i++)
        if (InTab(list[i])) (Skins::HeroCanUse(list[i]) ? usable : other).push_back(i);
    if (s_Tab != 2) {
        rows.insert(rows.end(), usable.begin(), usable.end());
        rows.insert(rows.end(), other.begin(), other.end());
        return rows;
    }
    static const int kTargets[] = { Skins::PetUniria, Skins::PetDinorant, Skins::PetAngel, Skins::PetImp, Skins::PetGround };
    for (int target : kTargets) {
        bool header = false;
        for (const std::vector<int>* group : { &usable, &other })
            for (int i : *group) {
                if (!(Skins::PetTargets(list[i]) & target)) continue;
                if (!header) { rows.push_back(HeaderRow - target); header = true; }
                rows.push_back(i);
            }
    }
    return rows;
}

int Pages(int rows) { return (std::max)(1, (rows + RowsPerPage - 1) / RowsPerPage); }

// Cuál de las dos armas del juego elegidas es la de esa fila; -1 si ninguna.
int GameWeaponPick(int row)
{
    if (row < 0) return -1;
    const Skins::Entry& entry = Skins::List()[row];
    if (entry.kind != Skins::KindGameWeapon) return -1;
    for (int pick = 0; pick < 2; pick++)
        if (s_Look.gameWeapon[pick] == entry.setIndex + 1) return pick;
    return -1;
}

// La entrada de la lista del arma del juego elegida en `pick`.
const Skins::Entry* GameWeaponEntry(int pick)
{
    if (pick < 0 || pick > 1 || s_Look.gameWeapon[pick] == 0) return nullptr;
    for (const Skins::Entry& entry : Skins::List())
        if (entry.kind == Skins::KindGameWeapon && entry.setIndex + 1 == s_Look.gameWeapon[pick]) return &entry;
    return nullptr;
}

bool IsSelected(int row)
{
    if (s_Tab == 3) {
        if (row < 0) return s_Look.weaponKey[0] == 0 && s_Look.gameWeapon[0] == 0 && s_Look.gameWeapon[1] == 0;
        const Skins::Entry& entry = Skins::List()[row];
        if (entry.kind == Skins::KindGameWeapon) return GameWeaponPick(row) >= 0;
        return entry.key == KeyOf(s_Look.weaponKey);
    }
    if (s_Tab != 0) {
        const std::string key = KeyOf(TabKey());
        return row < 0 ? key.empty() : key == Skins::List()[row].key;
    }
    if (row < 0) return s_Look.setKind == Skins::KindNone;
    const Skins::Entry& entry = Skins::List()[row];
    if (entry.kind != s_Look.setKind) return false;
    if (entry.kind == Skins::KindGameSet) return entry.setIndex == s_Look.setIndex;
    return entry.key == KeyOf(s_Look.setKey);
}

// El set del juego elegido, si está en la lista.
const Skins::Entry* SelectedGameSet()
{
    if (s_Look.setKind != Skins::KindGameSet) return nullptr;
    for (const Skins::Entry& entry : Skins::List())
        if (entry.kind == Skins::KindGameSet && entry.setIndex == s_Look.setIndex) return &entry;
    return nullptr;
}

// Los colores elegibles: sin color y los desbloqueados.
std::vector<int> Colors(const Skins::Entry& entry)
{
    std::vector<int> colors{ ItemGlow::kNone };
    for (int glow = 1; glow <= ItemGlow::kMax; glow++)
        if (entry.glowMask & (1u << glow)) colors.push_back(glow);
    return colors;
}

void Send()
{
    Skins::SendSelect(s_Look);
    PlayBuffer(25, 0, 0);
}

void ClearGameWeapon(int pick)
{
    s_Look.gameWeapon[pick] = 0;
    s_Look.gameWeaponLevel[pick] = 0;
    s_Look.gameWeaponExcellent[pick] = 0;
}

// Pestaña de armas: "Ninguna" saca todas; un arma de Content/skin va en
// weaponKey; un arma del juego ocupa el lugar de la de su misma categoría, o
// uno libre, o el de la que no está activa.  Elegir una ya elegida la saca.
void ChooseWeapon(int row)
{
    if (row < 0) {
        SetKey(s_Look.weaponKey, std::string());
        s_Look.weaponLevel = 0;
        ClearGameWeapon(0);
        ClearGameWeapon(1);
        s_WeaponPick = -1;
    } else if (Skins::List()[row].kind != Skins::KindGameWeapon) {
        SetKey(s_Look.weaponKey, Skins::List()[row].key);
        s_WeaponPick = -1;
    } else if (const int selected = GameWeaponPick(row); selected >= 0) {
        ClearGameWeapon(selected);
        s_WeaponPick = s_Look.gameWeapon[selected ^ 1] != 0 ? (selected ^ 1) : -1;
    } else {
        const Skins::Entry& entry = Skins::List()[row];
        const int category = Skins::GameWeaponCategory(entry.setIndex);
        int pick = -1;
        for (int n = 0; n < 2 && pick < 0; n++)
            if (s_Look.gameWeapon[n] != 0 && Skins::GameWeaponCategory(s_Look.gameWeapon[n] - 1) == category) pick = n;
        for (int n = 0; n < 2 && pick < 0; n++)
            if (s_Look.gameWeapon[n] == 0) pick = n;
        if (pick < 0) pick = (s_WeaponPick == 0) ? 1 : 0;
        s_Look.gameWeapon[pick] = (WORD)(entry.setIndex + 1);
        s_Look.gameWeaponLevel[pick] = (BYTE)entry.level;
        s_Look.gameWeaponExcellent[pick] = 0;
        s_WeaponPick = pick;
    }
    Send();
}

void Choose(int row)
{
    if (s_Tab == 3) {
        ChooseWeapon(row);
        return;
    }
    if (s_Tab != 0) {
        SetKey(TabKey(), row < 0 ? std::string() : Skins::List()[row].key);
        Send();
        return;
    }
    s_Look.setKind = Skins::KindNone;
    s_Look.setLevel = 0;
    s_Look.setGlow = ItemGlow::kNone;
    s_Look.setExcellent = 0;
    s_Look.setIndex = 0;
    SetKey(s_Look.setKey, std::string());
    if (row >= 0) {
        const Skins::Entry& entry = Skins::List()[row];
        s_Look.setKind = (BYTE)entry.kind;
        if (entry.kind == Skins::KindGameSet) {
            s_Look.setIndex = (WORD)entry.setIndex;
            s_Look.setLevel = (BYTE)entry.level;
        } else {
            SetKey(s_Look.setKey, entry.key);
        }
    }
    Send();
}

void Step(int& value, int delta, int count)
{
    value = (value + delta + count) % count;
}

// El +N y el color se eligen en la pestaña de sets (el set del juego) y el
// +N también en la de armas (el arma de skin elegida).
bool WeaponLevelShown()
{
    return s_Tab == 3 && s_WeaponPick < 0 && !KeyOf(s_Look.weaponKey).empty();
}

// El arma del juego activa de la pestaña de armas.
const Skins::Entry* TabGameWeapon()
{
    return s_Tab == 3 ? GameWeaponEntry(s_WeaponPick) : nullptr;
}

const Skins::Entry* TabGameSet()
{
    return s_Tab == 0 ? SelectedGameSet() : nullptr;
}

void ChangeLevel(int delta)
{
    if (const Skins::Entry* weapon = TabGameWeapon()) {
        int level = s_Look.gameWeaponLevel[s_WeaponPick];
        Step(level, delta, weapon->level + 1);
        s_Look.gameWeaponLevel[s_WeaponPick] = (BYTE)level;
        Send();
        return;
    }
    if (WeaponLevelShown()) {
        int level = s_Look.weaponLevel;
        Step(level, delta, Proto::SKIN_WEAPON_MAX_LEVEL + 1);
        s_Look.weaponLevel = (BYTE)level;
        Send();
        return;
    }
    const Skins::Entry* entry = TabGameSet();
    if (!entry) return;
    int level = s_Look.setLevel;
    Step(level, delta, entry->level + 1);
    s_Look.setLevel = (BYTE)level;
    Send();
}

void ChangeColor(int delta)
{
    const Skins::Entry* entry = TabGameSet();
    if (!entry) return;
    const std::vector<int> colors = Colors(*entry);
    if (colors.size() < 2) return;
    int pos = (int)(std::find(colors.begin(), colors.end(), (int)s_Look.setGlow) - colors.begin());
    if (pos >= (int)colors.size()) pos = 0;
    Step(pos, delta, (int)colors.size());
    s_Look.setGlow = (BYTE)colors[pos];
    Send();
}

// El excelente se elige sólo si el set se completó con todas las piezas
// excelentes (bit 0 de la máscara de colores).
bool ExcellentUnlocked(const Skins::Entry& entry)
{
    return (entry.glowMask & 1u) != 0;
}

void ToggleExcellent()
{
    if (const Skins::Entry* weapon = TabGameWeapon()) {
        if (!ExcellentUnlocked(*weapon)) return;
        s_Look.gameWeaponExcellent[s_WeaponPick] = s_Look.gameWeaponExcellent[s_WeaponPick] ? 0 : 1;
        Send();
        return;
    }
    const Skins::Entry* entry = TabGameSet();
    if (!entry || !ExcellentUnlocked(*entry)) return;
    s_Look.setExcellent = s_Look.setExcellent ? 0 : 1;
    Send();
}

void Redeem()
{
    if (s_Code.empty()) return;
    Skins::SendCode(s_Code.c_str());
    s_Code.clear();
    PlayBuffer(25, 0, 0);
}

// "< valor >" con las flechas grises si no hay a dónde moverse.
void Selector(int x, int y, const char* value, bool enabled)
{
    m_dwTextColor = enabled ? 0xFF00FFFFu : 0xFF606060u;
    Centered(x, y, "<", ArrowWidth);
    Centered(x + ListWidth - ArrowWidth, y, ">", ArrowWidth);
    m_dwTextColor = 0xFFFFFFFFu;
    Centered(x + ArrowWidth, y, value, ListWidth - 2 * ArrowWidth);
}

void Button(int x, int y, int w, int h, const char* text, bool hover)
{
    Gfx::Color3f(1.0f, 1.0f, 1.0f);
    EnableAlphaTest(true);
    if (s_TexButton >= 0)
        GL_DrawTexture(s_TexButton, (float)x, (float)y, (float)w, (float)h, 0.0f, 0.0f, 0.875f, 0.75f, 1, 1);
    m_dwTextColor = hover ? 0xFF00FFFFu : 0xFFFFFFFFu;
    Centered(x, y + (h - 12) / 2, text, w);
}

// El marco: fondo, barra de título y los bordes del chat (nis_*).
void Frame(int x, int y)
{
    Rect((float)x, (float)y, (float)Width, (float)Height, 0.0f, 0.0f, 0.0f, 0.85f);
    EnableAlphaTest(true);
    Gfx::Color3f(1.0f, 1.0f, 1.0f);
    if (s_TexTitle >= 0)
        GL_DrawTexture(s_TexTitle, (float)x, (float)y, (float)Width, (float)TitleHeight, 0.0f, 0.0f, 1.0f, 0.9375f, 1, 1);
    if (s_TexHFrame >= 0) {
        GL_DrawTexture(s_TexHFrame, (float)x, (float)(y + TitleHeight), (float)Width, 5.0f, 0.0f, 0.0f, 1.0f, 0.625f, 1, 1);
        GL_DrawTexture(s_TexHFrame, (float)x, (float)(y + Height - 5), (float)Width, 5.0f, 0.0f, 0.0f, 1.0f, 0.625f, 1, 1);
    }
    for (int fy = y + TitleHeight; fy < y + Height - 5; fy += 40) {
        const float h = (float)(std::min)(40, y + Height - 5 - fy);
        const float v = 0.625f * h / 40.0f;
        GL_DrawTexture(1281, (float)x, (float)fy, 5.0f, h, 0.0f, 0.0f, 0.625f, v, 1, 1);
        GL_DrawTexture(1281, (float)(x + Width - 5), (float)fy, 5.0f, h, 0.0f, 0.0f, 0.625f, v, 1, 1);
    }
}

// Arma un OBJECT de prueba y dibuja una pieza con los huesos que dejó
// BMD_Animation en el scratch global (como RenderObjectScreen).
void DrawPiece(int model, const float position[3], int level, int glow, int option, float scale, BYTE cls)
{
    // La piel de la clase en las mallas BITMAP_SKIN (los sets que dejan ver los
    // brazos o las piernas), como RenderCharacter con cada pieza del cuerpo.
    AsModel(Models + model * BMD_STRIDE)->Skin = (char)(((cls & 7) << 1) | (cls >> 3));
    char object[0x200] = {};
    *(short*)(object + 2) = (short)model;
    ItemObjectAttributeForRender(AsObject(object));
    *(float*)(object + 0x0C) = scale;
    *(float*)(object + 0x10) = position[0];
    *(float*)(object + 0x14) = position[1];
    *(float*)(object + 0x18) = position[2];
    *(int*)(object + 0xDC) = 0;
    AsCharacter(object)->Class = 2;
    PART_t part{};
    part.Type = (short)model;
    part.Level = (BYTE)level;
    part.Glow = (BYTE)glow;
    part.Option1 = (BYTE)option;
    float light[3] = { 1.0f, 1.0f, 1.0f };
    // HideSkin en 0: a diferencia del inventario, acá la pieza va sobre el cuerpo.
    RenderPartObject((intptr_t)object, model, &part, light, 1.0f, (unsigned)(level << 3), (unsigned char)option,
                     '\x01', 0, '\x01', 0, 2);
}

// La pose de un arma colgada en la espalda (hueso 47), relativa al hueso: la
// misma tabla que RenderLinkObject para Link = 1 (la de 0.97 y la de escudos y
// segunda arma del DLL).
void BackPose(int type, int hand, float out[12])
{
    float angles[3] = { 70.0f, 0.0f, 90.0f };
    float offset[3] = { -20.0f, 5.0f, 40.0f };
    auto set = [&](float a0, float a1, float a2, float t0, float t1, float t2) {
        angles[0] = a0; angles[1] = a1; angles[2] = a2;
        offset[0] = t0; offset[1] = t1; offset[2] = t2;
    };
    if ((type >= 0x218 && type <= 0x21e) || type == 0x220 || type == 0x222) set(0, 20, 180, -10, 8, 40);
    else if (type == 0x239) set(110, 180, 90, -10, 5, -10);
    else if ((type >= 0x210 && type <= 0x22f) || type == 0x238) set(70, 0, 90, -10, 5, 10);
    else if (type == 598) set(70, 0, 90, -35, 10, 0);
    else if (type == 605) set(30, -10, 135, -10, 10, 0);
    else if (type == 608) set(30, 0, 90, -20, 0, -20);
    else if (type == 606 || type == 607) set(50, 0, 90, -28, 10, -25);
    else if (type >= 592 && type < 624) set(70, 0, 90, -10, 10, 0);
    else if (hand != 0) set(-110, 180, 90, 20, 15, 40);
    Matrix_BuildFromEuler(angles, out);
    out[3] = offset[0];
    out[7] = offset[1];
    out[11] = offset[2];
}

void Pose(int model, float* angle, float bodyHeight, BYTE action = 0, float frame = 0.0f)
{
    BMD* bmd = (BMD*)(Models + model * BMD_STRIDE);
    bmd->CurrentAction = action < bmd->NumActions ? action : 0;
    bmd->BodyHeight = bodyHeight;
    float head[3] = { 0.0f, 0.0f, 0.0f };
    // BMD_Animation mezcla el cuadro anterior (PriorFrame) con el actual según
    // la fracción, como el cuadro que deja BMD::PlayAnimation al cruzar un
    // entero.  En el cuadro 0 (pose quieta) no hay anterior.
    float priorFrame = 0.0f;
    if (frame >= 1.0f) {
        priorFrame = std::floor(frame) - 1.0f;
    } else if (frame > 0.0f && bmd->Actions) {
        const int frames = reinterpret_cast<const ModelAnimationAction*>(bmd->Actions)[bmd->CurrentAction].FrameCount;
        priorFrame = (float)(frames > 0 ? frames - 1 : 0);
    }
    unsigned int prior = 0;
    memcpy(&prior, &priorFrame, sizeof(prior));
    // La raíz quieta en todas las acciones: sin LockPositions (el ataque, la
    // embestida) el hueso raíz avanza con la animación y se va del recuadro.
    ModelAnimationAction* actions = reinterpret_cast<ModelAnimationAction*>(bmd->Actions);
    const std::uint8_t lock = actions ? actions[bmd->CurrentAction].LockPositions : 1;
    if (actions) actions[bmd->CurrentAction].LockPositions = 1;
    // Con la raíz fija el animador suma BodyHeight a la altura del hueso raíz;
    // en 0 todas las acciones quedan a la altura de las que no la fijan (caminar
    // sí la fija y con -90 quedaba 90 unidades más abajo).
    bmd->BodyHeight = 0.0f;
    BMD_Animation(bmd, reinterpret_cast<float*>(&DAT_06970a9c), frame, prior, bmd->CurrentAction,
                  (unsigned int*)angle, head, '\0', '\0');
    if (actions) actions[bmd->CurrentAction].LockPositions = lock;
}

}  // namespace

bool IsOpen() { return s_Open && Hero; }
void Covers(std::vector<Ui::Cover::Area>& out) { if (IsOpen()) out.push_back({ s_X, s_Y, Width, Height }); }
bool HasTextFocus() { return IsOpen() && s_Focus; }

bool Contains(int x, int y)
{
    if (!IsOpen()) return false;
    return s_Moving || s_Dragging || Ui::Rect{s_X, s_Y, Width, Height}.Contains(x, y);
}

void Close()
{
    s_Open = false;
    s_Dragging = false;
    s_Moving = false;
    s_Focus = false;
}

void Toggle()
{
    if (s_Open) { Close(); PlayBuffer(25, 0, 0); return; }
    if (!Hero) return;
    if (!s_Placed) {
        s_X = (640 - Width) / 2;
        s_Y = 60;
        s_Placed = true;
    }
    s_Open = true;
    s_Page = 0;
    s_Look = Skins::HeroLook();
    s_WeaponPick = s_Look.gameWeapon[0] != 0 ? 0 : (s_Look.gameWeapon[1] != 0 ? 1 : -1);
    PlayBuffer(25, 0, 0);
}

void Reset()
{
    Close();
    s_Look = Proto::PMSG_SKIN_LOOK{};
    s_WeaponPick = -1;
    s_Tab = 0;
    s_Page = 0;
    s_Code.clear();
}

bool OnChar(int character)
{
    if (!HasTextFocus()) return false;
    if (character == 8) {                                   // Backspace
        if (!s_Code.empty()) s_Code.pop_back();
    } else if (character == 13) {                           // Enter: canjear
        Redeem();
    } else if (character == 27) {                           // Esc: suelta el campo
        s_Focus = false;
    } else if ((int)s_Code.size() < MaxCode) {
        if (character >= 'A' && character <= 'Z') character += 'a' - 'A';
        if ((character >= 'a' && character <= 'z') || (character >= '0' && character <= '9'))
            s_Code.push_back((char)character);
    }
    return true;
}

void Render()
{
    if (!IsOpen()) return;
    LoadTextures();
    Clamp();
    const int x = s_X, y = s_Y;
    const DWORD color = m_dwTextColor, back = m_dwBackColor;
    HGDIOBJ font = gFont.SelectFont(gFont.GetTextDC(), gFont.GetFont(FONT_BOLD));
    Frame(x, y);
    m_dwBackColor = 0;
    m_dwTextColor = 0xFFFFFFFFu;
    LeftText(x + 8, y + 3, gClientText.Get(ClientTextId::Skins));
    m_dwTextColor = Inside(x + Width - CloseSize - 4, y + 2, CloseSize, CloseSize) ? 0xFF00FFFFu : 0xFFC0C0C0u;
    Centered(x + Width - CloseSize - 4, y + 3, "X", CloseSize);

    // El recuadro del personaje.
    Rect((float)(x + PreviewX), (float)(y + PreviewY), (float)PreviewWidth, (float)PreviewHeight, 0.25f, 0.22f, 0.15f, 0.6f);
    Rect((float)(x + PreviewX + 1), (float)(y + PreviewY + 1), (float)(PreviewWidth - 2), (float)(PreviewHeight - 2), 0.02f, 0.02f, 0.03f, 0.9f);

    // Pestañas.
    const int lx = x + ListX;
    static const ClientTextId kTabText[kTabs] = {
        ClientTextId::SkinSets, ClientTextId::SkinWings, ClientTextId::SkinPets, ClientTextId::SkinWeapons
    };
    for (int tab = 0; tab < kTabs; tab++) {
        const int tx = lx + tab * (ListWidth / kTabs);
        const bool hover = Inside(tx, y + TabsY, ListWidth / kTabs, TabHeight);
        if (s_Tab == tab) Rect((float)tx, (float)(y + TabsY), (float)(ListWidth / kTabs), (float)TabHeight, 0.35f, 0.28f, 0.1f, 0.7f);
        m_dwTextColor = s_Tab == tab ? 0xFF00FFFFu : (hover ? 0xFFFFFFFFu : 0xFF909090u);
        Centered(tx, y + TabsY + 2, gClientText.Get(kTabText[tab]), ListWidth / kTabs);
    }

    // Filas.
    gFont.SelectFont(gFont.GetTextDC(), gFont.GetFont(FONT_NORMAL));
    const std::vector<int> rows = Rows();
    s_Page = (std::min)(s_Page, Pages((int)rows.size()) - 1);
    const std::vector<Skins::Entry>& list = Skins::List();
    for (int i = 0; i < RowsPerPage; i++) {
        const int at = s_Page * RowsPerPage + i;
        if (at >= (int)rows.size()) break;
        const int row = rows[at];
        const int ry = y + RowsY + i * RowStep;
        if (IsHeader(row)) {
            Rect((float)lx, (float)(ry + RowStep - 2), (float)ListWidth, 1.0f, 0.6f, 0.5f, 0.2f, 0.7f);
            m_dwTextColor = 0xFF40C8FFu;
            Centered(lx, ry + 2, HeaderName(HeaderTarget(row)), ListWidth);
            continue;
        }
        std::string name;
        bool usable = true;
        if (row < 0) name = gClientText.Get(ClientTextId::SkinNone);
        else {
            const Skins::Entry& entry = list[row];
            name = Skins::EntryName(entry);
            if (entry.kind == Skins::KindGameSet || entry.kind == Skins::KindGameWeapon) name += " +" + std::to_string(entry.level);
            usable = Skins::HeroCanUse(entry);
        }
        const bool hover = usable && Inside(lx, ry, ListWidth, RowStep);
        if (IsSelected(row)) Rect((float)lx, (float)ry, (float)ListWidth, (float)RowStep, 0.2f, 0.35f, 0.5f, 0.6f);
        else if (hover) Rect((float)lx, (float)ry, (float)ListWidth, (float)RowStep, 0.3f, 0.3f, 0.3f, 0.4f);
        if (IsSelected(row) && s_Tab == 3 && GameWeaponPick(row) >= 0 && GameWeaponPick(row) != s_WeaponPick) m_dwTextColor = 0xFF80C0C0u;
        else if (IsSelected(row)) m_dwTextColor = 0xFF00FFFFu;
        else if (!usable) m_dwTextColor = 0xFF606060u;
        else m_dwTextColor = 0xFFFFFFD2u;
        Centered(lx, ry + 2, name.c_str(), ListWidth);
    }
    const int pages = Pages((int)rows.size());
    if (pages > 1) {
        char page[16];
        Platform::TextFormatSecure(page, "%d/%d", s_Page + 1, pages);
        Selector(lx, y + PagesY, page, true);
    }

    // +N y color del set del juego elegido, +N del arma de skin, o +N y
    // excelente del arma del juego activa.
    if (const Skins::Entry* weapon = TabGameWeapon()) {
        char level[16];
        Platform::TextFormatSecure(level, "+%d", (int)s_Look.gameWeaponLevel[s_WeaponPick]);
        Selector(lx, y + LevelY, level, weapon->level > 0);
        Selector(lx, y + ExcellentY,
                 gClientText.Get(s_Look.gameWeaponExcellent[s_WeaponPick] ? ClientTextId::SkinExcellent : ClientTextId::SkinNormal),
                 ExcellentUnlocked(*weapon));
    } else if (WeaponLevelShown()) {
        char level[16];
        Platform::TextFormatSecure(level, "+%d", (int)s_Look.weaponLevel);
        Selector(lx, y + LevelY, level, true);
    } else if (const Skins::Entry* entry = TabGameSet()) {
        char level[16];
        Platform::TextFormatSecure(level, "+%d", (int)s_Look.setLevel);
        Selector(lx, y + LevelY, level, entry->level > 0);
        const std::vector<int> colors = Colors(*entry);
        const char* colorName = s_Look.setGlow != ItemGlow::kNone ? ItemGlow::ColorName(s_Look.setGlow)
                                                                    : gClientText.Get(ClientTextId::SkinGlowNone);
        Selector(lx, y + ColorY, colorName, colors.size() > 1);
        Selector(lx, y + ExcellentY,
                 gClientText.Get(s_Look.setExcellent ? ClientTextId::SkinExcellent : ClientTextId::SkinNormal),
                 ExcellentUnlocked(*entry));
    }

    // El código: el campo y el botón.
    m_dwTextColor = 0xFFB4B4B4u;
    LeftText(x + CodeX, y + CodeY - 13, gClientText.Get(ClientTextId::SkinCodeHint));
    Rect((float)(x + CodeX), (float)(y + CodeY), (float)CodeWidth, (float)CodeHeight,
         s_Focus ? 0.6f : 0.35f, s_Focus ? 0.5f : 0.35f, s_Focus ? 0.2f : 0.35f, 0.9f);
    Rect((float)(x + CodeX + 1), (float)(y + CodeY + 1), (float)(CodeWidth - 2), (float)(CodeHeight - 2), 0.0f, 0.0f, 0.0f, 1.0f);
    std::string shown = s_Code;
    if (s_Focus && ((int)(WorldTime / 500.0) & 1) == 0) shown += "_";
    m_dwTextColor = 0xFFFFFFFFu;
    LeftText(x + CodeX + 4, y + CodeY + 3, shown.c_str());
    Button(x + RedeemX, y + CodeY - 2, RedeemWidth, CodeHeight + 4, gClientText.Get(ClientTextId::SkinRedeem),
           Inside(x + RedeemX, y + CodeY - 2, RedeemWidth, CodeHeight + 4));

    gFont.SelectFont(gFont.GetTextDC(), font);
    m_dwTextColor = color;
    m_dwBackColor = back;
    Gfx::Color4f(1.0f, 1.0f, 1.0f, 1.0f);
}

void Render3D()
{
    if (!IsOpen()) return;
    Skins::PreviewPiece pieces[Skins::kPreviewPieces];
    if (!Skins::HeroPreview(s_Look, pieces)) return;

    // Vuelta lenta si no se lo está girando con el mouse.
    if (!s_Dragging) s_Rotation += 0.6f;
    if (s_Rotation >= 360.0f) s_Rotation -= 360.0f;

    // La pose del héroe parado (SetPlayerStop la elige según la clase y el arma:
    // las acciones 1..12); la acción 0 es la pose de armado, con los brazos
    // abiertos.  Mientras camina o ataca se queda la última.
    static BYTE s_PoseAction = 1;
    const BYTE heroAction = AsCharacter(Hero)->Object.CurrentAction;
    if (heroAction >= 1 && heroAction <= 12) s_PoseAction = heroAction;

    RenderCharacter(pieces, s_X + PreviewX, s_Y + PreviewY, PreviewWidth, PreviewHeight, s_Rotation, PreviewScale,
                    s_PoseAction, 0.0f, AsCharacter(Hero)->SafeZone != 0, 0.5f, AsCharacter(Hero)->Class);
}

void RenderCharacter(const Skins::PreviewPiece* pieces, int boxX, int boxY, int boxW, int boxH, float rotation,
                     float scale, unsigned char action, float frame, bool onBack, float anchorY, unsigned char cls)
{
    // Se dibuja en un viewport del tamaño del recuadro: así lo que sobresale
    // (las alas abiertas) queda recortado.  El FOV se achica en la misma
    // proporción que el alto para que el personaje salga del mismo tamaño que
    // con el viewport entero del pase de ítems (1 grado de alto de pantalla).
    const int screenH = (int)gWindow.GetHeight();
    const int left = gWindow.PixelFromUiX(boxX + 1);
    const int right = gWindow.PixelFromUiX(boxX + boxW - 1);
    const int top = screenH * (boxY + 1) / 480;
    const int bottom = screenH * (boxY + boxH - 1) / 480;
    if (right <= left || bottom <= top) return;
    const float fovFull = 1.0f;
    const float fovBox = (float)(2.0 * atan(tan(0.5 * 0.017453292519943295) * (double)(bottom - top) / (double)screenH)
                                 / 0.017453292519943295);
    auto setView = [](int x, int y, int w, int h, float fov) {
        Gfx::MatrixMode(Gfx::Matrix::Projection);
        Gfx::LoadIdentity();
        GL_SetViewport(x, y, w, h);
        GL_SetPerspective(*(const int*)&fov, (float)w / (float)h, *(const int*)&CameraViewNear, CameraViewFar);
        Gfx::MatrixMode(Gfx::Matrix::ModelView);
    };
    setView(left, top, right - left, bottom - top, fovBox);
    // En WebGPU el viewport solo no recorta: si quien llama no puso un recorte
    // (la foto de las cartas pone el de lo que queda a la vista), va el recuadro.
    const bool ownClip = RenderState::Get().clip[2] == 0;
    if (ownClip) Gfx::Clip(left, screenH - bottom, right - left, bottom - top);
    struct Restore {
        float fov;
        std::function<void(int, int, int, int, float)> set;
        bool clip;
        ~Restore() { if (clip) Gfx::NoClip(); set(0, 0, (int)gWindow.GetRealWidth(), (int)gWindow.GetHeight(), fov); }
    } restore{ fovFull, setView, ownClip };

    float target[3];
    // Los pies a la altura `anchorY`.  Con el viewport del recuadro, la
    // perspectiva (gluPerspective2) multiplica el desplazamiento vertical por
    // alto de pantalla / alto del recuadro: se divide para que caiga donde se pide.
    const int anchorUi = boxY + boxH / 2 + (int)((anchorY - 0.5f) * (float)boxH * (float)(bottom - top) / (float)screenH);
    Camera_BuildMouseRay(boxX + boxW / 2, anchorUi, target);
    float camera[3] = { _CameraRayOriginX, _CameraRayOriginY, _CameraRayOriginZ };
    float direction[3] = { target[0] - camera[0], target[1] - camera[1], target[2] - camera[2] };
    float position[3];
    VectorMA(camera, 0.1f, direction, position);

    float angle[3] = { 270.0f, rotation, 0.0f };
    const float bodyHeight = PreviewBodyHeight;

    // El cuerpo: el esqueleto del jugador (390) y cada pieza encima.
    BMD* player = (BMD*)(Models + 390 * BMD_STRIDE);
    const BYTE savedAction = player->CurrentAction;
    const float savedHeight = player->BodyHeight;
    float wingAt[3] = { position[0], position[1], position[2] };
    bool wingPlaced = false;
    float handBone[2][12] = {};
    float backBone[12] = {};
    for (int n = 0; n < Skins::kPreviewPieces; n++) {
        if (n == Skins::kPreviewWing || n >= Skins::kPreviewWeapon || pieces[n].model < 0) continue;
        Pose(390, angle, bodyHeight, action, frame);
        if (!wingPlaced) {
            wingPlaced = true;
            // Dónde van las alas: el hueso de la espalda (sin escala ni
            // traslación en BMD_Animation; se escala acá).
            const float* bone = reinterpret_cast<const float*>(&DAT_06970a9c) + WingBone * 12;
            for (int k = 0; k < 3; k++) wingAt[k] = position[k] + bone[k * 4 + 3] * scale;
        }
        DrawPiece(pieces[n].model, position, pieces[n].level, pieces[n].glow, pieces[n].option, scale, cls);
    }
    // Los huesos de las manos, para colgar las armas.
    Pose(390, angle, bodyHeight, action, frame);
    for (int hand = 0; hand < 2; hand++)
        memcpy(handBone[hand], reinterpret_cast<const float*>(&DAT_06970a9c) + WeaponBone[hand] * 12, sizeof(handBone[hand]));
    memcpy(backBone, reinterpret_cast<const float*>(&DAT_06970a9c) + WingBone * 12, sizeof(backBone));
    player->CurrentAction = savedAction;
    player->BodyHeight = savedHeight;

    // Las alas, posadas con su propio modelo sobre la espalda.
    const Skins::PreviewPiece& wing = pieces[Skins::kPreviewWing];
    if (wing.model >= 0) {
        BMD* bmd = (BMD*)(Models + wing.model * BMD_STRIDE);
        const BYTE wingAction = bmd->CurrentAction;
        const float wingHeight = bmd->BodyHeight;
        Pose(wing.model, angle, 0.0f);
        DrawPiece(wing.model, wingAt, wing.level, wing.glow, 0, scale, cls);
        bmd->CurrentAction = wingAction;
        bmd->BodyHeight = wingHeight;
    }

    // Las armas, como en el mundo (RenderCharacterBackItem): en la zona segura
    // colgadas en la espalda, y si no en la mano, donde el hueso de la mano es
    // el padre del hueso raíz del arma (BMD__RotationPosition + BMD_Animation
    // con Parent).  Todo en el espacio del esqueleto que se acaba de dibujar.
    for (int hand = 0; hand < 2; hand++) {
        const Skins::PreviewPiece& weapon = pieces[Skins::kPreviewWeapon + hand];
        if (weapon.model < 0) continue;
        BMD* bmd = (BMD*)(Models + weapon.model * BMD_STRIDE);
        const BYTE weaponAction = bmd->CurrentAction;
        const float weaponHeight = bmd->BodyHeight;
        bmd->CurrentAction = 0;
        bmd->BodyHeight = 0.0f;
        const int logic = weapon.logic >= 0 ? weapon.logic : weapon.model;
        // Las flechas y los bolts van siempre en la espalda.
        if (onBack || logic == 535 || logic == 543) {
            float local[12];
            BackPose(logic, hand, local);
            R_ConcatTransforms(backBone, local, reinterpret_cast<float*>(&DAT_06989c9c));
        } else {
            memcpy(&DAT_06989c9c, handBone[hand], sizeof(handBone[hand]));
        }
        float head[3] = { 0.0f, 0.0f, 0.0f };
        BMD_Animation(bmd, reinterpret_cast<float*>(&DAT_06970a9c), 0.0f, 0, 0,
                      (unsigned int*)angle, head, '\x01', '\0');
        DrawPiece(weapon.model, position, weapon.level, weapon.glow, weapon.option, scale, cls);
        bmd->CurrentAction = weaponAction;
        bmd->BodyHeight = weaponHeight;
    }
}

void UpdateMouse()
{
    const bool push = MouseLButtonPush != 0;
    if (!IsOpen()) { s_Dragging = s_Moving = false; return; }

    // Arrastres en curso: mover la ventana o girar al personaje.
    if (s_Moving) {
        if (!MouseLButton) s_Moving = false;
        else { s_X = (int)MouseX - s_MoveDX; s_Y = (int)MouseY - s_MoveDY; Clamp(); }
    }
    if (s_Dragging) {
        if (!MouseLButton) s_Dragging = false;
        else {
            s_Rotation += ((int)MouseX - s_DragX) * 2.0f;
            s_DragX = (int)MouseX;
        }
    }
    const int x = s_X, y = s_Y;
    const bool inside = Inside(x, y, Width, Height);
    if (!inside && !s_Moving && !s_Dragging) {
        if (push) s_Focus = false;               // un click afuera suelta el campo
        return;
    }
    // MouseOnWindow frena el click al mundo; MouseLButton (mantenido) queda
    // como está porque lo necesitan los arrastres.
    UIState::CaptureMouseForUI();
    MouseLButtonPush = 0;
    MouseLButtonPop = 0;
    if (!push) return;

    if (Inside(x + Width - CloseSize - 4, y + 2, CloseSize, CloseSize)) {
        Close();
        PlayBuffer(25, 0, 0);
        return;
    }
    s_Focus = Inside(x + CodeX, y + CodeY, CodeWidth, CodeHeight);
    if (s_Focus) return;
    if (Inside(x, y, Width, TitleHeight)) {
        s_Moving = true;
        s_MoveDX = (int)MouseX - x;
        s_MoveDY = (int)MouseY - y;
        return;
    }
    if (Inside(x + RedeemX, y + CodeY - 2, RedeemWidth, CodeHeight + 4)) { Redeem(); return; }
    if (Inside(x + PreviewX, y + PreviewY, PreviewWidth, PreviewHeight)) {
        s_Dragging = true;
        s_DragX = (int)MouseX;
        return;
    }
    const int lx = x + ListX;
    for (int tab = 0; tab < kTabs; tab++) {
        if (Inside(lx + tab * (ListWidth / kTabs), y + TabsY, ListWidth / kTabs, TabHeight) && s_Tab != tab) {
            s_Tab = tab;
            s_Page = 0;
            PlayBuffer(25, 0, 0);
            return;
        }
    }
    const std::vector<int> rows = Rows();
    const int pages = Pages((int)rows.size());
    if (pages > 1) {
        if (Inside(lx, y + PagesY, ArrowWidth, 14)) { s_Page = (s_Page + pages - 1) % pages; return; }
        if (Inside(lx + ListWidth - ArrowWidth, y + PagesY, ArrowWidth, 14)) { s_Page = (s_Page + 1) % pages; return; }
    }
    for (int i = 0; i < RowsPerPage; i++) {
        const int at = s_Page * RowsPerPage + i;
        if (at >= (int)rows.size()) break;
        if (!Inside(lx, y + RowsY + i * RowStep, ListWidth, RowStep)) continue;
        const int row = rows[at];
        if (IsHeader(row)) return;
        if (row >= 0 && !Skins::HeroCanUse(Skins::List()[row])) return;
        if (s_Tab == 3 && GameWeaponPick(row) >= 0 && GameWeaponPick(row) != s_WeaponPick) {
            s_WeaponPick = GameWeaponPick(row);   // una elegida que no está activa: se activa
            PlayBuffer(25, 0, 0);
        }
        else if (!IsSelected(row) || (s_Tab == 3 && GameWeaponPick(row) >= 0)) Choose(row);
        return;
    }
    if (TabGameWeapon()) {
        if (Inside(lx, y + LevelY, ArrowWidth, 14)) { ChangeLevel(-1); return; }
        if (Inside(lx + ListWidth - ArrowWidth, y + LevelY, ArrowWidth, 14)) { ChangeLevel(1); return; }
        if (Inside(lx, y + ExcellentY, ArrowWidth, 14) ||
            Inside(lx + ListWidth - ArrowWidth, y + ExcellentY, ArrowWidth, 14)) { ToggleExcellent(); return; }
    }
    else if (WeaponLevelShown()) {
        if (Inside(lx, y + LevelY, ArrowWidth, 14)) { ChangeLevel(-1); return; }
        if (Inside(lx + ListWidth - ArrowWidth, y + LevelY, ArrowWidth, 14)) { ChangeLevel(1); return; }
    }
    else if (TabGameSet()) {
        if (Inside(lx, y + LevelY, ArrowWidth, 14)) { ChangeLevel(-1); return; }
        if (Inside(lx + ListWidth - ArrowWidth, y + LevelY, ArrowWidth, 14)) { ChangeLevel(1); return; }
        if (Inside(lx, y + ColorY, ArrowWidth, 14)) { ChangeColor(-1); return; }
        if (Inside(lx + ListWidth - ArrowWidth, y + ColorY, ArrowWidth, 14)) { ChangeColor(1); return; }
        if (Inside(lx, y + ExcellentY, ArrowWidth, 14) ||
            Inside(lx + ListWidth - ArrowWidth, y + ExcellentY, ArrowWidth, 14)) { ToggleExcellent(); return; }
    }
}

}  // namespace SkinWindow
