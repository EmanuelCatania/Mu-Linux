#pragma once

// Los tres niveles gráficos (Bajo, Medio y Alto): la única tabla, para el
// cliente y el launcher.  Un nivel es una lista de opciones que ya existen y
// no se guarda: el elegido es el que coincide en todas con Config.ini.  Medio es
// el valor por defecto de cada una.  De Antilag sólo entra la sombra plana: al
// medir fue lo único de ahí que pareció ganar algo, poco y sólo con OpenGL, sin
// sacar nada que haga falta para jugar.
// Las texturas HD quedan afuera: prenderlas las manda a descargar, y un nivel
// sólo cambia cómo se dibuja.

#include "app/config/OptionTable.h"

#include <cstring>

namespace GraphicsLevels {

namespace Opt = UserOptionTable;

enum Level { Low, Medium, High, LevelCount };

enum class Id
{
	FpsLimit, TextureQuality, Sharpness, Antialiasing, Shadows, DrawDistance,
	DynamicLights, Bloom, Sky, Underwater, WorldWater,
	DeleteShadows,
};

struct Setting
{
	Id id;
	Opt::IntOption option;
	int low;
	int high;

	constexpr int Value(int level) const { return level == Low ? low : level == High ? high : option.def; }
};

constexpr Setting kSettings[] = {
	{ Id::FpsLimit, Opt::kFpsLimit, 30, 60 },
	{ Id::TextureQuality, Opt::kTextureQuality, 0, 2 },
	{ Id::Sharpness, Opt::kSharpness, 0, 0 },
	{ Id::Antialiasing, Opt::kAntialiasing, 0, 2 },
	{ Id::Shadows, Opt::kShadows, 0, 2 },
	{ Id::DrawDistance, Opt::kDrawDistance, 0, 2 },
	{ Id::DynamicLights, Opt::kDynamicLights, 0, 1 },
	{ Id::Bloom, Opt::kBloom, 0, 1 },
	{ Id::Sky, Opt::kSky, 0, 1 },
	{ Id::Underwater, Opt::kUnderwater, 0, 2 },
	{ Id::WorldWater, Opt::kWorldWater, 0, 1 },
	{ Id::DeleteShadows, { "Antilag", Opt::kAntilagKeys[0], 0, 1, 0 }, 1, 0 },
};

// 0 en Config.ini: el juego ya no baja solo a Bajo.  Queda así al elegir un
// nivel, al cambiar a mano una opción de la tabla o las texturas HD y después de
// bajar una vez.
constexpr Opt::IntOption kAutoLow{ "Window", "GraphicsAuto", 0, 1, 1 };

// La opción de la tabla con esa sección y clave, o nullptr.
inline const Setting* Find(const char* section, const char* key)
{
	for (const Setting& s : kSettings)
		if (!std::strcmp(s.option.section, section) && !std::strcmp(s.option.key, key)) return &s;
	return nullptr;
}

// La opción gráfica que, cambiada a mano, deja la marca de arriba: las de la
// tabla y las texturas HD.  nullptr si no es una de ellas.
inline const Opt::IntOption* ByHand(const char* section, const char* key)
{
	if (const Setting* s = Find(section, key)) return &s->option;
	const bool hd = !std::strcmp(Opt::kHDTextures.section, section) && !std::strcmp(Opt::kHDTextures.key, key);
	return hd ? &Opt::kHDTextures : nullptr;
}

// El nivel cuyos valores coinciden todos con los que hay, o -1.  `read` devuelve
// el valor que tiene una opción.
template <class Read>
int Match(Read read)
{
	for (int level = Low; level < LevelCount; ++level)
	{
		bool all = true;
		for (const Setting& s : kSettings)
			if (read(s) != s.Value(level))
			{
				all = false;
				break;
			}
		if (all) return level;
	}
	return -1;
}

} // namespace GraphicsLevels
