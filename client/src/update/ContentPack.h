#pragma once

// Contenedor cifrado de los .toml de Content (content.mupak).
//
// Los .toml del cliente ya no viajan sueltos: van todos en un archivo cifrado
// con XChaCha20-Poly1305 (monocypher).  No se abre con un bloc de notas y
// cualquier byte cambiado hace fallar la verificación.  Hay dos:
//
//   Content/content.mupak     el de fábrica, con kFactoryKey.  Lo arma
//                             `mu-patch content-pack` al publicar la Release.
//   User/Cache/content.mupak  el del operador, con la clave que manda el
//                             ConnectServer (F4:19).  Lo escribe ContentSync.
//
// La clave de fábrica está en el repo, que es público: ese pack sólo evita la
// edición casual.  Lo que protege el contenido del operador es su clave, que
// no se guarda en disco.
//
// Formato:
//   "MUPAK" 01 00 00        8 bytes, también son los datos asociados del AEAD
//   nonce                   24 bytes
//   mac                     16 bytes
//   cifrado                 el resto:
//     u32 cantidad
//     por archivo: u16 largo de la ruta, ruta (relativa a Content/, con '/'),
//                  u32 tamaño, datos
// Todo en little-endian.  El nonce sale de un BLAKE2b del texto con la clave:
// el mismo contenido da el mismo archivo (la Release no lo vuelve a subir si
// no cambió).

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace ContentPack {

constexpr std::size_t kKeySize = 32;

// Clave de ejemplo, pública.  Cada operador cifra lo suyo con la de su server.
extern const std::uint8_t kFactoryKey[kKeySize];

struct File {
    std::string path;   // relativa a Content/, con '/'
    std::string data;
};

// Una ruta que puede ir en el pack: relativa, con '/', sin "." ni "..", sin
// ':' ni '\\' y de 1 a 255 bytes imprimibles.
bool IsValidPath(const std::string& path);

// Arma el pack.  Las rutas se ordenan; una repetida (sin distinguir mayúsculas)
// o inválida es un error.
bool Encode(std::vector<File> files, const std::uint8_t key[kKeySize], std::vector<std::uint8_t>& out,
            std::string* error = nullptr);

// Abre el pack.  false si no es un pack, la clave no es la suya o fue tocado.
bool Decode(const std::uint8_t* data, std::size_t size, const std::uint8_t key[kKeySize], std::vector<File>& out,
            std::string* error = nullptr);

} // namespace ContentPack
