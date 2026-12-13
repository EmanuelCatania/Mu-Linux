#include "stdafx.h"
#include "ui/FriendWindow.h"
#include "ui/SkinWindow.h"
#include "ui/UIState.h"
#include "ui/ChatHistory.h"
#include "game/item/Skins.h"
#include "game/item/ItemDefines.h"
#include "assets/model/ModelTypes.h"
#include "assets/data/ContentCatalog.h"
#include "assets/text/ClientText.h"
#include "render/Gfx.h"
#include "render/text/TextCore.h"
#include "net/Network.h"
#include "net/NetText.h"
#include "platform/Text.h"
#include "app/core/Font.h"
#include "app/core/Window.h"
#include "app/config/UserSettings.h"
#include "globals.h"
#include "functions.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <deque>
#include <string>
#include <vector>

int __cdecl LevelConvert(BYTE Level);

namespace FriendWindow {
namespace {

// Tamaños del protocolo (server/Source/MuServer/Common/FriendProtocol.h).
constexpr int NameSize = 40;                 // CHARACTER_NAME_SIZE
constexpr int SubjectSize = 64;              // FRIEND_MAIL_SUBJECT_SIZE
constexpr int BodySize = 1000;               // FRIEND_MAIL_BODY_SIZE
constexpr int MailCost = 1000;               // FRIEND_MAIL_COST
constexpr int PhotoSize = 13;                // FRIEND_MAIL_PHOTO: CharSet[11] + dir + action
constexpr BYTE ServerOffline = 0xFF;         // FRIEND_SERVER_OFFLINE

enum RequestResult : BYTE { NotFound, Added, Sent, Full, Already, Self, Pending, Rejected };
enum MailResult : BYTE { MailFailedR, MailSentR, MailNotFoundR, MailNoMoneyR, MailSelfR };

// Sonidos de la 0.98 (Content/audio/sound/sounds.toml).
constexpr int SoundFriendOnline = 39;        // iFLogInAlert.wav
constexpr int SoundNewMail = 43;             // iFMailAlert.wav
constexpr int SoundRequest = 45;             // iFMSGAlert.wav

// ── Dibujo: la ventana base de la 5.2 (CUIBaseWindow / UIControls.cpp) ─────

// SetLineColor de UIControls.cpp.
struct Color { BYTE r, g, b, a; };
constexpr Color kLine[] = {
    {146, 134, 121, 255}, {37, 37, 37, 255}, {106, 97, 88, 255}, {0, 0, 0, 179},
    {173, 167, 150, 255}, {53, 49, 48, 255}, {26, 22, 21, 255}, {0, 0, 0, 255},
};

constexpr int Frame = 5, TitleBar = 21;      // borde y alto de la barra de título
constexpr int RowHeight = 13, HeaderHeight = 16, ScrollWidth = 13;
constexpr int ButtonHeight = 14;

enum Tex { TexTitle, TexButton, TexCheck, TexLetter, TexMail, TexPush, TexQuestion, TexResize, TexScroll, TexSize, TexBar, TexCount };
int s_Tex[TexCount];
bool s_TexLoaded = false;

void LoadTextures()
{
    if (s_TexLoaded) return;
    s_TexLoaded = true;
    s_Tex[TexTitle] = gContentCatalog.LoadClientTexture("Interface/win_titlebar.jpg");
    s_Tex[TexButton] = gContentCatalog.LoadClientTexture("Interface/win_button.tga");
    s_Tex[TexCheck] = gContentCatalog.LoadClientTexture("Interface/win_check.tga");
    s_Tex[TexLetter] = gContentCatalog.LoadClientTexture("Interface/win_letter.jpg");
    s_Tex[TexMail] = gContentCatalog.LoadClientTexture("Interface/win_mail.tga");
    s_Tex[TexPush] = gContentCatalog.LoadClientTexture("Interface/win_push.jpg");
    s_Tex[TexQuestion] = gContentCatalog.LoadClientTexture("Interface/win_question.tga");
    s_Tex[TexResize] = gContentCatalog.LoadClientTexture("Interface/win_resize.tga");
    s_Tex[TexScroll] = gContentCatalog.LoadClientTexture("Interface/win_scrollbar.jpg");
    s_Tex[TexSize] = gContentCatalog.LoadClientTexture("Interface/win_size.jpg");
    s_Tex[TexBar] = gContentCatalog.LoadClientTexture("Interface/Menu03_new_friend.jpg");
}

DWORD Rgb(int r, int g, int b) { return 0xFF000000u | (DWORD)r | ((DWORD)g << 8) | ((DWORD)b << 16); }
const DWORD kCaption = Rgb(230, 220, 200), kCaptionOff = Rgb(115, 110, 100);
const DWORD kGift = Rgb(255, 204, 25);       // el dorado del zen y las joyas
const DWORD kText = Rgb(230, 230, 230), kTextDim = Rgb(150, 150, 150), kDisabled = Rgb(100, 100, 100);

bool Inside(int x, int y, int w, int h)
{
    return Ui::Rect{x, y, w, h}.Contains((int)MouseX, (int)MouseY);
}

void Fill(int x, int y, int w, int h, const Color& c, float alpha = -1.0f)
{
    if (w <= 0 || h <= 0) return;
    EnableAlphaTest(true);
    Gfx::Color4f(c.r / 255.0f, c.g / 255.0f, c.b / 255.0f, alpha >= 0.0f ? alpha : c.a / 255.0f);
    GL_DrawRect((float)x, (float)y, (float)w, (float)h);
    Gfx::Color4f(1.0f, 1.0f, 1.0f, 1.0f);
    GL_ResetState();
}

void Line(int index, int x, int y, int w, int h) { Fill(x, y, w, h, kLine[index]); }

void Box(int index, int x, int y, int w, int h)
{
    Line(index, x, y, w, 1);
    Line(index, x, y + h - 1, w, 1);
    Line(index, x, y, 1, h);
    Line(index, x + w - 1, y, 1, h);
}

void Bitmap(int tex, float x, float y, float w, float h, float u, float v, float uw, float vh, float tint = 1.0f)
{
    if (tex < 0) return;
    EnableAlphaTest(true);
    Gfx::Color4f(tint, tint, tint, 1.0f);
    GL_DrawTexture(tex, x, y, w, h, u, v, uw, vh, 1, 1);
    Gfx::Color4f(1.0f, 1.0f, 1.0f, 1.0f);
}

void DrawLabel(int x, int y, const char* text, DWORD color)
{
    m_dwTextColor = color;
    RenderText(x, y, const_cast<char*>(text), 0, 0, nullptr);
}

void TextCentered(int x, int y, int width, const char* text, DWORD color)
{
    m_dwTextColor = color;
    RenderText(x, y, const_cast<char*>(text), (int)(width * gWindow.GetWidth() / 640), 1, nullptr);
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

// CUIButton: win_button, más claro con el mouse encima y corrido un pixel
// mientras se aprieta.  Devuelve true con el click.
bool Button(int x, int y, int w, int h, const char* text, bool enabled = true)
{
    const bool hover = enabled && Inside(x, y, w, h);
    const bool pressed = hover && MouseLButton;
    if (pressed) Bitmap(s_Tex[TexButton], (float)(x + 1), (float)(y + 1), (float)(w - 1), (float)(h - 1),
                        0.0f, 0.0f, 48.0f / 64.0f, 15.0f / 16.0f, 0.6f);
    else Bitmap(s_Tex[TexButton], (float)x, (float)y, (float)w, (float)h, 0.0f, 0.0f, 49.0f / 64.0f, 1.0f,
                hover ? 1.0f : 0.8f);
    TextCentered(x + (pressed ? 1 : 0), y + (h - 12) / 2 + 1 + (pressed ? 1 : 0), w, text, enabled ? kCaption : kDisabled);
    return hover && MouseLButtonPush;
}

void CheckBox(int x, int y, bool checked)
{
    Box(0, x, y, 9, 9);
    if (checked) Bitmap(s_Tex[TexCheck], (float)(x + 2), (float)(y + 2), 5.0f, 5.0f, 0.0f, 0.0f, 5.0f / 8.0f, 5.0f / 8.0f);
}

// ── Ventanas ────────────────────────────────────────────────────────────────

enum WindowId { WinMain, WinWrite, WinRead, WinCount };
struct Window {
    bool open = false, placed = false;
    int x = 0, y = 0, w = 0, h = 0;
    int minW = 0, minH = 0;                   // 0 = no se redimensiona
};
Window s_Win[WinCount];
int s_Order[WinCount] = { WinMain, WinWrite, WinRead };   // de atrás para adelante
int s_Drag = -1;                              // ventana que se mueve o redimensiona
bool s_Resizing = false;
int s_DragDX = 0, s_DragDY = 0;

void Clamp(Window& win)
{
    const int left = -gWindow.GetRightShift(), right = 640 + gWindow.GetRightShift();
    win.x = (std::max)(left, (std::min)(win.x, right - win.w));
    win.y = (std::max)(0, (std::min)(win.y, 480 - 48 - win.h));
}

// ── Superposición ───────────────────────────────────────────────────────────
// El fondo de las ventanas es translúcido y las fotos se dibujan en otro pase
// (3D), así que lo de atrás no queda tapado solo: cada ventana se dibuja
// recortada a lo que las de adelante dejan ver.
struct Rect { int x, y, w, h; };

// `from` menos `cut`: hasta cuatro franjas.
void Subtract(std::vector<Rect>& out, const Rect& from, const Rect& cut)
{
    const int x0 = (std::max)(from.x, cut.x), y0 = (std::max)(from.y, cut.y);
    const int x1 = (std::min)(from.x + from.w, cut.x + cut.w), y1 = (std::min)(from.y + from.h, cut.y + cut.h);
    if (x0 >= x1 || y0 >= y1) { out.push_back(from); return; }
    if (y0 > from.y) out.push_back({ from.x, from.y, from.w, y0 - from.y });
    if (y1 < from.y + from.h) out.push_back({ from.x, y1, from.w, from.y + from.h - y1 });
    if (x0 > from.x) out.push_back({ from.x, y0, x0 - from.x, y1 - y0 });
    if (x1 < from.x + from.w) out.push_back({ x1, y0, from.x + from.w - x1, y1 - y0 });
}

std::vector<Rect> Visible(const Rect& rect, const std::vector<Rect>& covers)
{
    std::vector<Rect> pieces{ rect }, next;
    for (const Rect& cover : covers) {
        next.clear();
        for (const Rect& piece : pieces) Subtract(next, piece, cover);
        pieces.swap(next);
    }
    return pieces;
}

void ClipUi(const Rect& r)
{
    const int screenH = (int)gWindow.GetHeight();
    const int left = gWindow.PixelFromUiX(r.x), right = gWindow.PixelFromUiX(r.x + r.w);
    const int top = screenH * r.y / 480, bottom = screenH * (r.y + r.h) / 480;
    Gfx::Clip(left, screenH - bottom, right - left, bottom - top);
}

bool WindowContains(const Window& win) { return win.open && Inside(win.x, win.y, win.w, win.h); }

void Raise(int id)
{
    int at = 0;
    for (int i = 0; i < WinCount; ++i) if (s_Order[i] != id) s_Order[at++] = s_Order[i];
    s_Order[WinCount - 1] = id;
}

int TopWindow()
{
    for (int i = WinCount - 1; i >= 0; --i) if (s_Win[s_Order[i]].open) return s_Order[i];
    return -1;
}

void OpenWindow(int id, int w, int h, int x, int y)
{
    Window& win = s_Win[id];
    win.w = w;
    win.h = h;
    if (!win.placed) { win.x = x; win.y = y; win.placed = true; }
    win.open = true;
    Clamp(win);
    Raise(id);
}

// El marco de la 5.2: fondo, barra de título, bordes 1+3+1 y el botón de cerrar.
void DrawWindow(const Window& win, const char* title, bool top)
{
    const int x = win.x, y = win.y, w = win.w, h = win.h;
    Line(3, x, y + Frame, w, h - 2 * Frame);
    Bitmap(s_Tex[TexTitle], (float)(x + 6), (float)(y + Frame), (float)(w - 12), 15.0f, 0.0f, 0.0f, 1.0f, 15.0f / 16.0f);
    Box(0, x, y, w, h);
    for (int i = 1; i <= 3; ++i) Box(1, x + i, y + i, w - 2 * i, h - 2 * i);
    Box(2, x + 4, y + 4, w - 8, h - 8);
    Line(2, x + 4, y + TitleBar - 1, w - 8, 1);
    Line(4, x, y, 2, 2);
    Line(4, x + w - 2, y, 2, 2);
    Line(4, x, y + h - 2, 2, 2);
    Line(4, x + w - 2, y + h - 2, 2, 2);
    HGDIOBJ font = gFont.SelectFont(gFont.GetTextDC(), gFont.GetFont(FONT_BOLD));
    DrawLabel(x + 9, y + 7, Fit(title, w - 40).c_str(), top ? kCaption : kCaptionOff);
    gFont.SelectFont(gFont.GetTextDC(), font);
    const bool hover = Inside(x + w - 16, y + 8, 9, 9);
    Bitmap(s_Tex[TexSize], (float)(x + w - 16), (float)(y + 8), 9.0f, 9.0f, 0.0f, 9.0f / 32.0f, 9.0f / 32.0f, 9.0f / 32.0f,
           hover ? (MouseLButton ? 0.6f : 1.0f) : 0.8f);
    if (win.minW > 0)   // el tirador para cambiar el tamaño
        Bitmap(s_Tex[TexResize], (float)(x + w - 10), (float)(y + h - 10), 9.0f, 9.0f, 0.0f, 0.0f, 9.0f / 16.0f, 9.0f / 16.0f);
}

bool CloseClicked(const Window& win) { return Inside(win.x + win.w - 16, win.y + 8, 9, 9); }

// ── Lista con barra de desplazamiento (CUIBaseListBox) ─────────────────────

struct ListState {
    int first = 0;                            // primera fila visible
    bool dragging = false;
};

void Scrollbar(ListState& list, int x, int top, int bottom, int rows, int visible)
{
    Line(2, x, top, 1, bottom - top);
    Line(2, x + ScrollWidth - 1, top, 1, bottom - top);
    const bool upHover = Inside(x, top, ScrollWidth, ScrollWidth);
    const bool downHover = Inside(x, bottom - ScrollWidth, ScrollWidth, ScrollWidth);
    Bitmap(s_Tex[TexScroll], (float)x, (float)top, 13.0f, 13.0f, 0.0f, 3.0f / 32.0f, 13.0f / 16.0f, 13.0f / 32.0f,
           upHover && MouseLButton ? 0.6f : 1.0f);
    Bitmap(s_Tex[TexScroll], (float)x, (float)(bottom - ScrollWidth), 13.0f, 13.0f, 0.0f, 16.0f / 32.0f, 13.0f / 16.0f,
           13.0f / 32.0f, downHover && MouseLButton ? 0.6f : 1.0f);
    const int track = bottom - top - 2 * ScrollWidth;
    if (rows <= visible || track <= 4) return;
    const int thumb = (std::max)(8, track * visible / rows);
    const int maxFirst = rows - visible;
    const int ty = top + ScrollWidth + (track - thumb) * list.first / maxFirst;
    Bitmap(s_Tex[TexScroll], (float)(x + 1), (float)ty, 11.0f, 1.0f, 0.0f, 0.0f, 11.0f / 16.0f, 1.0f / 32.0f);
    Bitmap(s_Tex[TexScroll], (float)(x + 1), (float)(ty + 1), 11.0f, (float)(thumb - 2), 0.0f, 1.0f / 32.0f,
           11.0f / 16.0f, 1.0f / 32.0f);
    Bitmap(s_Tex[TexScroll], (float)(x + 1), (float)(ty + thumb - 1), 11.0f, 1.0f, 0.0f, 2.0f / 32.0f, 11.0f / 16.0f,
           1.0f / 32.0f);
}

void ClampList(ListState& list, int rows, int visible)
{
    list.first = (std::max)(0, (std::min)(list.first, rows - visible));
}

// El click en la barra.  true si era suyo.
bool ScrollbarClick(ListState& list, int x, int top, int bottom, int rows, int visible)
{
    if (!Inside(x, top, ScrollWidth, bottom - top)) return false;
    if (Inside(x, top, ScrollWidth, ScrollWidth)) --list.first;
    else if (Inside(x, bottom - ScrollWidth, ScrollWidth, ScrollWidth)) ++list.first;
    else list.dragging = true;
    ClampList(list, rows, visible);
    return true;
}

void ScrollbarDrag(ListState& list, int top, int bottom, int rows, int visible)
{
    if (!list.dragging) return;
    if (!MouseLButton) { list.dragging = false; return; }
    const int track = bottom - top - 2 * ScrollWidth;
    if (track <= 0 || rows <= visible) return;
    list.first = ((int)MouseY - top - ScrollWidth) * (rows - visible + 1) / track;
    ClampList(list, rows, visible);
}

// ── Datos ───────────────────────────────────────────────────────────────────

struct Friend { std::string name; BYTE server = ServerOffline; };
struct Letter {
    DWORD id = 0;
    std::string from, date, subject, body;
    BYTE state = 0;                           // 0 sin leer, 1 leída, 2 recién llegada
    bool hasBody = false, checked = false;
    BYTE photo[PhotoSize] = {};
    bool giftPending = false;                 // de la lista, antes de leerla
    Gift gift;                                // del texto (hasBody)
};

bool HasGift(const Gift& gift) { return gift.money != 0 || gift.section != 0xFF; }
bool GiftPending(const Letter& letter)
{
    return letter.hasBody ? (HasGift(letter.gift) && !letter.gift.claimed) : letter.giftPending;
}

std::vector<Friend> s_Friends;
std::vector<Letter> s_Mail;
int s_Tab = 0;                                // 0 amigos, 1 cartas
int s_FriendSel = -1, s_MailSel = -1;
ListState s_FriendList, s_MailList, s_ReadBody;
DWORD s_ReadId = 0;
DWORD s_Window = 0;                           // id de la carta en vuelo
bool s_Sending = false;
DWORD s_BlinkStart = 0;                       // aviso de carta nueva en la barra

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

int LetterIndex(DWORD id)
{
    for (size_t i = 0; i < s_Mail.size(); ++i) if (s_Mail[i].id == id) return (int)i;
    return -1;
}

int FindFriend(const std::string& name)
{
    for (size_t i = 0; i < s_Friends.size(); ++i)
        if (TextEngine::CompareIgnoreCase(s_Friends[i].name, name) == 0) return (int)i;
    return -1;
}

// ── Envíos ──────────────────────────────────────────────────────────────────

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

// ── La foto (CUIPhotoViewer) ────────────────────────────────────────────────

// Las 24 poses de SetPhotoPose, en ese orden: lo que viaja en la carta es el
// índice.  Acción del jugador para hombre y para la elfa (0.97: Chat_Gestures).
struct Pose { BYTE male, female; bool loop; };
constexpr Pose kPoses[] = {
    {1, 2, true},        // STAND
    {93, 94, false},     // GREETING
    {97, 98, false},     // CLAP
    {103, 104, false},   // GESTURE
    {101, 102, false},   // DIRECTION
    {109, 110, false},   // AWKWARD
    {107, 108, false},   // CRY
    {111, 112, false},   // SEE
    {99, 100, false},    // CHEER
    {105, 106, false},   // UNKNOWN
    {113, 114, false},   // WIN
    {115, 116, false},   // SMILE
    {117, 118, false},   // SLEEP
    {119, 120, false},   // COLD
    {121, 122, false},   // AGAIN
    {123, 123, false},   // RESPECT
    {124, 124, false},   // SALUTE
    {95, 96, false},     // GOODBYE
    {13, 14, true},      // MOVE
    {128, 128, false},   // RUSH
    {133, 135, true},    // SIT
    {139, 140, true},    // POSE
    {137, 138, true},    // HEALING
    {34, 34, true},      // ATTACK
};
constexpr int PoseCount = (int)(sizeof(kPoses) / sizeof(kPoses[0]));

constexpr int PhotoWidth = 119, PhotoHeight = 141;
// Tamaño y altura de los pies: el cuerpo entero con las alas, como la foto de la 5.2.
constexpr float PhotoScale = 0.0040f, PhotoFeet = 0.88f;

struct Photo {
    Skins::PreviewPiece pieces[Skins::kPreviewPieces];
    BYTE cls = 0;
    bool valid = false;
    float angle = 0.0f, zoom = 1.0f;          // las de ahora
    float setAngle = 0.0f, setZoom = 1.0f;    // las elegidas (el click derecho vuelve)
    int setPose = 0, pose = 0;
    float frame = 0.0f;
    DWORD last = 0;
    bool repeat = false;
    bool dragging = false, help = false;
    int dragX = 0;
    int x = 0, y = 0;                         // dónde se dibujó (para Render3D)
    bool shown = false;
};
Photo s_WritePhoto, s_ReadPhoto;

BYTE PoseAction(const Photo& photo, int pose)
{
    const Pose& p = kPoses[(pose % PoseCount + PoseCount) % PoseCount];
    return (photo.cls & 7) == 2 ? p.female : p.male;
}

void SetPose(Photo& photo, int pose)
{
    photo.pose = (pose % PoseCount + PoseCount) % PoseCount;
    photo.frame = 0.0f;
}

void ChangeAnimation(Photo& photo, int direction)
{
    photo.setPose = (photo.setPose + direction + PoseCount * 100) % PoseCount;
    SetPose(photo, photo.setPose);
    photo.repeat = true;
}

// Data1 de la 5.2: zoom (0.8..1.1 en pasos de 0.1) en los bits 6-7 y el ángulo
// / 6 en los bits 0-5.
BYTE EncodeDir(const Photo& photo)
{
    float angle = std::fmod(photo.angle, 360.0f);
    if (angle < 0.0f) angle += 360.0f;
    const int zoom = (std::max)(0, (std::min)(3, ((int)(photo.zoom * 100.0f) - 80 + 5) / 10));
    return (BYTE)((zoom << 6) | (((int)angle / 6) & 0x3F));
}

// El CharSet de la carta a las piezas, como ChangeCharacterExt (0x45C8C0) pero
// sin entidad: el casco .. las botas, las alas y las dos armas.
void DecodeCharSet(Photo& photo, const BYTE* cs)
{
    for (Skins::PreviewPiece& piece : photo.pieces) piece = Skins::PreviewPiece();
    const BYTE cls = (BYTE)(((cs[0] >> 4) | (cs[0] & 0x10)) >> 1);
    photo.cls = cls;
    const BYTE* e = cs + 1;                   // Equipment[] de ChangeCharacterExt
    const int level = e[7] + ((e[6] + (e[5] << 8)) << 8);
    const int defaults[5] = { 912, 919, 926, 933, 940 };
    const int bases[5] = { 624, 656, 688, 720, 752 };
    const int types[5] = { e[2] >> 4, e[2] & 0xF, e[3] >> 4, e[3] & 0xF, e[4] >> 4 };
    const int high[5] = { e[8] >> 7, (e[8] & 0x40) != 0, (e[8] & 0x20) != 0, (e[8] & 0x10) != 0, (e[8] & 8) != 0 };
    const int excellent[5] = { e[9] >> 7, (e[9] & 0x40) != 0, (e[9] & 0x20) != 0, (e[9] & 0x10) != 0, (e[9] & 8) != 0 };
    for (int n = 0; n < 5; ++n) {
        const int type = types[n] + 16 * high[n];
        photo.pieces[n].model = type == 31 ? (cls & 7) + 4 * (cls >> 3) + defaults[n] : type + bases[n];
        photo.pieces[n].level = LevelConvert((BYTE)((level >> (6 + 3 * n)) & 7));
        photo.pieces[n].option = excellent[n];
    }
    // La cabeza: sólo con los cascos que la dejan ver (Skins::HeadForHelm).
    const int helm = photo.pieces[0].model;
    if (helm == 0x270 || helm == 0x272 || (helm > 0x279 && helm < 0x27e))
        photo.pieces[Skins::kPreviewHead].model = (cls & 7) + 0x390 + (cls >> 3) * 4;
    // Las alas.
    int wing = -1;
    if (((e[4] >> 2) & 3) == 3) {
        if ((e[8] & 7) != 0) wing = (e[8] & 7) + 786;
    } else if ((e[8] & 7) != 0) {
        const int item = gContentCatalog.GetWingItem((e[8] & 7) - 1);
        if (item >= 0) wing = ItemEntityModel(item);
    } else {
        wing = ((e[4] >> 2) & 3) + 784;
    }
    photo.pieces[Skins::kPreviewWing].model = wing;
    // Las armas (sin flechas ni saetas, como la ventana de skins).
    const int weaponLevel[2] = { LevelConvert((BYTE)(e[7] & 7)), LevelConvert((BYTE)((level >> 3) & 7)) };
    const int weaponOption[2] = { (e[9] & 4) != 0, (e[9] & 2) != 0 };
    for (int hand = 0; hand < 2; ++hand) {
        if (e[hand] == 0xFF) continue;
        const int model = e[hand] + 400;
        if (model == MODEL_BOW + 7 || model == MODEL_BOW + 15) continue;
        Skins::PreviewPiece& piece = photo.pieces[Skins::kPreviewWeapon + hand];
        piece.model = model;
        piece.logic = model;
        piece.level = weaponLevel[hand];
        piece.option = weaponOption[hand];
    }
    photo.valid = true;
}

void ResetPhoto(Photo& photo, float angle, float zoom, int pose)
{
    photo.setAngle = photo.angle = angle;
    photo.setZoom = photo.zoom = zoom;
    photo.setPose = (pose % PoseCount + PoseCount) % PoseCount;
    SetPose(photo, photo.setPose);
    photo.repeat = false;
    photo.dragging = photo.help = false;
    photo.last = 0;
}

// El avance de la animación y el cambio de pose al terminar (CUIPhotoViewer::Render).
void TickPhoto(Photo& photo)
{
    const DWORD now = GetTickCount();
    const DWORD elapsed = photo.last ? (std::min<DWORD>)(now - photo.last, 200) : 0;
    photo.last = now;
    BMD* player = (BMD*)(Models + 390 * BMD_STRIDE);
    const BYTE action = PoseAction(photo, photo.pose);
    if (!player->Actions || action >= player->NumActions) return;
    const int frames = reinterpret_cast<const ModelAnimationAction*>(player->Actions)[action].FrameCount;
    const float speed = ModelActionSpeed(player->Actions, action);
    if (frames <= 1) { photo.frame = 0.0f; return; }
    photo.frame += speed * (float)elapsed / 40.0f;
    if (photo.frame < (float)frames) return;
    photo.frame = std::fmod(photo.frame, (float)frames);
    if (!photo.repeat && rand() % 4 == 0) {
        photo.repeat = true;
        SetPose(photo, photo.setPose);
    } else if (!kPoses[photo.setPose].loop) {
        photo.repeat = false;
        SetPose(photo, 0);
    }
}

void PhotoHelp(const Photo& photo, int x, int y)
{
    if (!photo.help) return;
    const ClientTextId lines[3] = { ClientTextId::PhotoHelpZoom, ClientTextId::PhotoHelpRotate, ClientTextId::PhotoHelpReset };
    int width = 0;
    for (ClientTextId id : lines) width = (std::max)(width, TextWidth(gClientText.Get(id)));
    const int hx = x + 1, hy = y + PhotoHeight - 18 - 3 * 13 - 4;
    Fill(hx, hy, width + 8, 3 * 13 + 4, kLine[7], 0.8f);
    for (int i = 0; i < 3; ++i) DrawLabel(hx + 4, hy + 2 + i * 13, gClientText.Get(lines[i]), kText);
}

void DrawPhoto(Photo& photo, int x, int y, bool control)
{
    photo.x = x;
    photo.y = y;
    photo.shown = true;
    Fill(x, y, PhotoWidth, PhotoHeight, kLine[7], 0.6f);
    Box(2, x - 1, y - 1, PhotoWidth + 2, PhotoHeight + 2);
    if (!control) return;
    const float tint = photo.help ? 0.6f : 1.0f;
    Bitmap(s_Tex[TexQuestion], (float)(x + 1), (float)(y + PhotoHeight - 17), 16.0f, 16.0f, 0.0f, 0.0f, 1.0f, 1.0f, tint);
    PhotoHelp(photo, x, y);
}

// Click en la foto de la carta que se escribe.  true si era suyo.
bool PhotoClick(Photo& photo)
{
    if (!Inside(photo.x, photo.y, PhotoWidth, PhotoHeight)) return false;
    if (Inside(photo.x + 1, photo.y + PhotoHeight - 17, 16, 16)) { photo.help = !photo.help; return true; }
    photo.help = false;
    photo.dragging = true;
    photo.dragX = (int)MouseX;
    return true;
}

void PhotoDrag(Photo& photo)
{
    if (!photo.dragging) return;
    if (!MouseLButton) { photo.dragging = false; return; }
    photo.angle += (float)((int)MouseX - photo.dragX);
    photo.dragX = (int)MouseX;
}

void RenderPhoto3D(Photo& photo, const std::vector<Rect>& covers)
{
    if (!photo.shown || !photo.valid) return;
    TickPhoto(photo);
    const std::vector<Rect> pieces = Visible({ photo.x, photo.y, PhotoWidth, PhotoHeight }, covers);
    // Con alas, los gestos van con el arma en la espalda (SafeZone de la 5.2).
    const bool onBack = photo.pieces[Skins::kPreviewWing].model >= 0 && !kPoses[photo.pose].loop;
    for (const Rect& piece : pieces) {
        ClipUi(piece);
        SkinWindow::RenderCharacter(photo.pieces, photo.x, photo.y, PhotoWidth, PhotoHeight, photo.angle,
                                    PhotoScale * photo.zoom, PoseAction(photo, photo.pose), photo.frame, onBack, PhotoFeet, photo.cls);
    }
    Gfx::NoClip();
}

// ── Campos de texto ─────────────────────────────────────────────────────────

enum class Field { None, Popup, To, Title, Body };
Field s_Focus = Field::None;
std::string s_PopupInput, s_To, s_Title, s_Body;
WrapCache s_BodyWrap, s_ReadWrap, s_PopupWrap;

std::string* FocusedText(int& limit)
{
    switch (s_Focus) {
    case Field::Popup: limit = NameSize - 1; return &s_PopupInput;
    case Field::To: limit = NameSize - 1; return &s_To;
    case Field::Title: limit = SubjectSize - 1; return &s_Title;
    case Field::Body: limit = BodySize; return &s_Body;
    default: return nullptr;
    }
}

// Una línea editable: lo último que entra, con el cursor.
void InputLine(int x, int y, int w, const std::string& text, bool focus)
{
    Line(2, x, y + 12, w, 1);
    std::string shown = text;
    while (!shown.empty() && TextWidth(shown) > w - 8) shown.erase(0, TextEngine::NextCluster(shown, 0));
    if (focus && (GetTickCount() / 500) % 2 == 0) shown += "_";
    DrawLabel(x + 1, y, shown.c_str(), kText);
}

// ── Ventanitas (CUIMessageWindow / CUITextInputWindow) ──────────────────────

enum class PopupKind { Message, AddFriend, DeleteFriend, Request, DeleteMail, DiscardLetter };
struct Popup {
    PopupKind kind = PopupKind::Message;
    std::string text, name;
    std::vector<DWORD> letters;
};
std::deque<Popup> s_Popups;
constexpr int PopupWidth = 220;

void PushPopup(PopupKind kind, const std::string& text, const std::string& name = std::string(),
               std::vector<DWORD> letters = {})
{
    Popup popup;
    popup.kind = kind;
    popup.text = text;
    popup.name = name;
    popup.letters = std::move(letters);
    if (s_Popups.empty() && kind == PopupKind::AddFriend) {
        s_PopupInput.clear();
        s_Focus = Field::Popup;
    }
    s_Popups.push_back(std::move(popup));
}

void PushMessage(ClientTextId id) { PushPopup(PopupKind::Message, gClientText.Get(id)); }

struct PopupRect { int x, y, w, h, lines; };
PopupRect PopupGeometry(const Popup& popup)
{
    const int lines = (int)Wrap(s_PopupWrap, popup.text, PopupWidth - 20).size();
    const int field = popup.kind == PopupKind::AddFriend ? 20 : 0;
    const int h = TitleBar + 8 + lines * 13 + field + 6 + ButtonHeight + 10;
    return { 320 - PopupWidth / 2, 150, PopupWidth, h, lines };
}

bool PopupIsQuestion(const Popup& popup) { return popup.kind != PopupKind::Message; }

void ClosePopup()
{
    if (!s_Popups.empty()) s_Popups.pop_front();
    if (s_Focus == Field::Popup) s_Focus = Field::None;
    if (!s_Popups.empty() && s_Popups.front().kind == PopupKind::AddFriend) {
        s_PopupInput.clear();
        s_Focus = Field::Popup;
    }
}

void CloseWrite();

void AnswerPopup(bool yes)
{
    if (s_Popups.empty()) return;
    const Popup popup = s_Popups.front();
    ClosePopup();
    PlayBuffer(25, 0, 0);
    switch (popup.kind) {
    case PopupKind::AddFriend:
        if (yes && !s_PopupInput.empty()) SendName(0xC1, s_PopupInput);
        s_PopupInput.clear();
        break;
    case PopupKind::DeleteFriend:
        if (yes) SendName(0xC3, popup.name);
        break;
    case PopupKind::Request:
        SendAnswer(popup.name, yes);
        break;
    case PopupKind::DeleteMail:
        if (yes) for (DWORD id : popup.letters) SendId(0xC8, id);
        break;
    case PopupKind::DiscardLetter:
        if (yes) CloseWrite();
        break;
    default: break;
    }
}

void RenderPopup()
{
    if (s_Popups.empty()) return;
    const Popup& popup = s_Popups.front();
    const PopupRect r = PopupGeometry(popup);
    Window win;
    win.x = r.x; win.y = r.y; win.w = r.w; win.h = r.h;
    DrawWindow(win, gClientText.Get(PopupIsQuestion(popup) ? ClientTextId::FriendQuestion : ClientTextId::FriendMyFriend), true);
    const std::vector<std::string>& lines = Wrap(s_PopupWrap, popup.text, PopupWidth - 20);
    int y = r.y + TitleBar + 6;
    for (const std::string& line : lines) { TextCentered(r.x, y, r.w, line.c_str(), kText); y += 13; }
    if (popup.kind == PopupKind::AddFriend) {
        InputLine(r.x + 20, y + 2, r.w - 40, s_PopupInput, s_Focus == Field::Popup);
        y += 20;
    }
    const int by = r.y + r.h - Frame - ButtonHeight - 5;
    if (popup.kind == PopupKind::Message) {
        Button(r.x + (r.w - 50) / 2, by, 50, ButtonHeight, gClientText.Get(ClientTextId::FriendOk));
    } else if (popup.kind == PopupKind::Request) {
        Button(r.x + r.w / 2 - 56, by, 50, ButtonHeight, gClientText.Get(ClientTextId::FriendAccept));
        Button(r.x + r.w / 2 + 6, by, 50, ButtonHeight, gClientText.Get(ClientTextId::FriendReject));
    } else {
        Button(r.x + r.w / 2 - 56, by, 50, ButtonHeight, gClientText.Get(ClientTextId::FriendYes));
        Button(r.x + r.w / 2 + 6, by, 50, ButtonHeight, gClientText.Get(ClientTextId::FriendNo));
    }
}

void ClickPopup()
{
    const Popup& popup = s_Popups.front();
    const PopupRect r = PopupGeometry(popup);
    if (CloseClicked(Window{true, true, r.x, r.y, r.w, r.h})) {
        if (popup.kind == PopupKind::Request) AnswerPopup(false);
        else { ClosePopup(); PlayBuffer(25, 0, 0); }
        return;
    }
    const int by = r.y + r.h - Frame - ButtonHeight - 5;
    if (popup.kind == PopupKind::Message) {
        if (Inside(r.x + (r.w - 50) / 2, by, 50, ButtonHeight)) { ClosePopup(); PlayBuffer(25, 0, 0); }
        return;
    }
    if (Inside(r.x + r.w / 2 - 56, by, 50, ButtonHeight)) AnswerPopup(true);
    else if (Inside(r.x + r.w / 2 + 6, by, 50, ButtonHeight)) AnswerPopup(false);
    else if (popup.kind == PopupKind::AddFriend) s_Focus = Field::Popup;
}

bool PopupContains()
{
    if (s_Popups.empty()) return false;
    const PopupRect r = PopupGeometry(s_Popups.front());
    return Inside(r.x, r.y, r.w, r.h);
}

// ── El susurro (el botón Chat: no hay salas de chat) ────────────────────────

void OpenWhisper(const std::string& name)
{
    if (!InputEnable) {
        // Lo mismo que abre el chat con Enter (Input_WndProc).
        Input_SetLimit(0, (int)NetText::ChatMessageSize - 1, 42);
        Input_SetLimit(1, (int)NetText::CharacterNameSize, (int)NetText::CharacterNameClusters);
        InputTextHide[0] = 0;
        InputNumber = 2;
        InputEnable = 1;
        ChatHistory::ResetBrowse();
    }
    char* target = (char*)&DAT_07db8810;
    memset(target, 0, 0x100);
    TextEngine::CopyTruncated(target, (size_t)NetText::CharacterNameSize + 1, name);
    DAT_07d780ac = (DWORD)strlen(target);
    InputIndex = 0;
    s_Focus = Field::None;
}

// ── Ventana principal: "My Friend" ──────────────────────────────────────────

constexpr int MainWidth = 250, MainHeight = 170;

struct MainLayout {
    int cx, cy, cw;                           // el área de adentro
    int listX, listY, listW, listBottom;      // la lista (con su encabezado)
    int rowsY, visible, scrollX, buttonsY;
};

MainLayout Layout(const Window& win)
{
    MainLayout l{};
    l.cx = win.x + Frame;
    l.cy = win.y + TitleBar;
    l.cw = win.w - 2 * Frame;
    l.listX = l.cx;
    l.listY = l.cy + 22;
    l.listW = l.cw;
    l.buttonsY = win.y + win.h - Frame - ButtonHeight - 3;
    l.listBottom = l.buttonsY - 4;
    l.rowsY = l.listY + HeaderHeight;
    l.visible = (std::max)(1, (l.listBottom - l.rowsY) / RowHeight);
    l.scrollX = l.listX + l.listW - ScrollWidth;
    return l;
}

const char* TabLabel(int tab, char* buffer, size_t size)
{
    if (tab == 0) return gClientText.Get(ClientTextId::FriendTabList);
    const int unread = UnreadCount();
    if (unread > 0) Platform::TextFormatSecure(buffer, size, gClientText.Get(ClientTextId::FriendTabMailUnread), unread);
    else Platform::TextCopySecure(buffer, size, gClientText.Get(ClientTextId::FriendTabMail));
    return buffer;
}

constexpr int TabWidth = 70, TabHeight = 19;

void DrawTabs(const MainLayout& l)
{
    for (int tab = 0; tab < 2; ++tab) {
        const int tx = l.cx + tab * (TabWidth + 1);
        Fill(tx, l.cy + 2, TabWidth, TabHeight, kLine[s_Tab == tab ? 5 : 6]);
        Box(2, tx, l.cy + 2, TabWidth, TabHeight);
        char buffer[64];
        const bool hover = Inside(tx, l.cy + 2, TabWidth, TabHeight);
        TextCentered(tx, l.cy + 6, TabWidth, TabLabel(tab, buffer, sizeof(buffer)),
                     s_Tab == tab ? kCaption : (hover ? kText : kTextDim));
    }
}

void DrawHeader(const MainLayout& l)
{
    Fill(l.listX, l.listY, l.listW, HeaderHeight, kLine[5]);
    Box(2, l.listX, l.listY, l.listW, l.listBottom - l.listY);
    Line(2, l.listX, l.listY + HeaderHeight - 1, l.listW, 1);
}

void RowHighlight(const MainLayout& l, int ry, bool selected)
{
    if (selected) Fill(l.listX + 1, ry, l.listW - ScrollWidth - 1, RowHeight, Color{255, 255, 255, 255}, 0.7f);
    else if (Inside(l.listX + 1, ry, l.listW - ScrollWidth - 1, RowHeight))
        Fill(l.listX + 1, ry, l.listW - ScrollWidth - 1, RowHeight, Color{255, 255, 255, 255}, 0.15f);
}

int ServerColumnWidth() { return TextWidth("  99 Server") + 8; }

void ServerText(BYTE server, char* buffer, size_t size)
{
    if (server == ServerOffline || server >= 0xFC) Platform::TextCopySecure(buffer, size, gClientText.Get(ClientTextId::FriendOffline));
    else Platform::TextFormatSecure(buffer, size, gClientText.Get(ClientTextId::FriendServer), (int)server + 1);
}

void RenderFriends(const MainLayout& l)
{
    const int rows = (int)s_Friends.size();
    ClampList(s_FriendList, rows, l.visible);
    DrawHeader(l);
    const int serverW = ServerColumnWidth();
    const int serverX = l.scrollX - serverW;
    Line(2, serverX, l.listY, 1, HeaderHeight);
    TextCentered(l.listX, l.listY + 2, serverX - l.listX, gClientText.Get(ClientTextId::FriendColName), kCaption);
    TextCentered(serverX, l.listY + 2, serverW, gClientText.Get(ClientTextId::FriendColServer), kCaption);
    for (int i = 0; i < l.visible; ++i) {
        const int at = s_FriendList.first + i;
        if (at >= rows) break;
        const Friend& f = s_Friends[at];
        const int ry = l.rowsY + i * RowHeight;
        const bool selected = at == s_FriendSel;
        RowHighlight(l, ry, selected);
        const bool online = f.server != ServerOffline && f.server < 0xFC;
        const DWORD color = selected ? Rgb(0, 0, 0) : (online ? kText : kTextDim);
        DrawLabel(l.listX + 4, ry + 1, Fit(f.name, serverX - l.listX - 6).c_str(), color);
        char server[48];
        ServerText(f.server, server, sizeof(server));
        TextCentered(serverX, ry + 1, serverW, server, color);
    }
    Scrollbar(s_FriendList, l.scrollX, l.rowsY, l.listBottom - 1, rows, l.visible);
    const bool selected = s_FriendSel >= 0 && s_FriendSel < rows;
    Button(l.cx + 2, l.buttonsY, 50, ButtonHeight, gClientText.Get(ClientTextId::FriendAddFriend));
    Button(l.cx + 53, l.buttonsY, 50, ButtonHeight, gClientText.Get(ClientTextId::FriendDeleteFriend), selected);
    Button(l.cx + 104, l.buttonsY, 50, ButtonHeight, gClientText.Get(ClientTextId::FriendChat),
           selected && s_Friends[s_FriendSel].server != ServerOffline);
    Button(l.cx + 155, l.buttonsY, 50, ButtonHeight, gClientText.Get(ClientTextId::FriendWrite));
}

struct MailColumns { int check, sender, date, title, end; };
MailColumns MailCols(const MainLayout& l)
{
    MailColumns c{};
    c.check = l.listX;
    c.sender = c.check + 25;
    c.date = c.sender + TextWidth("ZZZZZZZZZZ") + 8;
    c.title = c.date + TextWidth("0000-00-00") + 8;
    c.end = l.scrollX;
    return c;
}

void RenderLetters(const MainLayout& l)
{
    const int rows = (int)s_Mail.size();
    ClampList(s_MailList, rows, l.visible);
    DrawHeader(l);
    const MailColumns c = MailCols(l);
    bool all = rows > 0;
    for (const Letter& letter : s_Mail) all = all && letter.checked;
    CheckBox(c.check + 3, l.listY + 4, all);
    Line(2, c.sender, l.listY, 1, HeaderHeight);
    Line(2, c.date, l.listY, 1, HeaderHeight);
    Line(2, c.title, l.listY, 1, HeaderHeight);
    TextCentered(c.sender, l.listY + 2, c.date - c.sender, gClientText.Get(ClientTextId::MailColSender), kCaption);
    TextCentered(c.date, l.listY + 2, c.title - c.date, gClientText.Get(ClientTextId::MailColDate), kCaption);
    TextCentered(c.title, l.listY + 2, c.end - c.title, gClientText.Get(ClientTextId::MailColTitle), kCaption);
    for (int i = 0; i < l.visible; ++i) {
        const int at = s_MailList.first + i;
        if (at >= rows) break;
        const Letter& letter = s_Mail[at];
        const int ry = l.rowsY + i * RowHeight;
        const bool selected = at == s_MailSel;
        RowHighlight(l, ry, selected);
        CheckBox(c.check + 3, ry + 2, letter.checked);
        const bool unread = letter.state != 1;
        Bitmap(s_Tex[TexMail], (float)(c.check + 13), (float)(ry + 2), 13.0f, unread ? 9.0f : 10.0f, 0.0f,
               unread ? 0.0f : 9.0f / 32.0f, 13.0f / 16.0f, (unread ? 9.0f : 10.0f) / 32.0f);
        const DWORD color = selected ? Rgb(0, 0, 0) : (unread ? kText : kTextDim);
        DrawLabel(c.sender + 3, ry + 1, Fit(letter.from, c.date - c.sender - 4).c_str(), color);
        TextCentered(c.date, ry + 1, c.title - c.date, letter.date.substr(0, 10).c_str(), color);
        DrawLabel(c.title + 3, ry + 1, Fit(letter.subject, c.end - c.title - 4).c_str(),
                  (GiftPending(letter) && !selected) ? kGift : color);
    }
    Scrollbar(s_MailList, l.scrollX, l.rowsY, l.listBottom - 1, rows, l.visible);
    const bool selected = s_MailSel >= 0 && s_MailSel < rows;
    Button(l.cx + 2, l.buttonsY, 50, ButtonHeight, gClientText.Get(ClientTextId::FriendWrite));
    Button(l.cx + 53, l.buttonsY, 50, ButtonHeight, gClientText.Get(ClientTextId::MailRead), selected);
    Button(l.cx + 104, l.buttonsY, 50, ButtonHeight, gClientText.Get(ClientTextId::FriendReply), selected);
    Button(l.cx + 155, l.buttonsY, 50, ButtonHeight, gClientText.Get(ClientTextId::FriendDelete), rows > 0);
}

// ── Escribir y leer ─────────────────────────────────────────────────────────

constexpr int LetterWidth = 250 + 120, WriteHeight = 216, ReadHeight = 182;
constexpr int BodyWidth = 238;

void OpenWrite(const std::string& to, const std::string& title)
{
    s_To = to;
    s_Title = title;
    s_Body.clear();
    s_Sending = false;
    OpenWindow(WinWrite, LetterWidth, WriteHeight, 50, 50);
    // La foto: el héroe como se lo ve, parado de frente.
    Photo& photo = s_WritePhoto;
    Skins::HeroPreview(Skins::HeroLook(), photo.pieces);
    photo.cls = Hero ? AsCharacter(Hero)->Class : 0;
    photo.valid = Hero != 0;
    ResetPhoto(photo, 0.0f, 1.0f, 0);
    s_Focus = to.empty() ? Field::To : Field::Title;
    PlayBuffer(28, 0, 0);
}

void CloseWrite()
{
    s_Win[WinWrite].open = false;
    s_WritePhoto.shown = false;
    if (s_Focus == Field::To || s_Focus == Field::Title || s_Focus == Field::Body) s_Focus = Field::None;
}

void AskCloseWrite()
{
    if (s_Body.empty() && s_Title.empty()) { CloseWrite(); PlayBuffer(25, 0, 0); return; }
    PushPopup(PopupKind::DiscardLetter, gClientText.Get(ClientTextId::MailDiscardPrompt));
}

void ReplyTo(const Letter& letter)
{
    char title[160];
    Platform::TextFormatSecure(title, gClientText.Get(ClientTextId::MailReplyTitle), letter.subject.c_str());
    std::string subject = title;
    OpenWrite(letter.from, subject.substr(0, TextEngine::FitBytes(subject, SubjectSize - 1)));
    s_Focus = Field::Body;
}

// PMSG_FRIEND_MAIL_RECV: [C2][hi][lo][C5][window:4][name:40][subject:64][photoDir][photoAction][size:2][body].
// HackPacketCheck pide frame encriptado para 0xC5, así que sale como C4.
void SendMail()
{
    if (s_Sending) return;
    if (s_To.empty()) { PushMessage(ClientTextId::MailNeedReceiver); return; }
    if (s_Title.empty()) { PushMessage(ClientTextId::MailNeedTitle); return; }
    if (s_Body.empty()) { PushMessage(ClientTextId::MailNeedBody); return; }
    const std::string body = s_Body.substr(0, TextEngine::FitBytes(s_Body, BodySize));
    constexpr int head = 4 + 4 + NameSize + SubjectSize + 2 + 2;
    BYTE pkt[head + BodySize] = {};
    const int size = head + (int)body.size();
    pkt[0] = 0xC2;
    pkt[1] = (BYTE)(size >> 8);
    pkt[2] = (BYTE)size;
    pkt[3] = 0xC5;
    ++s_Window;
    memcpy(pkt + 4, &s_Window, 4);
    CopyName(pkt + 8, s_To);
    TextEngine::CopyTruncated((char*)pkt + 8 + NameSize, SubjectSize, s_Title);
    pkt[8 + NameSize + SubjectSize] = EncodeDir(s_WritePhoto);
    pkt[8 + NameSize + SubjectSize + 1] = (BYTE)s_WritePhoto.setPose;
    const WORD bodySize = (WORD)body.size();
    memcpy(pkt + 8 + NameSize + SubjectSize + 2, &bodySize, 2);
    memcpy(pkt + head, body.data(), body.size());
    gNetwork.SendFrameC4(pkt, size);
    s_Sending = true;
    PlayBuffer(25, 0, 0);
}

void LoadReadPhoto(const Letter& letter)
{
    Photo& photo = s_ReadPhoto;
    bool any = false;
    for (int i = 0; i < 11; ++i) any = any || letter.photo[i] != 0;
    if (!any) { photo.valid = false; return; }
    DecodeCharSet(photo, letter.photo);
    const BYTE dir = letter.photo[11];
    ResetPhoto(photo, (float)((dir & 0x3F) * 6), (float)((dir >> 6) * 10 + 80) / 100.0f, letter.photo[12]);
}

void OpenRead(Letter& letter)
{
    s_ReadId = letter.id;
    s_ReadBody.first = 0;
    if (!letter.hasBody) SendId(0xC7, letter.id);
    else LoadReadPhoto(letter);
    if (letter.state != 1) letter.state = 1;     // el DataServer la marca leída al mandarla
    s_ReadPhoto.valid = s_ReadPhoto.valid && letter.hasBody;
    OpenWindow(WinRead, LetterWidth, ReadHeight, 90, 70);
    PlayBuffer(28, 0, 0);
}

void CloseRead()
{
    s_Win[WinRead].open = false;
    s_ReadPhoto.shown = false;
}

void RenderWrite(const Window& win)
{
    const int cx = win.x + Frame, cy = win.y + TitleBar;
    const int labelW = (std::max)(TextWidth(gClientText.Get(ClientTextId::MailReceiver)),
                                  TextWidth(gClientText.Get(ClientTextId::MailTitleField))) + 6;
    DrawLabel(cx + 3, cy + 4, gClientText.Get(ClientTextId::MailReceiver), kCaption);
    InputLine(cx + 3 + labelW, cy + 4, BodyWidth - labelW - 3, s_To, s_Focus == Field::To);
    DrawLabel(cx + 3, cy + 19, gClientText.Get(ClientTextId::MailTitleField), kCaption);
    InputLine(cx + 3 + labelW, cy + 19, BodyWidth - labelW - 3, s_Title, s_Focus == Field::Title);
    const int by = cy + 36, bh = 135;
    Fill(cx, by, BodyWidth, bh, kLine[7], 0.4f);
    Box(2, cx, by, BodyWidth, bh);
    std::string body = s_Body;
    const bool focus = s_Focus == Field::Body;
    if (focus && (GetTickCount() / 500) % 2 == 0) body += "_";
    const std::vector<std::string>& lines = Wrap(s_BodyWrap, body, BodyWidth - 10);
    const int visible = (bh - 6) / RowHeight;
    const int first = (std::max)(0, (int)lines.size() - visible);   // se sigue el final
    for (int i = first; i < (int)lines.size(); ++i) DrawLabel(cx + 4, by + 3 + (i - first) * RowHeight, lines[i].c_str(), kText);
    const int buttons = win.y + win.h - Frame - ButtonHeight - 3;
    Button(win.x + 12, buttons, 50, ButtonHeight, gClientText.Get(ClientTextId::MailSendButton), !s_Sending);
    Button(win.x + 63, buttons, 50, ButtonHeight, gClientText.Get(ClientTextId::MailClose));
    const int px = win.x + win.w - Frame - PhotoWidth - 1;
    Button(px, buttons, 58, ButtonHeight, gClientText.Get(ClientTextId::MailPrevAction));
    Button(px + PhotoWidth - 58, buttons, 58, ButtonHeight, gClientText.Get(ClientTextId::MailNextAction));
    DrawPhoto(s_WritePhoto, px, cy + 4, true);
}

void ClickWrite(const Window& win)
{
    const int cx = win.x + Frame, cy = win.y + TitleBar;
    const int buttons = win.y + win.h - Frame - ButtonHeight - 3;
    const int px = win.x + win.w - Frame - PhotoWidth - 1;
    if (Inside(cx, cy + 2, BodyWidth, 14)) { s_Focus = Field::To; return; }
    if (Inside(cx, cy + 17, BodyWidth, 14)) { s_Focus = Field::Title; return; }
    if (Inside(cx, cy + 36, BodyWidth, 135)) { s_Focus = Field::Body; return; }
    if (Inside(win.x + 12, buttons, 50, ButtonHeight)) { SendMail(); return; }
    if (Inside(win.x + 63, buttons, 50, ButtonHeight)) { AskCloseWrite(); return; }
    if (Inside(px, buttons, 58, ButtonHeight)) { ChangeAnimation(s_WritePhoto, -1); PlayBuffer(25, 0, 0); return; }
    if (Inside(px + PhotoWidth - 58, buttons, 58, ButtonHeight)) { ChangeAnimation(s_WritePhoto, 1); PlayBuffer(25, 0, 0); return; }
    if (PhotoClick(s_WritePhoto)) return;
    s_Focus = Field::None;
}

// Con regalo, abajo del cuerpo va una franja con lo que trae y el botón de
// recibirlo (sólo las cartas del admin, web/lib/admin-mail.js).
constexpr int GiftHeight = 18, GiftButtonWidth = 56;

struct ReadLayout { int bodyX, bodyY, bodyH, visible, buttons, giftY; };
ReadLayout ReadGeometry(const Window& win, const Letter& letter)
{
    ReadLayout r{};
    r.bodyX = win.x + Frame;
    r.bodyY = win.y + TitleBar + 36;
    r.buttons = win.y + win.h - Frame - ButtonHeight - 3;
    const bool gift = letter.hasBody && HasGift(letter.gift);
    r.giftY = gift ? r.buttons - 4 - GiftHeight : 0;
    r.bodyH = (gift ? r.giftY - 2 : r.buttons - 4) - r.bodyY;
    r.visible = (std::max)(1, (r.bodyH - 6) / RowHeight);
    return r;
}

std::string GroupDigits(DWORD value)
{
    const char sep = (gUserSettings.GetLanguage() == USER_LANG_ENGLISH) ? ',' : '.';
    std::string digits = std::to_string(value), out;
    for (size_t i = 0; i < digits.size(); ++i) {
        if (i != 0 && (digits.size() - i) % 3 == 0) out += sep;
        out += digits[i];
    }
    return out;
}

// El nombre del ítem: la Box of Luck cambia según el nivel (Item_Display).
std::string GiftItemName(const Gift& gift)
{
    const int type = GetItemIndex(gift.section, gift.index);
    if (type < 0) return std::string();
    if (type == GetItemIndex(14, 11)) {
        switch (gift.level) {
        case 1: return GlobalText[105];
        case 2: return GlobalText[106];
        case 3: return GlobalText[107];
        case 5: return GlobalText[109];
        case 6: return GlobalText[110];
        case 7: return GlobalText[111];
        case 8: case 9: case 10: case 11: case 12: {
            char text[96];
            Platform::TextFormatSecure(text, "%s +%d", GlobalText[115], gift.level - 7);
            return text;
        }
        default: break;
        }
    }
    std::string name = gContentCatalog.GetItemName(type);
    if (gift.level != 0) name += " +" + std::to_string(gift.level);
    return name;
}

std::string GiftText(const Gift& gift)
{
    std::string what;
    if (gift.money != 0) {
        char zen[64];
        Platform::TextFormatSecure(zen, gClientText.Get(ClientTextId::MailGiftZen), GroupDigits(gift.money).c_str());
        what = zen;
    }
    if (gift.section != 0xFF) {
        if (!what.empty()) what += " + ";
        what += GiftItemName(gift);
    }
    char text[200];
    Platform::TextFormatSecure(text, gClientText.Get(ClientTextId::MailGift), what.c_str());
    return text;
}

bool s_Claiming = false;                      // pedido de regalo en vuelo

void RenderRead(const Window& win)
{
    const Letter* letter = FindLetter(s_ReadId);
    if (!letter) { CloseRead(); return; }
    const int cx = win.x + Frame, cy = win.y + TitleBar;
    char header[200];
    Platform::TextFormatSecure(header, gClientText.Get(ClientTextId::MailHeader), letter->from.c_str(), letter->date.c_str());
    DrawLabel(cx + 3, cy + 4, Fit(header, BodyWidth - 4).c_str(), kCaption);
    char title[200];
    Platform::TextFormatSecure(title, "%s %s", gClientText.Get(ClientTextId::MailTitleField), letter->subject.c_str());
    DrawLabel(cx + 3, cy + 19, Fit(title, BodyWidth - 4).c_str(), kText);
    const ReadLayout r = ReadGeometry(win, *letter);
    Fill(r.bodyX, r.bodyY, BodyWidth, r.bodyH, kLine[7], 0.4f);
    Box(2, r.bodyX, r.bodyY, BodyWidth, r.bodyH);
    if (!letter->hasBody) {
        DrawLabel(r.bodyX + 4, r.bodyY + 3, "...", kTextDim);
    } else {
        const std::vector<std::string>& lines = Wrap(s_ReadWrap, letter->body, BodyWidth - ScrollWidth - 8);
        ClampList(s_ReadBody, (int)lines.size(), r.visible);
        for (int i = 0; i < r.visible; ++i) {
            const int at = s_ReadBody.first + i;
            if (at >= (int)lines.size()) break;
            DrawLabel(r.bodyX + 4, r.bodyY + 3 + i * RowHeight, lines[at].c_str(), kText);
        }
        Scrollbar(s_ReadBody, r.bodyX + BodyWidth - ScrollWidth, r.bodyY, r.bodyY + r.bodyH, (int)lines.size(), r.visible);
    }
    if (r.giftY != 0) {
        Fill(r.bodyX, r.giftY, BodyWidth, GiftHeight, kLine[7], 0.4f);
        Box(2, r.bodyX, r.giftY, BodyWidth, GiftHeight);
        DrawLabel(r.bodyX + 4, r.giftY + 3, Fit(GiftText(letter->gift), BodyWidth - GiftButtonWidth - 12).c_str(),
                  letter->gift.claimed ? kTextDim : kGift);
        const bool claimed = letter->gift.claimed;
        Button(r.bodyX + BodyWidth - GiftButtonWidth - 2, r.giftY + 2, GiftButtonWidth, GiftHeight - 4,
               gClientText.Get(claimed ? ClientTextId::MailGiftReceived : ClientTextId::MailGiftReceive),
               !claimed && !s_Claiming);
    }
    const int index = LetterIndex(s_ReadId);
    Button(cx + 2, r.buttons, 50, ButtonHeight, gClientText.Get(ClientTextId::FriendReply));
    Button(cx + 53, r.buttons, 50, ButtonHeight, gClientText.Get(ClientTextId::FriendDelete));
    Button(cx + 104, r.buttons, 40, ButtonHeight, gClientText.Get(ClientTextId::MailPrevious), index > 0);
    Button(cx + 145, r.buttons, 40, ButtonHeight, gClientText.Get(ClientTextId::MailNext),
           index >= 0 && index + 1 < (int)s_Mail.size());
    Button(cx + 186, r.buttons, 50, ButtonHeight, gClientText.Get(ClientTextId::MailClose));
    DrawPhoto(s_ReadPhoto, win.x + win.w - Frame - PhotoWidth - 1, cy + 4, false);
}

void ClickRead(const Window& win)
{
    Letter* letter = FindLetter(s_ReadId);
    if (!letter) { CloseRead(); return; }
    const int cx = win.x + Frame;
    const ReadLayout r = ReadGeometry(win, *letter);
    if (r.giftY != 0 && Inside(r.bodyX + BodyWidth - GiftButtonWidth - 2, r.giftY + 2, GiftButtonWidth, GiftHeight - 4)) {
        if (!letter->gift.claimed && !s_Claiming) {
            s_Claiming = true;
            SendId(0xC9, letter->id);
            PlayBuffer(25, 0, 0);
        }
        return;
    }
    if (letter->hasBody) {
        const int rows = (int)Wrap(s_ReadWrap, letter->body, BodyWidth - ScrollWidth - 8).size();
        if (ScrollbarClick(s_ReadBody, r.bodyX + BodyWidth - ScrollWidth, r.bodyY, r.bodyY + r.bodyH, rows, r.visible)) return;
    }
    const int index = LetterIndex(s_ReadId);
    if (Inside(cx + 2, r.buttons, 50, ButtonHeight)) { ReplyTo(*letter); return; }
    if (Inside(cx + 53, r.buttons, 50, ButtonHeight)) {
        PushPopup(PopupKind::DeleteMail,
                  gClientText.Get(GiftPending(*letter) ? ClientTextId::MailDeleteGiftPrompt : ClientTextId::MailDeletePrompt),
                  std::string(), { letter->id });
        return;
    }
    if (Inside(cx + 104, r.buttons, 40, ButtonHeight) && index > 0) { OpenRead(s_Mail[index - 1]); return; }
    if (Inside(cx + 145, r.buttons, 40, ButtonHeight) && index >= 0 && index + 1 < (int)s_Mail.size()) {
        OpenRead(s_Mail[index + 1]);
        return;
    }
    if (Inside(cx + 186, r.buttons, 50, ButtonHeight)) { CloseRead(); PlayBuffer(25, 0, 0); }
}

// ── Clicks de la ventana principal ──────────────────────────────────────────

void ClickFriends(const MainLayout& l)
{
    const int rows = (int)s_Friends.size();
    if (ScrollbarClick(s_FriendList, l.scrollX, l.rowsY, l.listBottom - 1, rows, l.visible)) return;
    const bool selected = s_FriendSel >= 0 && s_FriendSel < rows;
    if (Inside(l.cx + 2, l.buttonsY, 50, ButtonHeight)) {
        PushPopup(PopupKind::AddFriend, gClientText.Get(ClientTextId::FriendAddPrompt));
        PlayBuffer(25, 0, 0);
        return;
    }
    if (Inside(l.cx + 53, l.buttonsY, 50, ButtonHeight)) {
        if (selected) PushPopup(PopupKind::DeleteFriend, gClientText.Get(ClientTextId::FriendDeletePrompt), s_Friends[s_FriendSel].name);
        return;
    }
    if (Inside(l.cx + 104, l.buttonsY, 50, ButtonHeight)) {
        if (selected && s_Friends[s_FriendSel].server != ServerOffline) { OpenWhisper(s_Friends[s_FriendSel].name); PlayBuffer(25, 0, 0); }
        return;
    }
    if (Inside(l.cx + 155, l.buttonsY, 50, ButtonHeight)) {
        OpenWrite(selected ? s_Friends[s_FriendSel].name : std::string(), std::string());
        return;
    }
    for (int i = 0; i < l.visible; ++i) {
        const int at = s_FriendList.first + i;
        if (at >= rows) break;
        if (!Inside(l.listX + 1, l.rowsY + i * RowHeight, l.listW - ScrollWidth - 1, RowHeight)) continue;
        s_FriendSel = at;
        return;
    }
}

std::vector<DWORD> CheckedLetters()
{
    std::vector<DWORD> ids;
    for (const Letter& letter : s_Mail) if (letter.checked) ids.push_back(letter.id);
    if (ids.empty() && s_MailSel >= 0 && s_MailSel < (int)s_Mail.size()) ids.push_back(s_Mail[s_MailSel].id);
    return ids;
}

void ClickLetters(const MainLayout& l)
{
    const int rows = (int)s_Mail.size();
    if (ScrollbarClick(s_MailList, l.scrollX, l.rowsY, l.listBottom - 1, rows, l.visible)) return;
    const bool selected = s_MailSel >= 0 && s_MailSel < rows;
    if (Inside(l.cx + 2, l.buttonsY, 50, ButtonHeight)) { OpenWrite(std::string(), std::string()); return; }
    if (Inside(l.cx + 53, l.buttonsY, 50, ButtonHeight)) {
        if (selected) OpenRead(s_Mail[s_MailSel]);
        return;
    }
    if (Inside(l.cx + 104, l.buttonsY, 50, ButtonHeight)) {
        if (selected) ReplyTo(s_Mail[s_MailSel]);
        return;
    }
    if (Inside(l.cx + 155, l.buttonsY, 50, ButtonHeight)) {
        std::vector<DWORD> ids = CheckedLetters();
        if (ids.empty()) PushMessage(ClientTextId::MailSelectPrompt);
        else {
            bool gift = false;
            for (DWORD id : ids) if (const Letter* letter = FindLetter(id)) gift = gift || GiftPending(*letter);
            PushPopup(PopupKind::DeleteMail,
                      gClientText.Get(gift ? ClientTextId::MailDeleteGiftPrompt : ClientTextId::MailDeletePrompt),
                      std::string(), std::move(ids));
        }
        return;
    }
    const MailColumns c = MailCols(l);
    if (Inside(c.check, l.listY, 25, HeaderHeight)) {
        bool all = rows > 0;
        for (const Letter& letter : s_Mail) all = all && letter.checked;
        for (Letter& letter : s_Mail) letter.checked = !all;
        return;
    }
    for (int i = 0; i < l.visible; ++i) {
        const int at = s_MailList.first + i;
        if (at >= rows) break;
        const int ry = l.rowsY + i * RowHeight;
        if (!Inside(l.listX + 1, ry, l.listW - ScrollWidth - 1, RowHeight)) continue;
        if (Inside(c.check, ry, 13, RowHeight)) { s_Mail[at].checked = !s_Mail[at].checked; return; }
        // Primer click selecciona; el segundo sobre la misma la abre.
        if (s_MailSel == at) OpenRead(s_Mail[at]);
        else s_MailSel = at;
        return;
    }
}

void ClickMain(const Window& win)
{
    const MainLayout l = Layout(win);
    for (int tab = 0; tab < 2; ++tab) {
        if (!Inside(l.cx + tab * (TabWidth + 1), l.cy + 2, TabWidth, TabHeight)) continue;
        if (s_Tab != tab) { s_Tab = tab; PlayBuffer(25, 0, 0); }
        return;
    }
    if (s_Tab == 0) ClickFriends(l);
    else ClickLetters(l);
}

void RenderMain(const Window& win)
{
    const MainLayout l = Layout(win);
    DrawTabs(l);
    if (s_Tab == 0) RenderFriends(l);
    else RenderLetters(l);
}

const char* WindowTitle(int id, char* buffer, size_t size)
{
    switch (id) {
    case WinMain: return gClientText.Get(ClientTextId::FriendMyFriend);
    case WinWrite:
        Platform::TextFormatSecure(buffer, size, gClientText.Get(ClientTextId::MailWriteTitle), MailCost);
        return buffer;
    default: {
        const Letter* letter = FindLetter(s_ReadId);
        Platform::TextFormatSecure(buffer, size, gClientText.Get(ClientTextId::MailReadTitle),
                                   letter ? letter->subject.c_str() : "");
        return buffer;
    }
    }
}

void CloseWindow(int id)
{
    PlayBuffer(25, 0, 0);
    if (id == WinMain) s_Win[WinMain].open = false;
    else if (id == WinWrite) AskCloseWrite();
    else CloseRead();
}

}  // namespace

bool IsOpen() { return Hero && s_Win[WinMain].open; }

void RequestFriend(const char* name)
{
    if (name && *name) SendName(0xC1, name);
}

void Whisper(const char* name)
{
    if (name && *name) OpenWhisper(name);
}

bool HasTextFocus()
{
    if (!Hero || s_Focus == Field::None) return false;
    if (s_Focus == Field::Popup) return !s_Popups.empty();
    return s_Win[WinWrite].open;
}

bool Contains(int x, int y)
{
    if (!Hero) return false;
    if (s_Drag >= 0 || s_WritePhoto.dragging || s_FriendList.dragging || s_MailList.dragging || s_ReadBody.dragging)
        return true;
    if (!s_Popups.empty()) {
        const PopupRect r = PopupGeometry(s_Popups.front());
        if (Ui::Rect{r.x, r.y, r.w, r.h}.Contains(x, y)) return true;
    }
    for (const Window& win : s_Win)
        if (win.open && Ui::Rect{win.x, win.y, win.w, win.h}.Contains(x, y)) return true;
    return false;
}

void Close()
{
    for (Window& win : s_Win) win.open = false;
    s_WritePhoto.shown = s_ReadPhoto.shown = false;
    s_Drag = -1;
    s_Focus = Field::None;
}

void Toggle()
{
    Window& main = s_Win[WinMain];
    if (main.open) { main.open = false; PlayBuffer(25, 0, 0); return; }
    if (!Hero || !UIState::CanOpenInformationalPanel()) return;
    LoadTextures();
    main.minW = MainWidth;
    main.minH = 150;
    OpenWindow(WinMain, main.placed ? main.w : MainWidth, main.placed ? main.h : MainHeight, 640 - MainWidth - 200, 60);
    if (UnreadCount() > 0 && s_Friends.empty()) s_Tab = 1;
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
    s_Tab = 0;
    s_FriendSel = s_MailSel = -1;
    s_FriendList = s_MailList = s_ReadBody = ListState();
    s_Friends.clear();
    s_Mail.clear();
    s_Popups.clear();
    s_PopupInput.clear();
    s_To.clear();
    s_Title.clear();
    s_Body.clear();
    s_Sending = false;
    s_Claiming = false;
    s_BlinkStart = 0;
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
        if (s_Focus == Field::Popup) AnswerPopup(false);
        else s_Focus = Field::None;
    } else if (character == 9) {                            // Tab: siguiente campo
        if (s_Focus == Field::To) s_Focus = Field::Title;
        else if (s_Focus == Field::Title) s_Focus = Field::Body;
        else if (s_Focus == Field::Body) s_Focus = Field::To;
    } else if (character == 13) {                           // Enter
        if (s_Focus == Field::Popup) AnswerPopup(true);
        else if (s_Focus == Field::To) s_Focus = Field::Title;
        else if (s_Focus == Field::Title) s_Focus = Field::Body;
        else if ((int)text->size() < limit) text->push_back('\n');
    } else if (character >= 32 && character != 127) {
        std::string add;
        TextEngine::Append(add, (char32_t)character);
        if ((int)(text->size() + add.size()) <= limit) *text += add;
    }
    return true;
}

bool Wheel(int notches)
{
    if (!Hero || notches == 0) return false;
    if (!s_Popups.empty() && PopupContains()) return true;
    for (int i = WinCount - 1; i >= 0; --i) {
        const int id = s_Order[i];
        const Window& win = s_Win[id];
        if (!WindowContains(win)) continue;
        if (id == WinWrite && Inside(s_WritePhoto.x, s_WritePhoto.y, PhotoWidth, PhotoHeight)) {
            s_WritePhoto.help = false;
            s_WritePhoto.zoom = (std::max)(0.8f, (std::min)(1.1f, s_WritePhoto.zoom + notches * 0.05f));
        } else if (id == WinMain) {
            ListState& list = s_Tab == 0 ? s_FriendList : s_MailList;
            list.first -= notches;
            const MainLayout l = Layout(win);
            ClampList(list, s_Tab == 0 ? (int)s_Friends.size() : (int)s_Mail.size(), l.visible);
        } else if (id == WinRead) {
            const Letter* letter = FindLetter(s_ReadId);
            if (letter && letter->hasBody) {
                s_ReadBody.first -= notches;
                const ReadLayout r = ReadGeometry(win, *letter);
                ClampList(s_ReadBody, (int)Wrap(s_ReadWrap, letter->body, BodyWidth - ScrollWidth - 8).size(), r.visible);
            }
        }
        return true;
    }
    return false;
}

void UpdateMouse()
{
    const bool push = MouseLButtonPush != 0;
    if (!Hero) { s_Drag = -1; return; }

    // Arrastres en curso: mover o redimensionar, las barras y la foto.
    if (s_Drag >= 0) {
        Window& win = s_Win[s_Drag];
        if (!MouseLButton || !win.open) s_Drag = -1;
        else if (s_Resizing) {
            win.w = (std::max)(win.minW, (int)MouseX - win.x + s_DragDX);
            win.h = (std::max)(win.minH, (int)MouseY - win.y + s_DragDY);
            win.w = (std::min)(win.w, 640 - win.x);
            win.h = (std::min)(win.h, 480 - 48 - win.y);
        } else {
            win.x = (int)MouseX - s_DragDX;
            win.y = (int)MouseY - s_DragDY;
            Clamp(win);
        }
    }
    PhotoDrag(s_WritePhoto);
    if (s_Win[WinMain].open) {
        const MainLayout l = Layout(s_Win[WinMain]);
        ScrollbarDrag(s_FriendList, l.rowsY, l.listBottom - 1, (int)s_Friends.size(), l.visible);
        ScrollbarDrag(s_MailList, l.rowsY, l.listBottom - 1, (int)s_Mail.size(), l.visible);
    }
    if (s_Win[WinRead].open) {
        const Letter* letter = FindLetter(s_ReadId);
        if (letter && letter->hasBody) {
            const ReadLayout r = ReadGeometry(s_Win[WinRead], *letter);
            ScrollbarDrag(s_ReadBody, r.bodyY, r.bodyY + r.bodyH, (int)Wrap(s_ReadWrap, letter->body, BodyWidth - ScrollWidth - 8).size(), r.visible);
        }
    }

    const bool dragging = s_Drag >= 0 || s_WritePhoto.dragging || s_FriendList.dragging || s_MailList.dragging || s_ReadBody.dragging;
    // Con una ventanita abierta, el resto de las ventanas no responde.
    if (!s_Popups.empty()) {
        if (!PopupContains() && !Contains((int)MouseX, (int)MouseY)) return;
        UIState::CaptureMouseForUI();
        MouseLButtonPush = 0;
        MouseLButtonPop = 0;
        if (push && PopupContains()) ClickPopup();
        return;
    }
    int target = -1;
    for (int i = WinCount - 1; i >= 0 && target < 0; --i) if (WindowContains(s_Win[s_Order[i]])) target = s_Order[i];
    if (target < 0 && !dragging) {
        // Un click afuera suelta el campo; el clic derecho sobre la foto se
        // atiende abajo.
        if (push && s_Focus != Field::None) s_Focus = Field::None;
        return;
    }
    UIState::CaptureMouseForUI();
    MouseLButtonPush = 0;
    MouseLButtonPop = 0;
    // El clic derecho sobre la foto vuelve al ángulo y al zoom elegidos.
    if (MouseRButtonPush && target == WinWrite && Inside(s_WritePhoto.x, s_WritePhoto.y, PhotoWidth, PhotoHeight)) {
        s_WritePhoto.help = false;
        s_WritePhoto.angle = s_WritePhoto.setAngle;
        s_WritePhoto.zoom = s_WritePhoto.setZoom;
        MouseRButtonPush = 0;
    }
    if (!push || target < 0) return;

    Raise(target);
    Window& win = s_Win[target];
    if (CloseClicked(win)) { CloseWindow(target); return; }
    if (win.minW > 0 && Inside(win.x + win.w - 10, win.y + win.h - 10, 10, 10)) {
        s_Drag = target;
        s_Resizing = true;
        s_DragDX = win.x + win.w - (int)MouseX;
        s_DragDY = win.y + win.h - (int)MouseY;
        return;
    }
    if (Inside(win.x, win.y, win.w, TitleBar)) {
        s_Drag = target;
        s_Resizing = false;
        s_DragDX = (int)MouseX - win.x;
        s_DragDY = (int)MouseY - win.y;
        return;
    }
    switch (target) {
    case WinMain: if (s_Focus != Field::Popup) s_Focus = Field::None; ClickMain(win); break;
    case WinWrite: ClickWrite(win); break;
    default: ClickRead(win); break;
    }
}

// Lo que tapa a la ventana `id`: las de adelante y la ventanita de pregunta.
std::vector<Rect> Covers(int id)
{
    std::vector<Rect> covers;
    bool above = false;
    for (int i = 0; i < WinCount; ++i) {
        const Window& win = s_Win[s_Order[i]];
        if (above && win.open) covers.push_back({ win.x, win.y, win.w, win.h });
        if (s_Order[i] == id) above = true;
    }
    if (!s_Popups.empty()) {
        const PopupRect r = PopupGeometry(s_Popups.front());
        covers.push_back({ r.x, r.y, r.w, r.h });
    }
    return covers;
}

void Render()
{
    if (!Hero) return;
    s_WritePhoto.shown = s_ReadPhoto.shown = false;
    bool any = !s_Popups.empty();
    for (const Window& win : s_Win) any = any || win.open;
    if (!any) return;
    LoadTextures();
    const DWORD color = m_dwTextColor, back = m_dwBackColor;
    m_dwBackColor = 0;
    HGDIOBJ font = gFont.SelectFont(gFont.GetTextDC(), gFont.GetFont(FONT_NORMAL));
    const int top = s_Popups.empty() ? TopWindow() : -1;
    for (int i = 0; i < WinCount; ++i) {
        const int id = s_Order[i];
        Window& win = s_Win[id];
        if (!win.open) continue;
        Clamp(win);
        char title[160];
        WindowTitle(id, title, sizeof(title));
        for (const Rect& piece : Visible({ win.x, win.y, win.w, win.h }, Covers(id))) {
            ClipUi(piece);
            DrawWindow(win, title, id == top);
            switch (id) {
            case WinMain: RenderMain(win); break;
            case WinWrite: RenderWrite(win); break;
            default: RenderRead(win); break;
            }
        }
        Gfx::NoClip();
    }
    RenderPopup();
    gFont.SelectFont(gFont.GetTextDC(), font);
    m_dwTextColor = color;
    m_dwBackColor = back;
    Gfx::Color4f(1.0f, 1.0f, 1.0f, 1.0f);
}

void Render3D()
{
    if (!Hero) return;
    if (s_Win[WinWrite].open) RenderPhoto3D(s_WritePhoto, Covers(WinWrite));
    if (s_Win[WinRead].open) RenderPhoto3D(s_ReadPhoto, Covers(WinRead));
}

bool RenderBar()
{
    LoadTextures();
    if (s_Tex[TexBar] < 0) return false;
    Gfx::Color3f(1.0f, 1.0f, 1.0f);
    GL_DrawTexture(s_Tex[TexBar], 384.0f, 432.0f, 256.0f, 48.0f, 0.0f, 0.0f, 1.0f, 0.75f, 1, 1);
    if (gWindow.IsTouchHud() || !Hero) return true;
    // CUIFriendMenu (582, 435, 52x18): apretado mientras la ventana está abierta.
    if (s_Win[WinMain].open)
        Bitmap(s_Tex[TexPush], 582.0f, 435.0f, 52.0f, 18.0f, 0.0f, 0.0f, 52.0f / 64.0f, 18.0f / 32.0f);
    // En pantalla ancha la cabeza de dragón de la derecha tapa el botón: el
    // sobre y el tooltip van después, con RenderBarOverlay.
    if (!gWindow.IsWide()) RenderBarOverlay();
    return true;
}

void RenderBarOverlay()
{
    if (s_Tex[TexBar] < 0 || gWindow.IsTouchHud() || !Hero) return;
    Gfx::Color3f(1.0f, 1.0f, 1.0f);
    // El sobre que parpadea con cartas sin leer y la ventana cerrada.
    if (!s_Win[WinMain].open && UnreadCount() > 0 && ((GetTickCount() - s_BlinkStart) / 480) % 2 == 0)
        Bitmap(s_Tex[TexLetter], 615.0f, 440.0f, 15.0f, 9.0f, 0.0f, 0.0f, 15.0f / 16.0f, 9.0f / 16.0f);
    if (Inside(582, 435, 52, 18)) RenderTipText(608, 420, const_cast<char*>(gClientText.Get(ClientTextId::FriendButtonTip)));
}

bool BarButtonClick(int mouseX, int mouseY)
{
    if (mouseX < 582 || mouseX >= 634 || mouseY < 435 || mouseY >= 453) return false;
    MouseLButtonPush = 0;
    Toggle();
    return true;
}

// ── Paquetes ────────────────────────────────────────────────────────────────

void OnListBegin()
{
    // Después del C0 el DataServer reenvía los pedidos (C2) y las cartas (C6).
    s_Friends.clear();
    s_Mail.clear();
    s_FriendSel = s_MailSel = -1;
    CloseRead();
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
    for (const Popup& popup : s_Popups)
        if (popup.kind == PopupKind::Request && TextEngine::CompareIgnoreCase(popup.name, who) == 0) return;
    char text[160];
    Platform::TextFormatSecure(text, gClientText.Get(ClientTextId::FriendRequestPrompt), who.c_str());
    PushPopup(PopupKind::Request, text, who);
    Notice(ClientTextId::FriendIncoming, who);
    PlayBuffer(SoundRequest, 0, 0);
}

void OnDelete(BYTE result, const char* name)
{
    if (result == 0) return;
    const std::string who = Name(name, NameSize);
    const int index = FindFriend(who);
    if (index < 0) return;
    s_Friends.erase(s_Friends.begin() + index);
    s_FriendSel = -1;
    Notice(ClientTextId::FriendRemoved, who);
}

void OnState(const char* name, BYTE server)
{
    const std::string who = Name(name, NameSize);
    const int index = FindFriend(who);
    if (index < 0) return;
    const bool was = s_Friends[index].server != ServerOffline, now = server != ServerOffline;
    s_Friends[index].server = server;
    if (was == now) return;
    Notice(now ? ClientTextId::FriendOnline : ClientTextId::FriendWentOffline, who);
    if (now) PlayBuffer(SoundFriendOnline, 0, 0);
}

void OnMailResult(BYTE result, DWORD window)
{
    if (window != s_Window) return;
    s_Sending = false;
    switch (result) {
    case MailSentR:
        Notice(ClientTextId::MailSent);
        s_Body.clear();
        s_Title.clear();
        CloseWrite();
        break;
    case MailNotFoundR: PushMessage(ClientTextId::MailNotFound); break;
    case MailNoMoneyR: PushMessage(ClientTextId::MailNoMoney); break;
    case MailSelfR: PushMessage(ClientTextId::MailSelf); break;
    default: PushMessage(ClientTextId::MailFailed); break;
    }
}

void OnMailEntry(DWORD id, const char* name, const char* date, const char* subject, BYTE state, bool gift)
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
    letter->giftPending = gift;
    if (state == 2) {
        Notice(ClientTextId::MailNew, letter->from);
        PlayBuffer(SoundNewMail, 0, 0);
        s_BlinkStart = GetTickCount();
    }
}

void OnMailText(DWORD id, const BYTE* photo, const Gift& gift, const char* body, int size)
{
    Letter* letter = FindLetter(id);
    if (!letter) return;
    letter->gift = gift;
    letter->giftPending = HasGift(gift) && !gift.claimed;
    letter->body = TextEngine::Sanitize(std::string_view(body, (size_t)size));
    letter->hasBody = true;
    letter->state = 1;
    if (photo) memcpy(letter->photo, photo, PhotoSize);
    if (s_ReadId == id) LoadReadPhoto(*letter);
}

void OnGiftResult(BYTE result, DWORD id, const Gift& gift)
{
    enum : BYTE { Failed = 0, Received = 1, NoSpace = 2, TooMuchMoney = 3, Busy = 4 };
    s_Claiming = false;
    Letter* letter = FindLetter(id);
    switch (result) {
    case Received:
        if (letter) {
            letter->gift = gift;
            letter->gift.claimed = true;
            letter->giftPending = false;
            letter->state = 1;
        }
        Notice(ClientTextId::MailGiftOk);
        PlayBuffer(SoundNewMail, 0, 0);
        break;
    case NoSpace: Notice(ClientTextId::MailGiftNoSpace); break;
    case TooMuchMoney: Notice(ClientTextId::MailGiftTooMuchZen); break;
    case Busy: Notice(ClientTextId::MailGiftBusy); break;
    default:
        // Ya se había recibido (otra sesión) o la carta no tiene regalo.
        if (letter) { letter->gift.claimed = true; letter->giftPending = false; }
        Notice(ClientTextId::MailGiftFailed);
        break;
    }
}

void OnMailDelete(BYTE result, DWORD id)
{
    if (result == 0) return;
    const auto it = std::find_if(s_Mail.begin(), s_Mail.end(), [&](const Letter& l) { return l.id == id; });
    if (it == s_Mail.end()) return;
    s_Mail.erase(it);
    s_MailSel = -1;
    if (s_ReadId == id) CloseRead();
    Notice(ClientTextId::MailDeleted);
}

} // namespace FriendWindow
