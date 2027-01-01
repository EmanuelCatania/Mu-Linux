#include "stdafx.h"
#include "game/item/ItemGlow.h"
#include "game/item/Skins.h"
#include "app/config/UserSettings.h"
#include "game/entity/EntityTypes.h"
#include "globals.h"
#include "functions.h"
#include "assets/data/ContentCatalog.h"
#include "game/item/ItemDefines.h"

namespace ItemGlow {
namespace {

// La paleta de los Glow Crystals: el modelo gris del cristal y el brillo de
// los +N teñidos toman estos colores.
const float kColors[kMax][3] = {
    { 0.10f, 0.85f, 1.00f },   // 1 cian
    { 0.20f, 1.00f, 0.25f },   // 2 verde
    { 0.70f, 0.25f, 1.00f },   // 3 violeta
    { 1.00f, 0.78f, 0.15f },   // 4 dorado
    { 1.00f, 0.45f, 0.05f },   // 5 naranja
    { 1.00f, 0.12f, 0.12f },   // 6 rojo
    { 0.15f, 0.35f, 1.00f },   // 7 azul
    { 1.00f, 1.00f, 1.00f },   // 8 blanco
    { 1.00f, 0.95f, 0.10f },   // 9 amarillo
    { 1.00f, 0.10f, 0.85f },   // 10 magenta
    { 0.60f, 1.00f, 0.05f },   // 11 lima
    { 0.00f, 0.00f, 0.00f },   // 12 negro
    { 1.00f, 0.45f, 0.70f },   // 13 rosa
    { 0.50f, 0.80f, 1.00f },   // 14 celeste
    { 0.78f, 0.60f, 1.00f },   // 15 lila
    { 0.50f, 1.00f, 0.70f },   // 16 menta
    { 1.00f, 0.68f, 0.45f },   // 17 durazno
    { 0.05f, 0.95f, 0.70f },   // 18 turquesa
    { 0.35f, 0.15f, 1.00f },   // 19 índigo
    { 1.00f, 0.38f, 0.25f },   // 20 coral
    { 1.00f, 0.62f, 0.05f },   // 21 ámbar
    { 0.95f, 0.10f, 0.55f },   // 22 fucsia
    { 0.05f, 0.45f, 1.00f },   // 23 zafiro
    { 1.00f, 0.93f, 0.62f },   // 24 crema
};

// Eng, Spn, Por (eUserLanguage); sin idioma elegido, inglés.
const char* const kNames[3][kMax] = {
    { "Cyan", "Green", "Purple", "Gold", "Orange", "Red", "Blue", "White", "Yellow", "Magenta", "Lime", "Black", "Pink", "Sky Blue", "Lilac", "Mint", "Peach", "Turquoise", "Indigo", "Coral", "Amber", "Fuchsia", "Sapphire", "Cream" },
    { "Cian", "Verde", "Violeta", "Dorado", "Naranja", "Rojo", "Azul", "Blanco", "Amarillo", "Magenta", "Lima", "Negro", "Rosa", "Celeste", "Lila", "Menta", "Durazno", "Turquesa", "Índigo", "Coral", "Ámbar", "Fucsia", "Zafiro", "Crema" },
    { "Ciano", "Verde", "Violeta", "Dourado", "Laranja", "Vermelho", "Azul", "Branco", "Amarelo", "Magenta", "Lima", "Preto", "Rosa", "Celeste", "Lilás", "Menta", "Pêssego", "Turquesa", "Índigo", "Coral", "Âmbar", "Fúcsia", "Safira", "Creme" },
};

int s_Current = kNone;

// GetItemIndex(14, 100) en el cliente: los agregados van después de los 512
// vanilla, 480 por sección.
constexpr int kCrystalType = ITEM_MAX_VANILLA + 14 * ITEM_MAX_EX_PER_SECTION + (100 - ITEM_MAX_TYPE_VANILLA);
constexpr int kMixCrystalType = kCrystalType + 1;   // (14, 101)
constexpr int kCrystalLevels = 12;                   // +0..+11 cada uno

// Sin modelo propio un item usa uno prestado: un cristal que el server no
// tiene responde con el de la manzana.
bool IsCrystalModel(int model, int type)
{
    return gContentCatalog.HasOwnModel(type) && model == ItemModel(type);
}

} // namespace

bool GetColor(int glow, float rgb[3])
{
    if (Sanitize(glow) == kNone) return false;
    rgb[0] = kColors[glow - 1][0];
    rgb[1] = kColors[glow - 1][1];
    rgb[2] = kColors[glow - 1][2];
    return true;
}

const char* GetTooltip(int glow)
{
    static const char* const kLabel[3] = { "Glow", "Brillo", "Brilho" };
    static char line[64];
    if (Sanitize(glow) == kNone) return "";
    int lang = gUserSettings.GetLanguage();
    if (lang < USER_LANG_ENGLISH || lang >= MAX_USER_LANGUAGE) lang = USER_LANG_ENGLISH;
    snprintf(line, sizeof(line), "%s: %s", kLabel[lang], kNames[lang][glow - 1]);
    return line;
}

const char* ColorName(int glow)
{
    if (Sanitize(glow) == kNone) return "";
    int lang = gUserSettings.GetLanguage();
    if (lang < USER_LANG_ENGLISH || lang >= MAX_USER_LANGUAGE) lang = USER_LANG_ENGLISH;
    return kNames[lang][glow - 1];
}

int Current()
{
    return s_Current;
}

void ReceiveViewport(const unsigned char* msg, int size)
{
    constexpr int kSlots = 7;
    if (!msg || size < 6 + kSlots || !CharactersClient) return;
    const int key = ((msg[4] & 0x7F) << 8) | msg[5];
    const int index = FindCharacterIndex(key);
    if (index < 0 || index >= 400) return;
    CHARACTER* c = AsCharacter((char*)(uintptr_t)CharactersClient + (size_t)index * CHARACTER_STRIDE);
    // 0.97.51: con skin, el color va a las piezas reales (game/item/Skins.h).
    Skins::WriteScope skinScope(c);
    const unsigned char* glow = msg + 6;
    c->Weapon[0].Glow = Sanitize(glow[0]);
    c->Weapon[1].Glow = Sanitize(glow[1]);
    for (int n = 1; n <= 5; n++) {
        c->BodyPart[n].Glow = Sanitize(glow[n + 1]);   // slots 2..6
    }
}

void ReceiveCharacterList(const unsigned char* msg, int size)
{
    constexpr int kSlots = 7;
    constexpr int kPreview = 5;   // los personajes del char-select (F3:00)
    if (!msg || size < 5 + kSlots || !CharactersClient) return;
    const int slot = msg[4];
    if (slot >= kPreview) return;
    CHARACTER* c = AsCharacter((char*)(uintptr_t)CharactersClient + (size_t)slot * CHARACTER_STRIDE);
    const unsigned char* glow = msg + 5;
    c->Weapon[0].Glow = Sanitize(glow[0]);
    c->Weapon[1].Glow = Sanitize(glow[1]);
    for (int n = 1; n <= 5; n++) {
        c->BodyPart[n].Glow = Sanitize(glow[n + 1]);   // slots 2..6
    }
}

int CrystalGlow(int itemType, int level)
{
    if (level < 0 || level >= kCrystalLevels) return kNone;
    if (itemType == kCrystalType)    return Sanitize(level + 1);
    if (itemType == kMixCrystalType) return Sanitize(kCrystalLevels + level + 1);
    return kNone;
}

int CrystalGlowForModel(int model, int level)
{
    if (model < 0) return kNone;
    if (IsCrystalModel(model, kCrystalType))    return CrystalGlow(kCrystalType, level);
    if (IsCrystalModel(model, kMixCrystalType)) return CrystalGlow(kMixCrystalType, level);
    return kNone;
}

const char* CrystalName(int itemType, int level)
{
    const int glow = CrystalGlow(itemType, level);
    if (glow == kNone) return nullptr;
    // El nombre base lo manda el server en el idioma del jugador ("Glow
    // Crystal", "Cristal de Brillo"); el color va antes en inglés y después
    // en español y portugués.
    static char name[96];
    int lang = gUserSettings.GetLanguage();
    if (lang < USER_LANG_ENGLISH || lang >= MAX_USER_LANGUAGE) lang = USER_LANG_ENGLISH;
    const char* base = gContentCatalog.GetItemName(itemType);
    if (lang == USER_LANG_ENGLISH) snprintf(name, sizeof(name), "%s %s", kNames[lang][glow - 1], base);
    else                           snprintf(name, sizeof(name), "%s %s", base, kNames[lang][glow - 1]);
    return name;
}

const char* CrystalNameForModel(int model, int level)
{
    if (model < 0) return nullptr;
    if (IsCrystalModel(model, kCrystalType))    return CrystalName(kCrystalType, level);
    if (IsCrystalModel(model, kMixCrystalType)) return CrystalName(kMixCrystalType, level);
    return nullptr;
}

Scope::Scope(int glow) : m_Saved(s_Current)
{
    s_Current = Sanitize(glow);
}

Scope::~Scope()
{
    s_Current = m_Saved;
}

} // namespace ItemGlow
