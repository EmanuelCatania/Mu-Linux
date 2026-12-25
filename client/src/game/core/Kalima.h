#pragma once
// Kalima (0.99).  El 0.97.11 no tiene el mapa: la parte de cliente sale de
// MU 5.2 (GMHellas.cpp, CSWaterTerrain.cpp y los ganchos InHellas() de
// ZzzCharacter.cpp, ZzzObject.cpp y ZzzScene.cpp) y los datos, del cliente
// 0.99B+ (World25, Object25, Monster64..70.bmd, hellgate.bmd).
//
// Los seis niveles son los mapas 24..29 (MAP_KALIMA1..6) y comparten mundo.
// El terreno no se dibuja: el piso son los objetos del mapa y, a z = 350, una
// malla de agua translúcida que cubre a los personajes hasta la cintura.  Se
// nada como en Atlans (swimmable en maps.toml).
//
// El portal lo crea el server como NPC (clases 901..906, una por nivel) con el
// modelo hellgate.bmd; se entra caminando hasta él, sin paquete del cliente.
// En Webzen son las clases 152..157; acá el 152 es Karane, así que van al rango
// propio (900 en adelante).
//
// Las variantes "grandes" (Death Centurion, Illusion of Kundun) comparten modelo
// con la chica y llevan SubType 9: los sitios que reproducen el banco de sonidos
// del modelo le suman 5 (Character_Motion.cpp, Scene_CharSelect_Nav.cpp).

#if MU_VERSION >= MU_VERSION_099

struct OBJECT;
struct CHARACTER;

// Clases de Monster.txt del portal a Kalima 1..6.
constexpr int KALIMA_GATE_FIRST = 901;
constexpr int KALIMA_GATE_LAST = 906;

inline bool Kalima_IsGate(int type) { return type >= KALIMA_GATE_FIRST && type <= KALIMA_GATE_LAST; }

// Objeto del mapa recién creado: oculta los emisores (cascadas y luces, que en
// el .obj son cajas) y pone a flotar las plantas (5.2 MoveHellasVisual y
// RenderHellasVisual).
void Kalima_CreateObject(OBJECT& o, int type);

// Monstruo o NPC recién creado desde el catálogo: deja el portal abierto.
void Kalima_SetupMonster(CHARACTER* c, int type);

// Una vez por tick de juego: ambiente del mapa, portales y los ítems del piso,
// que flotan sobre el agua (5.2: z = agua + 180).
void Kalima_Tick();

// La malla de agua (5.2 CSWaterTerrain::Render).  Se dibuja después de los
// personajes y de los ítems del piso y antes de los efectos.
void Kalima_RenderWater();

#endif
