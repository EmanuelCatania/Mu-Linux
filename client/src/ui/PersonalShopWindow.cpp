// Ventana de la tienda personal (0.98).  Ver PersonalShopWindow.h y, para la
// interfaz del cliente KOR 0.98.10 que se sigue acá, la especificación en
// doc-port/tienda-personal-ui-0.98.10.md (fuera del repo).

#include "stdafx.h"
#include "platform/ITimer.h"
#include "ui/PersonalShopWindow.h"

#if MU_VERSION >= MU_VERSION_098

#include "ui/PanelAnchor.h"
#include "ui/CommandWindow.h"
#include "ui/ChatTypes.h"
#include "game/item/PersonalShop.h"
#include "game/item/ItemDefines.h"
#include "game/item/ItemTypes.h"
#include "game/entity/EntityTypes.h"
#include "game/entity/EntityName.h"
#include "assets/data/ContentCatalog.h"
#include "assets/text/ClientText.h"
#include "render/Gfx.h"
#include "render/text/TextCore.h"
#include "platform/Text.h"
#include "app/core/Font.h"
#include "app/core/Window.h"
#include "structs.h"
#include "globals.h"
#include "functions.h"

#include <cmath>
#include <cstring>
#include <string>
#include <vector>

extern "C" char PersonalShopOpened;
void __cdecl CloseInventoryRelatedWindows(void);
void __cdecl InventoryGrid_Tick(char* origin_x, int origin_y, short* inv_base, int grid_w, int grid_h, char mode_flag);
extern "C" void __cdecl RenderInventoryInterface(int StartX, int StartY, int Flag);
extern "C" void __cdecl RenderItemsBoxes(float fPosX, float fPosY, intptr_t InventoryPtr, int iMaxWidth, int iMaxHeight);
void __cdecl Camera_ProjectWorldToScreen(float* world, int* x, int* y);

namespace PersonalShopWindow {
namespace {

using namespace PersonalShop;

constexpr int Width = 190, Height = 433;
constexpr int GridX = 15, GridY = 110;
constexpr int MinLevel = 6;                       // nivel 6, como el 0.98.10

// Colores del 0.98.10 (formato del motor, 0xAABBGGRR).
constexpr DWORD kTitle = 0xFFDCDCDCu, kTitleBack = 0xFF141414u;
constexpr DWORD kShopName = 0xFF0DE90Du;
constexpr DWORD kButtonText = 0xFF19CCFFu, kButtonOff = 0xFFAAAAAAu;
constexpr DWORD kWarn = 0xFF96DCFFu;
constexpr DWORD kDialogText = 0xFF00B3FFu;        // glColor (1.0, 0.7, 0)
constexpr DWORD kSignPrefix = 0xFF0096FAu, kSignName = 0xFF00E6E6u, kSignBack = 0x8029396Cu;
constexpr DWORD kSignTitle = 0xFFFFFFFFu, kSignTitleBack = 0xC829396Cu;

enum class Mode { None, Own, View };
Mode s_Mode = Mode::None;

enum class Dialog { None, Title, Price, PriceConfirm, OpenConfirm, Buy };
Dialog s_Dialog = Dialog::None;
std::string s_Input;
int s_DialogCell = -1;
DWORD s_DialogPrice = 0;
ITEM s_DialogItem = {};
// Dentro del modal, el título que se está por mandar con el 0x02.
std::string s_PendingTitle;
// El título que se escribe en la ventana (el que viaja recién con el 0x02).
std::string s_EditTitle;

int s_TexButton = -1, s_TexShop = -1, s_TexShopOn = -1;

struct SignRect { int x, y, w, h, key; std::string name; };
std::vector<SignRect> s_SignRects;
bool s_SignsVisible = true;

void LoadTextures()
{
    if (s_TexButton >= 0) return;
    s_TexButton = gContentCatalog.LoadClientTexture("Interface/text_button.jpg");
    s_TexShop = gContentCatalog.LoadClientTexture("Interface/btn_pshop.jpg");
    s_TexShopOn = gContentCatalog.LoadClientTexture("Interface/btn_pshop2.jpg");
}

const char* T(ClientTextId id) { return gClientText.Get(id); }

int WX() { return gWindow.PanelOrigin(Ui::InventoryPair); }

bool Inside(int x, int y, int w, int h)
{
    return Ui::Rect{x, y, w, h}.Contains((int)MouseX, (int)MouseY);
}

int HeroLevel()
{
    return CharacterAttribute ? *(WORD*)((BYTE*)CharacterAttribute + 14) : 0;
}

DWORD HeroZen()
{
    return CharacterMachine ? *(DWORD*)((BYTE*)CharacterMachine + 1352) : 0;
}

std::string GroupDigits(DWORD value)
{
    char raw[16];
    snprintf(raw, sizeof(raw), "%lu", (unsigned long)value);
    std::string out;
    const int n = (int)strlen(raw);
    for (int i = 0; i < n; ++i) {
        if (i > 0 && (n - i) % 3 == 0) out += ',';
        out += raw[i];
    }
    return out;
}

void Notice(const char* text, int type = 2) { UIChatLogWindow_AddText("", text, type); }

int TextWidth(const std::string& text)
{
    if (text.empty()) return 0;
    SIZE size{};
    gFont.MeasureText(gFont.GetTextDC(), text.data(), (int)text.size(), &size);
    return (int)(size.cx / gWindow.GetScreenRateX());
}

void Text(int x, int y, const char* text, DWORD color, DWORD back = 0)
{
    m_dwTextColor = color;
    m_dwBackColor = back;
    RenderText(x, y, const_cast<char*>(text), 0, 0, nullptr);
}

void TextCentered(int x, int y, int width, const char* text, DWORD color, DWORD back = 0)
{
    m_dwTextColor = color;
    m_dwBackColor = back;
    RenderText(x, y, const_cast<char*>(text), (int)(width * gWindow.GetWidth() / 640), 1, nullptr);
}

void Fill(float x, float y, float w, float h, float r, float g, float b, float a)
{
    EnableAlphaTest(true);
    Gfx::Color4f(r, g, b, a);
    GL_DrawRect(x, y, w, h);
    Gfx::Color4f(1.0f, 1.0f, 1.0f, 1.0f);
}

// El ítem de una celda de la grilla (la celda primaria guarda x/y del ítem).
const ITEM* CellItem(const BYTE* pool, int cell)
{
    if (cell < 0 || cell >= Slots) return nullptr;
    const ITEM* item = (const ITEM*)pool + cell;
    return item->Type == -1 ? nullptr : item;
}

int PrimaryCell(const ITEM* item) { return item->x + GridW * item->y; }

const char* ItemName(const ITEM& item)
{
    const ITEM_ATTRIBUTE* attr = (const ITEM_ATTRIBUTE*)ItemAttribute_Base();
    if (!attr || item.Type < 0 || item.Type >= ITEM_MAX_EX) return "";
    return attr[item.Type].Name;
}

bool Blocked()
{
    return TradeOpened || ShopOpened || WarehouseOpened || ChaosMixOpened || EventWindowOpened ||
           GuildCreatorOpened || (GoldenArcherOpenType != 0 && GoldenArcherOpenType != 3) ||
           ServerDivisionOpened;
}

void Show(Mode mode)
{
    // La tienda va donde va el personaje o el party: los cierra (y la ventana
    // de comandos, como FUN_00548490 del 0.98.10).
    CommandWindow::Close();
    CharacterOpened = 0;
    PartyOpened = 0;
    InventoryOpened = 1;
    PersonalShopOpened = 1;
    s_Mode = mode;
    if (mode == Mode::Own) s_EditTitle = Title();
}

void Hide()
{
    PersonalShopOpened = 0;
    s_Mode = Mode::None;
    s_Dialog = Dialog::None;
    s_Input.clear();
}

bool CanOpen(bool notify)
{
    if (HeroLevel() < MinLevel) {
        if (notify) {
            char text[128];
            snprintf(text, sizeof(text), T(ClientTextId::PShopLevel), MinLevel);
            Notice(text);
        }
        return false;
    }
    if (Blocked()) {
        if (notify) Notice(T(ClientTextId::PShopCantOpen));
        return false;
    }
    return true;
}

void OpenOwn()
{
    if (!CanOpen(true)) return;
    if (s_Mode == Mode::View) SendLeave();
    Show(Mode::Own);
    PlayBuffer(25, 0, 0);
}

// ── Diálogos ────────────────────────────────────────────────────────────────

void OpenDialog(Dialog dialog)
{
    s_Dialog = dialog;
    s_Input.clear();
    if (dialog == Dialog::Title) s_Input = s_EditTitle;
}

void CloseDialog()
{
    s_Dialog = Dialog::None;
    s_Input.clear();
}

bool ValidTitle(const std::string& title)
{
    // El 0.98.10 rechaza dos espacios seguidos y las palabras filtradas.  El
    // filtro del chat no está en este cliente: lo aplica el server.
    if (title.empty() || title.find("  ") != std::string::npos) return false;
    for (char c : title) if (c != ' ') return true;
    return false;
}

void SendPrice(int cell, DWORD price)
{
    // Con la tienda abierta el server no deja cambiar precios: primero se cierra.
    if (IsOpen()) SendClose();
    SendSetPrice(cell, price);
}

void ConfirmDialog()
{
    const Dialog dialog = s_Dialog;
    PlayBuffer(25, 0, 0);
    switch (dialog) {
    case Dialog::Title:
        if (!ValidTitle(s_Input)) {
            Notice(T(ClientTextId::PShopInvalidTitle));
            return;
        }
        s_EditTitle = s_Input;
        CloseDialog();
        break;
    case Dialog::Price: {
        const unsigned long long typed = s_Input.empty() ? 0 : strtoull(s_Input.c_str(), nullptr, 10);
        if (typed == 0) return;
        if (typed > MaxPrice) {
            char text[128];
            snprintf(text, sizeof(text), T(ClientTextId::PShopPriceTooHigh), GroupDigits(MaxPrice).c_str());
            Notice(text);
            return;
        }
        s_DialogPrice = (DWORD)typed;
        // Más barato que lo que paga el NPC: se confirma, como el 0.98.10.
        const int npc = ItemValue(&s_DialogItem, 1);
        if (npc > 0 && s_DialogPrice < (DWORD)npc) {
            s_Dialog = Dialog::PriceConfirm;
            return;
        }
        SendPrice(s_DialogCell, s_DialogPrice);
        CloseDialog();
        break;
    }
    case Dialog::PriceConfirm:
        SendPrice(s_DialogCell, s_DialogPrice);
        CloseDialog();
        break;
    case Dialog::OpenConfirm:
        SendOpen(s_PendingTitle.c_str());
        CloseDialog();
        break;
    case Dialog::Buy:
        SendBuy(s_DialogCell);
        CloseDialog();
        break;
    default:
        break;
    }
}

void CancelDialog()
{
    PlayBuffer(25, 0, 0);
    // "No" al precio barato vuelve a pedirlo.
    if (s_Dialog == Dialog::PriceConfirm) {
        s_Dialog = Dialog::Price;
        s_Input.clear();
        return;
    }
    CloseDialog();
}

// DESVIACION: en el 0.98.10 el botón va en InvX+76; acá el de reparar ocupa
// InvX+60..84, así que va a continuación.
int InventoryButtonX() { return (int)InventoryStartX + 88; }
int InventoryButtonY() { return (int)InventoryStartY + 395; }
bool InventoryButtonShown() { return InventoryOpened && HeroLevel() >= MinLevel && !Blocked(); }

bool IsInputDialog() { return s_Dialog == Dialog::Title || s_Dialog == Dialog::Price; }
bool HasItemDialog() { return s_Dialog == Dialog::PriceConfirm || s_Dialog == Dialog::Buy; }

// Geometría de los diálogos del 0.98.10 (§4.2 y §6.2 de la especificación).
struct ButtonRect { int x, y, w, h; };
ButtonRect OkButton() { return HasItemDialog() ? ButtonRect{234, 190, 70, 21} : ButtonRect{255, 160, 52, 16}; }
ButtonRect CancelButton() { return HasItemDialog() ? ButtonRect{333, 190, 70, 21} : ButtonRect{330, 160, 52, 16}; }
int DialogBottom() { return HasItemDialog() ? 230 : 190; }

void DrawButton(int tex, const ButtonRect& r)
{
    const bool hover = Inside(r.x, r.y, r.w, r.h);
    EnableAlphaTest(true);
    const float tint = hover ? 1.0f : 0.85f;
    Gfx::Color4f(tint, tint, tint, 1.0f);
    // ok.jpg / cancel.jpg: 70x21 en una textura de 128x32.
    GL_DrawTexture(tex, (float)r.x, (float)r.y, (float)r.w, (float)r.h, 0.0f, 0.0f, 0.546875f, 0.65625f, 1, 1);
    Gfx::Color4f(1.0f, 1.0f, 1.0f, 1.0f);
}

// ── Botones de la ventana ───────────────────────────────────────────────────

struct WindowButtons { ButtonRect open, close, title; };
WindowButtons Buttons()
{
    const int x = WX();
    return { {x + 30, 396, 56, 24}, {x + 105, 396, 56, 24}, {x + 20, 65, 150, 24} };
}

void ClickOpen()
{
    if (!ValidTitle(s_EditTitle) || !AllPriced()) {
        Notice(T(ClientTextId::PShopNotReady));
        return;
    }
    s_PendingTitle = s_EditTitle;
    if (IsOpen()) {
        // Aplicar: cambia el título.  El server cierra y vuelve a abrir.
        SendOpen(s_PendingTitle.c_str());
        PlayBuffer(25, 0, 0);
        return;
    }
    OpenDialog(Dialog::OpenConfirm);
}

void OnResult(int sub, int result)
{
    switch (sub) {
    case 0x01:
        if (result != 1) Notice(T(ClientTextId::PShopPriceFailed));
        break;
    case 0x02:
        if (result == 2) {
            char text[128];
            snprintf(text, sizeof(text), T(ClientTextId::PShopLevel), MinLevel);
            Notice(text);
        } else if (result != 1) {
            Notice(T(ClientTextId::PShopCantOpen));
        }
        break;
    case 0x05:
        if (result != 1) Notice(T(ClientTextId::PShopNotOpen));
        break;
    case 0x06:
        if (s_Dialog == Dialog::Buy) CloseDialog();
        switch (result) {
        case 1: PlayBuffer(29, 0, 0); break;
        case 3: Notice(T(ClientTextId::PShopNotOpen)); break;
        case 4: Notice(T(ClientTextId::PShopBusy)); break;
        case 7: Notice(T(ClientTextId::PShopNoZen)); break;
        case 8: Notice(T(ClientTextId::PShopInventoryFull)); break;
        default: Notice(T(ClientTextId::PShopItemGone)); break;
        }
        break;
    case 0x12:
        Notice(T(ClientTextId::PShopOwnerClosed));
        break;
    default:
        break;
    }
}

void OnSold(int cell, const char* buyer)
{
    (void)cell;
    char text[160];
    snprintf(text, sizeof(text), T(ClientTextId::PShopSold), buyer);
    Notice(text, 1);
}

void OnViewOpened()
{
    if (Blocked()) {
        SendLeave();
        Notice(T(ClientTextId::PShopCantOpen));
        return;
    }
    CloseDialog();
    Show(Mode::View);
    PlayBuffer(25, 0, 0);
}

void OnViewClosed()
{
    if (s_Mode != Mode::View) return;
    if (s_Dialog == Dialog::Buy) CloseDialog();
    Hide();
}

void InstallCallbacks()
{
    static bool installed = false;
    if (installed) return;
    installed = true;
    Callbacks callbacks;
    callbacks.onResult = OnResult;
    callbacks.onSold = OnSold;
    callbacks.onViewOpened = OnViewOpened;
    callbacks.onViewClosed = OnViewClosed;
    SetCallbacks(callbacks);
}

// Los carteles: "[Tienda] nombre" y el título partido en una o dos líneas.
void WrapTitle(const std::string& title, int width, std::string& first, std::string& second)
{
    first = title;
    second.clear();
    if (TextWidth(title) <= width) return;
    size_t cut = 0;
    while (cut < title.size()) {
        const size_t next = TextEngine::NextCluster(title, cut);
        if (TextWidth(title.substr(0, next)) > width) break;
        cut = next;
    }
    const size_t space = title.rfind(' ', cut);
    if (space != std::string::npos && space > cut / 2) cut = space;
    first = title.substr(0, cut);
    second = title.substr(cut);
    while (!second.empty() && second[0] == ' ') second.erase(0, 1);
}

} // namespace

// ── API ─────────────────────────────────────────────────────────────────────

void Toggle()
{
    InstallCallbacks();
    if (IsVisible()) {
        Close();
        PlayBuffer(25, 0, 0);
        return;
    }
    OpenOwn();
}

void OpenOwnFromCommand()
{
    InstallCallbacks();
    if (s_Mode == Mode::Own) return;
    OpenOwn();
}

void RequestView(int key, const char* name)
{
    InstallCallbacks();
    if (key < 0 || key == (int)HeroKey) return;
    if (HeroLevel() < MinLevel) {
        char text[128];
        snprintf(text, sizeof(text), T(ClientTextId::PShopLevel), MinLevel);
        Notice(text);
        return;
    }
    if (s_Mode == Mode::View && ViewKey() == key) return;
    if (s_Mode == Mode::View) SendLeave();
    SendView(key, name);
}

void Close()
{
    if (s_Mode == Mode::View) SendLeave();
    Hide();
}

void Reset()
{
    InstallCallbacks();
    Hide();
    s_EditTitle.clear();
    s_PendingTitle.clear();
    s_SignRects.clear();
}

bool IsVisible() { return PersonalShopOpened != 0 && s_Mode != Mode::None; }
bool IsViewing() { return IsVisible() && s_Mode == Mode::View; }
BYTE* GridPool() { return IsViewing() ? OffsetPShopViewItems : OffsetPShopItems; }
int OriginX() { return WX(); }

bool HasTextFocus() { return s_Dialog != Dialog::None; }
bool HasModalDialog() { return s_Dialog != Dialog::None && s_Dialog != Dialog::Title; }

namespace { bool s_DrawingDialogItem = false; }

bool HidesItemAt(float x, float y, float w, float h)
{
    if (s_DrawingDialogItem || !HasModalDialog()) return false;
    const float left = 213.0f, right = 426.0f, top = 100.0f, bottom = (float)DialogBottom();
    return x < right && x + w > left && y < bottom && y + h > top;
}

bool OnChar(int character)
{
    if (s_Dialog == Dialog::None) return false;
    if (character == 13) { ConfirmDialog(); return true; }
    if (character == 27) { CancelDialog(); return true; }
    if (!IsInputDialog()) return true;
    if (character == 8) {
        if (!s_Input.empty()) s_Input.erase(TextEngine::PreviousCluster(s_Input, s_Input.size()));
        return true;
    }
    if (s_Dialog == Dialog::Price) {
        if (character >= '0' && character <= '9' && s_Input.size() < 9) s_Input.push_back((char)character);
        return true;
    }
    if (character >= 32 && character != 127) {
        std::string add;
        TextEngine::Append(add, (char32_t)character);
        if ((int)(s_Input.size() + add.size()) <= TitleSize - 1) s_Input += add;
    }
    return true;
}

bool Contains(int x, int y)
{
    if (s_Dialog != Dialog::None && s_Dialog != Dialog::Title) return true;   // modal
    for (const SignRect& sign : s_SignRects) {
        if (Ui::Rect{sign.x, sign.y, sign.w, sign.h}.Contains(x, y)) return true;
    }
    return false;
}

void UpdateMouse()
{
    InstallCallbacks();
    if (!Hero) return;

    if (s_Dialog == Dialog::Title) {
        // El nombre se escribe en la caja de la ventana (0.98.10): un click
        // fuera la cierra, guardando el nombre si es válido, y sigue de largo
        // (p. ej. al botón Abrir).
        if (IsClickPushed()) {
            const ButtonRect box = Buttons().title;
            if (Inside(box.x, box.y, box.w, box.h)) {
                MouseLButtonPush = 0;
                return;
            }
            if (ValidTitle(s_Input)) s_EditTitle = s_Input;
            CloseDialog();
        }
    }

    if (s_Dialog != Dialog::None && s_Dialog != Dialog::Title) {
        // Modal: ningún click pasa al resto.
        if (IsClickPushed()) {
            const ButtonRect ok = OkButton(), cancel = CancelButton();
            if (Inside(ok.x, ok.y, ok.w, ok.h)) ConfirmDialog();
            else if (Inside(cancel.x, cancel.y, cancel.w, cancel.h)) CancelDialog();
        }
        MouseLButtonPush = 0;
        MouseRButtonPush = 0;
        return;
    }

    // Los carteles se dibujan sobre el mundo: el click es de ellos.
    if (IsClickPushed()) {
        for (const SignRect& sign : s_SignRects) {
            if (!Ui::Rect{sign.x, sign.y, sign.w, sign.h}.Contains((int)MouseX, (int)MouseY)) continue;
            MouseLButtonPush = 0;
            if (sign.key != (int)HeroKey) RequestView(sign.key, sign.name.c_str());
            return;
        }
    }

    if (IsClickPushed() && InventoryButtonShown() &&
        Inside(InventoryButtonX(), InventoryButtonY(), 24, 24)) {
        MouseLButtonPush = 0;
        Toggle();
        return;
    }

    if (!IsVisible() || s_Mode != Mode::Own || !IsClickPushed()) return;
    const WindowButtons b = Buttons();
    if (Inside(b.open.x, b.open.y, b.open.w, b.open.h)) {
        MouseLButtonPush = 0;
        ClickOpen();
    } else if (Inside(b.close.x, b.close.y, b.close.w, b.close.h)) {
        MouseLButtonPush = 0;
        if (IsOpen()) { SendClose(); PlayBuffer(25, 0, 0); }
    } else if (Inside(b.title.x, b.title.y, b.title.w, b.title.h)) {
        MouseLButtonPush = 0;
        OpenDialog(Dialog::Title);
    }
}

void GridHitTest()
{
    if (!IsVisible()) return;
    const int x = WX();
    if ((int)MouseX >= x && (int)MouseX < x + Width && (int)MouseY >= 0 && (int)MouseY < Height)
        MouseOnWindow = 1;
    InventoryGrid_Tick((char*)(uintptr_t)(x + GridX), GridY, (short*)GridPool(), GridW, GridH, '\0');
}

void AskPrice(int cell)
{
    const ITEM* item = CellItem(OffsetPShopItems, cell);
    if (!item || s_Mode != Mode::Own) return;
    s_DialogCell = PrimaryCell(item);
    s_DialogItem = *item;
    OpenDialog(Dialog::Price);
}

void AskBuy(int cell)
{
    const ITEM* item = CellItem(OffsetPShopViewItems, cell);
    if (!item || !IsViewing()) return;
    s_DialogCell = PrimaryCell(item);
    s_DialogItem = *item;
    s_DialogPrice = ViewPrice(s_DialogCell);
    if (s_DialogPrice == 0) return;
    OpenDialog(Dialog::Buy);
}

void BeforeMove(const BYTE* sourcePool, const BYTE* targetPool)
{
    if ((sourcePool == OffsetPShopItems || targetPool == OffsetPShopItems) && IsOpen()) SendClose();
}

void OnMoveConfirmed(const BYTE* sourcePool, int sourceCell, const BYTE* targetPool, int targetCell)
{
    const bool fromShop = sourcePool == OffsetPShopItems;
    const bool toShop = targetPool == OffsetPShopItems;
    if (fromShop && toShop) {
        MoveOwnPrice(sourceCell, targetCell);
    } else if (fromShop) {
        ForgetOwnPrice(sourceCell);
    } else if (toShop) {
        // Entra sin precio (el server se lo borra): se pide en el momento.
        ForgetOwnPrice(targetCell);
        if (IsVisible() && s_Mode == Mode::Own && s_Dialog == Dialog::None) AskPrice(targetCell);
    }
}

bool TooltipPrice(const void* item, char* text, int size, bool* red)
{
    const BYTE* p = (const BYTE*)item;
    const BYTE* pool = nullptr;
    if (p >= OffsetPShopItems && p < OffsetPShopItems + Slots * sizeof(ITEM)) pool = OffsetPShopItems;
    else if (p >= OffsetPShopViewItems && p < OffsetPShopViewItems + Slots * sizeof(ITEM)) pool = OffsetPShopViewItems;
    if (!pool || !IsVisible()) return false;
    const int cell = PrimaryCell((const ITEM*)item);
    const DWORD price = pool == OffsetPShopItems ? Price(cell) : ViewPrice(cell);
    if (price == 0) {
        snprintf(text, size, "%s", T(ClientTextId::PShopNoPrice));
        *red = true;
        return true;
    }
    snprintf(text, size, T(ClientTextId::PShopSellPrice), GroupDigits(price).c_str());
    *red = pool == OffsetPShopViewItems && HeroZen() < price;
    return true;
}

// ── Render ──────────────────────────────────────────────────────────────────

void Render()
{
    if (!IsVisible()) return;
    LoadTextures();
    const int x = WX(), y = 0;

    Gfx::Color3f(1.0f, 1.0f, 1.0f);
    EnableAlphaTest(true);
    RenderInventoryInterface(x, y, 0);
    RenderItemsBoxes((float)(x + GridX), (float)(y + GridY), (intptr_t)GridPool(), GridW, GridH);
    Gfx::Color3f(1.0f, 1.0f, 1.0f);

    gFont.SelectFont(gFont.GetTextDC(), gFont.GetFont(FONT_BOLD));
    TextCentered(x + 35, y + 12, 120, T(ClientTextId::PShopTitle), kTitle, kTitleBack);
    gFont.SelectFont(gFont.GetTextDC(), gFont.GetFont(FONT_NORMAL));

    const bool own = s_Mode == Mode::Own;
    if (own) {
        // Estado: rojo "En preparación", verde "Abierta".
        if (IsOpen()) Fill((float)(x + 20), (float)(y + 48), 150.0f, 14.0f, 0.1f, 0.8f, 0.1f, 0.6f);
        else Fill((float)(x + 20), (float)(y + 48), 150.0f, 14.0f, 0.6f, 0.0f, 0.0f, 0.8f);
        GL_ResetState();
        EnableAlphaTest(true);
        TextCentered(x + 20, y + 50, 150, T(IsOpen() ? ClientTextId::PShopOpened : ClientTextId::PShopPreparing),
                     IsOpen() ? 0xBE000000u : 0xFFFFFFFFu);
    }

    // Caja del nombre de la tienda (Item_Money.jpg).
    Gfx::Color3f(1.0f, 1.0f, 1.0f);
    GL_DrawTexture(271, (float)(x + 20), (float)(y + 65), 150.0f, 24.0f, 0.0f, 0.0f, 0.8828125f, 0.5625f, 1, 1);
    if (own && s_Dialog == Dialog::Title) {
        std::string shown = s_Input;
        while (!shown.empty() && TextWidth(shown) > 140) shown.erase(0, TextEngine::NextCluster(shown, 0));
        if ((Platform::GetTimer().Ticks() / 500) % 2 == 0) shown += "_";
        TextCentered(x + 20, y + 72, 150, shown.c_str(), kShopName);
    } else {
        const std::string shopName = own ? s_EditTitle : std::string(ViewTitle());
        if (shopName.empty() && own) TextCentered(x + 20, y + 72, 150, T(ClientTextId::PShopTitlePlaceholder), kButtonOff);
        else TextCentered(x + 20, y + 72, 150, shopName.c_str(), kShopName);
    }

    // Aviso que parpadea, y sus líneas.
    const float blink = 0.6f + 0.4f * std::sin(Platform::GetTimer().Ticks() * 0.005f);
    const BYTE level = (BYTE)(blink * 255.0f);
    const DWORD warn = 0xFF000000u | ((DWORD)level << 8) | (DWORD)level;   // amarillo que late
    Text(x + 30, y + 230, T(ClientTextId::PShopWarning), warn, kTitleBack);
    const ClientTextId lines[] = {
        own ? ClientTextId::PShopWarnOwn1 : ClientTextId::PShopWarnView1,
        ClientTextId::PShopWarn2,
        ClientTextId::PShopWarn3,
        own ? ClientTextId::PShopWarnOwn4 : ClientTextId::PShopWarnView4,
        own ? ClientTextId::PShopWarnOwn5 : ClientTextId::PShopWarnView5,
    };
    for (int i = 0; i < 5; ++i) Text(x + 30, y + 245 + 15 * i, T(lines[i]), kWarn);
    Text(x + 30, y + 330, T(ClientTextId::PShopZenOnly1), warn);
    Text(x + 30, y + 345, T(ClientTextId::PShopZenOnly2), warn);

    if (own) {
        const WindowButtons b = Buttons();
        EnableAlphaTest(true);
        Gfx::Color3f(1.0f, 1.0f, 1.0f);
        if (s_TexButton >= 0) {
            GL_DrawTexture(s_TexButton, (float)b.open.x, (float)b.open.y, 56.0f, 24.0f, 0.0f, 0.0f, 0.875f, 0.75f, 1, 1);
            GL_DrawTexture(s_TexButton, (float)b.close.x, (float)b.close.y, 56.0f, 24.0f, 0.0f, 0.0f, 0.875f, 0.75f, 1, 1);
        }
        TextCentered(b.open.x + 2, b.open.y + 7, 52,
                     T(IsOpen() ? ClientTextId::PShopApplyButton : ClientTextId::PShopOpenButton), kButtonText);
        TextCentered(b.close.x + 2, b.close.y + 7, 52, T(ClientTextId::PShopCloseButton),
                     IsOpen() ? kButtonText : kButtonOff);
    }
    m_dwBackColor = 0;
    Gfx::Color3f(1.0f, 1.0f, 1.0f);
}

void RenderDialog()
{
    if (s_Dialog == Dialog::None || s_Dialog == Dialog::Title) return;
    Gfx::Color3f(1.0f, 1.0f, 1.0f);
    EnableAlphaTest(true);
    const int bottom = DialogBottom();
    GL_DrawTexture(252, 213.0f, 100.0f, 213.0f, 5.0f, 0.0f, 0.0f, 0.83203125f, 0.625f, 1, 1);
    // El fondo va en tramos de 40; el último se recorta para no pasarse del
    // borde inferior.
    for (int y = 105; y < bottom; y += 40) {
        const int h = (bottom - y < 40) ? bottom - y : 40;
        GL_DrawTexture(251, 213.0f, (float)y, 213.0f, (float)h, 0.0f, 0.0f, 0.83203125f, 0.625f * h / 40.0f, 1, 1);
    }
    GL_DrawTexture(252, 213.0f, (float)bottom, 213.0f, 5.0f, 0.0f, 0.0f, 0.83203125f, 0.625f, 1, 1);

    gFont.SelectFont(gFont.GetTextDC(), gFont.GetFont(FONT_NORMAL));
    char line[160];
    switch (s_Dialog) {
    case Dialog::Title:
    case Dialog::Price: {
        const bool price = s_Dialog == Dialog::Price;
        TextCentered(213, 115, 213, T(price ? ClientTextId::PShopEnterPrice : ClientTextId::PShopEnterTitle), kTitle);
        const int fx = price ? 293 : 253, fw = price ? 60 : 133;
        Fill((float)fx, 136.0f, (float)fw, 14.0f, 0.0f, 0.0f, 0.0f, 1.0f);
        GL_ResetState();
        EnableAlphaTest(true);
        if (price) TextCentered(248, 138, 50, T(ClientTextId::PShopZen), kWarn, 0xFF282828u);
        std::string shown = s_Input;
        while (!shown.empty() && TextWidth(shown) > fw - 8) shown.erase(0, TextEngine::NextCluster(shown, 0));
        if ((Platform::GetTimer().Ticks() / 500) % 2 == 0) shown += "_";
        Text(fx + 3, 138, shown.c_str(), 0xFFFFFFFFu);
        break;
    }
    case Dialog::OpenConfirm:
        TextCentered(213, 125, 213, T(ClientTextId::PShopOpenPrompt), kTitle);
        break;
    case Dialog::PriceConfirm:
        snprintf(line, sizeof(line), T(ClientTextId::PShopSellPrice), GroupDigits(s_DialogPrice).c_str());
        TextCentered(290, 130, 130, line, kDialogText);
        TextCentered(290, 148, 130, T(ClientTextId::PShopPriceConfirm), kDialogText);
        break;
    case Dialog::Buy:
        snprintf(line, sizeof(line), "( %s )", ItemName(s_DialogItem));
        TextCentered(290, 130, 130, line, kDialogText);
        snprintf(line, sizeof(line), T(ClientTextId::PShopSellPrice), GroupDigits(s_DialogPrice).c_str());
        TextCentered(290, 148, 130, line, HeroZen() < s_DialogPrice ? 0xFF3C3CFFu : kDialogText);
        TextCentered(290, 166, 130, T(ClientTextId::PShopBuyPrompt), kDialogText);
        break;
    default:
        break;
    }
    m_dwBackColor = 0;
    DrawButton(241, OkButton());
    DrawButton(243, CancelButton());
}

void Render3D()
{
    if (!HasItemDialog() || s_DialogItem.Type < 0) return;
    s_DrawingDialogItem = true;
    RenderItem3D(245.0f, 115.0f, 40.0f, 60.0f, s_DialogItem.Type, s_DialogItem.Level, s_DialogItem.Option1, 0, false);
    s_DrawingDialogItem = false;
}

void RenderInventoryButton()
{
    // Sólo desde nivel 6 y sin otra ventana del inventario abierta.
    if (!InventoryButtonShown()) return;
    LoadTextures();
    const int tex = IsVisible() ? s_TexShopOn : s_TexShop;
    if (tex < 0) return;
    const float bx = (float)InventoryButtonX(), by = (float)InventoryButtonY();
    Gfx::Color3f(1.0f, 1.0f, 1.0f);
    EnableAlphaTest(true);
    GL_DrawTexture(tex, bx, by, 24.0f, 24.0f, 0.0f, 0.0f, 0.75f, 0.75f, 1, 1);
    if ((int)MouseX >= (int)bx && (int)MouseX < (int)bx + 24 && (int)MouseY >= (int)by && (int)MouseY < (int)by + 24) {
        gFont.SelectFont(gFont.GetTextDC(), gFont.GetFont(FONT_NORMAL));
        m_dwTextColor = 0xFFFFFFFFu;
        m_dwBackColor = 0xFF000000u;
        RenderTipText((int)bx, (int)by - 13,
                      const_cast<char*>(T(IsVisible() ? ClientTextId::PShopButtonClose : ClientTextId::PShopButtonOpen)));
        m_dwBackColor = 0;
    }
}

// Los carteles van donde va la burbuja del personaje (RenderBooleans: arriba de
// la cabeza, sy - 36) y con su misma letra, como en el 0.98.10:
//   - sin mensaje: "[Tienda] nombre" y abajo el título, en hasta dos renglones;
//   - con un mensaje o el nombre a la vista: un renglón "[Tienda] título" pegado
//     arriba de la burbuja.
void SetSignsVisible(bool visible)
{
    s_SignsVisible = visible;
    if (!visible) s_SignRects.clear();
}

void RenderSigns()
{
    s_SignRects.clear();
    if (!s_SignsVisible || !Hero || !CharactersClient) return;
    gFont.SelectFont(gFont.GetTextDC(), gFont.GetFont(FONT_NORMAL));
    const std::string prefix = T(ClientTextId::PShopSignPrefix);
    const int rowH = (std::max)(1, 480 * gFont.GetHeight() / (int)gWindow.GetHeight());
    const CHARACTER* chars = (const CHARACTER*)(uintptr_t)CharactersClient;
    const CHAT* chats = AsChat((const void*)DAT_07e016f8);
    const int chatCount = (int)(sizeof(DAT_07e016f8) / sizeof(CHAT));

    for (int i = 0; i < 400; ++i) {
        const CHARACTER& c = chars[i];
        if (!c.Object.Live || !c.Object.Visible || c.Object.Kind != 1) continue;
        const char* title = Sign((int)c.Key);
        if (!title || !*title) continue;

        // La burbuja activa del personaje, si tiene (ya ubicada por la pasada 1).
        const CHAT* bubble = nullptr;
        for (int n = 0; n < chatCount; ++n) {
            const CHAT& chat = chats[n];
            if (chat.Owner == &c && (chat.IDLifeTime > 0 || chat.LifeTime[0] > 0)) { bubble = &chat; break; }
        }

        const std::string name = EntityName::Get(&c);
        int x = 0, y = 0, w = 0, h = 0;
        if (bubble) {
            // Un renglón arriba de la burbuja: el título cortado al ancho de ella.
            const int bw = 640 * bubble->Width / (int)gWindow.GetWidth();
            const int bh = 480 * bubble->Height / (int)gWindow.GetHeight();
            std::string head = prefix + title;
            const int maxW = (std::max)(bw, TextWidth(prefix + name));
            while (head.size() > prefix.size() && TextWidth(head) > maxW)
                head.erase(TextEngine::PreviousCluster(head, head.size()));
            w = (std::max)(bw, TextWidth(head) + 4);
            x = bubble->x;
            y = bubble->y - rowH;
            h = rowH + bh;
            Fill((float)x, (float)y, (float)w, (float)rowH, 0x6C / 255.0f, 0x39 / 255.0f, 0x29 / 255.0f, 0xC8 / 255.0f);
            GL_ResetState();
            EnableAlphaTest(true);
            Text(x + 2, y, head.substr(0, prefix.size()).c_str(), kSignPrefix);
            Text(x + 2 + TextWidth(prefix), y, head.substr(prefix.size()).c_str(), kSignName);
        } else {
            float headPos[3] = { c.Object.Position[0], c.Object.Position[1],
                                 c.Object.Position[2] + c.Object.BoundingBoxMax[2] + 60.0f };
            int sx = 0, sy = 0;
            Camera_ProjectWorldToScreen(headPos, &sx, &sy);
            if (sx < -200 || sx > 840 || sy < 0 || sy > 480) continue;

            std::string first, second;
            WrapTitle(title, 110, first, second);
            const int rows = second.empty() ? 2 : 3;
            w = (std::max)((std::max)(TextWidth(prefix + name), TextWidth(first)), TextWidth(second)) + 4;
            h = rows * rowH;
            x = sx - w / 2;
            y = sy - 36;
            Fill((float)x, (float)y, (float)w, (float)rowH, 0x6C / 255.0f, 0x39 / 255.0f, 0x29 / 255.0f, 0xC8 / 255.0f);
            Fill((float)x, (float)(y + rowH), (float)w, (float)((rows - 1) * rowH),
                 0x50 / 255.0f, 0x32 / 255.0f, 0x14 / 255.0f, 0x96 / 255.0f);
            GL_ResetState();
            EnableAlphaTest(true);
            Text(x + 2, y, prefix.c_str(), kSignPrefix);
            Text(x + 2 + TextWidth(prefix), y, name.c_str(), kSignName);
            TextCentered(x, y + rowH, w, first.c_str(), kSignTitle);
            if (!second.empty()) TextCentered(x, y + 2 * rowH, w, second.c_str(), kSignTitle);
        }

        s_SignRects.push_back({x, y, w, h, (int)c.Key, name});
    }
    m_dwBackColor = 0;
}

} // namespace PersonalShopWindow

#endif
