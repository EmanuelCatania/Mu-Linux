#include "stdafx.h"
#include "ui/SlideHelp.h"
#include "render/Gfx.h"
#include "platform/Text.h"
#include "platform/ITimer.h"
#include "app/core/Font.h"
#include "app/core/Window.h"
#include "app/config/UserSettings.h"

CSlideHelp gSlideHelp;

namespace {
constexpr float MaxSpeed = 2.5f * 25.0f;    // 5.2: 2.5 px por cuadro, a 25 fps
constexpr float Accel = 25.0f * 25.0f;      // 5.2: +-1 px/cuadro por cuadro
constexpr float FadePerSecond = 3.0f;       // 5.2: 30 de 205 por cuadro
constexpr float BandAlpha = 0.7f;
constexpr int MaxQueue = 8;
constexpr DWORD HelpColor = 0xFFE6E6E6u, NoticeColor = 0xFF66D2FFu;   // ABGR

int LineHeight()
{
    const float rate = gWindow.GetScreenRateY() > 0.0f ? gWindow.GetScreenRateY() : 1.0f;
    const int line = (int)((float)gFont.GetHeight() / rate + 0.999f);
    return line > 6 ? line : 6;
}
}

void CSlideHelp::Add(const char* text, bool notice)
{
    if (!text || !text[0]) return;
    if (!notice && !gUserSettings.GetSlideHelp()) return;
    if ((int)m_Queue.size() >= MaxQueue) return;
    Entry entry;
    entry.text = text;
    entry.notice = notice;
    // Un aviso del server pasa adelante de la ayuda que espera (no de la que
    // ya está cruzando).
    if (notice && m_Queue.size() > 1) {
        auto at = m_Queue.begin() + 1;
        while (at != m_Queue.end() && at->notice) ++at;
        m_Queue.insert(at, entry);
    } else {
        m_Queue.push_back(entry);
    }
}

void CSlideHelp::Clear()
{
    m_Queue.clear();
    m_Started = false;
    m_Alpha = 0.0f;
    m_Speed = 0.0f;
}

// Ancho del texto hasta cada carácter, para dibujar sólo el tramo que entra en
// pantalla: RenderText corre el origen de un texto que se sale por un borde
// (IDA sub_47F4C0), así que no se le puede pasar una x negativa.
void CSlideHelp::Measure()
{
    const Entry& entry = m_Queue.front();
    gFont.SelectFont(gFont.GetTextDC(), gFont.GetFont(entry.notice ? FONT_BOLD : FONT_NORMAL));
    m_Offset.clear();
    m_Width.clear();
    const std::string& text = entry.text;
    const float scale = 640.0f / (float)(gWindow.GetWidth() ? gWindow.GetWidth() : 640);
    for (size_t i = 0; i <= text.size(); ++i) {
        // Principio de un carácter UTF-8 (o el final del texto).
        if (i < text.size() && ((unsigned char)text[i] & 0xC0) == 0x80) continue;
        SIZE size = {};
        if (i) gFont.MeasureText(gFont.GetTextDC(), text.c_str(), (int)i, &size);
        m_Offset.push_back((int)i);
        m_Width.push_back((float)size.cx * scale);
    }
    m_MeasuredWidth = gWindow.GetWidth();
}

void CSlideHelp::Render()
{
    if (SceneFlag != 5) {
        Clear();
        return;
    }
    const unsigned long now = Platform::GetTimer().Ticks();
    float dt = m_LastTick ? (float)(now - m_LastTick) / 1000.0f : 0.0f;
    m_LastTick = now;
    if (dt > 0.1f) dt = 0.1f;

    const bool active = !m_Queue.empty();
    m_Alpha += (active ? FadePerSecond : -FadePerSecond) * dt;
    if (m_Alpha > 1.0f) m_Alpha = 1.0f;
    if (m_Alpha <= 0.0f) {
        m_Alpha = 0.0f;
        if (!active) return;
    }

    const int shift = gWindow.GetRightShift();
    const float left = (float)-shift, right = (float)(640 + shift);
    const int line = LineHeight();
    const int height = line + 4;

    EnableAlphaTest(true);
    Gfx::Color4f(0.0f, 0.0f, 0.0f, m_Alpha * BandAlpha);
    GL_DrawRect(left, 0.0f, right - left, (float)height);
    Gfx::Color4f(1.0f, 1.0f, 1.0f, 1.0f);
    GL_ResetState();
    if (!active) return;

    if (!m_Started) {
        m_Started = true;
        m_Position = right;
        m_Speed = 0.0f;
        m_MeasuredWidth = 0;
    }
    if (m_MeasuredWidth != gWindow.GetWidth()) Measure();

    // Con el mouse sobre la franja el texto se frena, para poder leerlo.
    const bool hover = (int)MouseY >= 0 && (int)MouseY < height;
    m_Speed += (hover ? -Accel : Accel) * dt;
    if (m_Speed > MaxSpeed) m_Speed = MaxSpeed;
    if (m_Speed < 0.0f) m_Speed = 0.0f;
    m_Position -= m_Speed * dt;

    const Entry& entry = m_Queue.front();
    const float total = m_Width.back();
    if (m_Position + total < left) {
        m_Queue.pop_front();
        m_Started = false;
        return;
    }

    // Primer carácter que empieza dentro de la pantalla y último que termina
    // dentro.
    size_t first = 0, last = m_Offset.size() - 1;
    while (first < last && m_Position + m_Width[first] < left) ++first;
    while (last > first && m_Position + m_Width[last] > right) --last;
    if (first >= last) return;

    char visible[260];
    const int bytes = m_Offset[last] - m_Offset[first];
    memcpy(visible, entry.text.c_str() + m_Offset[first], (size_t)bytes);
    visible[bytes] = 0;

    gFont.SelectFont(gFont.GetTextDC(), gFont.GetFont(entry.notice ? FONT_BOLD : FONT_NORMAL));
    // Los colores del texto son globales y esta franja es casi lo último que
    // se dibuja: los nombres de los ítems del suelo, que son lo primero del
    // cuadro siguiente y no fijan su fondo (RenderItemName, igual que en el
    // binario), heredaban el transparente de acá y perdían el recuadro negro
    // mientras cruzaba un texto.  Se reponen los dos.
    const DWORD back = m_dwBackColor, fore = m_dwTextColor;
    m_dwBackColor = 0;
    m_dwTextColor = entry.notice ? NoticeColor : HelpColor;
    RenderText((int)(m_Position + m_Width[first]), 2, visible, 0, 0, nullptr);
    m_dwBackColor = back;
    m_dwTextColor = fore;
    gFont.SelectFont(gFont.GetTextDC(), gFont.GetFont(FONT_NORMAL));
}
