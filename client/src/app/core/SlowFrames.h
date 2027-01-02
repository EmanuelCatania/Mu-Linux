#pragma once

// ¿La PC no llega a dibujar el mundo?  Recibe lo que tardó cada cuadro y dice
// que sí cuando el promedio de 10 segundos queda debajo de 20 por segundo.  Sin
// dependencias: la prueba la compila sola.
class SlowFrames
{
public:
	// `map`: el mapa en pantalla, o -1 si el cuadro no cuenta (fuera del mundo o
	// con la ventana atrás).  `fpsLimit`: 0 sin límite.  `effects`: el render que
	// está andando dibuja los efectos que Bajo apaga (WebGPU).  Sin ellos, como
	// con OpenGL, bajar no gana nada y gastaría la única vez.
	bool Add(double seconds, int map, int fpsLimit, bool effects)
	{
		// Un límite puesto debajo de lo que se mide no es una PC lenta.
		if (!effects || map < 0 || map != m_Map || (fpsLimit > 0 && fpsLimit < 25))
		{
			m_Map = map;
			m_Warmup = m_Time = 0;
			m_Frames = 0;
			return false;
		}
		// Un tirón suelto (una carga, el disco) no pesa más que esto.
		if (seconds > 1.0) seconds = 1.0;
		// Los primeros segundos de un mapa todavía cargan cosas.
		if (m_Warmup < 5.0)
		{
			m_Warmup += seconds;
			return false;
		}
		m_Time += seconds;
		++m_Frames;
		if (m_Time < 10.0) return false;
		const bool slow = m_Frames < m_Time * 20.0;
		m_Time = 0;
		m_Frames = 0;
		return slow;
	}

private:
	int m_Map = -1;
	int m_Frames = 0;
	double m_Warmup = 0;
	double m_Time = 0;
};
