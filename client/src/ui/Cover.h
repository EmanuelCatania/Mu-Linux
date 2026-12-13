#pragma once
#include <vector>

// Ventanas flotantes (skins, correo) contra lo que se dibuja en otro pase.
// Los modelos 3D de los ítems y de las vistas previas van después que toda la
// interfaz 2D, así que una ventana no los tapa sola: se dibujan recortados a
// lo que las ventanas de adelante dejan a la vista.
namespace Ui::Cover {

struct Area { int x, y, w, h; };   // coordenadas 640x480

// `area` menos cada una de `covers`: los rectángulos que quedan a la vista.
std::vector<Area> Visible(const Area& area, const std::vector<Area>& covers);

// Recorta lo que se dibuje desde acá a `area` (Gfx::NoClip lo saca).
void Clip(const Area& area);

// Las ventanas flotantes abiertas, que tapan a los ítems de los paneles.
std::vector<Area> Floating();

}
