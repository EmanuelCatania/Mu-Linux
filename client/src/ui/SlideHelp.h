#pragma once
#include <deque>
#include <string>
#include <vector>

// Ayuda deslizante (0.98, Webzen 0.98.10): un texto que cruza la franja de
// arriba de la pantalla, de derecha a izquierda.
// DESVIACION: Webzen los traía en slide.bmd y el cliente elegía uno al azar
// cada minuto según el nivel.  Acá los elige el server (Data/Util/Slide.toml,
// por nivel, tipo de cuenta e idioma) y llegan como aviso C1:0D de tipo 10
// (ayuda) u 11 (aviso del server, en negrita; no se apaga desde las opciones).
// El dibujo sigue a CUISlideHelp del 5.2 (UIControls.cpp): franja negra
// translúcida en y = 0, 2.5 px por cuadro a 25 fps, y se frena con el mouse
// encima.
class CSlideHelp {
public:
    void Add(const char* text, bool notice);
    void Clear();
    void Render();

private:
    struct Entry {
        std::string text;
        bool notice = false;
    };
    void Measure();
    std::deque<Entry> m_Queue;      // el primero es el que se está mostrando
    std::vector<int> m_Offset;      // byte donde empieza cada carácter (+ el final)
    std::vector<float> m_Width;     // ancho hasta ese byte, en unidades de 640
    unsigned long m_MeasuredWidth = 0;   // ancho de la interfaz con el que se midió
    float m_Position = 0.0f;        // x del principio del texto
    float m_Speed = 0.0f;           // unidades de 640 por segundo
    float m_Alpha = 0.0f;           // de la franja, 0 a 1
    unsigned long m_LastTick = 0;
    bool m_Started = false;
};
extern CSlideHelp gSlideHelp;
