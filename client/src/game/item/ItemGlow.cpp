#include "stdafx.h"
#include "game/item/ItemGlow.h"
#include "app/config/UserSettings.h"
#include "game/entity/EntityTypes.h"
#include "globals.h"
#include "functions.h"

namespace ItemGlow {
namespace {

// Los colores de los cristales (las texturas crystal01..08 de los modelos).
const float kColors[kMax][3] = {
    { 0.10f, 0.85f, 1.00f },   // 1 cian
    { 0.20f, 1.00f, 0.25f },   // 2 verde
    { 0.70f, 0.25f, 1.00f },   // 3 violeta
    { 1.00f, 0.78f, 0.15f },   // 4 dorado
    { 1.00f, 0.45f, 0.05f },   // 5 naranja
    { 1.00f, 0.12f, 0.12f },   // 6 rojo
    { 0.15f, 0.35f, 1.00f },   // 7 azul
    { 1.00f, 1.00f, 1.00f },   // 8 blanco
};

// Eng, Spn, Por (eUserLanguage); sin idioma elegido, inglés.
const char* const kNames[3][kMax] = {
    { "Cyan", "Green", "Purple", "Gold", "Orange", "Red", "Blue", "White" },
    { "Cian", "Verde", "Violeta", "Dorado", "Naranja", "Rojo", "Azul", "Blanco" },
    { "Ciano", "Verde", "Violeta", "Dourado", "Laranja", "Vermelho", "Azul", "Branco" },
};

int s_Current = kNone;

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
    const unsigned char* glow = msg + 6;
    c->Weapon[0].Glow = Sanitize(glow[0]);
    c->Weapon[1].Glow = Sanitize(glow[1]);
    for (int n = 1; n <= 5; n++) {
        c->BodyPart[n].Glow = Sanitize(glow[n + 1]);   // slots 2..6
    }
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
