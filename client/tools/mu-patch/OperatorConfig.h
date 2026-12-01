#pragma once

// Lo que el operador cambia desde el panel web (sección "Versión y parches"),
// sin tocar variables de entorno ni recrear el contenedor.
//
// Data/Launcher.json: la configuración del launcher que va en launcher.json.
// Cada campo que trae reemplaza al que vino por línea de comandos (las
// variables MU_LAUNCHER_* del entrypoint); un campo vacío o que no está deja
// el de la línea de comandos.  `mu-patch watch --config` lo relee en cada
// pasada, así que un cambio se publica en la vuelta siguiente.
//
//   {
//     "connectServers": [ "mu.ejemplo.com:44405" ],
//     "patchUrls": [ "https://mu.ejemplo.com/updates" ],
//     "base": { "source": "dueño/repo", "tag": "0.97.50", "key": "<64 hex>" },
//     "news": "Texto del launcher",
//     "web": "https://mu.ejemplo.com"
//   }
//
// <published>/status.json: lo que hizo watch en la última pasada, para que el
// panel lo muestre.  No se sirve en /updates/ (no está en la lista de mu-web).

#include "update/Announce.h"

#include <cstdint>
#include <string>

namespace MuPatch {

// Aplica sobre *inout los campos de `text`.  false (y el motivo) si el JSON o
// algún valor no es válido; en ese caso *inout queda como estaba.
bool ApplyOperatorConfig(const std::string& text, Update::Announce& inout, std::string* error);

struct WatchStatus
{
	// Parches: "idle" (todavía no publicó), "published", "unchanged" o "error".
	std::string patchesState = "idle";
	std::string patchesMessage;
	std::int64_t patchesTime = 0;
	// launcher.json: "off" (no se arma), "ok" o "error".
	std::string launcherState = "off";
	std::string launcherMessage;
	// Data/Launcher.json: "none" (no está), "ok" o "error".
	std::string configState = "none";
	std::string configMessage;
};

std::string DumpWatchStatus(const WatchStatus& status, std::int64_t now);

} // namespace MuPatch
