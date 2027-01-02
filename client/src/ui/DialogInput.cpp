#include "stdafx.h"
#include "ui/DialogInput.h"
#include "ui/UIState.h"
#include "platform/input/Input.h"
#include "globals.h"
#include "functions.h"

namespace DialogInput {
namespace {
bool s_owned = false;     // la última pulsación del izquierdo es del cartel, aunque ya se haya cerrado
bool s_waiting = false;   // pulsación que el cartel todavía no leyó
enum class Enter { Up, World, Dialog };
Enter s_enter = Enter::Up;   // de quién es el Enter, hasta que se suelta la tecla
bool s_asked = false;        // Enter que el cartel todavía no contestó
bool s_passing = false;

// En el login y en la lista de personajes, un click al costado cierra el cartel
// y vale para lo que tiene debajo, como en el original.
bool OverWorld() { return SceneFlag == 5 && UIState::HasModalDialog(); }
}

bool Take(const Platform::InputEvent& event)
{
    if (s_passing) return false;
    const bool open = OverWorld();
    switch (event.type) {
    case Platform::InputEventType::LeftDown:
        return s_owned = s_waiting = open;
    case Platform::InputEventType::LeftDoubleClick:   // va adonde fue el primero
        return s_owned = s_owned || open;
    case Platform::InputEventType::LeftUp:
        return s_owned;
    case Platform::InputEventType::RightDown:
        return open;
    case Platform::InputEventType::Text: {
        if (event.character != 0xD) return false;
        // Las repeticiones no pasan del cartel al mundo ni del mundo al cartel.
        const bool dialog = UIState::HasModalDialog();
        if (s_enter == Enter::Dialog || (s_enter == Enter::World && dialog)) return true;
        s_enter = dialog ? Enter::Dialog : Enter::World;
        // El importe de zen y la línea de chat a medio escribir los atiende Input_OnEvent.
        if (!open || GoldInputEnable || InputEnable) return false;
        s_asked = true;
        DAT_055ca038 = 1;
        return true;
    }
    default:
        return false;
    }
}

void Tick()
{
    if (!(Platform::GetInput().KeyState(13) & 0x8000)) s_enter = Enter::Up;

    const bool modal = OverWorld();
    if (modal) {
        if (MouseLButton) s_owned = true;   // ya estaba apretado cuando se abrió
        MouseLButton = MouseLButtonPush = s_waiting;
    }
    s_waiting = false;
    UI_InGameMenu();
    if (modal) {
        MouseLButton = MouseLButtonPush = MouseLButtonPop = 0;
        MouseRButton = MouseRButtonPush = 0;
        DAT_07eaa179 = 0;   // tecla del PIN: no le llega el soltar
    }
    // Un cartel que no se contesta con Enter (party, guild, trade) no frena al chat.
    if (s_asked && DAT_055ca038 && OverWorld()) {
        Platform::InputEvent enter{ Platform::InputEventType::Text };
        enter.character = 0xD;
        s_passing = true;
        Input_OnEvent(enter);
        s_passing = false;
    }
    s_asked = false;
}
}
