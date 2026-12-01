#include "stdafx.h"
#include "net/ContentSync.h"
#include "net/ContentSyncCore.h"
#include "net/LauncherPolicy.h"
#include "net/NetChannel.h"
#include "net/Network.h"
#include "net/Protocol/ProtocolBase.h"
#include "net/Protocol/ConnectServerProtocol.h"
#include "app/util/Sha256.h"
#include "assets/data/AssetList.h"
#include "assets/data/ContentStore.h"
#include "platform/ContentLayers.h"
#include "platform/ISocket.h"
#include "platform/ITimer.h"
#include "platform/Text.h"
#include "platform/UserPath.h"

#include <cstring>
#include <fstream>
#include <map>
#include <string>
#include <vector>

extern "C" void DbgLogPublic(const char* msg);
extern bool CreateSocketNoExit(const char* ip, unsigned int port);

namespace ContentSync {

namespace {

using ContentSyncCore::Entry;

enum class Stage { Idle, Connecting, Manifest, Files, Done };

const std::uint32_t kConnectTimeout = 3000;   // conectar y terminar el saludo
const std::uint32_t kIdleTimeout = 3000;      // sin respuesta en medio de la descarga
const std::uint32_t kTotalTimeout = 60000;    // tope de toda la sincronización
const int kMaxRestarts = 3;                   // veces que se acepta "el manifiesto cambió"

Stage s_Stage = Stage::Idle;
std::uint32_t s_Start = 0;
std::uint32_t s_LastActivity = 0;
std::uint32_t s_Serial = 0;
int s_Total = 0;
int s_Restarts = 0;
std::vector<Entry> s_Entries;
std::vector<int> s_Wanted;
std::size_t s_Current = 0;          // posición en s_Wanted
std::vector<std::uint8_t> s_Data;   // archivo en curso
std::map<int, std::string> s_Downloaded;   // índice del manifiesto -> archivo verificado
int s_Replaced = 0;
bool s_HaveKey = false;             // llegó la clave del pack del operador (F4:19)
bool s_Changed = false;             // cambió lo que se lee: hay que recargar

std::uint32_t Now() { return Platform::GetTimer().Ticks(); }

void Log(const char* text)
{
    char line[256];
    Platform::TextFormat(line, "ContentSync: %s", text);
    DbgLogPublic(line);
}

void Finish(const char* why)
{
    if (s_Stage == Stage::Done) return;
    s_Stage = Stage::Done;
    char line[192];
    Platform::TextFormat(line, "%s (%d archivos reemplazados, %u ms)", why, s_Replaced, Now() - s_Start);
    Log(line);
    if (s_Changed) {
        // Lo que ya estaba leído antes de la intro: las capas (alias.toml y los
        // .toml de cada entidad) y la lista de texturas del logo.
        Platform::ContentLayers::Init();
        AssetList_ClearCache();
    }
    s_Entries.clear();
    s_Wanted.clear();
    s_Data.clear();
    s_Downloaded.clear();
}

void RequestKey()
{
    Proto::PMSG_CONTENT_KEY_RECV req{};
    req.header = {0xC1, (std::uint8_t)sizeof(req), 0xF4, 0x18};
    NetChannel::Send((const char*)&req, sizeof(req));
}

void RequestManifest(std::uint16_t first)
{
    Proto::PMSG_CONTENT_MANIFEST_RECV req{};
    req.header = {0xC1, (std::uint8_t)sizeof(req), 0xF4, 0x10};
    req.serial = first == 0 ? 0 : s_Serial;
    req.first = first;
    NetChannel::Send((const char*)&req, sizeof(req));
    s_LastActivity = Now();
}

void RequestFile()
{
    Proto::PMSG_CONTENT_FILE_RECV req{};
    req.header = {0xC1, (std::uint8_t)sizeof(req), 0xF4, 0x12};
    req.serial = s_Serial;
    req.index = (std::uint16_t)s_Wanted[s_Current];
    req.offset = (std::uint32_t)s_Data.size();
    NetChannel::Send((const char*)&req, sizeof(req));
    s_LastActivity = Now();
}

void Restart()
{
    if (++s_Restarts > kMaxRestarts) {
        Finish("el contenido del server cambia sin parar, se sigue con lo que hay");
        return;
    }
    s_Stage = Stage::Manifest;
    s_Entries.clear();
    s_Wanted.clear();
    s_Data.clear();
    s_Downloaded.clear();
    s_Current = 0;
    RequestManifest(0);
}

bool HashLocal(const std::string& path, std::uint8_t hash[32])
{
    return ContentStore::Hash(path, hash);
}

// El pack del operador queda con lo que dice su manifiesto: lo que se bajó y lo
// que ya se veía igual (de su pack anterior o del de fábrica).  Un archivo que
// no se pudo bajar queda afuera, y se lee el de fábrica.
void Commit()
{
    std::vector<ContentStore::File> files;
    files.reserve(s_Entries.size());
    for (std::size_t i = 0; i < s_Entries.size(); ++i) {
        const Entry& entry = s_Entries[i];
        if (!ContentSyncCore::IsSafePath(entry.path)) continue;
        ContentStore::File file{entry.path, {}};
        if (auto it = s_Downloaded.find((int)i); it != s_Downloaded.end()) {
            file.data = it->second;
        } else {
            std::uint8_t hash[32];
            if (!ContentStore::Read(entry.path, file.data)) continue;
            CSha256 sha;
            sha.Update(file.data.data(), file.data.size());
            sha.Final(hash);
            if (std::memcmp(hash, entry.hash, 32) != 0) continue;
        }
        files.push_back(std::move(file));
    }
    bool changed = false;
    if (!ContentStore::WriteServer(files, &changed)) {
        Finish("no se pudo guardar el contenido del server, se sigue con lo que hay");
        return;
    }
    s_Changed = s_Changed || changed;
    Finish("contenido al día");
}

void NextFile()
{
    s_Data.clear();
    if (s_Current >= s_Wanted.size()) {
        Commit();
        return;
    }
    RequestFile();
}

} // namespace

void Start()
{
    s_Stage = Stage::Done;
    s_Replaced = 0;
    s_Restarts = 0;
    s_HaveKey = false;
    s_Changed = false;
    s_Start = Now();
    if (!gNetwork.HasConnectServer()) return;
    gNetwork.BeginConnectServerSession();
    if (!CreateSocketNoExit(szServerIpAddress, (unsigned int)g_ServerPort)) {
        Log("no se pudo conectar al ConnectServer, se sigue con lo que hay");
        return;
    }
    s_Stage = Stage::Connecting;
    s_LastActivity = s_Start;
    Log("conectando al ConnectServer");
}

bool Tick()
{
    if (s_Stage == Stage::Done || s_Stage == Stage::Idle) return true;
    const std::uint32_t now = Now();
    if (!Platform::GetSocket().IsOpen(SocketClientSocket)) {
        Finish("la conexión con el ConnectServer se cerró, se sigue con lo que hay");
        return true;
    }
    if (now - s_Start > kTotalTimeout) {
        Finish("la sincronización tardó demasiado, se sigue con lo que hay");
        return true;
    }
    if (s_Stage == Stage::Connecting) {
        if (NetChannel::IsSecure()) {
            s_Stage = Stage::Manifest;
            LauncherPolicy::Request();
            RequestKey();   // contesta antes que el manifiesto (mismo orden de llegada)
            RequestManifest(0);
        } else if (NetChannel::IsPlain()) {
            Finish("el ConnectServer no tiene canal cifrado, no se sincroniza");
            return true;
        } else if (now - s_Start > kConnectTimeout) {
            Finish("el ConnectServer no contestó, se sigue con lo que hay");
            return true;
        }
        return false;
    }
    if (now - s_LastActivity > kIdleTimeout) {
        Finish("el ConnectServer dejó de contestar, se sigue con lo que hay");
        return true;
    }
    return s_Stage == Stage::Done;
}

void OnContentKey(const std::uint8_t* msg, int size)
{
    if (s_Stage != Stage::Manifest || s_HaveKey) return;
    Proto::PMSG_CONTENT_KEY_SEND pkt;
    if (!msg || size < (int)sizeof(pkt)) return;
    std::memcpy(&pkt, msg, sizeof(pkt));
    if (pkt.result != Proto::CONTENT_OK) {
        Log("el ConnectServer no da la clave del contenido por esta conexión");
        return;
    }
    s_HaveKey = true;
    // Con la clave se abre el pack del operador de la vez anterior: desde acá
    // se compara contra él, y lo que se lee cambia aunque no se baje nada.
    if (ContentStore::ActivateServer(pkt.key)) s_Changed = true;
    std::memset(pkt.key, 0, sizeof(pkt.key));
}

void OnManifest(const std::uint8_t* msg, int size)
{
    if (s_Stage != Stage::Manifest) return;
    ContentSyncCore::ManifestPart part;
    if (!ContentSyncCore::ParseManifest(msg, size, part)) {
        Finish("manifiesto mal formado, se sigue con lo que hay");
        return;
    }
    if (part.result == Proto::CONTENT_CHANGED) { Restart(); return; }
    if (part.result != Proto::CONTENT_OK) {
        Finish("el ConnectServer no reparte contenido por esta conexión");
        return;
    }
    if (s_Entries.empty()) {
        s_Serial = part.serial;
        s_Total = part.total;
    } else if (part.serial != s_Serial || part.first != s_Entries.size()) {
        Restart();
        return;
    }
    if (!s_HaveKey) {
        Finish("el ConnectServer no manda la clave del contenido, se sigue con lo que hay");
        return;
    }
    for (auto& entry : part.entries) s_Entries.push_back(std::move(entry));
    if ((int)s_Entries.size() < s_Total) {
        if (part.entries.empty()) { Finish("manifiesto incompleto, se sigue con lo que hay"); return; }
        RequestManifest((std::uint16_t)s_Entries.size());
        return;
    }
    s_Wanted = ContentSyncCore::Plan(s_Entries, HashLocal);
    char line[96];
    Platform::TextFormat(line, "manifiesto versión %u: %d archivos, %d para bajar", s_Serial, s_Total, (int)s_Wanted.size());
    Log(line);
    s_Stage = Stage::Files;
    s_Current = 0;
    NextFile();
}

void OnFile(const std::uint8_t* msg, int size)
{
    if (s_Stage != Stage::Files) return;
    Proto::PMSG_CONTENT_FILE_SEND head;
    if (!msg || size < (int)sizeof(head)) return;
    std::memcpy(&head, msg, sizeof(head));
    if (head.result == Proto::CONTENT_CHANGED) { Restart(); return; }
    if (head.result != Proto::CONTENT_OK || (int)sizeof(head) + head.length != size
        || head.serial != s_Serial || head.index != s_Wanted[s_Current] || head.offset != s_Data.size()) {
        Finish("respuesta inesperada del ConnectServer, se sigue con lo que hay");
        return;
    }
    const Entry& entry = s_Entries[head.index];
    if (head.size != entry.size || s_Data.size() + head.length > entry.size) {
        Finish("el archivo no coincide con el manifiesto, se sigue con lo que hay");
        return;
    }
    s_Data.insert(s_Data.end(), msg + sizeof(head), msg + sizeof(head) + head.length);
    s_LastActivity = Now();
    if (s_Data.size() < entry.size) {
        if (head.length == 0) { Finish("archivo cortado, se sigue con lo que hay"); return; }
        RequestFile();
        return;
    }
    std::uint8_t hash[32];
    CSha256 sha;
    sha.Update(s_Data.data(), s_Data.size());
    sha.Final(hash);
    char line[320];
    if (std::memcmp(hash, entry.hash, 32) != 0) {
        Platform::TextFormat(line, "%s llegó con otro hash, no se usa", entry.path.c_str());
        Log(line);
    } else {
        s_Downloaded[head.index] = std::string(s_Data.begin(), s_Data.end());
        ++s_Replaced;
        Platform::TextFormat(line, "%s actualizado", entry.path.c_str());
        Log(line);
    }
    ++s_Current;
    NextFile();
}

} // namespace ContentSync

namespace ContentSync {

void CheckLauncherRevision()
{
    static bool s_Seen = false;
    static std::string s_Revision;
    std::string revision;
    {
        std::ifstream file(std::string(Platform::UserDir()) + "Cache/content.rev", std::ios::binary);
        if (file) std::getline(file, revision);
    }
    if (!s_Seen) {
        s_Seen = true;
        s_Revision = revision;
        return;
    }
    if (revision == s_Revision) return;
    s_Revision = revision;
    Platform::ContentLayers::Init();
    AssetList_ClearCache();
    Log("el launcher agregó contenido: capas actualizadas");
}

} // namespace ContentSync
