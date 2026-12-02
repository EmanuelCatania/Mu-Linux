#pragma once

// Los .toml de Content, vistos a través de los packs cifrados
// (update/ContentPack.h).  De la que gana a la que pierde:
//
//   1. User/Cache/content.mupak   el del operador.  Se abre recién cuando el
//                                 ConnectServer manda su clave (F4:19) y sólo
//                                 tiene los archivos de su manifiesto.
//   2. Content/content.mupak      el de fábrica, con la clave pública.
//      Content/**/*.toml          sueltos, sólo si no hay pack de fábrica (una
//                                 copia de desarrollo o una instalación vieja).
//
// Con pack de fábrica los .toml sueltos no se leen: agregar uno no cambia nada.
// Init instala los lectores de TomlLines y de ContentLayers.

#include <cstdint>
#include <string>
#include <vector>

namespace ContentStore {

// Abre el pack de fábrica.  Antes de ContentLayers::Init.
void Init();

// Clave del operador (32 bytes): abre su pack, si hay uno y es de esa clave.
// La clave queda sólo en memoria.  true si el pack del operador quedó abierto.
bool ActivateServer(const std::uint8_t key[32]);
bool HasServerKey();

// `path` relativa a Content/, con '/'.
bool Read(const std::string& path, std::string& text);
bool Hash(const std::string& path, std::uint8_t hash[32]);

// Todos los .toml que se ven (sin repetir), relativos a Content/.
void List(std::vector<std::string>& paths);

struct File {
    std::string path;
    std::string data;
};

// Reemplaza el pack del operador por `files` (lo que manda su manifiesto),
// cifrado con su clave.  Si ya tiene exactamente eso no escribe nada.
// `changed` = cambió lo que se lee.  false si no hay clave o no se pudo escribir.
bool WriteServer(const std::vector<File>& files, bool* changed);

// Para el log: de dónde salen los .toml.
std::string Describe();

} // namespace ContentStore
