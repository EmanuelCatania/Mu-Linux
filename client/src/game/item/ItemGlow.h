#pragma once
#include <cstdint>

// Color del brillo de los +N teñido con un Glow Crystal (mezcla del Celestial
// Warden).  El server lo guarda en el item (CItem::m_Glow) y lo manda en el
// byte 6 de los 7 del item; el cliente lo guarda en ITEM::Glow (+65) y, para
// las piezas puestas de un personaje, en PART_t::Glow.  Los demás jugadores
// llegan por el F3:DA, y los de la lista del char-select por el F3:DB.  El
// índice es el mismo que la paleta del server (ITEM_GLOW_* en Item.h).
namespace ItemGlow {

constexpr int kNone = 0;
constexpr int kMax = 24;          // 1..12 el Glow Crystal (14, 100) +0..+11,
                                  // 13..24 el de mezclas (14, 101) +0..+11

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
// El nombre del color ("Rojo") en el idioma del jugador; "" sin teñir.
const char* ColorName(int glow);

// El color que usa PartObjectColor mientras se dibuja una pieza o un item.
// Lo pone quien sabe de qué item se trata (la pieza del personaje, el item del
// inventario) y lo restaura al salir.
int Current();

// C1:F3:DA (ItemManager.h del server): el color de las armas y de las cinco
// piezas de armadura de un jugador, después del 0x12 que lo crea y de cada 0x25.
//   [C1][13][F3][DA] index[2] glow[7]   (slots 0..6)
void ReceiveViewport(const unsigned char* msg, int size);

// C1:F3:DB: lo mismo para un personaje de la lista del char-select, después
// del F3:00 (sólo si tiene alguna pieza teñida).
//   [C1][12][F3][DB] slot glow[7]
void ReceiveCharacterList(const unsigned char* msg, int size);

// Los Glow Crystals son dos items y el nivel es el color, como la Box of Luck
// (14, 11) cambia de nombre y de modelo según el nivel: (14, 100) +0..+11 =
// glow 1..12 y el de mezclas (14, 101) +0..+11 = glow 13..24.  El modelo tiene
// la textura gris y se tiñe con la paleta.
// El color de un cristal de ese tipo y nivel (0..15); kNone si no es cristal.
int CrystalGlow(int itemType, int level);
// Lo mismo a partir del modelo (el suelo y RenderPartObjectEffect sólo lo tienen).
int CrystalGlowForModel(int model, int level);
// "Violet Glow Crystal" / "Cristal de Brillo Violeta"; nullptr si no es cristal.
const char* CrystalName(int itemType, int level);
const char* CrystalNameForModel(int model, int level);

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
