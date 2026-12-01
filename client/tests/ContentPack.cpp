// Pack cifrado de los .toml (update/ContentPack.h): ida y vuelta, clave
// equivocada, bytes cambiados, rutas inválidas y que el mismo contenido dé el
// mismo archivo.

#include "update/ContentPack.h"
#include <cstdio>
#include <string>
#include <vector>

namespace {

int s_Failures = 0;

void Require(bool ok, const char* what)
{
    if (!ok) {
        std::printf("FALLA: %s\n", what);
        ++s_Failures;
    }
}

using ContentPack::File;
using Bytes = std::vector<std::uint8_t>;

const std::uint8_t kOtherKey[ContentPack::kKeySize] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16,
                                                     17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32};

std::vector<File> Sample()
{
    return {
        {"item/models.toml", "[models]\n400 = [\"Data\\\\Item\\\\\", \"Sword\", 1]\n"},
        {"alias.toml", "[alias]\n\"Object8\" = \"map/atlans/objects\"\n"},
        {"monster/01-BullFighter/monster.toml", std::string("source = \"Monster\"\n\0binario\xFF", 28)},
        {"vacio.toml", ""},
    };
}

void RoundTrip()
{
    Bytes pack;
    std::string error;
    Require(ContentPack::Encode(Sample(), ContentPack::kFactoryKey, pack, &error), "armar");
    std::vector<File> files;
    Require(ContentPack::Decode(pack.data(), pack.size(), ContentPack::kFactoryKey, files, &error), "abrir");
    Require(files.size() == 4, "cantidad");
    // Ordenados por ruta sin distinguir mayúsculas.
    Require(files.size() == 4 && files[0].path == "alias.toml" && files[1].path == "item/models.toml"
                && files[2].path == "monster/01-BullFighter/monster.toml" && files[3].path == "vacio.toml",
            "orden");
    const auto sample = Sample();
    for (const File& want : sample) {
        bool found = false;
        for (const File& got : files) found = found || (got.path == want.path && got.data == want.data);
        Require(found, "contenido igual");
    }

    Bytes again;
    Require(ContentPack::Encode(Sample(), ContentPack::kFactoryKey, again) && again == pack,
            "el mismo contenido da el mismo archivo");
    Bytes other;
    Require(ContentPack::Encode(Sample(), kOtherKey, other) && other != pack, "otra clave, otro archivo");

    // Sin texto claro a la vista.
    const std::string raw(pack.begin(), pack.end());
    Require(raw.find("alias") == std::string::npos && raw.find("Monster") == std::string::npos, "cifrado");
}

void Rejects()
{
    Bytes pack;
    Require(ContentPack::Encode(Sample(), ContentPack::kFactoryKey, pack), "armar");
    std::vector<File> files;
    Require(!ContentPack::Decode(pack.data(), pack.size(), kOtherKey, files), "clave equivocada");
    Require(files.empty(), "clave equivocada no deja archivos");
    for (std::size_t at : {std::size_t(0), std::size_t(10), std::size_t(40), pack.size() / 2, pack.size() - 1}) {
        Bytes bad = pack;
        bad[at] ^= 0x01;
        Require(!ContentPack::Decode(bad.data(), bad.size(), ContentPack::kFactoryKey, files), "un byte cambiado");
    }
    Bytes cut(pack.begin(), pack.end() - 1);
    Require(!ContentPack::Decode(cut.data(), cut.size(), ContentPack::kFactoryKey, files), "cortado");
    Require(!ContentPack::Decode(pack.data(), 10, ContentPack::kFactoryKey, files), "muy corto");
    Require(!ContentPack::Decode(nullptr, 0, ContentPack::kFactoryKey, files), "nulo");

    Bytes out;
    Require(!ContentPack::Encode({{"a.toml", "1"}, {"A.toml", "2"}}, ContentPack::kFactoryKey, out), "repetida");
    for (const char* path : {"", "/abs.toml", "a/../b.toml", "./a.toml", "a\\b.toml", "c:x.toml", "a//b.toml", "a/"})
        Require(!ContentPack::Encode({{path, "x"}}, ContentPack::kFactoryKey, out), path);
    Require(ContentPack::Encode({}, ContentPack::kFactoryKey, out), "vacío");
    Require(ContentPack::Decode(out.data(), out.size(), ContentPack::kFactoryKey, files) && files.empty(),
            "vacío abre");
}

} // namespace

int main()
{
    RoundTrip();
    Rejects();
    if (s_Failures) {
        std::printf("%d fallas\n", s_Failures);
        return 1;
    }
    std::printf("ContentPack: ok\n");
    return 0;
}
