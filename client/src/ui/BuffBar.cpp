#include "stdafx.h"
#include "ui/BuffBar.h"
#include "net/Protocol/GameServerProtocol.h"
#include "render/Gfx.h"
#include "platform/Text.h"
#include "ui/MoveList.h"
#include "platform/ITimer.h"
#include "assets/text/ClientText.h"
#include "app/core/Window.h"
#include "ui/PanelAnchor.h"
#include "net/Recv/NetRecv.h"
#include <cstring>

CBuffBar gBuffBar;

namespace {
// Íconos del atlas de skills (bitmap 298): 8 columnas de celdas de 32x36,
// como los dibuja sub_4BB940. En la barra van más chicos, a la izquierda en la
// altura del contador de FPS (F12), cerca del borde de arriba.
constexpr int CellW = 32, CellH = 36;
constexpr int IconW = 16, IconH = 18, Gap = 2, BarY = 10, BarX = 110;

// Efeito 3 do Effect.txt (mesmo numero usado pelas seasons novas). Ele nao
// tem skill associada, entao a barra usa um icone proprio em vez do atlas 298.
constexpr int EffectElfSoldier = 3;
constexpr int ElfSoldierIconSlot = 1301;

void DrawSkillIcon(int skill, float x, float y)
{
    const int index = SkillIconCell(skill);
    const float u = (float)((index % 8) * CellW) / SKILL_ICON_ATLAS_WIDTH;
    const float v = (float)((index / 8) * CellH) / SKILL_ICON_ATLAS_HEIGHT;
    GL_DrawTexture(298, x, y, (float)IconW, (float)IconH, u, v,
                   (float)CellW / SKILL_ICON_ATLAS_WIDTH, (float)(CellH - 1) / SKILL_ICON_ATLAS_HEIGHT, 1, 1);
}

void DrawElfSoldierIcon(float x, float y)
{
    GL_DrawTexture(ElfSoldierIconSlot, x, y, (float)IconW, (float)IconH,
                   0.0f, 0.0f, 1.0f, 1.0f, 1, 1);
}

void FormatTime(unsigned long seconds, char* out, size_t size)
{
    if (seconds >= 3600)
        Platform::TextFormatSecure(out, size, "%lu:%02lu:%02lu", seconds / 3600, seconds / 60 % 60, seconds % 60);
    else
        Platform::TextFormatSecure(out, size, "%lu:%02lu", seconds / 60, seconds % 60);
}

// Lo que mejora cada efecto (índices de Effect.txt del server).
ClientTextId BonusText(int effect)
{
    switch (effect) {
        case 1: return ClientTextId::BuffDamage;
        case 2: return ClientTextId::BuffDefense;
        case 4: return ClientTextId::BuffDamageReduction;
        case 5: return ClientTextId::BuffCriticalDamage;   // 0.99: Critical Damage del Dark Lord
        case 8: return ClientTextId::BuffMaxLife;
        default: return ClientTextId::Count;
    }
}
}

int CBuffBar::TotalBonus(int effect) const
{
    int total = 0;
    for (int i = 0; i < m_Count; ++i) {
        const Buff& buff = m_Buffs[i];
        if (buff.seconds != 0 && Remaining(buff) == 0) continue;
        if (buff.effect == effect) {
            total += buff.value[0];
        } else if (buff.effect == EffectElfSoldier) {
            // O Elf Soldier Buff carrega ataque em value[0] e defesa em
            // value[1]; o painel C continua consultando os efeitos 1 e 2.
            if (effect == 1) total += buff.value[0];
            else if (effect == 2) total += buff.value[1];
        }
    }
    return total;
}

void CBuffBar::Receive(const unsigned char* packet, int size)
{
    if (size < (int)sizeof(Proto::PMSG_EFFECT_INFO_SEND)) return;
    Proto::PMSG_EFFECT_INFO_SEND msg;
    std::memcpy(&msg, packet, sizeof(msg));

    // O 0x07 curto pode nao encontrar o proprio heroi pelo Key em alguns
    // caminhos (o detalhe estendido chega por DataSend direto). Para o buff do
    // Elf Soldier, aplica/remove o visual no Hero por este pacote tambem; o
    // bit em entity+120 evita duplicar quando o caminho curto funcionou.
    if (msg.effect == 3 && Hero != nullptr) {
        BYTE* heroBytes = (BYTE*)Hero;
        if (msg.state) {
            // Forca o caminho do efeito no proprio heroi mesmo que o 0x07
            // curto nao tenha encontrado a entidade pelo Key.
            *(DWORD*)(heroBytes + 120) &= ~STATE_ELF_SOLDIER_VISUAL;
        }
        ApplyPersistentSkillEffect97k(heroBytes, STATE_ELF_SOLDIER_VISUAL,
                                      msg.state ? 1 : 0);
    }

    int slot = 0;
    while (slot < m_Count && m_Buffs[slot].effect != msg.effect) ++slot;
    if (!msg.state) {
        if (slot == m_Count) return;
        for (int i = slot + 1; i < m_Count; ++i) m_Buffs[i - 1] = m_Buffs[i];
        --m_Count;
        return;
    }
    if (slot == m_Count) {
        if (m_Count == MaxBuffs) return;
        ++m_Count;
    }
    Buff& buff = m_Buffs[slot];
    buff = Buff{};
    buff.effect = msg.effect;
    buff.skill = msg.skill;
    buff.seconds = msg.time;
    buff.receivedAt = Platform::GetTimer().Ticks();
    std::memcpy(buff.value, msg.value, sizeof(buff.value));
    std::memcpy(buff.caster, msg.caster, sizeof(msg.caster));
    std::memcpy(buff.name, msg.name, sizeof(msg.name));
}

void CBuffBar::Clear()
{
    m_Count = 0;
}

unsigned long CBuffBar::Remaining(const Buff& buff) const
{
    const unsigned long elapsed = (Platform::GetTimer().Ticks() - buff.receivedAt) / 1000;
    return elapsed < buff.seconds ? buff.seconds - elapsed : 0;
}

void CBuffBar::Render()
{
    if (SceneFlag != 5 || m_Count == 0) return;
    int visible = 0;
    for (int i = 0; i < m_Count; ++i)
        if (!m_Buffs[i].seconds || Remaining(m_Buffs[i])) ++visible;
    if (!visible) return;

    int x = gWindow.PanelOrigin(Ui::WindowLeft) + BarX;
    const Buff* hovered = nullptr;
    int hoveredX = 0;
    Gfx::Color4f(1.0f, 1.0f, 1.0f, 1.0f);
    for (int i = 0; i < m_Count; ++i) {
        const Buff& buff = m_Buffs[i];
        const unsigned long left = Remaining(buff);
        if (buff.seconds && !left) continue;
        // Los últimos 10 segundos el ícono parpadea, como aviso.
        const bool blink = buff.seconds && left <= 10 && (Platform::GetTimer().Ticks() / 250) % 2;
        Gfx::Color4f(1.0f, 1.0f, 1.0f, blink ? 0.4f : 1.0f);
        if (buff.effect == EffectElfSoldier)
            DrawElfSoldierIcon((float)x, (float)BarY);
        else if (buff.skill > 0 && buff.skill < 256)
            DrawSkillIcon(buff.skill, (float)x, (float)BarY);
        else {
            Gfx::Color4f(0.2f, 0.2f, 0.2f, 0.8f);
            GL_DrawRect((float)x, (float)BarY, (float)IconW, (float)IconH);
        }
        if (MouseX >= (DWORD)x && MouseX < (DWORD)(x + IconW) && MouseY >= (DWORD)BarY && MouseY < (DWORD)(BarY + IconH)) {
            hovered = &buff;
            hoveredX = x;
        }
        x += IconW + Gap;
    }
    Gfx::Color4f(1.0f, 1.0f, 1.0f, 1.0f);
    // Con el menú M abierto los íconos quedan debajo: sin tooltip.
    if (hovered && !gMoveList.IsOpen()) RenderTooltip(*hovered, hoveredX + IconW / 2, BarY + IconH + 4);
}

void CBuffBar::RenderTooltip(const Buff& buff, int x, int y) const
{
    char* line = TextList;
    int count = 0;
    auto add = [&](int color, int bold, const char* text) {
        Platform::TextFormatSecure(line + count * 100, 100, "%s", text);
        TextListColor[count] = color;
        TextBold[count] = bold;
        ++count;
    };
    // El nombre del skill sale del catálogo (traducido); si no hay skill, el
    // que manda el server en el buff.
    char name[256] = {};   // GetSkillInformation copia hasta 256
    if (buff.skill > 0 && buff.skill < 256) {
        int mana = 0, distance = 0, skillMana = 0;
        GetSkillInformation(buff.skill, 1, name, &mana, &distance, &skillMana);
    }
    if (!name[0]) Platform::TextFormatSecure(name, sizeof(name), "%s", buff.name);
    add(1, 1, name);

    char text[100];
    if (buff.effect == EffectElfSoldier) {
        Platform::TextFormatSecure(text, sizeof(text), gClientText.Get(ClientTextId::BuffDamage), (int)buff.value[0]);
        add(0, 0, text);
        Platform::TextFormatSecure(text, sizeof(text), gClientText.Get(ClientTextId::BuffDefense), (int)buff.value[1]);
        add(0, 0, text);
    } else {
        const ClientTextId bonus = BonusText(buff.effect);
        if (bonus != ClientTextId::Count) {
            Platform::TextFormatSecure(text, sizeof(text), gClientText.Get(bonus), (int)buff.value[0]);
            add(0, 0, text);
        }
    }
    if (buff.seconds) {
        char time[16];
        FormatTime(Remaining(buff), time, sizeof(time));
        Platform::TextFormatSecure(text, sizeof(text), gClientText.Get(ClientTextId::BuffTimeLeft), time);
        add(0, 0, text);
    }
    if (buff.caster[0]) {
        Platform::TextFormatSecure(text, sizeof(text), gClientText.Get(ClientTextId::BuffCaster), buff.caster);
        add(3, 0, text);
    }
    CharMenu_RenderTextList(x, y, count, 0, 1, 1);
}

bool CBuffBar::HasEffect(int effect) const
{
    for (int i = 0; i < m_Count; ++i)
        if (m_Buffs[i].effect == effect && (!m_Buffs[i].seconds || Remaining(m_Buffs[i])))
            return true;
    return false;
}
