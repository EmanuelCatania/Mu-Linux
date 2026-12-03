#include "stdafx.h"
#include "ui/ChaosGuide.h"
#include "ui/ChaosStation.h"
#include "ui/UIState.h"
#include "net/NetText.h"
#include "render/Gfx.h"
#include "platform/Text.h"
#include "app/core/Font.h"
#include "app/core/Window.h"
#include "assets/text/ClientText.h"
#include "assets/data/ContentCatalog.h"
#include "game/item/ItemGlow.h"
#include "game/item/ItemDefines.h"
#include "globals.h"
#include "functions.h"

#include <algorithm>
#include <cstring>
#include <string>
#include <vector>

namespace ChaosGuide {
namespace {

struct Ingredient {
    int type = -1;
    int count = 1;
    int minLevel = 0;
    int maxLevel = 15;
};

struct Recipe {
    int kind = 0;           // eChaosRecipeKind del server
    int glow = 0;
    int rate = 0;
    int menu = 0;           // botón del selector del NPC (1 o 2); 0 = en todos
    std::string name;
    std::vector<Ingredient> ingredients;
    int resultType = -1;
    int resultLevel = 0;
};

constexpr int kCreate = 0, kDye = 2, kUndye = 3;   // ChaosRecipes.h: eChaosRecipeKind

// El panel usa el marco de las ventanas de 190x433 (RenderInventoryInterface).
constexpr int Width = 190, Height = 433;
constexpr int TitleY = 12;
constexpr int RowsY = 44, RowStep = 42, RowsPerPage = 8;
constexpr int IconX = 15, IconSize = 20, SignWidth = 14;
constexpr int MaxIcons = 3;                     // ingredientes por fila; el resto, "..."
constexpr int CloseX = 25, FooterY = 395;       // como la X de la ventana de quest
constexpr int PrevX = 80, PageX = 105, NextX = 145, ArrowWidth = 24;
// El botón "Recetas" del panel del chaos box, debajo del de mezclar.
constexpr int ButtonX = 35, ButtonY = 345, ButtonWidth = 120, ButtonHeight = 22;

// Todas las del NPC, y las del botón con el que se abrió el chaos box.
std::vector<Recipe> s_All;
std::vector<Recipe> s_Recipes;
int s_FilteredFor = -2;     // ChaosStation::Selected() de s_Recipes; -2 = sin armar
bool s_Open = false;
int s_Page = 0;

void Refresh()
{
    const int selected = ChaosStation::Active() ? ChaosStation::Selected() : -1;
    if (selected == s_FilteredFor) return;
    s_FilteredFor = selected;
    s_Recipes.clear();
    for (const Recipe& r : s_All)
        if (r.menu == 0 || r.menu == selected + 1) s_Recipes.push_back(r);
    s_Page = 0;
}

int ItemType(int section, int index)
{
    if (section < 0 || section >= ITEM_MAX_SECTION || index < 0) return -1;
    if (index < ITEM_MAX_TYPE_VANILLA) return section * ITEM_MAX_TYPE_VANILLA + index;
    if (index - ITEM_MAX_TYPE_VANILLA >= ITEM_MAX_EX_PER_SECTION) return -1;
    return ITEM_MAX_VANILLA + section * ITEM_MAX_EX_PER_SECTION + (index - ITEM_MAX_TYPE_VANILLA);
}

int PanelX() { return gWindow.PanelOrigin(Ui::ChaosGuide); }
int ChaosX() { return gWindow.PanelOrigin(Ui::Chaos); }

bool Inside(int x, int y, int w, int h)
{
    return Ui::Rect{x, y, w, h}.Contains((int)MouseX, (int)MouseY);
}

int Pages() { return ((int)s_Recipes.size() + RowsPerPage - 1) / RowsPerPage; }

int RowsOnPage()
{
    const int first = s_Page * RowsPerPage;
    return (std::max)(0, (std::min)(RowsPerPage, (int)s_Recipes.size() - first));
}

// Texto centrado en un ancho lógico (igual que el menú M).
void Centered(int x, int y, const char* text, int width)
{
    RenderText(x, y, const_cast<char*>(text), (int)(width * gWindow.GetWidth() / 640), 1, nullptr);
}

void Left(int x, int y, const char* text)
{
    RenderText(x, y, const_cast<char*>(text), 0, 0, nullptr);
}

// Un ícono de la fila: el ítem y dónde va.
struct Icon {
    int x;
    int type;
    int level;
    int count;
};

// Ingredientes, "+", "=" y el resultado (o el color, en un teñido).  Devuelve
// cuántos íconos hay y deja en `signs` los x de los signos.
int Layout(const Recipe& r, Icon* icons, int* plusX, int& plusCount, int& equalsX, bool& more)
{
    int n = 0, x = IconX;
    plusCount = 0;
    equalsX = -1;
    const int shown = (std::min)((int)r.ingredients.size(), MaxIcons);
    more = (int)r.ingredients.size() > MaxIcons;
    for (int i = 0; i < shown; ++i) {
        const Ingredient& ing = r.ingredients[i];
        if (i > 0) { plusX[plusCount++] = x; x += SignWidth; }
        icons[n++] = {x, ing.type, ing.minLevel, ing.count};
        x += IconSize;
    }
    if (more) x += SignWidth;                       // el "..."
    if (r.kind == kCreate || r.kind == kDye) {
        equalsX = x;
        x += SignWidth;
        if (r.kind == kCreate && r.resultType >= 0) icons[n++] = {x, r.resultType, r.resultLevel, 1};
    }
    return n;
}

int ResultX(int equalsX) { return equalsX + SignWidth; }

// "Cristal de Brillo Rojo", "Jewel of Bless x 2", "Sword +7".
std::string ItemLabel(const Icon& icon)
{
    std::string label;
    if (const char* crystal = ItemGlow::CrystalName(icon.type, icon.level)) {
        label = crystal;
    } else {
        label = gContentCatalog.GetItemName(icon.type);
        if (icon.level > 0) label += " +" + std::to_string(icon.level);
    }
    if (icon.count > 1) label += " x " + std::to_string(icon.count);
    return label;
}

}  // namespace

void Receive(const BYTE* msg, int size)
{
    s_All.clear();
    s_Recipes.clear();
    s_FilteredFor = -2;
    s_Page = 0;
    if (!msg || size < (int)sizeof(Proto::PMSG_CHAOS_GUIDE_SEND)) return;
    const int count = msg[offsetof(Proto::PMSG_CHAOS_GUIDE_SEND, count)];
    const int stride = (int)sizeof(Proto::PMSG_CHAOS_GUIDE_RECIPE);
    if (size < (int)sizeof(Proto::PMSG_CHAOS_GUIDE_SEND) + count * stride) return;
    for (int i = 0; i < count; ++i) {
        Proto::PMSG_CHAOS_GUIDE_RECIPE in;
        memcpy(&in, msg + sizeof(Proto::PMSG_CHAOS_GUIDE_SEND) + i * stride, sizeof(in));
        Recipe r;
        r.kind = in.kind;
        r.glow = ItemGlow::Sanitize(in.glow);
        r.rate = (std::min<int>)(in.rate, 100);
        r.menu = in.menu;
        char name[Proto::CHAOS_RECIPE_TEXT_SIZE * 2] = {};
        NetText::FromServer(name, sizeof(name), in.name, sizeof(in.name));
        r.name = name;
        r.resultType = ItemType(in.resultSection, in.resultIndex[0] | (in.resultIndex[1] << 8));
        r.resultLevel = in.resultLevel & 0x0F;
        const int ings = (std::min<int>)(in.ingredients, Proto::CHAOS_RECIPE_MAX_INGREDIENTS);
        for (int k = 0; k < ings; ++k) {
            const Proto::PMSG_CHAOS_GUIDE_INGREDIENT& src = in.ingredient[k];
            Ingredient ing;
            ing.type = ItemType(src.section, src.index[0] | (src.index[1] << 8));
            ing.count = (std::max<int>)(src.count, 1);
            ing.minLevel = src.minLevel & 0x0F;
            ing.maxLevel = src.maxLevel & 0x0F;
            if (ing.type >= 0) r.ingredients.push_back(ing);
        }
        s_All.push_back(r);
    }
}

void Clear()
{
    s_All.clear();
    s_Recipes.clear();
    s_FilteredFor = -2;
    s_Open = false;
    s_Page = 0;
}

bool Available() { Refresh(); return ChaosStation::Active() && !s_Recipes.empty(); }
bool IsOpen() { return s_Open && ChaosMixOpened && Available(); }
void Close() { s_Open = false; }

void RenderButton(int chaosX, int chaosY)
{
    if (!Available()) return;
    const int x = chaosX + ButtonX, y = chaosY + ButtonY;
    const bool hover = Inside(x, y, ButtonWidth, ButtonHeight);
    Gfx::Color3f(1.0f, 1.0f, 1.0f);
    EnableAlphaTest(true);
    GL_DrawTexture(240, (float)x, (float)y, (float)ButtonWidth, (float)ButtonHeight,
                   0.0f, 0.0f, 0.83203125f, 1.0f, 1, 1);
    const DWORD color = m_dwTextColor, back = m_dwBackColor;
    m_dwBackColor = 0;
    m_dwTextColor = (hover || s_Open) ? 0xFF00FFFFu : 0xFFFFFFFFu;
    Centered(x, y + 5, gClientText.Get(ClientTextId::ChaosGuide), ButtonWidth);
    m_dwTextColor = color;
    m_dwBackColor = back;
}

void Render()
{
    if (!IsOpen()) return;
    const int px = PanelX();
    const DWORD color = m_dwTextColor, back = m_dwBackColor;
    HGDIOBJ font = gFont.SelectFont(gFont.GetTextDC(), gFont.GetFont(FONT_BOLD));
    Gfx::Color3f(1.0f, 1.0f, 1.0f);
    EnableAlphaTest(true);
    RenderInventoryInterface(px, 0, 0);
    m_dwBackColor = 0;
    m_dwTextColor = 0xFF00FFFFu;
    Centered(px + 15, TitleY, gClientText.Get(ClientTextId::ChaosGuide), Width - 30);

    gFont.SelectFont(gFont.GetTextDC(), gFont.GetFont(FONT_NORMAL));
    std::string hoverLabel;
    const int first = s_Page * RowsPerPage;
    for (int row = 0; row < RowsOnPage(); ++row) {
        const Recipe& r = s_Recipes[first + row];
        const int y = RowsY + row * RowStep;
        Icon icons[MaxIcons + 1];
        int plusX[MaxIcons], plusCount = 0, equalsX = -1;
        bool more = false;
        const int n = Layout(r, icons, plusX, plusCount, equalsX, more);

        m_dwTextColor = 0xFFFFFFFFu;
        for (int i = 0; i < plusCount; ++i) Centered(px + plusX[i], y + 5, "+", SignWidth);
        if (more) Centered(px + IconX + MaxIcons * IconSize + (MaxIcons - 1) * SignWidth, y + 5, "...", SignWidth);
        if (equalsX >= 0) Centered(px + equalsX, y + 5, "=", SignWidth);
        if (r.kind == kDye) {
            // El color del teñido en lugar de un ítem.
            float rgb[3];
            if (ItemGlow::GetColor(r.glow, rgb)) {
                Gfx::Color4f(1.0f, 1.0f, 1.0f, 1.0f);
                GL_DrawRect((float)(px + ResultX(equalsX)), (float)(y + 2), (float)IconSize, (float)IconSize);
                Gfx::Color4f(rgb[0], rgb[1], rgb[2], 1.0f);
                GL_DrawRect((float)(px + ResultX(equalsX) + 2), (float)(y + 4), (float)(IconSize - 4), (float)(IconSize - 4));
                GL_ResetState();
                Gfx::Color4f(1.0f, 1.0f, 1.0f, 1.0f);
            }
        }
        if (r.kind == kCreate && r.rate < 100) {
            char rate[16];
            Platform::TextFormatSecure(rate, "%d%%", r.rate);
            m_dwTextColor = 0xFF30F0FFu;
            Centered(px + Width - 45, y + 5, rate, 30);
        }
        // Sin ítems que mostrar: cómo se usa, en la línea de los íconos.
        if (r.kind == kUndye) {
            m_dwTextColor = 0xFFB4B4B4u;
            Left(px + IconX, y + 6, gClientText.Get(ClientTextId::ChaosGuideUndye));
        }
        m_dwTextColor = 0xFFFFFFD2u;
        Left(px + IconX, y + 24, r.name.c_str());

        for (int i = 0; i < n; ++i) {
            if (Inside(px + icons[i].x, y + 2, IconSize, IconSize)) hoverLabel = ItemLabel(icons[i]);
        }
    }
    if (s_Recipes.empty()) {
        m_dwTextColor = 0xFFFFFFFFu;
        Centered(px + 15, RowsY, gClientText.Get(ClientTextId::ChaosGuideEmpty), Width - 30);
    }

    // Pie: la X como en la ventana de quest y las páginas.
    Gfx::Color3f(1.0f, 1.0f, 1.0f);
    EnableAlphaTest(true);
    GL_DrawTexture(280, (float)(px + CloseX), (float)FooterY, 24.0f, 24.0f, 0.0f, 0.0f, 0.75f, 0.75f, 1, 1);
    if (Pages() > 1) {
        char page[16];
        Platform::TextFormatSecure(page, "%d/%d", s_Page + 1, Pages());
        m_dwTextColor = 0xFFFFFFFFu;
        Centered(px + PageX, FooterY + 6, page, 40);
        m_dwTextColor = s_Page > 0 ? 0xFF00FFFFu : 0xFF808080u;
        Centered(px + PrevX, FooterY + 6, "<", ArrowWidth);
        m_dwTextColor = s_Page + 1 < Pages() ? 0xFF00FFFFu : 0xFF808080u;
        Centered(px + NextX, FooterY + 6, ">", ArrowWidth);
    }
    if (!hoverLabel.empty()) {
        m_dwTextColor = 0xFFFFFFFFu;
        m_dwBackColor = 0xC0000000u;
        RenderTipText((int)MouseX + 12, (int)MouseY, hoverLabel.c_str());
    }
    gFont.SelectFont(gFont.GetTextDC(), font);
    m_dwTextColor = color;
    m_dwBackColor = back;
    Gfx::Color4f(1.0f, 1.0f, 1.0f, 1.0f);
}

void Render3D()
{
    if (!IsOpen()) return;
    const int px = PanelX();
    const int first = s_Page * RowsPerPage;
    for (int row = 0; row < RowsOnPage(); ++row) {
        const Recipe& r = s_Recipes[first + row];
        const int y = RowsY + row * RowStep;
        Icon icons[MaxIcons + 1];
        int plusX[MaxIcons], plusCount = 0, equalsX = -1;
        bool more = false;
        const int n = Layout(r, icons, plusX, plusCount, equalsX, more);
        for (int i = 0; i < n; ++i) {
            // RenderItem3D recibe el nivel como en ITEM::Level (+N << 3).
            RenderItem3D((float)(px + icons[i].x), (float)(y + 2), (float)IconSize, (float)IconSize,
                         icons[i].type, icons[i].level << 3, 0, 0, false);
        }
    }
}

void UpdateMouse()
{
    if (!ChaosMixOpened || !Available()) { s_Open = false; return; }
    const bool push = MouseLButtonPush != 0;
    if (Inside(ChaosX() + ButtonX, ButtonY, ButtonWidth, ButtonHeight)) {
        UIState::CaptureMouseForUI();
        if (push) {
            s_Open = !s_Open;
            s_Page = 0;
            MouseLButtonPush = 0;
            MouseLButton = 0;
            MouseLButtonPop = 0;
            PlayBuffer(25, 0, 0);
        }
        return;
    }
    if (!s_Open) return;
    const int px = PanelX();
    if (!Inside(px, 0, Width, Height)) return;
    UIState::CaptureMouseForUI();
    MouseLButton = 0;
    MouseLButtonPush = 0;
    MouseLButtonPop = 0;
    if (!push) return;
    if (Inside(px + CloseX, FooterY, 24, 24)) {
        s_Open = false;
        PlayBuffer(25, 0, 0);
        return;
    }
    if (Pages() > 1) {
        if (Inside(px + PrevX, FooterY, ArrowWidth, 24) && s_Page > 0) { --s_Page; return; }
        if (Inside(px + NextX, FooterY, ArrowWidth, 24) && s_Page + 1 < Pages()) { ++s_Page; return; }
    }
}

}  // namespace ChaosGuide
