#pragma once
#include "platform/IInput.h"

// DESVIACION: el click y el Enter que recibe un cartel (ErrorMessage) son sólo
// del cartel, también los que lo cierran: no llegan al mundo ni al chat.
namespace DialogInput {
    bool Take(const Platform::InputEvent& event);   // true: nadie más ve el evento
    void Tick();                                    // UI_InGameMenu con su click
}
