#include "stdafx.h"
#include "ui/GameSkin.h"
#include "assets/data/ContentCatalog.h"
#include "render/Gfx.h"
#include "app/core/Window.h"
#include "globals.h"
#include "functions.h"

#include <algorithm>

namespace Ui::Skin {
namespace {

constexpr int TexBox = 240;        // Message_box   213x64 en 256x64
constexpr int TexLevelBox = 245;   // Level_box      75x21 en 128x32
constexpr int TexBody = 251;       // Message_box1  213x40 en 256x64 (los costados)
constexpr int TexEdge = 252;       // Message_box2  213x5  en 256x8  (el borde)
constexpr float BoxU = 213.0f / 256.0f;

int s_TexButton = -1;              // text_button    56x24 en 64x32

void White()
{
    GL_ResetState();
    EnableAlphaTest(true);
    Gfx::Color3f(1.0f, 1.0f, 1.0f);
}

// Tres tramos: las puntas a su tamaño y el medio estirado.
void Sliced(int tex, int x, int y, int width, int height, float pixelsW, float texW, float v, int cap)
{
    const float capU = cap / texW, midU = (pixelsW - 2 * cap) / texW;
    GL_DrawTexture(tex, (float)x, (float)y, (float)cap, (float)height, 0.0f, 0.0f, capU, v, 1, 1);
    GL_DrawTexture(tex, (float)(x + cap), (float)y, (float)(width - 2 * cap), (float)height, capU, 0.0f, midU, v, 1, 1);
    GL_DrawTexture(tex, (float)(x + width - cap), (float)y, (float)cap, (float)height, capU + midU, 0.0f, capU, v, 1, 1);
}

void Glow()
{
    Gfx::Color3f(0.8f, 0.6f, 0.4f);
    GL_SetBlendAdditive();
}

}

void Panel(int x, int y, int width, int height)
{
    // Como los carteles del juego (RenderErrorMessage): el borde (252) arriba
    // y abajo, y el cuerpo (251, sólo los costados) repetido en el medio.
    constexpr int Body = 40, Edge = 5;
    White();
    GL_DrawTexture(TexEdge, (float)x, (float)y, (float)width, (float)Edge, 0.0f, 0.0f, BoxU, Edge / 8.0f, 1, 1);
    for (int py = y + Edge; py < y + height - Edge; py += Body) {
        const int h = (std::min)(Body, y + height - Edge - py);
        GL_DrawTexture(TexBody, (float)x, (float)py, (float)width, (float)h, 0.0f, 0.0f, BoxU, h / 64.0f, 1, 1);
    }
    GL_DrawTexture(TexEdge, (float)x, (float)(y + height - Edge), (float)width, (float)Edge, 0.0f, 0.0f, BoxU, Edge / 8.0f, 1, 1);
}

void Box(int x, int y, int width, int height)
{
    White();
    GL_DrawTexture(TexBox, (float)x, (float)y, (float)width, (float)height, 0.0f, 0.0f, BoxU, 1.0f, 1, 1);
}

void Button(const Rect& r, const char* text, bool selected)
{
    if (s_TexButton < 0) s_TexButton = gContentCatalog.LoadClientTexture("Interface/text_button.jpg");
    const bool hover = r.Contains((int)MouseX, (int)MouseY);
    White();
    if (s_TexButton >= 0) {
        Sliced(s_TexButton, r.x, r.y, r.width, r.height, 56.0f, 64.0f, 0.75f, 8);
        if (selected || hover) {
            Glow();
            Sliced(s_TexButton, r.x, r.y, r.width, r.height, 56.0f, 64.0f, 0.75f, 8);
            White();
        }
    }
    m_dwTextColor = selected ? 0xFF00FFFFu : (hover ? 0xFFA0FFFFu : 0xFFFFFFFFu);
    RenderText(r.x, r.y + (r.height - 12) / 2, const_cast<char*>(text), (int)(r.width * gWindow.GetWidth() / 640), 1, nullptr);
}

void Field(int x, int y, int width, int height, bool focus)
{
    White();
    Sliced(TexLevelBox, x, y, width, height, 75.0f, 128.0f, 21.0f / 32.0f, 8);
    if (focus) {
        Glow();
        Sliced(TexLevelBox, x, y, width, height, 75.0f, 128.0f, 21.0f / 32.0f, 8);
        White();
    }
}

}
