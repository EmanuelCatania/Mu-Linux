#include "stdafx.h"
#include "assets/data/ContentStore.h"
#include "assets/data/TomlLines.h"
#include "app/util/Sha256.h"
#include "platform/ContentLayers.h"
#include "platform/UserPath.h"
#include "platform/Web/WebFiles.h"
#include "update/ContentPack.h"

#include <algorithm>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <mutex>
#include <sstream>
#include <system_error>
#include <unordered_map>
#include <unordered_set>

extern "C" void DbgLogPublic(const char* msg);

namespace ContentStore {

namespace {

namespace fs = std::filesystem;

struct Layer {
    bool loaded = false;
    std::unordered_map<std::string, File> files;   // clave en minúsculas
};

struct State {
    Layer server;
    Layer factory;
};

std::mutex s_Mutex;
std::shared_ptr<const State> s_Current = std::make_shared<State>();
std::uint8_t s_Key[ContentPack::kKeySize] = {};
bool s_HasKey = false;

const char kFactoryPack[] = "Content/content.mupak";

void Log(const std::string& text)
{
    DbgLogPublic(("ContentStore: " + text).c_str());
}

std::string Lower(std::string text)
{
    for (char& c : text) if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
    return text;
}

// '\\' a '/', sin "./" ni barras repetidas al principio.
std::string Normalize(const std::string& path)
{
    std::string out;
    for (char c : path) {
        if (c == '\\') c = '/';
        if (c == '/' && (out.empty() || out.back() == '/')) continue;
        out += c;
    }
    while (out.compare(0, 2, "./") == 0) out.erase(0, 2);
    return out;
}

std::string ServerPackPath()
{
    return std::string(Platform::UserDir()) + "Cache/content.mupak";
}

std::shared_ptr<const State> Current()
{
    std::lock_guard<std::mutex> lock(s_Mutex);
    return s_Current;
}

bool ReadDisk(const fs::path& path, std::string& out)
{
    std::ifstream file(path, std::ios::binary);
    if (!file) return false;
    out.assign(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
    return true;
}

bool LoadPack(const fs::path& path, const std::uint8_t key[ContentPack::kKeySize], Layer& layer, std::string& error)
{
    std::string raw;
    if (!ReadDisk(path, raw)) {
        error = "no está";
        return false;
    }
    std::vector<ContentPack::File> files;
    if (!ContentPack::Decode((const std::uint8_t*)raw.data(), raw.size(), key, files, &error)) return false;
    layer.loaded = true;
    for (auto& file : files) {
        File entry{file.path, std::move(file.data)};
        layer.files.emplace(Lower(entry.path), std::move(entry));
    }
    return true;
}

// Escribe en un temporal y lo pone en su lugar: un corte a mitad de camino no
// deja un pack roto.
bool WriteDisk(const fs::path& target, const std::vector<std::uint8_t>& data)
{
    fs::path temp = target;
    temp += ".tmp";
    std::error_code ec;
    fs::create_directories(target.parent_path(), ec);
    {
        std::ofstream file(temp, std::ios::binary | std::ios::trunc);
        if (!file) return false;
        file.write((const char*)data.data(), (std::streamsize)data.size());
        if (!file) return false;
    }
    fs::rename(temp, target, ec);
    if (ec) {
        fs::remove(temp, ec);
        return false;
    }
    return true;
}

bool ReadFrom(const State& state, const std::string& path, std::string& text)
{
    const std::string key = Lower(Normalize(path));
    if (auto it = state.server.files.find(key); it != state.server.files.end()) {
        text = it->second.data;
        return true;
    }
    if (state.factory.loaded) {
        auto it = state.factory.files.find(key);
        if (it == state.factory.files.end()) return false;
        text = it->second.data;
        return true;
    }
    const std::string disk = "Content/" + Normalize(path);
    Platform::WebFiles::Ensure(disk);
    return ReadDisk(fs::u8path(disk), text);
}

// Lector de TomlLines: rutas "Content/..."; cualquier otra se abre del disco.
bool TomlReader(const char* path, std::string& text)
{
    const std::string normalized = Normalize(path ? path : "");
    if (Lower(normalized.substr(0, 8)) == "content/") return Read(normalized.substr(8), text);
    return ReadDisk(fs::u8path(normalized), text);
}

bool LayersRead(const std::string& path, std::string& text) { return Read(path, text); }
void LayersList(std::vector<std::string>& paths) { List(paths); }

} // namespace

void Init()
{
    auto state = std::make_shared<State>();
    Platform::WebFiles::Ensure(kFactoryPack);
    std::string error;
    if (LoadPack(fs::u8path(kFactoryPack), ContentPack::kFactoryKey, state->factory, error)) {
        Log("pack de fábrica con " + std::to_string(state->factory.files.size()) + " archivos");
    } else {
        state->factory = Layer{};
        if (error != "no está") Log(std::string(kFactoryPack) + ": " + error + "; se leen los .toml sueltos");
    }
    {
        std::lock_guard<std::mutex> lock(s_Mutex);
        state->server = s_Current->server;
        s_Current = state;
    }
    TomlLines::Reader() = TomlReader;
    Platform::ContentLayers::TomlSource source;
    source.read = LayersRead;
    source.list = LayersList;
    Platform::ContentLayers::SetTomlSource(source);
}

bool ActivateServer(const std::uint8_t key[32])
{
    Layer server;
    std::string error;
    const bool loaded = LoadPack(fs::u8path(ServerPackPath()), key, server, error);
    if (!loaded) {
        server = Layer{};
        if (error != "no está") Log("el pack del operador no abre con su clave (" + error + "): se vuelve a bajar");
    }
    std::lock_guard<std::mutex> lock(s_Mutex);
    std::memcpy(s_Key, key, sizeof(s_Key));
    s_HasKey = true;
    auto state = std::make_shared<State>(*s_Current);
    state->server = std::move(server);
    s_Current = state;
    return loaded;
}

bool HasServerKey()
{
    std::lock_guard<std::mutex> lock(s_Mutex);
    return s_HasKey;
}

bool Read(const std::string& path, std::string& text)
{
    return ReadFrom(*Current(), path, text);
}

bool Hash(const std::string& path, std::uint8_t hash[32])
{
    std::string text;
    if (!Read(path, text)) return false;
    CSha256 sha;
    sha.Update(text.data(), text.size());
    sha.Final(hash);
    return true;
}

void List(std::vector<std::string>& paths)
{
    const auto state = Current();
    std::unordered_set<std::string> seen;
    auto add = [&](const std::string& path) {
        if (seen.insert(Lower(path)).second) paths.push_back(path);
    };
    for (const auto& [key, file] : state->server.files) add(file.path);
    if (state->factory.loaded) {
        for (const auto& [key, file] : state->factory.files) add(file.path);
        return;
    }
    std::error_code error;
    for (fs::recursive_directory_iterator it("Content", fs::directory_options::skip_permission_denied, error), stop;
         !error && it != stop; it.increment(error))
        if (it->is_regular_file(error) && Lower(it->path().extension().string()) == ".toml")
            add(it->path().lexically_relative("Content").generic_string());
}

bool WriteServer(const std::vector<File>& files, bool* changed)
{
    if (changed) *changed = false;
    std::uint8_t key[ContentPack::kKeySize];
    std::shared_ptr<const State> state;
    {
        std::lock_guard<std::mutex> lock(s_Mutex);
        if (!s_HasKey) return false;
        std::memcpy(key, s_Key, sizeof(key));
        state = s_Current;
    }
    bool same = state->server.files.size() == files.size();
    for (std::size_t i = 0; same && i < files.size(); ++i) {
        auto it = state->server.files.find(Lower(files[i].path));
        same = it != state->server.files.end() && it->second.data == files[i].data;
    }
    if (same) return true;

    std::vector<ContentPack::File> pack;
    pack.reserve(files.size());
    for (const File& file : files) pack.push_back({file.path, file.data});
    std::vector<std::uint8_t> data;
    std::string error;
    const bool encoded = ContentPack::Encode(pack, key, data, &error);
    std::memset(key, 0, sizeof(key));
    if (!encoded) {
        Log("no se pudo armar el pack del operador: " + error);
        return false;
    }
    if (!WriteDisk(fs::u8path(ServerPackPath()), data)) {
        Log("no se pudo escribir " + ServerPackPath());
        return false;
    }
    Layer server;
    server.loaded = true;
    for (const File& file : files) server.files.emplace(Lower(file.path), file);
    {
        std::lock_guard<std::mutex> lock(s_Mutex);
        auto next = std::make_shared<State>(*s_Current);
        next->server = std::move(server);
        s_Current = next;
    }
    if (changed) *changed = true;
    return true;
}

std::string Describe()
{
    const auto state = Current();
    std::string text = state->factory.loaded
        ? "pack de fábrica (" + std::to_string(state->factory.files.size()) + ")"
        : std::string(".toml sueltos");
    if (state->server.loaded)
        text += " + pack del operador (" + std::to_string(state->server.files.size()) + ")";
    return text;
}

} // namespace ContentStore
