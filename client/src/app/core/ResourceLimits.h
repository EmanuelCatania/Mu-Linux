#pragma once

// Cupos iniciales del binario; el catálogo puede ampliar ambas tablas.
// No dependen de cabeceras de plataforma ni del ancho de sus punteros.
constexpr int MODEL_MAX_VANILLA = 963;
constexpr int BITMAP_MAX_VANILLA = 1450;

// Slots fijos del cliente por encima del binario, declarados en
// Content/interface/textures.toml (hoy 1520, las cabezas de WDecorOld del modo
// ancho).  El catálogo asigna sus texturas desde acá: antes arrancaba en 1450 y,
// con suficientes texturas agregadas, pisaba esos slots.
constexpr int BITMAP_CLIENT_FIXED_END = 1600;
