#pragma once

// Selección de personaje de la 0.99.15 (scenes/v099/Scene_CharSelect.cpp).
// Las funciones de la escena son las mismas de scenes/v097/Scene_CharSelect.h;
// acá va lo que la 0.99 agrega.

// Texturas del fondo 2D (Content/interface/textures.toml [char_select_099]).
// Slots fijos del cliente, por debajo de BITMAP_CATALOG_BEGIN.
constexpr int BITMAP_SELECT_BACK_LEFT  = 1527;   // Logo/v099/back1   256x256
constexpr int BITMAP_SELECT_BACK_RIGHT = 1528;   // Logo/v099/back2   256x256
constexpr int BITMAP_SELECT_MOON       = 1529;   // Logo/v099/bkmoon   45x36
constexpr int BITMAP_SELECT_CLOUD_BANK = 1530;   // Logo/v099/bkcloud 206x42
constexpr int BITMAP_SELECT_CLOUD      = 1531;   // Logo/v099/cloud   256x123
constexpr int BITMAP_SELECT_BACKDROP_BEGIN = BITMAP_SELECT_BACK_LEFT;
constexpr int BITMAP_SELECT_BACKDROP_END   = BITMAP_SELECT_CLOUD + 1;
