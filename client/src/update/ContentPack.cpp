#include "update/ContentPack.h"

#include "net/crypto/monocypher.h"

#include <algorithm>
#include <cstring>

namespace ContentPack {

const std::uint8_t kFactoryKey[kKeySize] = {
    0x99, 0x41, 0x8C, 0x92, 0x5A, 0x8A, 0x4A, 0x80, 0x62, 0xE0, 0xE0, 0x28, 0x72, 0xF4, 0xCB, 0x5E,
    0x26, 0x3D, 0x18, 0x91, 0xCE, 0x28, 0x98, 0x5A, 0xCC, 0x68, 0x0F, 0x92, 0xDF, 0xE1, 0xF7, 0xF0,
};

namespace {

const std::uint8_t kMagic[8] = {'M', 'U', 'P', 'A', 'K', 0x01, 0x00, 0x00};
const std::size_t kNonceSize = 24;
const std::size_t kMacSize = 16;
const std::size_t kHeaderSize = sizeof(kMagic) + kNonceSize + kMacSize;
const std::size_t kMaxPlain = 64u * 1024u * 1024u;   // sobra: hoy son ~200 KB
const std::uint32_t kMaxFiles = 100000;

bool Fail(std::string* error, const char* why)
{
    if (error) *error = why;
    return false;
}

std::string Lower(std::string text)
{
    for (char& c : text) if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
    return text;
}

void PutU16(std::vector<std::uint8_t>& out, std::uint32_t v)
{
    out.push_back((std::uint8_t)v);
    out.push_back((std::uint8_t)(v >> 8));
}

void PutU32(std::vector<std::uint8_t>& out, std::uint32_t v)
{
    for (int i = 0; i < 4; ++i) out.push_back((std::uint8_t)(v >> (8 * i)));
}

struct Reader {
    const std::uint8_t* p;
    std::size_t left;
    bool Take(void* out, std::size_t n)
    {
        if (n > left) return false;
        std::memcpy(out, p, n);
        p += n;
        left -= n;
        return true;
    }
    bool U16(std::uint32_t& v)
    {
        std::uint8_t b[2];
        if (!Take(b, 2)) return false;
        v = b[0] | (std::uint32_t)b[1] << 8;
        return true;
    }
    bool U32(std::uint32_t& v)
    {
        std::uint8_t b[4];
        if (!Take(b, 4)) return false;
        v = b[0] | (std::uint32_t)b[1] << 8 | (std::uint32_t)b[2] << 16 | (std::uint32_t)b[3] << 24;
        return true;
    }
};

} // namespace

bool IsValidPath(const std::string& path)
{
    if (path.empty() || path.size() > 255 || path.front() == '/' || path.back() == '/') return false;
    for (unsigned char c : path)
        if (c < 0x20 || c == 0x7F || c == '\\' || c == ':') return false;
    std::size_t start = 0;
    while (start <= path.size()) {
        const std::size_t slash = path.find('/', start);
        const std::string part = path.substr(start, slash == std::string::npos ? std::string::npos : slash - start);
        if (part.empty() || part == "." || part == "..") return false;
        if (slash == std::string::npos) break;
        start = slash + 1;
    }
    return true;
}

bool Encode(std::vector<File> files, const std::uint8_t key[kKeySize], std::vector<std::uint8_t>& out,
            std::string* error)
{
    std::sort(files.begin(), files.end(), [](const File& a, const File& b) {
        const std::string la = Lower(a.path), lb = Lower(b.path);
        return la != lb ? la < lb : a.path < b.path;
    });
    for (std::size_t i = 0; i < files.size(); ++i) {
        if (!IsValidPath(files[i].path)) return Fail(error, "ruta inválida");
        if (i > 0 && Lower(files[i - 1].path) == Lower(files[i].path)) return Fail(error, "ruta repetida");
    }
    if (files.size() > kMaxFiles) return Fail(error, "demasiados archivos");

    std::vector<std::uint8_t> plain;
    PutU32(plain, (std::uint32_t)files.size());
    for (const File& file : files) {
        PutU16(plain, (std::uint32_t)file.path.size());
        plain.insert(plain.end(), file.path.begin(), file.path.end());
        PutU32(plain, (std::uint32_t)file.data.size());
        plain.insert(plain.end(), file.data.begin(), file.data.end());
        if (plain.size() > kMaxPlain) return Fail(error, "el contenido es demasiado grande");
    }

    out.assign(kHeaderSize + plain.size(), 0);
    std::memcpy(out.data(), kMagic, sizeof(kMagic));
    std::uint8_t* nonce = out.data() + sizeof(kMagic);
    std::uint8_t* mac = nonce + kNonceSize;
    crypto_blake2b_keyed(nonce, kNonceSize, key, kKeySize, plain.data(), plain.size());
    crypto_aead_lock(out.data() + kHeaderSize, mac, key, nonce, kMagic, sizeof(kMagic), plain.data(), plain.size());
    crypto_wipe(plain.data(), plain.size());
    return true;
}

bool Decode(const std::uint8_t* data, std::size_t size, const std::uint8_t key[kKeySize], std::vector<File>& out,
            std::string* error)
{
    out.clear();
    if (!data || size < kHeaderSize || std::memcmp(data, kMagic, sizeof(kMagic)) != 0)
        return Fail(error, "no es un content.mupak");
    const std::size_t plainSize = size - kHeaderSize;
    if (plainSize > kMaxPlain) return Fail(error, "el contenido es demasiado grande");
    std::vector<std::uint8_t> plain(plainSize);
    const std::uint8_t* nonce = data + sizeof(kMagic);
    const std::uint8_t* mac = nonce + kNonceSize;
    if (crypto_aead_unlock(plain.data(), mac, key, nonce, kMagic, sizeof(kMagic), data + kHeaderSize, plainSize) != 0)
        return Fail(error, "clave equivocada o archivo modificado");

    Reader in{plain.data(), plain.size()};
    std::uint32_t count = 0;
    if (!in.U32(count) || count > kMaxFiles) return Fail(error, "pack mal formado");
    out.reserve(count);
    for (std::uint32_t i = 0; i < count; ++i) {
        File file;
        std::uint32_t length = 0, bytes = 0;
        if (!in.U16(length) || length > in.left) return Fail(error, "pack mal formado");
        file.path.assign((const char*)in.p, length);
        in.p += length;
        in.left -= length;
        if (!in.U32(bytes) || bytes > in.left) return Fail(error, "pack mal formado");
        file.data.assign((const char*)in.p, bytes);
        in.p += bytes;
        in.left -= bytes;
        if (!IsValidPath(file.path)) return Fail(error, "ruta inválida en el pack");
        out.push_back(std::move(file));
    }
    crypto_wipe(plain.data(), plain.size());
    if (in.left != 0) return Fail(error, "pack mal formado");
    return true;
}

} // namespace ContentPack
