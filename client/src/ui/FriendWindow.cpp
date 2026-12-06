#include "stdafx.h"
#include "ui/FriendWindow.h"
#include "ui/PanelAnchor.h"
#include "ui/UIState.h"
#include "assets/data/ContentCatalog.h"
#include "assets/text/ClientText.h"
#include "render/Gfx.h"
#include "render/text/TextCore.h"
#include "net/Network.h"
#include "platform/Text.h"
#include "app/core/Font.h"
#include "app/core/Window.h"
#include "globals.h"
#include "functions.h"

#include <algorithm>
#include <cstring>
#include <string>
#include <vector>

namespace FriendWindow {
namespace {

// Tamaños del protocolo (server/Source/MuServer/Common/FriendProtocol.h).
constexpr int NameSize = 40;                 // CHARACTER_NAME_SIZE
constexpr int SubjectSize = 64;              // FRIEND_MAIL_SUBJECT_SIZE
constexpr int BodySize = 1000;               // FRIEND_MAIL_BODY_SIZE
constexpr int MailCost = 1000;               // FRIEND_MAIL_COST
constexpr BYTE ServerOffline = 0xFF;         // FRIEND_SERVER_OFFLINE

enum RequestResult : BYTE { NotFound, Added, Sent, Full, Already, Self, Pending, Rejected };
enum MailResult : BYTE { MailFailedR, MailSentR, MailNotFoundR, MailNoMoneyR, MailSelfR };

// Coordenadas lógicas (640x480) relativas a la ventana.
constexpr int Width = 260, Height = 280;
constexpr int TitleHeight = 18, CloseSize = 14;
constexpr int Margin = 8, InnerWidth = Width - 2 * Margin;
constexpr int TabsY = 24, TabHeight = 16;
constexpr int RowsY = 44, RowStep = 15, RowsPerPage = 10;
constexpr int PagerY = RowsY + RowsPerPage * RowStep + 2;
constexpr int HintY = 214, FieldY = 228, FieldHeight = 18;
constexpr int AddX = 186, AddWidth = Width - Margin - AddX;
constexpr int ButtonsY = 254, ButtonHeight = 18;
constexpr int HalfButton = (InnerWidth - 4) / 2;
constexpr int ThirdButton = (InnerWidth - 8) / 3;
// Redactar.
constexpr int ToY = 26, SubjectY = 62, BodyY = 98, BodyHeight = 148;
constexpr int LineStep = 13;
// Leer.
constexpr int ReadFromY = 26, ReadDateY = 40, ReadSubjectY = 56, ReadBodyY = 76;
constexpr int ReadBodyHeight = 172;

enum class View { Friends, Mail, Compose, Read };
enum class Field { None, Name, To, Subject, Body };

struct Friend { std::string name; BYTE server = ServerOffline; };
struct Letter {
    DWORD id = 0;
    std::string from, date, subject, body;
    BYTE state = 0;                           // 0 sin leer, 1 leída, 2 recién llegada
    bool hasBody = false;
};

bool s_Open = false, s_Placed = false, s_Moving = false;
int s_X = 0, s_Y = 0, s_MoveDX = 0, s_MoveDY = 0;
View s_View = View::Friends;
Field s_Focus = Field::None;
int s_Page = 0;
int s_Selected = -1;                          // índice en s_Friends / s_Mail
DWORD s_ReadId = 0;
std::vector<Friend> s_Friends;
std::vector<std::string> s_Requests;
std::vector<Letter> s_Mail;
std::string s_NameInput, s_To, s_Subject, s_Body;
DWORD s_Window = 0;                           // id de la carta en vuelo
bool s_Sending = false;
int s_TexTitle = -1, s_TexHFrame = -1, s_TexButton = -1;

std::string Name(const char* field, int size)
{
    return TextEngine::Sanitize(std::string_view(field, strnlen(field, (size_t)size)));
}

void Notice(ClientTextId id, const std::string& name = std::string())
{
    char text[256];
    Platform::TextFormatSecure(text, gClientText.Get(id), name.c_str());
    UIChatLogWindow_AddText("", text, 1);
}

void LoadTextures()
{
    if (s_TexTitle >= 0) return;
    s_TexTitle = gContentCatalog.LoadClientTexture("Interface/win_titlebar.jpg");
    s_TexHFrame = gContentCatalog.LoadClientTexture("Interface/nis_hframe.jpg");
    s_TexButton = gContentCatalog.LoadClientTexture("Interface/text_button.jpg");
}

void Clamp()
{
    const int left = -gWindow.GetRightShift(), right = 640 + gWindow.GetRightShift();
    s_X = (std::max)(left, (std::min)(s_X, right - Width));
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

void Rect(int x, int y, int w, int h, float r, float g, float b, float a)
{
    EnableAlphaTest(true);
    Gfx::Color4f(r, g, b, a);
    GL_DrawRect((float)x, (float)y, (float)w, (float)h);
    Gfx::Color4f(1.0f, 1.0f, 1.0f, 1.0f);
    GL_ResetState();
}

// Ancho lógico (640) de un texto con la fuente seleccionada.
int TextWidth(std::string_view text)
{
    if (text.empty()) return 0;
    SIZE size{};
    gFont.MeasureText(gFont.GetTextDC(), text.data(), (int)text.size(), &size);
    return (int)(size.cx / gWindow.GetScreenRateX());
}

// El mayor prefijo que entra en `width`, sin partir una letra.
std::string Fit(const std::string& text, int width)
{
    if (TextWidth(text) <= width) return text;
    size_t fit = 0;
    for (size_t at = 0; at < text.size();) {
        const size_t next = TextEngine::NextCluster(text, at);
        if (TextWidth(std::string_view(text.data(), next)) + 6 > width) break;
        fit = at = next;
    }
    return text.substr(0, fit) + "..";
}

// Cortes de línea por ancho; '\n' corta siempre.  Se recalcula sólo cuando
// cambia el texto (medir en cada frame mil letras sería caro).
struct WrapCache {
    std::string text;
    int width = 0;
    std::vector<std::string> lines;
};

const std::vector<std::string>& Wrap(WrapCache& cache, const std::string& text, int width)
{
    if (cache.text == text && cache.width == width && !cache.lines.empty()) return cache.lines;
    cache.text = text;
    cache.width = width;
    cache.lines.clear();
    size_t pos = 0;
    for (;;) {
        const size_t newline = text.find('\n', pos);
        std::string paragraph = text.substr(pos, newline == std::string::npos ? std::string::npos : newline - pos);
        if (paragraph.empty()) cache.lines.emplace_back();
        while (!paragraph.empty()) {
            size_t fit = 0, lastSpace = 0;
            for (size_t at = 0; at < paragraph.size();) {
                const size_t next = TextEngine::NextCluster(paragraph, at);
                if (TextWidth(std::string_view(paragraph.data(), next)) > width) break;
                at = fit = next;
                if (paragraph[next - 1] == ' ') lastSpace = next;
            }
            if (fit == 0) fit = TextEngine::NextCluster(paragraph, 0);
            else if (fit < paragraph.size() && lastSpace > 0) fit = lastSpace;
            cache.lines.push_back(paragraph.substr(0, fit));
            paragraph.erase(0, fit);
        }
        if (newline == std::string::npos) break;
        pos = newline + 1;
    }
    return cache.lines;
}

WrapCache s_ComposeWrap, s_ReadWrap;

int UnreadCount()
{
    int count = 0;
    for (const Letter& letter : s_Mail) if (letter.state != 1) ++count;
    return count;
}

Letter* FindLetter(DWORD id)
{
    for (Letter& letter : s_Mail) if (letter.id == id) return &letter;
    return nullptr;
}

int FindFriend(const std::string& name)
{
    for (size_t i = 0; i < s_Friends.size(); ++i)
        if (TextEngine::CompareIgnoreCase(s_Friends[i].name, name) == 0) return (int)i;
    return -1;
}

void RemoveRequest(const std::string& name)
{
    s_Requests.erase(std::remove_if(s_Requests.begin(), s_Requests.end(), [&](const std::string& r) {
        return TextEngine::CompareIgnoreCase(r, name) == 0;
    }), s_Requests.end());
}

// Filas de la pestaña de amigos: primero los pedidos, después los amigos.
int FriendRows() { return (int)(s_Requests.size() + s_Friends.size()); }
int MailRows() { return (int)s_Mail.size(); }
int Pages(int rows) { return (std::max)(1, (rows + RowsPerPage - 1) / RowsPerPage); }

// ── Envíos ────────────────────────────────────────────────────────────────

void CopyName(BYTE* field, const std::string& name)
{
    memset(field, 0, NameSize);
    TextEngine::CopyTruncated((char*)field, NameSize, name);
}

void SendName(BYTE opcode, const std::string& name)
{
    BYTE pkt[3 + NameSize] = { 0xC1, (BYTE)sizeof(pkt), opcode };
    CopyName(pkt + 3, name);
    gNetwork.SendC1(pkt, (int)sizeof(pkt));
}

void SendAnswer(const std::string& name, bool accept)
{
    BYTE pkt[4 + NameSize] = { 0xC1, (BYTE)sizeof(pkt), 0xC2, (BYTE)(accept ? 1 : 0) };
    CopyName(pkt + 4, name);
    gNetwork.SendC1(pkt, (int)sizeof(pkt));
}

void SendId(BYTE opcode, DWORD id)
{
    BYTE pkt[7] = { 0xC1, 7, opcode };
    memcpy(pkt + 3, &id, 4);
    gNetwork.SendC1(pkt, (int)sizeof(pkt));
}

// PMSG_FRIEND_MAIL_RECV: [C2][hi][lo][C5][window:4][name:40][subject:64][size:2][body].
// HackPacketCheck pide frame encriptado para 0xC5, así que sale como C4.
void SendMail()
{
    if (s_Sending || s_To.empty()) return;
    const std::string body = s_Body.substr(0, TextEngine::FitBytes(s_Body, BodySize));
    constexpr int head = 4 + 4 + NameSize + SubjectSize + 2;
    BYTE pkt[head + BodySize] = {};
    const int size = head + (int)body.size();
    pkt[0] = 0xC2;
    pkt[1] = (BYTE)(size >> 8);
    pkt[2] = (BYTE)size;
    pkt[3] = 0xC5;
    ++s_Window;
    memcpy(pkt + 4, &s_Window, 4);
    CopyName(pkt + 8, s_To);
    TextEngine::CopyTruncated((char*)pkt + 8 + NameSize, SubjectSize, s_Subject);
    const WORD bodySize = (WORD)body.size();
    memcpy(pkt + 8 + NameSize + SubjectSize, &bodySize, 2);
    memcpy(pkt + head, body.data(), body.size());
    gNetwork.SendFrameC4(pkt, size);
    s_Sending = true;
    PlayBuffer(25, 0, 0);
}

// ── Vistas ────────────────────────────────────────────────────────────────

void Show(View view)
{
    s_View = view;
    s_Page = 0;
    s_Selected = -1;
    s_Focus = Field::None;
}

void Compose(const std::string& to, const std::string& subject)
{
    s_To = to;
    s_Subject = subject;
    s_Body.clear();
    s_Sending = false;
    Show(View::Compose);
    s_Focus = to.empty() ? Field::To : Field::Body;
}

void OpenLetter(Letter& letter)
{
    s_ReadId = letter.id;
    if (!letter.hasBody) SendId(0xC7, letter.id);
    letter.state = 1;                         // el DataServer la marca leída al mandarla
    Show(View::Read);
}

std::string* FocusedText(int& limit)
{
    switch (s_Focus) {
    case Field::Name: limit = NameSize - 1; return &s_NameInput;
    case Field::To: limit = NameSize - 1; return &s_To;
    case Field::Subject: limit = SubjectSize - 1; return &s_Subject;
    case Field::Body: limit = BodySize; return &s_Body;
    default: return nullptr;
    }
}

void AddFriend()
{
    if (s_NameInput.empty()) return;
    SendName(0xC1, s_NameInput);
    s_NameInput.clear();
    PlayBuffer(25, 0, 0);
}

void Button(int x, int y, int w, int h, const char* text, bool enabled)
{
    Gfx::Color3f(1.0f, 1.0f, 1.0f);
    EnableAlphaTest(true);
    if (s_TexButton >= 0)
        GL_DrawTexture(s_TexButton, (float)x, (float)y, (float)w, (float)h, 0.0f, 0.0f, 0.875f, 0.75f, 1, 1);
    m_dwTextColor = !enabled ? 0xFF707070u : (Inside(x, y, w, h) ? 0xFF00FFFFu : 0xFFFFFFFFu);
    Centered(x, y + (h - 12) / 2, text, w);
}

void TextField(int x, int y, int w, const std::string& text, bool focus)
{
    Rect(x, y, w, FieldHeight, focus ? 0.8f : 0.4f, focus ? 0.7f : 0.35f, focus ? 0.3f : 0.2f, 0.9f);
    Rect(x + 1, y + 1, w - 2, FieldHeight - 2, 0.0f, 0.0f, 0.0f, 1.0f);
    std::string shown = text;
    // Lo último que entra, para ver lo que se está escribiendo.
    while (!shown.empty() && TextWidth(shown) > w - 14)
        shown.erase(0, TextEngine::NextCluster(shown, 0));
    if (focus && (GetTickCount() / 500) % 2 == 0) shown += "_";
    m_dwTextColor = 0xFFFFFFFFu;
    LeftText(x + 4, y + 3, shown.c_str());
}

void Frame(int x, int y)
{
    Rect(x, y, Width, Height, 0.0f, 0.0f, 0.0f, 0.85f);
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

void Tabs(int x, int y)
{
    const int tw = InnerWidth / 2;
    char mail[64];
    const int unread = UnreadCount();
    if (unread > 0) Platform::TextFormatSecure(mail, gClientText.Get(ClientTextId::FriendTabMailUnread), unread);
    else Platform::TextCopySecure(mail, gClientText.Get(ClientTextId::FriendTabMail));
    const char* names[2] = { gClientText.Get(ClientTextId::FriendTitle), mail };
    for (int tab = 0; tab < 2; ++tab) {
        const int tx = x + Margin + tab * tw;
        const bool active = (tab == 0) == (s_View == View::Friends);
        if (active) Rect(tx, y + TabsY, tw, TabHeight, 0.35f, 0.28f, 0.1f, 0.7f);
        m_dwTextColor = active ? 0xFF00FFFFu : (Inside(tx, y + TabsY, tw, TabHeight) ? 0xFFFFFFFFu : 0xFF909090u);
        if (tab == 1 && unread > 0 && !active) m_dwTextColor = 0xFF40C8FFu;
        Centered(tx, y + TabsY + 2, names[tab], tw);
    }
}

void Pager(int x, int y, int rows)
{
    const int pages = Pages(rows);
    if (pages <= 1) return;
    char text[32];
    Platform::TextFormatSecure(text, "%d / %d", s_Page + 1, pages);
    m_dwTextColor = s_Page > 0 ? 0xFF00FFFFu : 0xFF606060u;
    Centered(x + Margin, y + PagerY, "<", 20);
    m_dwTextColor = s_Page + 1 < pages ? 0xFF00FFFFu : 0xFF606060u;
    Centered(x + Width - Margin - 20, y + PagerY, ">", 20);
    m_dwTextColor = 0xFFFFFFFFu;
    Centered(x + Margin + 20, y + PagerY, text, InnerWidth - 40);
}

bool PagerClick(int x, int y, int rows)
{
    const int pages = Pages(rows);
    if (pages <= 1) return false;
    if (Inside(x + Margin, y + PagerY, 20, 12) && s_Page > 0) { --s_Page; return true; }
    if (Inside(x + Width - Margin - 20, y + PagerY, 20, 12) && s_Page + 1 < pages) { ++s_Page; return true; }
    return false;
}

void RenderFriends(int x, int y)
{
    const int rows = FriendRows();
    s_Page = (std::min)(s_Page, Pages(rows) - 1);
    if (rows == 0) {
        m_dwTextColor = 0xFF909090u;
        Centered(x + Margin, y + RowsY, gClientText.Get(ClientTextId::FriendEmpty), InnerWidth);
    }
    for (int i = 0; i < RowsPerPage; ++i) {
        const int at = s_Page * RowsPerPage + i;
        if (at >= rows) break;
        const int ry = y + RowsY + i * RowStep;
        const int rx = x + Margin;
        if (at < (int)s_Requests.size()) {
            Rect(rx, ry, InnerWidth, RowStep - 2, 0.3f, 0.25f, 0.05f, 0.5f);
            m_dwTextColor = 0xFFFFD040u;
            LeftText(rx + 2, ry + 1, Fit(s_Requests[at], 120).c_str());
            m_dwTextColor = Inside(rx + 126, ry, 56, RowStep - 2) ? 0xFF00FFFFu : 0xFF60FF60u;
            Centered(rx + 126, ry + 1, gClientText.Get(ClientTextId::FriendAccept), 56);
            m_dwTextColor = Inside(rx + 186, ry, 58, RowStep - 2) ? 0xFF00FFFFu : 0xFFFF6060u;
            Centered(rx + 186, ry + 1, gClientText.Get(ClientTextId::FriendReject), 58);
            continue;
        }
        const int index = at - (int)s_Requests.size();
        const Friend& f = s_Friends[index];
        if (index == s_Selected) Rect(rx, ry, InnerWidth, RowStep - 2, 0.35f, 0.28f, 0.1f, 0.7f);
        else if (Inside(rx, ry, InnerWidth, RowStep - 2)) Rect(rx, ry, InnerWidth, RowStep - 2, 0.2f, 0.2f, 0.2f, 0.5f);
        const bool online = f.server != ServerOffline;
        m_dwTextColor = online ? 0xFFFFFFFFu : 0xFF909090u;
        LeftText(rx + 2, ry + 1, Fit(f.name, 140).c_str());
        char status[48];
        if (online) Platform::TextFormatSecure(status, gClientText.Get(ClientTextId::FriendServer), (int)f.server + 1);
        else Platform::TextCopySecure(status, gClientText.Get(ClientTextId::FriendOffline));
        m_dwTextColor = online ? 0xFF60FF60u : 0xFF707070u;
        Centered(rx + 150, ry + 1, status, InnerWidth - 150);
    }
    Pager(x, y, rows);
    m_dwTextColor = 0xFFC0C0C0u;
    LeftText(x + Margin, y + HintY, gClientText.Get(ClientTextId::FriendNameHint));
    TextField(x + Margin, y + FieldY, AddX - Margin - 6, s_NameInput, s_Focus == Field::Name);
    Button(x + AddX, y + FieldY, AddWidth, FieldHeight, gClientText.Get(ClientTextId::FriendAdd), !s_NameInput.empty());
    const bool selected = s_Selected >= 0 && s_Selected < (int)s_Friends.size();
    Button(x + Margin, y + ButtonsY, HalfButton, ButtonHeight, gClientText.Get(ClientTextId::FriendDelete), selected);
    Button(x + Margin + HalfButton + 4, y + ButtonsY, HalfButton, ButtonHeight, gClientText.Get(ClientTextId::FriendWrite), true);
}

void RenderMail(int x, int y)
{
    const int rows = MailRows();
    s_Page = (std::min)(s_Page, Pages(rows) - 1);
    if (rows == 0) {
        m_dwTextColor = 0xFF909090u;
        Centered(x + Margin, y + RowsY, gClientText.Get(ClientTextId::FriendMailEmpty), InnerWidth);
    }
    for (int i = 0; i < RowsPerPage; ++i) {
        const int at = s_Page * RowsPerPage + i;
        if (at >= rows) break;
        const Letter& letter = s_Mail[at];
        const int ry = y + RowsY + i * RowStep;
        const int rx = x + Margin;
        if (at == s_Selected) Rect(rx, ry, InnerWidth, RowStep - 2, 0.35f, 0.28f, 0.1f, 0.7f);
        else if (Inside(rx, ry, InnerWidth, RowStep - 2)) Rect(rx, ry, InnerWidth, RowStep - 2, 0.2f, 0.2f, 0.2f, 0.5f);
        const bool unread = letter.state != 1;
        m_dwTextColor = unread ? 0xFF40C8FFu : 0xFFC0C0C0u;
        LeftText(rx + 2, ry + 1, Fit(letter.from, 70).c_str());
        m_dwTextColor = unread ? 0xFFFFFFFFu : 0xFFA0A0A0u;
        LeftText(rx + 76, ry + 1, Fit(letter.subject, 118).c_str());
        // "AAAA-MM-DD HH:MM": en la lista sólo el día y el mes.
        const std::string day = letter.date.size() >= 10 ? letter.date.substr(8, 2) + "/" + letter.date.substr(5, 2) : letter.date;
        m_dwTextColor = 0xFF909090u;
        Centered(rx + 198, ry + 1, day.c_str(), InnerWidth - 198);
    }
    Pager(x, y, rows);
    const bool selected = s_Selected >= 0 && s_Selected < rows;
    Button(x + Margin, y + ButtonsY, HalfButton, ButtonHeight, gClientText.Get(ClientTextId::FriendDelete), selected);
    Button(x + Margin + HalfButton + 4, y + ButtonsY, HalfButton, ButtonHeight, gClientText.Get(ClientTextId::FriendWrite), true);
}

void RenderCompose(int x, int y)
{
    m_dwTextColor = 0xFFC0C0C0u;
    LeftText(x + Margin, y + ToY, gClientText.Get(ClientTextId::FriendTo));
    TextField(x + Margin, y + ToY + 12, InnerWidth, s_To, s_Focus == Field::To);
    m_dwTextColor = 0xFFC0C0C0u;
    LeftText(x + Margin, y + SubjectY, gClientText.Get(ClientTextId::FriendSubject));
    TextField(x + Margin, y + SubjectY + 12, InnerWidth, s_Subject, s_Focus == Field::Subject);
    const bool focus = s_Focus == Field::Body;
    Rect(x + Margin, y + BodyY, InnerWidth, BodyHeight, focus ? 0.8f : 0.4f, focus ? 0.7f : 0.35f, focus ? 0.3f : 0.2f, 0.9f);
    Rect(x + Margin + 1, y + BodyY + 1, InnerWidth - 2, BodyHeight - 2, 0.0f, 0.0f, 0.0f, 1.0f);
    std::string body = s_Body;
    if (focus && (GetTickCount() / 500) % 2 == 0) body += "_";
    const std::vector<std::string>& lines = Wrap(s_ComposeWrap, body, InnerWidth - 10);
    const int visible = (BodyHeight - 6) / LineStep;
    const int first = (std::max)(0, (int)lines.size() - visible);   // se sigue el final
    m_dwTextColor = 0xFFFFFFFFu;
    for (int i = first; i < (int)lines.size(); ++i)
        LeftText(x + Margin + 4, y + BodyY + 3 + (i - first) * LineStep, lines[i].c_str());
    char count[32];
    Platform::TextFormatSecure(count, "%d / %d", (int)s_Body.size(), BodySize);
    m_dwTextColor = 0xFF707070u;
    Centered(x + Width - Margin - 80, y + BodyY + BodyHeight + 1, count, 80);
    char send[64];
    Platform::TextFormatSecure(send, gClientText.Get(ClientTextId::FriendSend), MailCost);
    Button(x + Margin, y + ButtonsY, HalfButton, ButtonHeight, send, !s_To.empty() && !s_Sending);
    Button(x + Margin + HalfButton + 4, y + ButtonsY, HalfButton, ButtonHeight, gClientText.Get(ClientTextId::FriendCancel), true);
}

void RenderRead(int x, int y)
{
    const Letter* letter = FindLetter(s_ReadId);
    if (!letter) { Show(View::Mail); return; }
    char from[128];
    Platform::TextFormatSecure(from, gClientText.Get(ClientTextId::FriendFrom), letter->from.c_str());
    m_dwTextColor = 0xFF40C8FFu;
    LeftText(x + Margin, y + ReadFromY, from);
    m_dwTextColor = 0xFF909090u;
    LeftText(x + Margin, y + ReadDateY, letter->date.c_str());
    m_dwTextColor = 0xFFFFD040u;
    LeftText(x + Margin, y + ReadSubjectY, Fit(letter->subject, InnerWidth).c_str());
    Rect(x + Margin, y + ReadSubjectY + 14, InnerWidth, 1, 0.6f, 0.5f, 0.2f, 0.7f);
    m_dwTextColor = 0xFFFFFFFFu;
    if (!letter->hasBody) {
        LeftText(x + Margin, y + ReadBodyY, "...");
    } else {
        const std::vector<std::string>& lines = Wrap(s_ReadWrap, letter->body, InnerWidth - 4);
        const int visible = ReadBodyHeight / LineStep;
        const int pages = (std::max)(1, ((int)lines.size() + visible - 1) / visible);
        s_Page = (std::min)(s_Page, pages - 1);
        for (int i = 0; i < visible; ++i) {
            const int at = s_Page * visible + i;
            if (at >= (int)lines.size()) break;
            LeftText(x + Margin + 2, y + ReadBodyY + i * LineStep, lines[at].c_str());
        }
        if (pages > 1) {
            char text[32];
            Platform::TextFormatSecure(text, "%d / %d", s_Page + 1, pages);
            m_dwTextColor = s_Page > 0 ? 0xFF00FFFFu : 0xFF606060u;
            Centered(x + Margin, y + ButtonsY - 14, "<", 20);
            m_dwTextColor = s_Page + 1 < pages ? 0xFF00FFFFu : 0xFF606060u;
            Centered(x + Width - Margin - 20, y + ButtonsY - 14, ">", 20);
            m_dwTextColor = 0xFFFFFFFFu;
            Centered(x + Margin + 20, y + ButtonsY - 14, text, InnerWidth - 40);
        }
    }
    Button(x + Margin, y + ButtonsY, ThirdButton, ButtonHeight, gClientText.Get(ClientTextId::FriendReply), true);
    Button(x + Margin + ThirdButton + 4, y + ButtonsY, ThirdButton, ButtonHeight, gClientText.Get(ClientTextId::FriendDelete), true);
    Button(x + Margin + 2 * (ThirdButton + 4), y + ButtonsY, ThirdButton, ButtonHeight, gClientText.Get(ClientTextId::FriendBack), true);
}

// ── Clicks ────────────────────────────────────────────────────────────────

void ClickFriends(int x, int y)
{
    if (PagerClick(x, y, FriendRows())) return;
    if (Inside(x + Margin, y + FieldY, AddX - Margin - 6, FieldHeight)) { s_Focus = Field::Name; return; }
    if (Inside(x + AddX, y + FieldY, AddWidth, FieldHeight)) { AddFriend(); return; }
    const bool selected = s_Selected >= 0 && s_Selected < (int)s_Friends.size();
    if (Inside(x + Margin, y + ButtonsY, HalfButton, ButtonHeight)) {
        if (selected) { SendName(0xC3, s_Friends[s_Selected].name); PlayBuffer(25, 0, 0); }
        return;
    }
    if (Inside(x + Margin + HalfButton + 4, y + ButtonsY, HalfButton, ButtonHeight)) {
        Compose(selected ? s_Friends[s_Selected].name : std::string(), std::string());
        return;
    }
    for (int i = 0; i < RowsPerPage; ++i) {
        const int at = s_Page * RowsPerPage + i;
        if (at >= FriendRows()) break;
        const int ry = y + RowsY + i * RowStep, rx = x + Margin;
        if (!Inside(rx, ry, InnerWidth, RowStep - 2)) continue;
        if (at < (int)s_Requests.size()) {
            const std::string name = s_Requests[at];
            if (Inside(rx + 126, ry, 56, RowStep - 2)) { SendAnswer(name, true); RemoveRequest(name); PlayBuffer(25, 0, 0); }
            else if (Inside(rx + 186, ry, 58, RowStep - 2)) { SendAnswer(name, false); RemoveRequest(name); PlayBuffer(25, 0, 0); }
            return;
        }
        s_Selected = at - (int)s_Requests.size();
        return;
    }
}

void ClickMail(int x, int y)
{
    if (PagerClick(x, y, MailRows())) return;
    const bool selected = s_Selected >= 0 && s_Selected < MailRows();
    if (Inside(x + Margin, y + ButtonsY, HalfButton, ButtonHeight)) {
        if (selected) { SendId(0xC8, s_Mail[s_Selected].id); PlayBuffer(25, 0, 0); }
        return;
    }
    if (Inside(x + Margin + HalfButton + 4, y + ButtonsY, HalfButton, ButtonHeight)) { Compose(std::string(), std::string()); return; }
    for (int i = 0; i < RowsPerPage; ++i) {
        const int at = s_Page * RowsPerPage + i;
        if (at >= MailRows()) break;
        if (!Inside(x + Margin, y + RowsY + i * RowStep, InnerWidth, RowStep - 2)) continue;
        // Primer click selecciona; el segundo sobre la misma la abre.
        if (s_Selected == at) OpenLetter(s_Mail[at]);
        else s_Selected = at;
        return;
    }
}

void ClickCompose(int x, int y)
{
    if (Inside(x + Margin, y + ToY + 12, InnerWidth, FieldHeight)) { s_Focus = Field::To; return; }
    if (Inside(x + Margin, y + SubjectY + 12, InnerWidth, FieldHeight)) { s_Focus = Field::Subject; return; }
    if (Inside(x + Margin, y + BodyY, InnerWidth, BodyHeight)) { s_Focus = Field::Body; return; }
    if (Inside(x + Margin, y + ButtonsY, HalfButton, ButtonHeight)) { SendMail(); return; }
    if (Inside(x + Margin + HalfButton + 4, y + ButtonsY, HalfButton, ButtonHeight)) { Show(View::Mail); return; }
    s_Focus = Field::None;
}

void ClickRead(int x, int y)
{
    const Letter* letter = FindLetter(s_ReadId);
    if (!letter) { Show(View::Mail); return; }
    if (letter->hasBody) {
        const int visible = ReadBodyHeight / LineStep;
        const int pages = (std::max)(1, ((int)s_ReadWrap.lines.size() + visible - 1) / visible);
        if (Inside(x + Margin, y + ButtonsY - 14, 20, 12) && s_Page > 0) { --s_Page; return; }
        if (Inside(x + Width - Margin - 20, y + ButtonsY - 14, 20, 12) && s_Page + 1 < pages) { ++s_Page; return; }
    }
    if (Inside(x + Margin, y + ButtonsY, ThirdButton, ButtonHeight)) {
        std::string subject = letter->subject;
        if (subject.compare(0, 4, "Re: ") != 0) subject = "Re: " + subject;
        Compose(letter->from, subject.substr(0, TextEngine::FitBytes(subject, SubjectSize - 1)));
        return;
    }
    if (Inside(x + Margin + ThirdButton + 4, y + ButtonsY, ThirdButton, ButtonHeight)) {
        SendId(0xC8, letter->id);
        PlayBuffer(25, 0, 0);
        Show(View::Mail);
        return;
    }
    if (Inside(x + Margin + 2 * (ThirdButton + 4), y + ButtonsY, ThirdButton, ButtonHeight)) Show(View::Mail);
}

}  // namespace

bool IsOpen() { return s_Open && Hero; }
bool HasTextFocus() { return IsOpen() && s_Focus != Field::None; }

bool Contains(int x, int y)
{
    if (!IsOpen()) return false;
    return s_Moving || Ui::Rect{s_X, s_Y, Width, Height}.Contains(x, y);
}

void Close()
{
    s_Open = false;
    s_Moving = false;
    s_Focus = Field::None;
}

void Toggle()
{
    if (s_Open) { Close(); PlayBuffer(25, 0, 0); return; }
    if (!Hero || !UIState::CanOpenInformationalPanel()) return;
    if (!s_Placed) {
        s_X = 640 - Width - 200;
        s_Y = 60;
        s_Placed = true;
    }
    s_Open = true;
    if (s_View == View::Read || s_View == View::Compose) s_Focus = Field::None;
    PlayBuffer(25, 0, 0);
}

void RequestList()
{
    BYTE pkt[3] = { 0xC1, 3, 0xC0 };
    gNetwork.SendC1(pkt, (int)sizeof(pkt));
}

void Reset()
{
    Close();
    s_View = View::Friends;
    s_Page = 0;
    s_Selected = -1;
    s_Friends.clear();
    s_Requests.clear();
    s_Mail.clear();
    s_NameInput.clear();
    s_To.clear();
    s_Subject.clear();
    s_Body.clear();
    s_Sending = false;
}

bool OnChar(int character)
{
    if (!HasTextFocus()) return false;
    int limit = 0;
    std::string* text = FocusedText(limit);
    if (!text) return false;
    if (character == 8) {                                   // Backspace
        if (!text->empty()) text->erase(TextEngine::PreviousCluster(*text, text->size()));
    } else if (character == 27) {                           // Esc
        s_Focus = Field::None;
    } else if (character == 9) {                            // Tab: siguiente campo
        if (s_Focus == Field::To) s_Focus = Field::Subject;
        else if (s_Focus == Field::Subject) s_Focus = Field::Body;
        else if (s_Focus == Field::Body) s_Focus = Field::To;
    } else if (character == 13) {                           // Enter
        if (s_Focus == Field::Name) AddFriend();
        else if (s_Focus == Field::To) s_Focus = Field::Subject;
        else if (s_Focus == Field::Subject) s_Focus = Field::Body;
        else if ((int)text->size() < limit) text->push_back('\n');
    } else if (character >= 32 && character != 127) {
        std::string add;
        TextEngine::Append(add, (char32_t)character);
        if ((int)(text->size() + add.size()) <= limit) *text += add;
    }
    return true;
}

void UpdateMouse()
{
    const bool push = MouseLButtonPush != 0;
    if (!IsOpen()) { s_Moving = false; return; }
    if (s_Moving) {
        if (!MouseLButton) s_Moving = false;
        else { s_X = (int)MouseX - s_MoveDX; s_Y = (int)MouseY - s_MoveDY; Clamp(); }
    }
    const int x = s_X, y = s_Y;
    if (!Inside(x, y, Width, Height) && !s_Moving) {
        if (push) s_Focus = Field::None;                    // un click afuera suelta el campo
        return;
    }
    UIState::CaptureMouseForUI();
    MouseLButtonPush = 0;
    MouseLButtonPop = 0;
    if (!push) return;

    if (Inside(x + Width - CloseSize - 4, y + 2, CloseSize, CloseSize)) { Close(); PlayBuffer(25, 0, 0); return; }
    if (Inside(x, y, Width, TitleHeight)) {
        s_Moving = true;
        s_MoveDX = (int)MouseX - x;
        s_MoveDY = (int)MouseY - y;
        return;
    }
    if (s_View == View::Friends || s_View == View::Mail) {
        const int tw = InnerWidth / 2;
        for (int tab = 0; tab < 2; ++tab) {
            if (!Inside(x + Margin + tab * tw, y + TabsY, tw, TabHeight)) continue;
            const View view = tab == 0 ? View::Friends : View::Mail;
            if (view != s_View) { Show(view); PlayBuffer(25, 0, 0); }
            return;
        }
        if (s_View == View::Friends) { s_Focus = Field::None; ClickFriends(x, y); }
        else { s_Focus = Field::None; ClickMail(x, y); }
        return;
    }
    if (s_View == View::Compose) ClickCompose(x, y);
    else ClickRead(x, y);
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
    LeftText(x + 8, y + 3, gClientText.Get(s_View == View::Friends ? ClientTextId::FriendTitle : ClientTextId::FriendTabMail));
    m_dwTextColor = Inside(x + Width - CloseSize - 4, y + 2, CloseSize, CloseSize) ? 0xFF00FFFFu : 0xFFC0C0C0u;
    Centered(x + Width - CloseSize - 4, y + 3, "X", CloseSize);
    gFont.SelectFont(gFont.GetTextDC(), gFont.GetFont(FONT_NORMAL));
    switch (s_View) {
    case View::Friends: Tabs(x, y); RenderFriends(x, y); break;
    case View::Mail: Tabs(x, y); RenderMail(x, y); break;
    case View::Compose: RenderCompose(x, y); break;
    case View::Read: RenderRead(x, y); break;
    }
    gFont.SelectFont(gFont.GetTextDC(), font);
    m_dwTextColor = color;
    m_dwBackColor = back;
    Gfx::Color4f(1.0f, 1.0f, 1.0f, 1.0f);
}

// ── Paquetes ──────────────────────────────────────────────────────────────

void OnListBegin()
{
    // Después del C0 el DataServer reenvía los pedidos (C2) y las cartas (C6).
    s_Friends.clear();
    s_Requests.clear();
    s_Mail.clear();
    s_Selected = -1;
    if (s_View == View::Read) Show(View::Mail);
}

void OnListEntry(const char* name, BYTE server)
{
    Friend f;
    f.name = Name(name, NameSize);
    f.server = server;
    if (!f.name.empty() && FindFriend(f.name) < 0) s_Friends.push_back(f);
}

void OnResult(BYTE result, const char* name, BYTE server)
{
    const std::string who = Name(name, NameSize);
    switch (result) {
    case Added:
        RemoveRequest(who);
        if (FindFriend(who) < 0) s_Friends.push_back(Friend{ who, server });
        Notice(ClientTextId::FriendResultAdded, who);
        break;
    case Sent: Notice(ClientTextId::FriendResultSent, who); break;
    case Full: Notice(ClientTextId::FriendResultFull); break;
    case Already: Notice(ClientTextId::FriendResultAlready, who); break;
    case Self: Notice(ClientTextId::FriendResultSelf); break;
    case Pending: Notice(ClientTextId::FriendResultPending, who); break;
    case Rejected: Notice(ClientTextId::FriendResultRejected, who); break;
    default: Notice(ClientTextId::FriendResultNotFound); break;
    }
}

void OnIncoming(const char* name)
{
    const std::string who = Name(name, NameSize);
    if (who.empty()) return;
    RemoveRequest(who);
    s_Requests.push_back(who);
    Notice(ClientTextId::FriendIncoming, who);
}

void OnDelete(BYTE result, const char* name)
{
    if (result == 0) return;
    const std::string who = Name(name, NameSize);
    const int index = FindFriend(who);
    if (index < 0) return;
    s_Friends.erase(s_Friends.begin() + index);
    s_Selected = -1;
    Notice(ClientTextId::FriendRemoved, who);
}

void OnState(const char* name, BYTE server)
{
    const std::string who = Name(name, NameSize);
    const int index = FindFriend(who);
    if (index < 0) return;
    const bool was = s_Friends[index].server != ServerOffline, now = server != ServerOffline;
    s_Friends[index].server = server;
    if (was != now) Notice(now ? ClientTextId::FriendOnline : ClientTextId::FriendWentOffline, who);
}

void OnMailResult(BYTE result, DWORD window)
{
    if (window != s_Window) return;
    s_Sending = false;
    switch (result) {
    case MailSentR:
        Notice(ClientTextId::MailSent);
        if (s_View == View::Compose) Show(View::Mail);
        s_Body.clear();
        break;
    case MailNotFoundR: Notice(ClientTextId::MailNotFound); break;
    case MailNoMoneyR: Notice(ClientTextId::MailNoMoney); break;
    case MailSelfR: Notice(ClientTextId::MailSelf); break;
    default: Notice(ClientTextId::MailFailed); break;
    }
}

void OnMailEntry(DWORD id, const char* name, const char* date, const char* subject, BYTE state)
{
    Letter* letter = FindLetter(id);
    if (!letter) {
        Letter added;
        added.id = id;
        // Lo más nuevo arriba: los ids crecen con cada carta.
        auto at = std::find_if(s_Mail.begin(), s_Mail.end(), [&](const Letter& l) { return l.id < id; });
        letter = &*s_Mail.insert(at, added);
    }
    letter->from = Name(name, NameSize);
    letter->date = Name(date, 20);
    letter->subject = Name(subject, SubjectSize);
    letter->state = state;
    if (state == 2) {
        Notice(ClientTextId::MailNew, letter->from);
        PlayBuffer(25, 0, 0);
    }
}

void OnMailText(DWORD id, const char* body, int size)
{
    Letter* letter = FindLetter(id);
    if (!letter) return;
    letter->body = TextEngine::Sanitize(std::string_view(body, (size_t)size));
    letter->hasBody = true;
    letter->state = 1;
}

void OnMailDelete(BYTE result, DWORD id)
{
    if (result == 0) return;
    const auto it = std::find_if(s_Mail.begin(), s_Mail.end(), [&](const Letter& l) { return l.id == id; });
    if (it == s_Mail.end()) return;
    s_Mail.erase(it);
    s_Selected = -1;
    if (s_View == View::Read && s_ReadId == id) Show(View::Mail);
    Notice(ClientTextId::MailDeleted);
}

} // namespace FriendWindow
