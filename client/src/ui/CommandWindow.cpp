// Ventana de comandos (0.98).  Ver CommandWindow.h; la ubicación y los botones
// siguen el cliente KOR 0.98.10 (FUN_004043C0 / FUN_00401880) y las acciones la
// 5.2 (NewUICommandWindow.cpp).

#include "stdafx.h"
#include "ui/GuildWindow.h"
#include "platform/ITimer.h"
#include "ui/CommandWindow.h"

#if MU_VERSION >= MU_VERSION_098

#include "ui/PanelAnchor.h"
#include "ui/UIState.h"
#include "ui/FriendWindow.h"
#include "ui/DuelWindow.h"
#include "ui/PersonalShopWindow.h"
#include "game/item/PersonalShop.h"
#include "game/entity/EntityTypes.h"
#include "game/entity/EntityName.h"
#include "game/party/Party.h"
#include "assets/text/ClientText.h"
#include "render/Gfx.h"
#include "net/Network.h"
#include "app/core/Font.h"
#include "app/core/Window.h"
#include "structs.h"
#include "globals.h"
#include "functions.h"

#include <cstdlib>
#include <cstring>
#include <string>

extern "C" char CommandWindowOpened;
void __cdecl CloseInventoryRelatedWindows(void);
extern "C" void __cdecl RenderInventoryInterface(int StartX, int StartY, int Flag);

namespace CommandWindow {
namespace {

#if MU_VERSION >= MU_VERSION_099
// 0.99: alianza, hostilidad y fin de hostilidad, después de Guild (5.2).
enum Command { None = -1, Trade, Buy, Party, Whisper, Guild, Alliance, Hostility, EndHostility, AddFriend, Follow, Duel, Count };
#else
enum Command { None = -1, Trade, Buy, Party, Whisper, Guild, AddFriend, Follow, Duel, Count };
#endif

constexpr ClientTextId kLabels[Count] = {
    ClientTextId::CmdTrade, ClientTextId::CmdBuy, ClientTextId::CmdParty, ClientTextId::CmdWhisper,
    ClientTextId::CmdGuild,
#if MU_VERSION >= MU_VERSION_099
    ClientTextId::CmdAlliance, ClientTextId::CmdHostility, ClientTextId::CmdEndHostility,
#endif
    ClientTextId::CmdAddFriend, ClientTextId::CmdFollow, ClientTextId::CmdDuel,
};

constexpr int Width = 190, Height = 433;
constexpr int ButtonX = 45, ButtonW = 100, ButtonH = 25;   // x = 495 con la ventana en 450
constexpr int MaxDistance = 2;                              // |dx| < 3 && |dy| < 3

int s_Command = None;
int s_FollowKey = -1;
DWORD s_FollowTick = 0;

const char* T(ClientTextId id) { return gClientText.Get(id); }
int WX() { return gWindow.PanelOrigin(Ui::RightPanel); }
// y = 30 + 40 * (i + 1); con los once botones de la 0.99 el paso baja a 28.
int ButtonY(int i) { return 70 + (Count > 8 ? 28 : 40) * i; }

bool Inside(int x, int y, int w, int h)
{
    return Ui::Rect{x, y, w, h}.Contains((int)MouseX, (int)MouseY);
}

void Notice(const char* text, int type = 2) { UIChatLogWindow_AddText("", text, type); }

// Todos los comandos están disponibles (el duelo llegó con la 0.97.55).
bool Enabled(int) { return true; }

CHARACTER* Character(int index)
{
    if (!CharactersClient || index < 0 || index >= 400) return nullptr;
    return (CHARACTER*)(uintptr_t)CharactersClient + index;
}

// El jugador seleccionado, si se le puede dar un comando (la 5.2 pide además
// que esté a menos de MAX_DISTANCE_TILE).
CHARACTER* Target(bool* inRange)
{
    *inRange = false;
    CHARACTER* hero = (CHARACTER*)Hero;
    CHARACTER* c = Character(SelectedCharacter);
    if (!hero || !c || c == hero || !c->Object.Live || c->Object.Kind != 1) return nullptr;
    if (c->Object.Type != 390 && !c->Change) return nullptr;
    *inRange = std::abs(c->PositionX - hero->PositionX) <= MaxDistance &&
               std::abs(c->PositionY - hero->PositionY) <= MaxDistance;
    return c;
}

void SendKey(BYTE head, WORD key, bool plainC1)
{
    BYTE packet[5] = { 0xC1, 0x05, head, (BYTE)(key >> 8), (BYTE)key };
    // HackPacketCheck.txt: 0x36 trade y 0x40 party van C3; 0x50 guild, C1.
    if (plainC1) gNetwork.SendC1(packet, sizeof(packet));
    else gNetwork.Send(packet, sizeof(packet));
}

void Run(CHARACTER* c)
{
    const WORD key = c->Key;
    const char* name = EntityName::Get(c);
    switch (s_Command) {
    case Trade:
        if (PersonalShop::Sign((int)key)) {
            Notice(T(ClientTextId::CmdNoTradeShop));
            return;
        }
        SendKey(0x36, key, false);
        break;
    case Buy:
        PersonalShopWindow::RequestView((int)key, name);
        break;
    case Party:
        // Sólo el primero de la lista invita (IDA: PartyNumber > 0 && strcmp(...)).
        if (PartyNumber > 0 && strcmp(Party_GetName(0), EntityName::Get(Hero)) != 0) {
            Notice(GlobalText[257], 1);
            return;
        }
        PartyKey = key;
        SendKey(0x40, key, false);
        {
            char message[300] = {};
            snprintf(message, sizeof(message), GlobalText[476], name);
            Notice(message, 1);
        }
        break;
    case Whisper:
        FriendWindow::Whisper(name);
        break;
    case Guild:
        SendKey(0x50, key, true);
        break;
#if MU_VERSION >= MU_VERSION_099
    case Alliance:
        GuildWindow::RequestRelation(GuildWindow::RelationUnion, 1, c);
        break;
    case Hostility:
        GuildWindow::RequestRelation(GuildWindow::RelationRival, 1, c);
        break;
    case EndHostility:
        GuildWindow::RequestRelation(GuildWindow::RelationRival, 2, c);
        break;
#endif
    case AddFriend:
        FriendWindow::RequestFriend(name);
        break;
    case Duel:
        DuelWindow::Request(key);
        break;
    case Follow: {
        s_FollowKey = (int)key;
        s_FollowTick = 0;
        char message[160];
        snprintf(message, sizeof(message), T(ClientTextId::CmdFollowing), name);
        Notice(message, 1);
        break;
    }
    default:
        break;
    }
}

// Seguir (5.2, ZzzInterface.cpp): mientras el otro se mueve, se camina hasta él.
void TickFollow()
{
    if (s_FollowKey < 0) return;
    CHARACTER* hero = (CHARACTER*)Hero;
    const int index = FindCharacterIndex(s_FollowKey);
    CHARACTER* c = Character(index);
    if (!hero || !c || !c->Object.Live || hero->Dead) { s_FollowKey = -1; return; }

    const DWORD now = Platform::GetTimer().Ticks();
    if (now - s_FollowTick < 400) return;
    s_FollowTick = now;

    const int tx = (int)(c->Object.Position[0] * 0.01f);
    const int ty = (int)(c->Object.Position[1] * 0.01f);
    if (std::abs(tx - hero->PositionX) <= 1 && std::abs(ty - hero->PositionY) <= 1) return;
    // Sólo con el héroe libre: no se corta un ataque ni un skill.
    if (hero->Object.CurrentAction >= 34 && hero->Object.CurrentAction < 93) return;

    TargetX = (DWORD)tx;
    TargetY = (DWORD)ty;
    if (Path_FindRoute(hero->PositionX, hero->PositionY, tx, ty, &hero->PathCurrent, 0.0f)) {
        hero->MovementType = 0;
        Combat_SendMovePathPacket(hero, &hero->Object);
    }
}

} // namespace

void Toggle()
{
    if (IsOpen()) {
        Close();
        PlayBuffer(25, 0, 0);
        return;
    }
    // Ocupa el lugar de los paneles de la derecha.
    if (InventoryOpened) {
        InventoryOpened = 0;
        CloseInventoryRelatedWindows();
    }
    CharacterOpened = 0;
    PartyOpened = 0;
    GuildOpened = 0;
    CommandWindowOpened = 1;
    PlayBuffer(25, 0, 0);
    // La ayuda es nuestra (la 5.2 no avisa nada: sólo marca el botón): se dice
    // una vez, al abrir, y no con cada comando que se elige.
    Notice(T(ClientTextId::CmdHint), 1);
}

void Close()
{
    CommandWindowOpened = 0;
    s_Command = None;
}

bool IsOpen() { return CommandWindowOpened != 0; }

void Reset()
{
    Close();
    s_FollowKey = -1;
}

bool Contains(int x, int y)
{
    return IsOpen() && Ui::Rect{WX(), 0, Width, Height}.Contains(x, y);
}

void UpdateMouse()
{
    if (!Hero) return;
    // Otro panel de la derecha la reemplaza.
    if (IsOpen() && UIState::HasRightPanel()) Close();

    if (IsOpen()) {
        const int x = WX();
        if (Inside(x, 0, Width, Height)) MouseOnWindow = 1;
        if (IsClickPushed()) {
            for (int i = 0; i < Count; ++i) {
                if (!Inside(x + ButtonX, ButtonY(i), ButtonW, ButtonH)) continue;
                MouseLButtonPush = 0;
                PlayBuffer(25, 0, 0);
                if (!Enabled(i)) { Notice(T(ClientTextId::CmdDuelUnavailable)); return; }
                s_Command = (s_Command == i) ? None : i;
                return;
            }
            if (Inside(x + 25, 395, 24, 24)) {
                MouseLButtonPush = 0;
                Close();
                PlayBuffer(25, 0, 0);
                return;
            }
        }
        // Con un comando elegido, el click derecho sobre un jugador lo ejecuta.
        if (s_Command != None && MouseRButtonPush) {
            bool inRange = false;
            CHARACTER* c = Target(&inRange);
            if (c) {
                MouseRButtonPush = 0;
                MouseRButton = 0;
                if (inRange) Run(c);
                else Notice(T(ClientTextId::CmdTooFar));
                return;
            }
        }
    }

    // Un click deja de seguir (y sigue de largo: camina adonde se clickeó).
    if (s_FollowKey >= 0 && IsClickPushed()) s_FollowKey = -1;
    TickFollow();
}

void Render()
{
    if (!IsOpen()) return;
    const int x = WX();
    Gfx::Color3f(1.0f, 1.0f, 1.0f);
    EnableAlphaTest(true);
    RenderInventoryInterface(x, 0, 0);

    gFont.SelectFont(gFont.GetTextDC(), gFont.GetFont(FONT_BOLD));
    m_dwBackColor = 0xFF141414u;
    m_dwTextColor = 0xFFDCDCDCu;
    RenderText(x + 35, 12, const_cast<char*>(T(ClientTextId::CmdTitle)), 120 * (int)gWindow.GetWidth() / 640, 1, nullptr);

    gFont.SelectFont(gFont.GetTextDC(), gFont.GetFont(FONT_NORMAL));
    m_dwBackColor = 0;
    for (int i = 0; i < Count; ++i) {
        const int bx = x + ButtonX, by = ButtonY(i);
        const bool hover = Inside(bx, by, ButtonW, ButtonH);
        const float tint = !Enabled(i) ? 0.5f : (i == s_Command ? 1.0f : (hover ? 0.9f : 0.75f));
        EnableAlphaTest(true);
        Gfx::Color4f(tint, tint, tint, 1.0f);
        GL_DrawTexture(240, (float)bx, (float)by, (float)ButtonW, (float)ButtonH, 0.0f, 0.0f, 0.83203125f, 1.0f, 1, 1);
        Gfx::Color4f(1.0f, 1.0f, 1.0f, 1.0f);
        m_dwTextColor = !Enabled(i) ? 0xFF808080u : (i == s_Command ? 0xFF00FFFFu : 0xFFFFFFFFu);
        RenderText(bx, by + 7, const_cast<char*>(T(kLabels[i])), ButtonW * (int)gWindow.GetWidth() / 640, 1, nullptr);
    }

    // La X de cierre (exit_01, como el inventario).
    const float cx = (float)(x + 25), cy = 395.0f;
    EnableAlphaTest(true);
    Gfx::Color3f(1.0f, 1.0f, 1.0f);
    GL_DrawTexture(280, cx, cy, 24.0f, 24.0f, 0.0f, 0.0f, 0.75f, 0.75f, 1, 1);
    if (Inside((int)cx, (int)cy, 24, 24)) {
        m_dwTextColor = 0xFFFFFFFFu;
        m_dwBackColor = 0xFF000000u;
        RenderTipText((int)cx, (int)cy - 13, const_cast<char*>(T(ClientTextId::CmdClose)));
    }
    m_dwBackColor = 0;
}

void RenderCursor()
{
    if (!IsOpen() || s_Command == None) return;
    bool inRange = false;
    CHARACTER* c = Target(&inRange);
    if (!c) return;
    gFont.SelectFont(gFont.GetTextDC(), gFont.GetFont(FONT_NORMAL));
    std::string text = std::string(T(kLabels[s_Command])) + ": " + EntityName::Get(c);
    m_dwBackColor = 0xC8000000u;
    m_dwTextColor = inRange ? 0xFF00FFFFu : 0xFF808080u;
    RenderText((int)MouseX + 18, (int)MouseY + 4, const_cast<char*>(text.c_str()), 0, 0, nullptr);
    m_dwBackColor = 0;
}

} // namespace CommandWindow

#endif
