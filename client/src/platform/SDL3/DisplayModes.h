#pragma once

// Resoluciones que el monitor tiene como modo de pantalla.  Las usan el menú de
// opciones del juego, el arranque y el launcher para no ofrecer ni aplicar una
// resolución que el monitor no tiene: en pantalla completa SDL caía al modo más
// cercano y la ventana quedaba más grande que la pantalla (el mouse no llegaba
// al borde de abajo).
//
// Sin datos del monitor (sin pantalla o sin lista de modos) no se filtra nada.

#include <SDL3/SDL.h>

namespace DisplayModes {

// display 0: la pantalla principal.
inline bool HasMode(SDL_DisplayID display, unsigned width, unsigned height)
{
	if (!display) display = SDL_GetPrimaryDisplay();
	if (!display) return true;
	int count = 0;
	SDL_DisplayMode** modes = SDL_GetFullscreenDisplayModes(display, &count);
	if (!modes) return true;
	bool found = count <= 0;
	for (int i = 0; i < count && !found; ++i)
		found = modes[i] && static_cast<unsigned>(modes[i]->w) == width && static_cast<unsigned>(modes[i]->h) == height;
	SDL_free(modes);
	return found;
}

} // namespace DisplayModes
