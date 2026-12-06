#pragma once

// Versión de MU que corre el server, escrita en la base al arrancar el
// DataServer (tabla MuServerInfo).  La web y el editor la leen para avisar si
// sus imágenes son de otra línea (0.97 / 0.98 ...).
namespace MuServerInfo
{
	void Write();
}
