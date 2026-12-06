#pragma once

// Skins (0.97.51): cambian cómo se ve un personaje, no sus estadísticas.  El
// server decide qué tiene desbloqueado cada cuenta y qué eligió cada personaje
// (GameServer/SkinSystem.cpp); acá se aplica sobre las piezas de la entidad.
//
// Dos tipos de skin de set:
//   - un set del juego: las cinco piezas (o cuatro, el MG no lleva casco) del
//     set de ese índice, con su +N y su color de Glow Crystal;
//   - uno de Content/skin/<clave>/skin.toml: cinco modelos propios.
// Las armas y escudos del juego se desbloquean al equiparlos (sin aviso) y se
// eligen hasta dos, cada una sobre el arma puesta de su categoría.
// Y de Content/skin también alas, un pet y un arma, que reemplazan el modelo
// de lo puesto: el pet al Angel o al Imp (los que vuelan al lado; pet = "angel"
// en el skin.toml lo deja sólo para uno), o a la
// montura que diga su skin.toml (mount = "uniria"), y el arma a cada mano
// cuya arma sea de la categoría del skin.toml.
//
// Las piezas de la entidad las escriben varios lugares (el equipo del héroe,
// el CharSet de los demás, el 0x25 y el F3:DA).  Cada uno se envuelve en un
// WriteScope: antes se devuelven las piezas reales, después se guardan y se
// vuelve a aplicar la skin.  Así sacarse la skin vuelve a lo que tiene puesto.

#include "net/Protocol/GameServerProtocol.h"

#include <cstdint>
#include <string>
#include <vector>

namespace Skins {

enum Kind { KindNone = 0, KindGameSet = 1, KindSet = 2, KindWings = 3, KindPet = 4, KindWeapon = 5, KindGameWeapon = 6 };

struct Entry {
    int kind = KindNone;
    int level = 0;            // set del juego: el +N más alto desbloqueado
    int setIndex = 0;         // set del juego; arma del juego: el índice del item
    std::uint32_t glowMask = 0;
    int classMask = 0;        // bit = clase (0 DW, 1 DK, 2 FE, 3 MG)
    std::string key;          // Content/skin
};

// Lo desbloqueado por la cuenta (C2:F3:D8).
const std::vector<Entry>& List();

// La skin elegida del héroe (la última que mandó el server).
Proto::PMSG_SKIN_LOOK HeroLook();

// Nombre para mostrar: el set del juego, por su armadura ("Legendary Armor"),
// o el `name` del skin.toml.
std::string EntryName(const Entry& entry);
std::string SetName(int setIndex);

// true si la clase del héroe puede usar esa skin.
bool HeroCanUse(const Entry& entry);

// A qué pets reemplaza un pet de skin (bits PetUniria..PetGround).
enum PetTarget { PetUniria = 1, PetDinorant = 2, PetAngel = 4, PetImp = 8, PetGround = 16 };
int PetTargets(const Entry& entry);

// La categoría (espada, escudo, ...) de un arma del juego; dos armas elegidas
// no comparten categoría.  -1 si no es un arma.
int GameWeaponCategory(int itemIndex);

void ReceiveList(const unsigned char* msg, int size);       // F3:D8
void ReceiveViewport(const unsigned char* msg, int size);   // F3:D9
void ReceiveUnlock(const unsigned char* msg, int size);     // F3:D6
void ReceiveCodeResult(const unsigned char* msg, int size); // F3:D7
void ReceiveSetBonus(const unsigned char* msg, int size);   // F3:D5

void SendSelect(const Proto::PMSG_SKIN_LOOK& look);
// "/skin <código>" en el chat: lo canjea.  true si era el comando.
bool TryChatCommand(const char* text);
void SendCode(const char* code);

// Lo que suma el set completo puesto (F3:D5); false si no hay.
bool GetSetBonus(int& defenseRate, int& defense);

// Al cambiar de personaje (también al entrar al mundo, F3:03).  No borra el
// bonus del set: el server lo manda (F3:D5) justo antes del F3:03.
void Reset();
// Al desconectar.
void ResetSession();

// Una entidad del pool se va a usar para otro personaje.
void Clear(void* character);

// Si el pet de skin que tiene puesto `character` camina por el piso
// (movement = "ground" en su skin.toml, en lugar del Rudolf), la acción de
// caminar de su modelo; si no, -1.
int GroundPetWalk(const void* character);

// El modelo con que se dibuja el pet `helper` (816 el Angel, 817 el Imp) de
// `character` según su skin, o -1.  Es el respaldo cuando la entidad no tiene
// la pieza del pet: al entrar al mundo (la skin llega antes que el equipo) y
// con un anillo de transformación (la entidad pasa a ser un monstruo).
int PetDrawModel(const void* character, short helper);

// El arma `type` de `character` se dibuja con un arma de skin: sus efectos
// son los del skin.toml, no los del arma real.
bool WeaponSkinned(const void* character, short type);

// Las alas de `character` se dibujan con unas alas de skin.
bool WingSkinned(const void* character);

class WriteScope {
public:
    explicit WriteScope(void* character);
    ~WriteScope();
    WriteScope(const WriteScope&) = delete;
    WriteScope& operator=(const WriteScope&) = delete;

private:
    int m_Index;
};

// Lo que se dibuja en la vista previa de la ventana de skins: el modelo de
// cada pieza (0..4 casco .. botas, 5 las alas, 6 la cabeza, 7 y 8 las armas de
// Weapon[0] y Weapon[1]; -1 = no hay) con
// su +N y su color, partiendo de lo que el héroe tiene puesto de verdad.
struct PreviewPiece {
    int model = -1;
    int level = 0;
    int glow = 0;
    int option = 0;   // Option1 de la pieza (excelente)
    int logic = -1;   // armas: el modelo del arma real, que decide la pose
};
constexpr int kPreviewWing = 5, kPreviewHead = 6, kPreviewWeapon = 7, kPreviewPieces = 9;
bool HeroPreview(const Proto::PMSG_SKIN_LOOK& look, PreviewPiece (&out)[kPreviewPieces]);

} // namespace Skins
