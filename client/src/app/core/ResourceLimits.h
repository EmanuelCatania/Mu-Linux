#pragma once

// Cupos iniciales del binario; el catálogo puede ampliar ambas tablas.
// No dependen de cabeceras de plataforma ni del ancho de sus punteros.
constexpr int MODEL_MAX_VANILLA = 963;
constexpr int BITMAP_MAX_VANILLA = 1450;

// Slots fijos de texturas propias del cliente, por encima de la tabla del
// binario: los usan Content/interface/textures.toml (1520, WDecorOld de la
// pantalla ancha) y el código que los dibuja.  Las texturas que carga el
// catálogo del server arrancan después, en BITMAP_CATALOG_BEGIN: si empezaran
// en BITMAP_MAX_VANILLA, con unas 70 texturas agregadas (un par de sets) el
// contador llegaba a 1520 y pisaba la decoración de la barra.
constexpr int BITMAP_CATALOG_BEGIN = 1600;
