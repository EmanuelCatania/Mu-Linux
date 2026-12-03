#pragma once
#include <cstdint>

// Color del brillo de los +N teñido con un Glow Crystal (mezcla del Celestial
// Warden).  El server lo guarda en el item (CItem::m_Glow) y lo manda en el
// byte 6 de los 7 del item; el cliente lo guarda en ITEM::Glow (+65) y, para
// las piezas puestas de un personaje, en PART_t::Glow.  Los demás jugadores
// llegan por el F3:E6.  El índice es el mismo que la paleta del server
// (ITEM_GLOW_* en Item.h).
namespace ItemGlow {

constexpr int kNone = 0;
constexpr int kMax = 8;           // 1 cian, 2 verde, 3 violeta, 4 dorado,
                                  // 5 naranja, 6 rojo, 7 azul, 8 blanco

// Un valor fuera de la paleta (de un server que usaba el byte para otra cosa)
// vale como sin teñir.
inline std::uint8_t Sanitize(int glow)
{
    return (glow > kNone && glow <= kMax) ? (std::uint8_t)glow : (std::uint8_t)kNone;
}

// El color de la paleta, sin escalar (0..1).  false = sin teñir.
bool GetColor(int glow, float rgb[3]);

// La línea del tooltip ("Brillo: Rojo") en el idioma del jugador; "" sin teñir.
const char* GetTooltip(int glow);

// El color que usa PartObjectColor mientras se dibuja una pieza o un item.
// Lo pone quien sabe de qué item se trata (la pieza del personaje, el item del
// inventario) y lo restaura al salir.
int Current();

// C1:F3:DA (ItemManager.h del server): el color de las armas y de las cinco
// piezas de armadura de un jugador, después del 0x12 que lo crea y de cada 0x25.
//   [C1][13][F3][DA] index[2] glow[7]   (slots 0..6)
void ReceiveViewport(const unsigned char* msg, int size);

class Scope {
public:
    explicit Scope(int glow);
    ~Scope();
    Scope(const Scope&) = delete;
    Scope& operator=(const Scope&) = delete;

private:
    int m_Saved;
};

} // namespace ItemGlow
