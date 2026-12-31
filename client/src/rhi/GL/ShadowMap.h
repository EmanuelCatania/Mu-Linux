#pragma once
#include "render/BufferedDraw.h"
#include <cstddef>
// DESVIACION: sombras proyectadas en OpenGL (opción). GL dibuja en el momento,
// así que durante la escena se guarda la geometría que proyecta (en el mundo)
// y al cerrarla se arma el mapa de sombras y se oscurece la imagen con un pase
// de pantalla completa que reconstruye cada píxel desde la profundidad.
namespace ShadowMapGL {
struct CasterVertex { float position[3], uv[2]; };
// Escena abierta, con casting activo, y el estado actual proyecta sombra
// (depth test y escritura de profundidad, sin mezcla aditiva).
bool Capturing();
// Lugar para una malla en los buffers del cuadro: el llamador escribe los
// vértices (con Place) y los índices, que son relativos a esa malla.  Los
// punteros valen hasta la próxima reserva; Commit la cierra.
struct Reservation { CasterVertex* vertices; unsigned* indices; unsigned base; const float* toWorld; };
Reservation Reserve(std::size_t vertexCount, std::size_t indexCount);
void Commit(std::size_t vertexCount, std::size_t indexCount);
// Posición en el espacio del modelView actual, pasada al mundo.
inline void Place(CasterVertex& v, const float* m, const float* p, float s, float t) {
    v.position[0] = m[0] * p[0] + m[4] * p[1] + m[8] * p[2] + m[12];
    v.position[1] = m[1] * p[0] + m[5] * p[1] + m[9] * p[2] + m[13];
    v.position[2] = m[2] * p[0] + m[6] * p[1] + m[10] * p[2] + m[14];
    v.uv[0] = s; v.uv[1] = t;
}
// Envío de BufferedDraw con la numeración de primitivas de OpenGL 1.1.
void CaptureImmediate(unsigned mode, const BufferedDraw::Vertex* vertices, std::size_t count);
}
