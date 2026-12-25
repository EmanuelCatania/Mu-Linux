#include "stdafx.h"
#include "ui/ChaosStation.h"
#include "ui/ChaosGuide.h"
#include "net/NetText.h"

#include <cstring>

namespace ChaosStation {
namespace {

bool s_Pending = false;     // llegó el F3:E5 y todavía no el 0x30
bool s_Active = false;
std::string s_Title;
MenuItem s_Menu[Proto::CHAOS_STATION_MENU_ITEMS];
int s_Count = 0;
int s_Selected = 0;
int s_Npc = -1;
int s_PendingNpc = -1;

std::string Text(const char* raw, size_t size)
{
    char out[Proto::CHAOS_RECIPE_TEXT_SIZE * 2] = {};
    NetText::FromServer(out, sizeof(out), raw, size);
    return out;
}

}  // namespace

void Receive(const BYTE* msg, int size)
{
    if (size < (int)sizeof(Proto::PMSG_CHAOS_STATION_SEND)) return;
    Proto::PMSG_CHAOS_STATION_SEND packet;
    memcpy(&packet, msg, sizeof(packet));
    const int count = packet.count < Proto::CHAOS_STATION_MENU_ITEMS ? packet.count : Proto::CHAOS_STATION_MENU_ITEMS;
    if (count <= 0) return;
    // La guía de recetas (F3:DC) llega después, si el NPC tiene alguna.
    ChaosGuide::Clear();
    s_Title = Text(packet.name, sizeof(packet.name));
    s_PendingNpc = packet.npc;
    s_Count = count;
    for (int i = 0; i < count; ++i) {
        const Proto::PMSG_CHAOS_STATION_ITEM& item = packet.item[i];
        MenuItem& out = s_Menu[i];
        out = MenuItem();
        out.Enabled = item.enabled != 0;
        out.Name = Text(item.name, sizeof(item.name));
        out.Lines = item.lines < Proto::CHAOS_STATION_MENU_HELP ? item.lines : Proto::CHAOS_STATION_MENU_HELP;
        for (int line = 0; line < out.Lines; ++line)
            out.Help[line] = Text(item.help[line], sizeof(item.help[line]));
    }
    s_Pending = true;
}

void OnChaosOpened()
{
    s_Active = s_Pending;
    s_Npc = s_Active ? s_PendingNpc : -1;
    s_Pending = false;
    s_Selected = 0;
    // El primer botón habilitado, como el "general" del Chaos Goblin.
    for (int i = 0; s_Active && i < s_Count; ++i) {
        if (s_Menu[i].Enabled) { s_Selected = i; break; }
    }
}

void Reset()
{
    s_Pending = false;
    s_Active = false;
    s_Npc = -1;
    s_Count = 0;
    s_Selected = 0;
}

bool Active() { return s_Active; }
int Npc() { return s_Active ? s_Npc : -1; }
const char* Title() { return s_Title.c_str(); }
int MenuCount() { return s_Active ? s_Count : 0; }

const MenuItem* Menu(int index)
{
    return (s_Active && index >= 0 && index < s_Count) ? &s_Menu[index] : nullptr;
}

void Select(int index)
{
    if (Menu(index) && s_Menu[index].Enabled) s_Selected = index;
}

int Selected() { return s_Selected; }

int EffectiveMixType(int localType, bool serverRecipe)
{
    return (s_Active && !serverRecipe) ? 0 : localType;
}

}  // namespace ChaosStation
