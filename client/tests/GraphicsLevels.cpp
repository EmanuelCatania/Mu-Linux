// Los niveles gráficos y el aviso de PC lenta, sin el juego.
#include "app/config/GraphicsLevels.h"
#include "app/core/SlowFrames.h"

#include <cstdio>
#include <cstdlib>

namespace {

void Require(bool ok, const char* what)
{
	if (ok) return;
	std::printf("falla: %s\n", what);
	std::exit(1);
}

// Cuadros de `seconds` durante `total` segundos; true si en alguno dice que sí.
bool Draws(SlowFrames& frames, double seconds, double total, int map = 0, int fpsLimit = 60, bool effects = true)
{
	bool slow = false;
	for (double t = 0; t < total; t += seconds) slow = frames.Add(seconds, map, fpsLimit, effects) || slow;
	return slow;
}

} // namespace

int main()
{
	using namespace GraphicsLevels;
	for (const Setting& s : kSettings)
	{
		for (int level = Low; level < LevelCount; ++level)
			Require(UserOptionTable::InRange(s.option, s.Value(level)), s.option.key);
		Require(s.Value(Medium) == s.option.def, "Medio es el valor por defecto");
		Require(Find(s.option.section, s.option.key) == &s, "cada opción una vez en la tabla");
	}
	// Cada nivel se reconoce como él mismo: los tres son distintos.
	for (int level = Low; level < LevelCount; ++level)
		Require(Match([level](const Setting& s) { return s.Value(level); }) == level, "nivel elegido");
	Require(Match([](const Setting& s) { return s.id == Id::Bloom ? 2 : s.Value(Medium); }) == -1, "cambiado a mano");
	// Ningún nivel prende las HD (las manda a descargar); a mano sí cuentan.
	Require(!Find("Window", "HDTextures") && ByHand("Window", "HDTextures") && !ByHand("Window", "VSync"), "texturas HD");

	SlowFrames slow;
	Require(!Draws(slow, 0.1, 14), "PC lenta: antes de los 5 + 10 segundos no");
	Require(Draws(slow, 0.1, 2), "PC lenta: 10 cuadros por segundo");

	SlowFrames fine;
	Require(!Draws(fine, 1.0 / 25, 60), "25 cuadros por segundo alcanzan");
	Require(!fine.Add(30.0, 0, 60, true) && !Draws(fine, 1.0 / 60, 30), "un tirón suelto no cuenta");

	SlowFrames opengl;
	Require(!Draws(opengl, 0.1, 60, 0, 60, false), "sin los efectos (OpenGL) no se baja");

	SlowFrames limited;
	Require(!Draws(limited, 1.0 / 15, 60, 0, 15), "un límite de 15 puesto a mano no es una PC lenta");

	SlowFrames away;
	for (int i = 0; i < 20; ++i)
		Require(!Draws(away, 0.1, 12) && !Draws(away, 0.1, 1, -1), "fuera del mundo o en segundo plano vuelve a empezar");
	SlowFrames maps;
	for (int i = 0; i < 20; ++i) Require(!Draws(maps, 0.1, 12, i % 2), "cada mapa empieza de nuevo");

	std::printf("graphics_levels: todo bien\n");
	return 0;
}
