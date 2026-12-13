#include "stdafx.h"
#include "ui/DuelWindow.h"
#include "ui/AccountWindow.h"
#include "ui/PanelAnchor.h"
#include "ui/UIState.h"
#include "assets/text/ClientText.h"
#include "game/entity/EntityTypes.h"
#include "game/entity/EntityName.h"
#include "net/Network.h"
#include "net/NetText.h"
#include "net/Protocol/GameServerProtocol.h"
#include "render/Gfx.h"
#include "platform/ITimer.h"
#include "platform/Text.h"
#include "app/core/Font.h"
#include "app/core/Window.h"
#include "globals.h"
#include "functions.h"

#include <algorithm>
#include <cstring>
#include <string>

namespace DuelWindow {
namespace {

enum class Phase {
    None,
    Requested,   // me retan: aceptar o rechazar
    Choosing,    // elegir el modo
    Waiting,     // ya elegí: falta el rival
    Bet,         // ventana de comercio abierta para la apuesta
    Countdown,   // en la arena, por empezar
    Fight,
};

constexpr int Width = 250;
constexpr int TitleHeight = 20;
constexpr int ButtonHeight = 19;
constexpr DWORD BannerMs = 4000;       // cuánto queda en pantalla el resultado

Phase s_Phase = Phase::None;
std::string s_Rival;
int s_Mode = Proto::DUEL_MODE_POINTS;
int s_Score[2] = { 0, 0 };             // el mío y el del rival
DWORD s_Deadline = 0;                  // fin del plazo de la etapa (ticks)
std::string s_Banner;                  // texto grande en el centro
DWORD s_BannerUntil = 0;
DWORD s_BannerColor = 0xFFFFFFFFu;

DWORD Now() { return Platform::GetTimer().Ticks(); }

const char* Text(ClientTextId id) { return gClientText.Get(id); }

int SecondsLeft()
{
    const DWORD now = Now();
    return (s_Deadline == 0 || (int)(s_Deadline - now) <= 0) ? 0 : (int)((s_Deadline - now + 999) / 1000);
}

void SetDeadline(int seconds) { s_Deadline = seconds > 0 ? Now() + (DWORD)seconds * 1000 : 0; }

void Centered(int x, int y, const char* text, int width)
{
    RenderText(x, y, const_cast<char*>(text), (int)(width * gWindow.GetWidth() / 640), 1, nullptr);
}

void Rect(float x, float y, float w, float h, float r, float g, float b, float a)
{
    EnableAlphaTest(true);
    Gfx::Color4f(r, g, b, a);
    GL_DrawRect(x, y, w, h);
    Gfx::Color4f(1.0f, 1.0f, 1.0f, 1.0f);
    GL_ResetState();
}

void Button(const Ui::Rect& r, const char* text)
{
    const bool hover = r.Contains((int)MouseX, (int)MouseY);
    Rect((float)r.x, (float)r.y, (float)r.width, (float)r.height, 0.55f, 0.47f, 0.25f, 0.9f);
    const float shade = hover ? 0.26f : 0.14f;
    Rect((float)(r.x + 1), (float)(r.y + 1), (float)(r.width - 2), (float)(r.height - 2), shade, shade * 0.9f, shade * 0.7f, 1.0f);
    m_dwTextColor = hover ? 0xFF00FFFFu : 0xFFFFFFFFu;
    Centered(r.x, r.y + (r.height - 12) / 2, text, r.width);
}

void Chat(const char* text) { UIChatLogWindow_AddText("", text, 1); }

void Chat(ClientTextId id) { Chat(Text(id)); }

void ShowBanner(const char* text, DWORD color)
{
    s_Banner = text;
    s_BannerColor = color;
    s_BannerUntil = Now() + BannerMs;
}

void Send(std::uint8_t op, std::uint8_t value, unsigned key = 0)
{
    Proto::PMSG_DUEL_RECV out{};
    out.header.type = 0xC1;
    out.header.size = (std::uint8_t)sizeof(out);
    out.header.head = 0xF3;
    out.header.subh = 0xC1;
    out.op = op;
    out.value = value;
    out.index[0] = (std::uint8_t)(key >> 8);
    out.index[1] = (std::uint8_t)key;
    BYTE pkt[sizeof(out)];
    memcpy(pkt, &out, sizeof(out));
    gNetwork.SendC1(pkt, sizeof(pkt));
}

ClientTextId ModeText(int mode)
{
    return mode == Proto::DUEL_MODE_BET ? ClientTextId::DuelBet
         : mode == Proto::DUEL_MODE_PRACTICE ? ClientTextId::DuelPractice : ClientTextId::DuelPoints;
}

std::string Clock(int seconds)
{
    char text[16];
    Platform::TextFormatSecure(text, "%d:%02d", seconds / 60, seconds % 60);
    return text;
}

// El cartel de la etapa (pedido, elección o espera), centrado arriba del medio.
bool HasPanel() { return s_Phase == Phase::Requested || s_Phase == Phase::Choosing || s_Phase == Phase::Waiting; }

int PanelHeight()
{
    return s_Phase == Phase::Choosing ? 190 : (s_Phase == Phase::Requested ? 92 : 100);
}

Ui::Rect Panel()
{
    const int height = PanelHeight();
    return { (640 - Width) / 2, 120 - (height > 150 ? 30 : 0), Width, height };
}

// Requested: 0 aceptar, 1 rechazar.  Choosing: 0..2 los modos, 3 cancelar.
// Waiting: 0 cancelar.
Ui::Rect PanelButton(int index)
{
    const Ui::Rect p = Panel();
    if (s_Phase == Phase::Requested) {
        const int w = 80, gap = 14;
        return { p.x + (Width - 2 * w - gap) / 2 + index * (w + gap), p.y + p.height - ButtonHeight - 10, w, ButtonHeight };
    }
    if (s_Phase == Phase::Choosing && index < 3) {
        const int w = 70, gap = 8;
        return { p.x + (Width - 3 * w - 2 * gap) / 2 + index * (w + gap), p.y + 46, w, ButtonHeight };
    }
    return { p.x + (Width - 80) / 2, p.y + p.height - ButtonHeight - 10, 80, ButtonHeight };
}

void Leave()
{
    Send(Proto::DUEL_OP_LEAVE, 0);
}

void Click()
{
    if (s_Phase == Phase::Requested) {
        for (int i = 0; i < 2; i++) {
            if (!PanelButton(i).Contains((int)MouseX, (int)MouseY)) continue;
            PlayBuffer(25, 0, 0);
            Send(Proto::DUEL_OP_ANSWER, i == 0 ? 1 : 0);
            // Con el sí, el server manda la elección de modo.
            s_Phase = Phase::None;
            return;
        }
    } else if (s_Phase == Phase::Choosing) {
        static const std::uint8_t kMode[3] = { Proto::DUEL_MODE_BET, Proto::DUEL_MODE_POINTS, Proto::DUEL_MODE_PRACTICE };
        for (int i = 0; i < 3; i++) {
            if (!PanelButton(i).Contains((int)MouseX, (int)MouseY)) continue;
            PlayBuffer(25, 0, 0);
            Send(Proto::DUEL_OP_CHOOSE, kMode[i]);
            return;
        }
        if (PanelButton(3).Contains((int)MouseX, (int)MouseY)) { PlayBuffer(25, 0, 0); Leave(); }
    } else if (s_Phase == Phase::Waiting) {
        if (PanelButton(0).Contains((int)MouseX, (int)MouseY)) { PlayBuffer(25, 0, 0); Leave(); }
    }
}

ClientTextId ErrorText(int error)
{
    switch (error) {
    case 1: return ClientTextId::DuelErrLevel;
    case 2: return ClientTextId::DuelErrTargetLevel;
    case 3: return ClientTextId::DuelErrBusy;
    case 4: return ClientTextId::DuelErrTargetBusy;
    case 5: return ClientTextId::DuelErrPlace;
    case 7: return ClientTextId::DuelErrStake;
    case 8: return ClientTextId::DuelErrSpace;
    default: return ClientTextId::DuelErrNoTarget;
    }
}

ClientTextId CancelText(int reason)
{
    switch (reason) {
    case 1: return ClientTextId::DuelCancelIdle;
    case 2: return ClientTextId::DuelCancelDisconnect;
    case 3: return ClientTextId::DuelCancelTimeout;
    case 5: return ClientTextId::DuelCancelBet;
    case 6: return ClientTextId::DuelDeclined;
    default: return ClientTextId::DuelCancelLeft;
    }
}

// El jugador al que apunta "/duel": el nombrado o el que está bajo el cursor.
const char* FindTarget(const char* argument)
{
    while (*argument == ' ') ++argument;
    if (!CharactersClient) return nullptr;
    char* base = (char*)(uintptr_t)CharactersClient;
    if (*argument) {
        for (int i = 0; i < 400; ++i) {
            char* candidate = base + (size_t)i * CHARACTER_STRIDE;
            if (candidate[0] && *(short*)(candidate + 2) == 390 && candidate[132] == 1 &&
                candidate != (char*)Hero &&
                Platform::TextCompareIgnoreCase(EntityName::Get(candidate), argument) == 0)
                return candidate;
        }
        return nullptr;
    }
    if (SelectedCharacter < 0 || SelectedCharacter >= 400) return nullptr;
    char* candidate = base + (size_t)SelectedCharacter * CHARACTER_STRIDE;
    if (candidate[0] && *(short*)(candidate + 2) == 390 && candidate[132] == 1 && candidate != (char*)Hero)
        return candidate;
    return nullptr;
}

} // namespace

bool TryChatCommand(const char* text)
{
    static const char kCommand[] = "/duel";
    const size_t length = sizeof(kCommand) - 1;
    if (!text || Platform::TextCompareIgnoreCaseN(text, kCommand, length) != 0 ||
        (text[length] != '\0' && text[length] != ' '))
        return false;

    const char* entity = FindTarget(text + length);
    if (!entity) {
        Chat(ClientTextId::DuelErrNoTarget);
        return true;
    }
    Send(Proto::DUEL_OP_REQUEST, 0, *(const WORD*)&((const CHARACTER*)(uintptr_t)entity)->Key);
    Chat(ClientTextId::DuelRequestSent);
    return true;
}

bool IsFighting() { return s_Phase == Phase::Fight; }

bool Contains(int x, int y)
{
    return HasPanel() && Panel().Contains(x, y);
}

void Reset()
{
    s_Phase = Phase::None;
    s_Rival.clear();
    s_Banner.clear();
    s_BannerUntil = 0;
    s_Deadline = 0;
    s_Score[0] = s_Score[1] = 0;
}

void UpdateMouse()
{
    if (!HasPanel()) return;
    // El pedido de la secundaria se dibuja encima y se atiende primero.
    if (AccountWindow::IsOpen()) return;
    // El pedido vence solo: el server ya lo dio por rechazado.
    if (s_Phase == Phase::Requested && SecondsLeft() == 0) { s_Phase = Phase::None; return; }
    if (!Panel().Contains((int)MouseX, (int)MouseY)) return;
    const bool push = MouseLButtonPush != 0;
    UIState::CaptureMouseForUI();
    MouseLButtonPush = 0;
    MouseLButtonPop = 0;
    if (push) Click();
}

void Render()
{
    const DWORD color = m_dwTextColor, back = m_dwBackColor;
    HGDIOBJ font = gFont.SelectFont(gFont.GetTextDC(), gFont.GetFont(FONT_BOLD));
    m_dwBackColor = 0;
    char line[128];

    if (HasPanel()) {
        const Ui::Rect p = Panel();
        Rect((float)p.x - 1, (float)p.y - 1, (float)Width + 2, (float)p.height + 2, 0.55f, 0.47f, 0.25f, 0.95f);
        Rect((float)p.x, (float)p.y, (float)Width, (float)p.height, 0.05f, 0.05f, 0.06f, 0.92f);
        Rect((float)p.x, (float)p.y, (float)Width, (float)TitleHeight, 0.20f, 0.16f, 0.08f, 1.0f);
        m_dwTextColor = 0xFF9CE0FFu;
        Centered(p.x, p.y + 5, Text(ClientTextId::DuelTitle), Width);

        if (s_Phase == Phase::Requested) {
            m_dwTextColor = 0xFFFFFFFFu;
            Platform::TextFormatSecure(line, Text(ClientTextId::DuelRequest), s_Rival.c_str());
            Centered(p.x, p.y + 30, line, Width);
            gFont.SelectFont(gFont.GetTextDC(), gFont.GetFont(FONT_NORMAL));
            m_dwTextColor = 0xFFB4B4B4u;
            Centered(p.x, p.y + 46, Clock(SecondsLeft()).c_str(), Width);
            Button(PanelButton(0), Text(ClientTextId::DuelAccept));
            Button(PanelButton(1), Text(ClientTextId::DuelDecline));
        } else if (s_Phase == Phase::Choosing) {
            m_dwTextColor = 0xFFFFFFFFu;
            Centered(p.x, p.y + 28, Text(ClientTextId::DuelChoose), Width);
            gFont.SelectFont(gFont.GetTextDC(), gFont.GetFont(FONT_NORMAL));
            static const ClientTextId kMode[3] = { ClientTextId::DuelBet, ClientTextId::DuelPoints, ClientTextId::DuelPractice };
            for (int i = 0; i < 3; i++) Button(PanelButton(i), Text(kMode[i]));
            static const ClientTextId kHelp[4] = {
                ClientTextId::DuelBetHelp, ClientTextId::DuelPointsHelp, ClientTextId::DuelPracticeHelp, ClientTextId::DuelRuleHelp
            };
            for (int i = 0; i < 4; i++) {
                m_dwTextColor = i == 3 ? 0xFF80D0FFu : 0xFFC8C8C8u;
                Centered(p.x, p.y + 74 + i * 13, Text(kHelp[i]), Width);
            }
            m_dwTextColor = 0xFFB4B4B4u;
            Platform::TextFormatSecure(line, Text(ClientTextId::DuelPrepTime), Clock(SecondsLeft()).c_str());
            Centered(p.x, p.y + 132, line, Width);
            Button(PanelButton(3), Text(ClientTextId::AccCancel));
        } else {
            m_dwTextColor = 0xFFFFFFFFu;
            Platform::TextFormatSecure(line, Text(ClientTextId::DuelWaiting), s_Rival.c_str());
            Centered(p.x, p.y + 30, line, Width);
            gFont.SelectFont(gFont.GetTextDC(), gFont.GetFont(FONT_NORMAL));
            m_dwTextColor = 0xFFB4B4B4u;
            Platform::TextFormatSecure(line, Text(ClientTextId::DuelPrepTime), Clock(SecondsLeft()).c_str());
            Centered(p.x, p.y + 48, line, Width);
            Button(PanelButton(0), Text(ClientTextId::AccCancel));
        }
    }

    gFont.SelectFont(gFont.GetTextDC(), gFont.GetFont(FONT_BOLD));

    // Con la apuesta abierta: qué hacer y cuánto queda.
    if (s_Phase == Phase::Bet) {
        Rect(200.0f, 4.0f, 240.0f, 34.0f, 0.0f, 0.0f, 0.0f, 0.6f);
        m_dwTextColor = 0xFF80FFFFu;
        Centered(200, 8, Text(ClientTextId::DuelBetHint), 240);
        m_dwTextColor = SecondsLeft() < 30 ? 0xFF4040FFu : 0xFFFFFFFFu;
        Platform::TextFormatSecure(line, Text(ClientTextId::DuelPrepTime), Clock(SecondsLeft()).c_str());
        Centered(200, 22, line, 240);
    }

    // En la arena: el marcador.
    if (s_Phase == Phase::Countdown || s_Phase == Phase::Fight) {
        Rect(200.0f, 4.0f, 240.0f, 36.0f, 0.0f, 0.0f, 0.0f, 0.6f);
        m_dwTextColor = 0xFFB4B4B4u;
        Platform::TextFormatSecure(line, "%s  -  %d", Text(ModeText(s_Mode)), Proto::DUEL_WIN_SCORE);
        Centered(200, 7, line, 240);
        m_dwTextColor = 0xFF80FF80u;
        Centered(200, 22, EntityName::Get((const char*)Hero), 90);
        m_dwTextColor = 0xFF8080FFu;
        Centered(350, 22, s_Rival.c_str(), 90);
        gFont.SelectFont(gFont.GetTextDC(), gFont.GetFont(FONT_BIG));
        m_dwTextColor = 0xFFFFFFFFu;
        Platform::TextFormatSecure(line, "%d : %d", s_Score[0], s_Score[1]);
        Centered(290, 17, line, 60);
    }

    gFont.SelectFont(gFont.GetTextDC(), gFont.GetFont(FONT_BIG));
    if (s_Phase == Phase::Countdown && SecondsLeft() > 0) {
        m_dwTextColor = 0xFF40C8FFu;
        Platform::TextFormatSecure(line, Text(ClientTextId::DuelStartsIn), SecondsLeft());
        Centered(0, 150, line, 640);
    } else if (!s_Banner.empty()) {
        if ((int)(s_BannerUntil - Now()) <= 0) s_Banner.clear();
        else {
            m_dwTextColor = s_BannerColor;
            Centered(0, 150, s_Banner.c_str(), 640);
        }
    }

    gFont.SelectFont(gFont.GetTextDC(), font);
    m_dwTextColor = color;
    m_dwBackColor = back;
    Gfx::Color4f(1.0f, 1.0f, 1.0f, 1.0f);
}

void OnPacket(const unsigned char* msg, int size)
{
    if (size < (int)sizeof(Proto::PMSG_DUEL_SEND)) return;
    Proto::PMSG_DUEL_SEND in;
    memcpy(&in, msg, sizeof(in));
    char name[sizeof(in.name) + 1] = {};
    NetText::FromServer(name, sizeof(name), in.name, sizeof(in.name));
    char line[128];

    switch (in.event) {
    case Proto::DUEL_EVENT_REQUEST:
        s_Rival = name;
        s_Phase = Phase::Requested;
        SetDeadline(in.time);
        PlayBuffer(25, 0, 0);
        break;
    case Proto::DUEL_EVENT_CHOOSE:
        s_Rival = name;
        s_Phase = Phase::Choosing;
        s_Score[0] = s_Score[1] = 0;
        SetDeadline(in.time);
        PlayBuffer(25, 0, 0);
        break;
    case Proto::DUEL_EVENT_WAIT:
        s_Phase = Phase::Waiting;
        SetDeadline(in.time);
        break;
    case Proto::DUEL_EVENT_MODE:
        s_Mode = in.value;
        Platform::TextFormatSecure(line, Text(ClientTextId::DuelModeIs), Text(ModeText(s_Mode)));
        Chat(line);
        SetDeadline(in.time);
        // Con apuesta el server abre la ventana de comercio; en los otros
        // modos ya viene el viaje a la arena.
        s_Phase = s_Mode == Proto::DUEL_MODE_BET ? Phase::Bet : Phase::None;
        if (s_Phase == Phase::Bet) Chat(ClientTextId::DuelBetHint);
        break;
    case Proto::DUEL_EVENT_START:
        s_Rival = name;
        s_Mode = in.mode;
        s_Score[0] = s_Score[1] = 0;
        s_Phase = Phase::Countdown;
        s_Banner.clear();
        SetDeadline(in.time);
        break;
    case Proto::DUEL_EVENT_FIGHT:
        s_Phase = Phase::Fight;
        s_Deadline = 0;
        ShowBanner(Text(ClientTextId::DuelFight), 0xFF40C8FFu);
        PlayBuffer(25, 0, 0);
        break;
    case Proto::DUEL_EVENT_SCORE:
        s_Score[0] = in.score[0];
        s_Score[1] = in.score[1];
        break;
    case Proto::DUEL_EVENT_END: {
        s_Score[0] = in.score[0];
        s_Score[1] = in.score[1];
        const bool inArena = s_Phase == Phase::Countdown || s_Phase == Phase::Fight;
        ClientTextId text = CancelText(in.time);
        DWORD color = 0xFFC8C8C8u;
        if (in.value == Proto::DUEL_END_WON) { text = ClientTextId::DuelWon; color = 0xFF80FF80u; }
        else if (in.value == Proto::DUEL_END_LOST) { text = ClientTextId::DuelLost; color = 0xFF6060FFu; }
        Chat(text);
        if (inArena) ShowBanner(Text(text), color);
        s_Phase = Phase::None;
        s_Deadline = 0;
        break;
    }
    case Proto::DUEL_EVENT_ERROR: {
        const ClientTextId text = ErrorText(in.value);
        if (text == ClientTextId::DuelErrLevel || text == ClientTextId::DuelErrTargetLevel) {
            Platform::TextFormatSecure(line, Text(text), Proto::DUEL_MIN_LEVEL);
            Chat(line);
        } else {
            Chat(text);
        }
        break;
    }
    default:
        break;
    }
}

} // namespace DuelWindow
