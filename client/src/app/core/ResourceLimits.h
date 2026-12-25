#pragma once

// Cupos iniciales del binario; el catálogo puede ampliar ambas tablas.
// No dependen de cabeceras de plataforma ni del ancho de sus punteros.
constexpr int MODEL_MAX_VANILLA = 963;
// Slots de modelo fijos del cliente por encima del binario (963..999): los
// efectos agregados (EffectIds.h) que no entran en el rango de efectos del 0.97k
// sin pisar uno que el binario crea sin modelo.  Los modelos dinámicos del
// catálogo arrancan después.
constexpr int MODEL_CLIENT_FIXED_END = 1000;
constexpr int BITMAP_MAX_VANILLA = 1450;

// Slots fijos de texturas propias del cliente, por encima de la tabla del
// binario: los usan Content/interface/textures.toml (1520, WDecorOld de la
// pantalla ancha) y el código que los dibuja.  Las texturas que carga el
// catálogo del server arrancan después, en BITMAP_CATALOG_BEGIN: si empezaran
// en BITMAP_MAX_VANILLA, con unas 70 texturas agregadas (un par de sets) el
// contador llegaba a 1520 y pisaba la decoración de la barra.
constexpr int BITMAP_CATALOG_BEGIN = 1600;

// Slots de sonido.  El binario tiene 420 y libera 120..419 al cambiar de
// mapa (Terrain_LegacyLoad), así que un sonido global nuevo sólo entra por
// debajo de 120, donde ya no quedan libres.  Los slots 420..439 son del
// cliente: se cargan al arrancar y no se liberan con el mapa.
constexpr int SOUND_MAX_VANILLA = 420;
constexpr int SOUND_SLOT_COUNT = 460;
