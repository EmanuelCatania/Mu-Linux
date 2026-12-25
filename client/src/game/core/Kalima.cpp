// Kalima.cpp
// Kalima de la 0.99: ver game/core/Kalima.h.

#include "stdafx.h"
#include "structs.h"
#include "globals.h"
#include "functions.h"
#include "assets/data/ContentCatalog.h"
#include "assets/model/ModelTypes.h"
#include "game/core/Kalima.h"
#include "game/core/MapManager.h"
#include "game/core/MapNumber.h"
#include "render/BufferedDraw.h"
#include "render/Gfx.h"

#if MU_VERSION >= MU_VERSION_099

#include <cmath>
#include <cstdlib>

namespace {

// Texturas del agua (Content/interface/textures.toml).
constexpr int BITMAP_KALIMA_WATER1 = 1525;   // Object25/water1.tga
constexpr int BITMAP_KALIMA_WATER2 = 1526;   // Object25/water2.jpg

// Sonidos del mapa (Content/audio/sound/sounds.toml, [map.24..29]).
constexpr int SOUND_KALIMA_AMBIENT = 122;    // aKalima.wav, en bucle
constexpr int SOUND_KALIMA_AMBIENT2 = 123;   // aKalima01.wav
constexpr int SOUND_KALIMA_AMBIENT3 = 124;   // aKalima02.wav
constexpr int SOUND_KUNDUN_AMBIENT1 = 128;   // mKundunAmbient1.wav
constexpr int SOUND_KUNDUN_AMBIENT2 = 129;   // mKundunAmbient2.wav

// Nivel medio del agua (5.2 CSWaterTerrain: (onda + 350 + (fondo + 700) / 2) / 2)
// y altura de lo que flota (GetWaterTerrain ~175 + 180).
constexpr float WATER_LEVEL = 350.0f;
constexpr float FLOAT_LEVEL = 355.0f;

// Lado de cada celda de la malla.  5.2 usa 50 y 42 x 42 vértices alrededor del
// héroe; acá la malla cubre lo que ve la cámara ampliada.
constexpr float WATER_CELL = 75.0f;

// Cuadro del portal ya abierto (5.2: queda clavado en el 8 al terminar de
// levantarse; hellgate.bmd tiene una sola acción de 11 claves).
constexpr float GATE_OPEN_FRAME = 8.0f;

CHARACTER* Character(int index)
{
    return reinterpret_cast<CHARACTER*>(CharactersClient + (std::uintptr_t)index * CHARACTER_STRIDE);
}

bool InKalima()
{
    return SceneFlag == 5 && IsKalimaMap(gMapManager.GetCurrentMap());
}

// Oleaje.  5.2 simula ondas sobre una grilla (un filtro de vecinos más dos capas
// de senos); acá va sólo la parte periódica, con la misma amplitud total
// (unas 25 unidades), que es la que se ve con el mapa en calma.
struct Wave { float kx, ky, speed, height; };
constexpr Wave kWaves[] = {
    { 0.018f, 0.000f, 1.10f, 10.0f },
    { 0.000f, 0.016f, -0.90f, 10.0f },
    { 0.017f, 0.017f, 1.70f, 6.0f },
    { 0.015f, -0.015f, -1.30f, 6.0f },
};

// Altura y normal del agua en (x, y).
float WaterAt(float x, float y, float time, float normal[3])
{
    float height = WATER_LEVEL, slopeX = 0.0f, slopeY = 0.0f;
    for (const Wave& wave : kWaves) {
        const float phase = x * wave.kx + y * wave.ky + time * wave.speed;
        height += std::sin(phase) * wave.height;
        const float slope = std::cos(phase) * wave.height;
        slopeX += slope * wave.kx;
        slopeY += slope * wave.ky;
    }
    const float length = std::sqrt(slopeX * slopeX + slopeY * slopeY + 1.0f);
    normal[0] = -slopeX / length;
    normal[1] = -slopeY / length;
    normal[2] = 1.0f / length;
    return height;
}

// Un vértice de la malla.  Las coordenadas de textura salen de la normal (5.2:
// u = N.y / 2 + 0.5, v = N.z / 2 + 0.1), que es lo que le da el aspecto de espejo.
void WaterVertex(float x, float y, float time, bool shine)
{
    float normal[3];
    const float z = WaterAt(x, y, time, normal);
    if (shine) {
        // 5.2: color (a, 2.5a, 3a) con a = 1 - N . (1, -1, 1).
        float a = 1.0f - (normal[0] - normal[1] + normal[2]);
        if (a < 0.0f) a = 0.0f;
        if (a > 1.0f) a = 1.0f;
        BufferedDraw::Color3f(a, a * 2.5f > 1.0f ? 1.0f : a * 2.5f, a * 3.0f > 1.0f ? 1.0f : a * 3.0f);
    }
    BufferedDraw::TexCoord2f(normal[1] * 0.5f + 0.5f, normal[2] * 0.5f + 0.1f);
    BufferedDraw::Vertex3f(x, y, shine ? z + 0.5f : z);
}

void WaterPass(float x0, float y0, int columns, int rows, float time, bool shine)
{
    for (int row = 0; row < rows; ++row) {
        const float y = y0 + (float)row * WATER_CELL;
        BufferedDraw::Begin(BufferedDraw::Primitive::TriangleStrip);
        for (int column = 0; column <= columns; ++column) {
            const float x = x0 + (float)column * WATER_CELL;
            WaterVertex(x, y, time, shine);
            WaterVertex(x, y + WATER_CELL, time, shine);
        }
        BufferedDraw::End();
    }
}

// Tipos de objeto de Object25 con comportamiento propio (5.2 GMHellas.cpp).
bool IsEmitter(int type) { return type >= 35 && type <= 40; }                    // luces, cascadas y espuma
bool IsFloatingPlant(int type) { return type == 15 || type == 29 || type == 32; }

void TickGates()
{
    if (!CharactersClient) return;
    // El pulso de la malla interior (5.2 MoveHellasMonsterVisual).
    const float pulse = std::sin(WorldTime * 0.001f) * 0.5f + 0.5f;
    for (int i = 0; i < 400; ++i) {
        CHARACTER* c = Character(i);
        OBJECT* o = &c->Object;
        if (!o->Live || !Kalima_IsGate(c->MonsterIndex)) continue;
        const CatalogMonster* gate = gContentCatalog.GetMonster(c->MonsterIndex);
        if (!gate || gate->Model != o->Type) continue;
        // Un NPC cambia de acción al hablarle o al quedar en reposo, y con eso
        // el cuadro vuelve a 0 (cerrado): el portal queda siempre abierto.
        o->CurrentAction = 0;
        o->PriorAction = 0;
        o->AnimationFrame = GATE_OPEN_FRAME;
        o->PriorAnimationFrame = GATE_OPEN_FRAME;
        o->BlendMesh = 1;
        o->BlendMeshLight = pulse;
    }
}

// Los ítems del piso flotan: el terreno está a z = 240, debajo del agua.
void FloatItems()
{
    for (int slot = 0; slot < 1000; ++slot) {
        unsigned char* item = (unsigned char*)Items + slot * GROUND_ITEM_STRIDE;
        if (item[72] == 0) continue;
        float& z = *(float*)(item + 96);
        if (z < FLOAT_LEVEL) z = FLOAT_LEVEL;
    }
}

} // namespace

void Kalima_CreateObject(OBJECT& o, int type)
{
    if (IsEmitter(type)) o.HiddenMesh = -2;
    if (IsFloatingPlant(type)) o.Position[2] = FLOAT_LEVEL;
}

void Kalima_SetupMonster(CHARACTER* c, int type)
{
    if (!c || !Kalima_IsGate(type)) return;
    OBJECT* o = &c->Object;
    // La única acción del modelo es la de levantarse: sin avance, el cuadro que
    // fija TickGates es el que se dibuja.
    BMD* model = AsModel(Models + (intptr_t)o->Type * BMD_STRIDE);
    if (model->Actions && model->NumActions > 0) ModelActionSpeed(model->Actions, 0) = 0.0f;
    o->CurrentAction = 0;
    o->PriorAction = 0;
    o->AnimationFrame = GATE_OPEN_FRAME;
    o->PriorAnimationFrame = GATE_OPEN_FRAME;
    o->BlendMesh = 1;
}

void Kalima_Tick()
{
    if (SceneFlag != 5) return;
    TickGates();   // el portal se abre en cualquier mapa
    if (!InKalima()) return;

    // 5.2 MoveHellasObjectSetting: el ambiente en bucle y, cada 100 cuadros, uno
    // de los dos sonidos sueltos.
    PlayBuffer(SOUND_KALIMA_AMBIENT, nullptr, 1);
    if (MoveSceneFrame % 100 == 0)
        PlayBuffer(std::rand() % 2 ? SOUND_KALIMA_AMBIENT2 : SOUND_KALIMA_AMBIENT3, nullptr, 0);

    // La zona de Kundun (5.2: x 25..51, y 44..119).  5.2 la condiciona con una
    // tabla de niveles que quedó sin efecto; Kundun sólo está en Kalima 6.
    if (gMapManager.GetCurrentMap() == MAP_KALIMA6 && Hero && MoveSceneFrame % 50 == 0) {
        const OBJECT* hero = AsObject(Hero);
        const int x = (int)(hero->Position[0] * 0.01f), y = (int)(hero->Position[1] * 0.01f);
        if (x >= 25 && x <= 51 && y >= 44 && y <= 119)
            PlayBuffer(std::rand() % 2 ? SOUND_KUNDUN_AMBIENT1 : SOUND_KUNDUN_AMBIENT2, nullptr, 0);
    }

    FloatItems();
}

void Kalima_RenderWater()
{
    if (!InKalima() || !Hero) return;

    const OBJECT* hero = AsObject(Hero);
    float half = CameraViewFar * 1.2f;
    if (half < 2400.0f) half = 2400.0f;
    if (half > 4800.0f) half = 4800.0f;
    const int cells = (int)(half * 2.0f / WATER_CELL);
    // La malla se ancla a la grilla del mundo: si siguiera al héroe, los vértices
    // se correrían con él y el oleaje titilaría.
    const float x0 = std::floor((hero->Position[0] - half) / WATER_CELL) * WATER_CELL;
    const float y0 = std::floor((hero->Position[1] - half) / WATER_CELL) * WATER_CELL;
    const float time = (float)(std::fmod((double)WorldTime, 3600000.0) / 1000.0);

    // 5.2 CSWaterTerrain::Render, dos pasadas: la base con alpha-test y color
    // fijo, y el brillo sumado encima.  El agua recibe sombra pero no la proyecta.
    Gfx::SetShadowCasting(false);
    GL_SetBlendSrcOver('\x01');
    GL_BindTextureSlot(BITMAP_KALIMA_WATER1);
    BufferedDraw::Color3f(0.2f, 0.5f, 0.65f);
    WaterPass(x0, y0, cells, cells, time, false);

    GL_SetBlendAdditive();
    GL_BindTextureSlot(BITMAP_KALIMA_WATER2);
    WaterPass(x0, y0, cells, cells, time, true);

    BufferedDraw::Color3f(1.0f, 1.0f, 1.0f);
    GL_SetBlendSrcOver('\x01');
    Gfx::SetShadowCasting(true);
}

#endif
