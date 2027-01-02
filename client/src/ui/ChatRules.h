#pragma once
#include "net/Protocol/ProtocolBase.h"
#include <cstddef>
#include <cstdint>
#include <string_view>

// Largo de una línea de chat y freno de las seguidas, sin estado del juego.
namespace ChatRules {
constexpr int MaxLetters = 120;                                   // letras visibles (clusters)
constexpr int MaxBytes   = (int)Proto::kChatMessageSize - 1;      // el campo lleva su NUL

bool Fits(std::string_view line);

// Un texto que llega es una sola línea: los controles y los saltos de línea (también
// los de Unicode) pasan a espacios, así no arman renglones que parezcan de otro.
void OneLine(char* text);

// Diez líneas seguidas y después una por segundo. El segundo va con margen: una
// línea que la red junta con la anterior no le llega antes de tiempo al server.
class Brake {
public:
    static constexpr std::uint32_t Saved = 10, EveryMs = 1100;
    bool Take(std::uint32_t nowMs);
private:
    std::uint32_t m_Saved = Saved, m_Since = 0;
};
}
