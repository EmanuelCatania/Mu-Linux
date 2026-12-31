// Recv_Guild.cpp — paquetes del server: guild, marcas de guild y guerra de guilds.
//
// Ver Net/Recv/NetRecv.h.

#include "stdafx.h"
#include "ui/GuildWindow.h"
#include "render/text/TextCore.h"
#include "net/NetText.h"
#include "platform/Text.h"
#include "net/Protocol/GameServerProtocol.h"
#include "net/Recv/NetRecv.h"
#include "platform/ITimer.h"

int  s_GuildRecordKey[kGuildMarkRecordCount] = { 0 };

// DESVIACION (0.97.40): el registro de 80 bytes guarda el nombre en +0..8 y la
// marca en +9, así que un nombre de 32 bytes no entra. El completo vive en esta
// tabla; el registro conserva una copia cortada en un borde de cluster.
static char s_GuildMarkName[kGuildMarkRecordCount][NetText::GuildNameSize + 1] = {};

BYTE* GuildMark_Record(int row)
{
    return (BYTE*)DAT_07e919bc + row * 80;
}

int GuildMark_UpsertRecord(int key, const BYTE* serverName, const BYTE* mark32)
{
    char name[NetText::GuildNameSize + 1] = {};
    NetText::FromServer(name, sizeof(name), serverName, NetText::GuildNameSize);
    int row = -1;
    for (int i = 0; i < kGuildMarkRecordCount; ++i) {
        if (GuildMark_Record(i)[0] != 0 && strcmp(s_GuildMarkName[i], name) == 0) {
            row = i;
            break;
        }
    }
    if (row < 0) {
        for (int i = 0; i < kGuildMarkRecordCount; ++i) {
            if (GuildMark_Record(i)[0] == 0) { row = i; break; }
        }
    }
    if (row < 0) row = 0; // misma alternativa de tabla acotada que 00434DC0.

    BYTE* dst = GuildMark_Record(row);
#if MU_VERSION >= MU_VERSION_099
    // El 0x5C no trae el número de gremio: no borra el que la fila ya tenía.
    const bool keepKey = key < 0 && dst[0] != 0 && strcmp(s_GuildMarkName[row], name) == 0;
    if (!keepKey) s_GuildRecordKey[row] = key;
#else
    s_GuildRecordKey[row] = key;
#endif
    memset(dst, 0, 80);
    TextEngine::CopyTruncated((char*)dst, 9, name);
    TextEngine::CopyTruncated(s_GuildMarkName[row], sizeof(s_GuildMarkName[row]), name);
    if (mark32) {
        for (int i = 0; i < 64; ++i)
            dst[9 + i] = (i & 1) ? (mark32[i / 2] & 0x0F)
                                  : (mark32[i / 2] >> 4);
    }
    return row;
}

// IDA: FUN_00434DC0/RenderTrade — búsqueda compartida por la clave de guild.
extern "C" int GuildMark_FindRecordByKey(int key)
{
    for (int i = 0; i < kGuildMarkRecordCount; ++i)
        if (GuildMark_Record(i)[0] != 0 && s_GuildRecordKey[i] == key)
            return i;
    return -1;
}

extern "C" const char* Guild_GetMarkName(int row)
{
    return (row >= 0 && row < kGuildMarkRecordCount && GuildMark_Record(row)[0])
        ? s_GuildMarkName[row] : "";
}

// sub_434DC0 guarda las celdas 8x8 decodificadas de la marca de guild en record+9. Dejamos
// el renderer detrás de este accesor para que su índice de marca siga siendo el mismo índice
// de registro que escriben los paquetes de viewport 5B/5C en Character+474.
extern "C" const BYTE* Guild_GetMarkPixels(int row)
{
    return (row >= 0 && row < kGuildMarkRecordCount)
        ? GuildMark_Record(row) + 9 : nullptr;
}

// Sin la fila de la marca, 0x5B (0x65 en la 0.99) no asocia a la entidad (deja
// +474 como estaba): el enlace queda pendiente y se pide el gremio hasta que su
// información (0x5A; 0x66 en la 0.99) lo complete, aunque el paquete llegue
// después.  Un pedido sin respuesta se repite cuando el gremio vuelve a
// aparecer, pasado un rato.
static WORD  s_GuildPendingEntity[400];
static int   s_GuildPendingKey[400];
static int   s_GuildPendingCount;
static int   s_GuildInfoAsked[kGuildMarkRecordCount];
static DWORD s_GuildInfoAskedTick[kGuildMarkRecordCount];
static int   s_GuildInfoAskedCount;

static const DWORD kGuildInfoRetryMs = 10000;

// Lo pedido y lo pendiente son de una conexión: las claves de gremio y de
// entidad las reparte cada server.
extern "C" void GuildMark_ResetRequests()
{
    s_GuildPendingCount = 0;
    s_GuildInfoAskedCount = 0;
}

extern "C" void GuildMark_ResetTable()
{
    for (int i = 0; i < kGuildMarkRecordCount; ++i) {
        GuildMark_Record(i)[0] = 0;
        s_GuildMarkName[i][0] = 0;
        s_GuildRecordKey[i] = -1;
    }
}

// La fila llegó o se dio de baja: si vuelve a faltar, se pide otra vez.
static void GuildMark_ForgetAsked(int guildKey)
{
    for (int i = 0; i < s_GuildInfoAskedCount; ++i) {
        if (s_GuildInfoAsked[i] != guildKey) continue;
        --s_GuildInfoAskedCount;
        s_GuildInfoAsked[i] = s_GuildInfoAsked[s_GuildInfoAskedCount];
        s_GuildInfoAskedTick[i] = s_GuildInfoAskedTick[s_GuildInfoAskedCount];
        return;
    }
}

static void GuildMark_AskInfo(int guildKey)
{
    const DWORD now = Platform::GetTimer().Ticks();
    int slot = -1;
    for (int i = 0; i < s_GuildInfoAskedCount; ++i) {
        if (s_GuildInfoAsked[i] != guildKey) continue;
        if (now - s_GuildInfoAskedTick[i] < kGuildInfoRetryMs) return;
        slot = i;
        break;
    }
    if (slot < 0) {
        if (s_GuildInfoAskedCount >= kGuildMarkRecordCount) return;
        slot = s_GuildInfoAskedCount++;
        s_GuildInfoAsked[slot] = guildKey;
    }
    s_GuildInfoAskedTick[slot] = now;

    Proto::PMSG_GUILD_INFO_RECV packet = {};
    packet.header = { 0xC1, (BYTE)sizeof(packet), 0x66 };
    packet.GuildNumber = (DWORD)guildKey;
    gNetwork.SendC1((BYTE*)&packet, (int)sizeof(packet));
    NetLog("NET: GuildMark pedido de informacion guild=%d", guildKey);
}

static void GuildMark_Pending(int guildKey, WORD entityKey)
{
    for (int i = 0; i < s_GuildPendingCount; ++i)
        if (s_GuildPendingEntity[i] == entityKey && s_GuildPendingKey[i] == guildKey) return;
    if (s_GuildPendingCount >= 400) return;
    s_GuildPendingEntity[s_GuildPendingCount] = entityKey;
    s_GuildPendingKey[s_GuildPendingCount] = guildKey;
    ++s_GuildPendingCount;
}

// La fila recien creada por 0x5A (0x66) completa los enlaces que esperaban su clave.
static void GuildMark_CompletePending(int guildKey)
{
    const int row = GuildMark_FindRecordByKey(guildKey);
    if (row < 0) return;
    GuildMark_ForgetAsked(guildKey);
    BYTE* base = (BYTE*)(uintptr_t)CharactersClient;
    bool completed = false;
    for (int i = 0; i < s_GuildPendingCount;) {
        if (s_GuildPendingKey[i] != guildKey) { ++i; continue; }
        const int entitySlot = FindCharacterIndex(s_GuildPendingEntity[i]);
        if (base && entitySlot >= 0 && entitySlot < 400) {
            BYTE* entity = base + entitySlot * CHARACTER_STRIDE;
            AsCharacter(entity)->GuildMarkIndex = (short)row;
            completed = true;
        }
        --s_GuildPendingCount;
        s_GuildPendingEntity[i] = s_GuildPendingEntity[s_GuildPendingCount];
        s_GuildPendingKey[i] = s_GuildPendingKey[s_GuildPendingCount];
    }
    // Al final y para todos: si el que se completó es el héroe, cambia la
    // relación de los que ya estaban.
    if (completed) GuildWar_RefreshEntityRelations();
}

// ── Guerra de guild (IDA: FUN_00435390 / E0 / 4F0 / AA0) ────────────────────
// Estos controladores cubren deliberadamente sólo el estado de paquetes y el ciclo
// de relaciones demostrados. Las acciones de celebración y el resto de la UI
// de guerra pertenecen a una unidad funcional posterior.
void GuildWar_CopyOpponentName(const BYTE* packet)
{
    NetText::FromServer(GuildWarName, NetText::GuildNameSize + 1, packet + 3, NetText::GuildNameSize);
}

int GuildMark_FindRecordByName(const char* name)
{
    for (int i = 0; i < kGuildMarkRecordCount; ++i)
        if (GuildMark_Record(i)[0] != 0 && strcmp(s_GuildMarkName[i], name) == 0)
            return i;
    return -1;
}

// IDA: FUN_00423CE0 — recalcula la relación local, aliada o enemiga de una entidad.
// IDA: FUN_00423CE0 (0x00423CE0)
void __cdecl GuildWar_UpdateEntityRelation(uintptr_t entityAddress, int, int, int)
{
    BYTE* entity = (BYTE*)(uintptr_t)entityAddress;
    BYTE* hero = (BYTE*)(uintptr_t)Hero;
    if (!entity || !AsCharacter(entity)->Object.Live || !hero) return;

    AsCharacter(entity)->GuildTeam = 0;
    const short heroGuild = AsCharacter(hero)->GuildMarkIndex;
    if (heroGuild != -1 && AsCharacter(entity)->GuildMarkIndex == heroGuild)
        AsCharacter(entity)->GuildTeam = 1;

    if (!EnableGuildWar) return;
    if (GuildWarIndex == -1) {
        if (!GuildWarName[0]) return;
        GuildWarIndex = GuildMark_FindRecordByName(GuildWarName);
    }
    if (GuildWarIndex >= 0 && AsCharacter(entity)->GuildMarkIndex == GuildWarIndex)
        AsCharacter(entity)->GuildTeam = 2;
}

void GuildWar_RefreshEntityRelations()
{
    BYTE* entities = (BYTE*)(uintptr_t)CharactersClient;
    if (!entities) return;

    for (int i = 0; i < 400; ++i) {
        BYTE* entity = entities + i * CHARACTER_STRIDE;
        GuildWar_UpdateEntityRelation(reinterpret_cast<uintptr_t>(entity), 0, 0, 0);
    }
}

// IDA: FUN_00423DB0.  The client keeps the normal guild relation (1) while
// clearing the active-war relation (2) from every visible entity.  This is
// intentionally separate from the legacy function with the same old label in
// Crypto.cpp, which belongs to the already-validated Trade cleanup path.
extern "C" void GuildWar_ResetClientState()
{
    EnableGuildWar = 0;
    GuildWarIndex = -1;
    GuildWarName[0] = '\0';
    GuildWar_RefreshEntityRelations();
}

void ReceiveDeclareWar97k(const BYTE* packet, int size)
{
    if (size < (int)sizeof(Proto::PMSG_GUILD_WAR_DECLARE_SEND)) return;
    Proto::PMSG_GUILD_WAR_DECLARE_SEND message;
    memcpy(&message, packet, sizeof(message));
    NetText::FromServer(GuildWarName, sizeof(message.GuildName) + 1, message.GuildName, sizeof(message.GuildName));
    // DESVIACION DLL: GCGuildWarDeclareRecv asigna ambos tipos, sin heredar soccer.
    EnableSoccer = (message.type == 1);
    SetErrorMessage(MESSAGE_GUILD_WAR);
}

void ReceiveDeclareWarResult97k(const BYTE* packet, int size)
{
    if (size < 4) return;
    static const int kText[] = { 519, 520, 521, 522, 523, 524, 525 };
    const BYTE result = packet[3];
    if (result < _countof(kText))
        UIChatLogWindow_AddText(nullptr, GlobalText[kText[result]], 2);

    // IDA limpia el estado de declaración pendiente sólo cuando la guerra no está activa.
    if (result != 1 && !EnableGuildWar) {
        GuildWar_ResetClientState();
    }
}

void ReceiveGuildBeginWar97k(const BYTE* packet, int size)
{
    // PMSG_GUILD_WAR_START_SEND (0.97.40): GuildName[32]@+3, type, team.
    const int NAME = (int)NetText::GuildNameSize;
    if (size < 5 + NAME) return;
    EnableGuildWar = 1;
    GuildWar_CopyOpponentName(packet);
    const bool soccer = packet[3 + NAME] != 0;
    if (soccer) EnableSoccer = 1;   // IDA no lo apaga en la otra rama
    HeroSoccerTeam = packet[4 + NAME];
    GuildWarIndex = GuildMark_FindRecordByName(GuildWarName);

    char notice[300] = {};
    Platform::TextFormatTruncated(notice, sizeof(notice), Platform::TruncateText,
                GlobalText[soccer ? 533 : 526], GuildWarName);
    UI_AddNotice(notice, 1);
    GuildWar_RefreshEntityRelations();

    // IDA: SetActionClass(Hero, Hero, 128, 128) y además manda el 0x18 por su
    // cuenta (doble envío, igual que el binario).
    SetActionClass(AsCharacter(Hero), AsObject(Hero), 128, 128);
    SendRequestAction(128);
}

void ReceiveGuildEndWar97k(const BYTE* packet, int size)
{
    if (size < 4) return;
    static const int kText[] = { 527, 528, 529, 530, 531, 532, 480 };
    const BYTE result = packet[3];
    if (result < _countof(kText)) {
        char notice[300] = {};
        Platform::TextFormatTruncated(notice, sizeof(notice), Platform::TruncateText, "%s", GlobalText[kText[result]]);
        UI_AddNotice(notice, 1);
    }

    EnableSoccer = 0;
    GuildWar_ResetClientState();

    // IDA: resultados 1, 2 y 4 -> Win = 2 -> (113, 121); 0, 3 y 5 -> Win = 0 ->
    // (107, 117); el 6 (Win = 1) no anima ni manda nada. Cada rama llama a
    // SetActionClass y ademas manda el 0x18 por su cuenta (doble envio fiel).
    if (result == 6) return;
    const bool victoryAction = result == 1 || result == 2 || result == 4;
    SetActionClass(AsCharacter(Hero), AsObject(Hero), victoryAction ? 113 : 107, victoryAction ? 121 : 117);
    SendRequestAction(victoryAction ? 121 : 117);
}

// 0x53
void NetRecv_53(BYTE* Msg, int Size, BYTE hdr, BYTE sub, bool bEncrypted)
{
    // ReceiveGuildLeave @ 00434950.
    if (Size < 4) return;
    static const int textIndex[] = { 511, 512, 513, 514, 515 };
    const BYTE result = Msg[3];
    if (result < _countof(textIndex))
        UIChatLogWindow_AddText(nullptr, GlobalText[textIndex[result]], 2);
    if (result == 1 || result == 4) {
        if (result == 4 && Hero) {
            const short row = AsCharacter((BYTE*)Hero)->GuildMarkIndex;
            if (row >= 0 && row < kGuildMarkRecordCount) {
                s_GuildRecordKey[row] = -1;
                GuildMark_Record(row)[0] = 0;
                s_GuildMarkName[row][0] = 0;
            }
            AsCharacter((BYTE*)Hero)->GuildMarkIndex = -1;
        }
        g_nGuildMemberCount = -1;
        GuildOpened = 0;
    }
    NetLog("NET: GuildLeave result=%u", (unsigned)result);
}

// 0x54
void NetRecv_54(BYTE* Msg, int Size, BYTE hdr, BYTE sub, bool bEncrypted)
{
    // El server manda `[C1][03][54]` (`GCGuildMasterQuestionSend`,
    // Protocol.cpp:1795) al hablar con el Guild Master cumpliendo los
    // requisitos.
    //
    // Si NO se cumplen, el server ni siquiera manda esto: contesta un
    // chat o un notice (NpcTalk.cpp:197-220 — ya estas en un guild,
    // nivel insuficiente, resets insuficientes).
    //
    // Mismo criterio que el 0x55 de abajo: se distingue por tamaño.
    if (Size == 3) {
        GuildCreator_OpenQuestionFromServer();
        NetLog("NET: GuildCreatorQuestion (dialogo previo)");
        return;
    }
    // 0x54 — server requests "close inventory" (port 0.52 sub_407BA0).
    NetLog("NET:  → 0x54 InventoryClose");
    Recv_InventoryClose(Msg);
}

// 0x55
void NetRecv_55(BYTE* Msg, int Size, BYTE hdr, BYTE sub, bool bEncrypted)
{
    // MuEmu CGGuildMasterOpenRecv authorizes the native guild
    // creador con el frame de tres bytes C1:03:55.
    if (Size == 3) {
        GuildCreator_OpenFromServer();
        NetLog("NET: GuildCreatorOpen");
        return;
    }
    // 0x55 — server requests "open inventory" (port 0.52 sub_407BD0).
    NetLog("NET:  → 0x55 InventoryOpen");
    Recv_InventoryOpen(Msg);
}

// 0x56
void NetRecv_56(BYTE* Msg, int Size, BYTE hdr, BYTE sub, bool bEncrypted)
{
    // ReceiveCreateGuildResult @ 00435280.
    if (Size < 4) return;
    static const int textIndex[] = { 516, -1, 517, 518, 940, 941, 942 };
    const BYTE result = Msg[3];
    if (result == 1) {
        GuildCreator_CloseFromResult();
        PlayBuffer(28, 0, 0);
        MouseUpdateTime = 0;
        MouseUpdateTimeMax = 6;
    } else if (result < _countof(textIndex) && textIndex[result] >= 0) {
        UIChatLogWindow_AddText(nullptr, GlobalText[textIndex[result]], 2);
    }
    NetLog("NET: GuildCreateResult result=%u", (unsigned)result);
}

// 0x50
void NetRecv_50(BYTE* Msg, int Size, BYTE hdr, BYTE sub, bool bEncrypted)
{
    // Guild invitation. ProtocolCore stores the inviter viewport
    // clave y después abre el diálogo 119; la respuesta es C1:51, no el
    // C1:41 de party. Mantener este estado aislado de los pedidos de party.
    if (Size < 5) return;
    GuildPlayerKey = (DWORD)((Msg[3] << 8) | Msg[4]);
    SetErrorMessage(MESSAGE_GUILD);
    NetLog("NET: -> 0x50 GuildRequest inviter=%u",
           (unsigned)GuildPlayerKey);
}

// 0x51
void NetRecv_51(BYTE* Msg, int Size, BYTE hdr, BYTE sub, bool bEncrypted)
{
    // ReceiveGuildResult @ 00434780: outcome text + dismiss.
    if (Size < 4) return;
    static const int textIndex[] = { 503, 504, 505, 506,
                                     507, 508, 509, 510 };
    const BYTE result = Msg[3];
    if (result < _countof(textIndex))
        UIChatLogWindow_AddText(nullptr, GlobalText[textIndex[result]], 2);
    SetErrorMessage(MESSAGE_NONE);
    NetLog("NET: -> 0x51 GuildResult result=%u", (unsigned)result);
}

// 0x52
void NetRecv_52(BYTE* Msg, int Size, BYTE hdr, BYTE sub, bool bEncrypted)
{
#if MU_VERSION >= MU_VERSION_099
    // 0.99: la lista lleva el cargo, el tope y el guild hostil, y la dibuja
    // la ventana nueva (ui/GuildWindow.cpp).
    GuildWindow::OnGuildList(Msg, Size);
    NetLog("NET: -> 0x52 GuildList result=%u members=%d score=%d",
           (unsigned)(Size > 4 ? Msg[4] : 0), g_nGuildMemberCount, GuildTotalScore);
    return;
#endif
    // ReceiveGuildList @ 004348B0. MuEmu Guild.h defines the
    // native long frame as:
    // [C2][sizeHi][sizeLo][52][result][count][TotalScore:DWORD]
    // [score] followed by count * { name[10], number, connected }.
    // La rama 0x65 existente es de otro protocolo y
    // no se puede usar acá porque los offsets de sus campos difieren.
    // Ojo con el PADDING de la struct del server (MuEmu Guild.h):
    //     struct PMSG_GUILD_LIST_SEND {
    //         PWMSG_HEAD header;   // C2:52   +0..3
    //         BYTE  result;        //         +4
    //         BYTE  count;         //         +5
    //                              //         +6,+7  PADDING
    //         DWORD TotalScore;    //         +8..11   (alineado a 4)
    //         BYTE  score;         //         +12
    //     };                       // sizeof = 16
    // Los miembros (`PMSG_GUILD_LIST`, 0.97.40: name[40], number, connected =
    // 42 bytes) arrancan en +16, no en +11.
    const int kHeaderSize = 16;
    if (Size < kHeaderSize) return;
    const BYTE count = Msg[5];
    // IDA: FUN_004348B0 avanza el staging DAT_07e91790 de a 13
    // bytes. El espacio real hasta DAT_07e919bc es 0x22C: admite
    // 42 registros, aunque MuEmu hoy envíe como máximo 40.
    const int NAME = (int)NetText::CharacterNameSize;
    const int memberSize = NAME + 2;
    const int maxMembers = kGuildMemberRecordCount;
    const int memberCount = (count < maxMembers) ? count : maxMembers;
    if (Size < kHeaderSize + (int)count * memberSize) return;

    g_nGuildMemberCount = memberCount;
    GuildTotalScore = *(const int*)(Msg + 8);
    if (GuildTotalScore < 0) GuildTotalScore = 0;
    // Se alimenta el WIDGET de lista (dword_55C9FF4), que es de donde
    // `RenderGuildList` saca las filas (`byte_7E919BC` el render lo usa nada más
    // que para el nombre del guild en el título).
    // Fiel a IDA ReceiveGuildList @0x4348B0: vtable[10] para limpiar
    // y vtable[28] por cada miembro, con el registro de 13 bytes
    //   name[41] · connected · party (o -1), ver kGuildMemberRecordSize.
    GuildList_Clear();
    memset(byte_7E91790, 0, kGuildMemberRecordCount * kGuildMemberRecordSize);
    for (int i = 0; i < memberCount; ++i) {
        const BYTE* src = Msg + kHeaderSize + i * memberSize;
        // El original arma cada registro EN `byte_7E91790` (stride
        // 13) y desde ahi se lo pasa a vtable[28]; el estado 126 de
        // UI_InGameMenu lo re-lee para el paquete de expulsar, asi
        // que hay que dejarlo escrito, no solo en un local.
        char* rec = &byte_7E91790[i * kGuildMemberRecordSize];
        NetText::FromServer(rec, NAME + 1, src, NAME);
        // IDA: FUN_004348B0 lee `number` en +10 y lo entrega al
        // widget como estado visual; el byte +11 determina el
        // número de party: negativo → byte & 0x7F, no negativo → -1.
        // MuEmu conserva ese orden en PMSG_GUILD_LIST.
        char connected = (char)src[NAME];
        char partyByte = (char)src[NAME + 1];
        char party     = (partyByte >= 0) ? (char)-1
                                           : (char)(partyByte & 0x7F);
        rec[NAME + 1] = connected;
        rec[NAME + 2] = party;
        GuildList_AddMember(rec, connected, party);
    }
    NetLog("NET: -> 0x52 GuildList result=%u members=%d score=%d",
           (unsigned)Msg[4], memberCount, GuildTotalScore);
}

#if MU_VERSION < MU_VERSION_099
// 0x5A
void NetRecv_5A(BYTE* Msg, int Size, BYTE hdr, BYTE sub, bool bEncrypted)
{
    // IDA: ProtocolCore → FUN_00434DC0 una vez por registro. El
    // contador es pkt[4]; cada registro (PMSG_VIEWPORT_GUILD_INFO, 0.97.40) es
    // [key:2][name:32][mark:32] = 66 bytes.
    const int NAME = (int)NetText::GuildNameSize;
    const int entrySize = 2 + NAME + 32;
    if (Size < 5) return;
    const BYTE count = Msg[4];
    if (Size < 5 + (int)count * entrySize) return;
    for (int i = 0; i < count; ++i) {
        const BYTE* entry = Msg + 5 + i * entrySize;
        const int guildKey = (entry[0] << 8) | entry[1];
        GuildMark_UpsertRecord(guildKey, entry + 2, entry + 2 + NAME);
        GuildMark_CompletePending(guildKey);
    }
    NetLog("NET: GuildMark batch count=%u", (unsigned)count);
}
#endif

// 0x5C
void NetRecv_5C(BYTE* Msg, int Size, BYTE hdr, BYTE sub, bool bEncrypted)
{
    // IDA: clave de entidad + registro independiente de nombre/marca;
    // asocia la fila devuelta a Character+474 y luego recalcula la relación.
    // PMSG_GUILD_VIEWPORT_CREATE_SEND (0.97.40): index[2], GuildName[32], Mark[32].
    if (Size < 5 + (int)NetText::GuildNameSize + 32) return;
    const WORD entityKey = (WORD)((Msg[3] << 8) | Msg[4]);
    const int row = GuildMark_UpsertRecord(-1, Msg + 5, Msg + 5 + NetText::GuildNameSize);
    if (s_IsRebuildingHero && entityKey == g_HeroKey) {
        // Ver Recv_JoinMapServer: no asociar al slot viejo que va
        // a ser borrado; la marca queda pendiente para el héroe nuevo.
        s_PendingHeroGuildMarkRow = (short)row;
        s_HasPendingHeroGuildMark = true;
        NetLog("NET: GuildMark hero=%u row=%d diferido por F3/03",
               (unsigned)entityKey, row);
        return;
    }
    const int entitySlot = FindCharacterIndex(entityKey);
    BYTE* base = (BYTE*)(uintptr_t)CharactersClient;
    if (base && entitySlot >= 0 && entitySlot < 400) {
        BYTE* entity = base + entitySlot * CHARACTER_STRIDE;
        AsCharacter(entity)->GuildMarkIndex = (short)row;
        // IDA: FUN_00423CE0 recibe la entidad después de actualizar Character+474.
        GuildWar_UpdateEntityRelation(reinterpret_cast<uintptr_t>(entity), 0, 0, 0);
        GuildWar_RefreshEntityRelations();
    }
    NetLog("NET: GuildMark entity=%u row=%d", (unsigned)entityKey, row);
}

// 0x5D
void NetRecv_5D(BYTE* Msg, int Size, BYTE hdr, BYTE sub, bool bEncrypted)
{
    // IDA: limpia la fila de guild de esta entidad y cierra/reinicia
    // el estado de la lista de miembros de Guild. No es un paquete Trade.
    if (Size < 5) return;
    const WORD entityKey = (WORD)((Msg[3] << 8) | Msg[4]);
    const int entitySlot = FindCharacterIndex(entityKey);
    BYTE* base = (BYTE*)(uintptr_t)CharactersClient;
    if (base && entitySlot >= 0 && entitySlot < 400)
        AsCharacter(base + entitySlot * CHARACTER_STRIDE)->GuildMarkIndex = -1;
#if MU_VERSION >= MU_VERSION_099
    GuildWindow::ClearEntity(entitySlot);
#endif
    GuildOpened = 0;
    g_nGuildMemberCount = -1;
    NetLog("NET: GuildMark clear entity=%u", (unsigned)entityKey);
}

// 0x60
void NetRecv_60(BYTE* Msg, int Size, BYTE hdr, BYTE sub, bool bEncrypted)
{
    // IDA: FUN_004353E0 ReceiveDeclareWarResult.
    NetLog("NET: GuildWar 0x60 DeclareResult");
    ReceiveDeclareWarResult97k(Msg, Size);
}

// 0x61
void NetRecv_61(BYTE* Msg, int Size, BYTE hdr, BYTE sub, bool bEncrypted)
{
    // IDA: FUN_00435390 ReceiveDeclareWar.
    NetLog("NET: GuildWar 0x61 Declare");
    ReceiveDeclareWar97k(Msg, Size);
}

// 0x62
void NetRecv_62(BYTE* Msg, int Size, BYTE hdr, BYTE sub, bool bEncrypted)
{
    // IDA: FUN_004354F0 ReceiveGuildBeginWar.
    NetLog("NET: GuildWar 0x62 Begin");
    ReceiveGuildBeginWar97k(Msg, Size);
}

// 0x63
void NetRecv_63(BYTE* Msg, int Size, BYTE hdr, BYTE sub, bool bEncrypted)
{
    // IDA: FUN_00435AA0 ReceiveGuildEndWar.
    NetLog("NET: GuildWar 0x63 End");
    ReceiveGuildEndWar97k(Msg, Size);
}

// 0x64
void NetRecv_64(BYTE* Msg, int Size, BYTE hdr, BYTE sub, bool bEncrypted)
{
    // IDA: ProtocolCore activa directamente el HUD de guerra y actualiza
    // sus dos puntajes de un byte.
    if (Size < 5) return;
    EnableGuildWar = 1;
    GuildWarScore[0] = Msg[3];
    GuildWarScore[1] = Msg[4];
    NetLog("NET: GuildWar 0x64 score=%d-%d",
           GuildWarScore[0], GuildWarScore[1]);
}

// IDA: sub_435110 @ 0x00435110 (GuildMark_AssociateEntities), una entidad.
//   guildKey se busca en la tabla de GuildMark_UpsertRecord.
//   entity+474 recibe la fila encontrada (o -1 si no existe).
//   entity+745 queda en 0, 1 (misma guild) o 2 (guerra activa).
static void GuildMark_AssociateEntity(BYTE* slot, WORD entityId, int guildKey)
{
    const int guildRow = GuildMark_FindRecordByKey(guildKey);
    // IDA sub_435110: si la clave no esta en la tabla de marcas,
    // +474 queda como estaba (el bucle sale sin escribir).
    if (guildRow >= 0)
        AsCharacter(slot)->GuildMarkIndex = (short)guildRow;
    else {
        GuildMark_Pending(guildKey, entityId);
        GuildMark_AskInfo(guildKey);
    }
    if (!AsCharacter(slot)->Object.Live) return;          // entidad inactiva
    AsCharacter(slot)->GuildTeam = 0;
    // Mismo guild que el heroe.  IDA no excluye al heroe: el
    // propio personaje tambien queda marcado con 1.
    if (Hero) {
        const short heroGuild = AsCharacter((BYTE*)Hero)->GuildMarkIndex;
        if (heroGuild != -1 && AsCharacter(slot)->GuildMarkIndex == heroGuild)
            AsCharacter(slot)->GuildTeam = 1;
    }
    if (!EnableGuildWar) return;
    // Guerra: si la fila enemiga todavia no se resolvio, se busca
    // por nombre (el paquete de la guerra pudo llegar antes).
    if (GuildWarIndex == -1) {
        if (!GuildWarName[0]) return;
        GuildWarIndex = GuildMark_FindRecordByName(GuildWarName);
    }
    if (GuildWarIndex >= 0 && AsCharacter(slot)->GuildMarkIndex == GuildWarIndex)
        AsCharacter(slot)->GuildTeam = 2;  // guild enemiga en la guerra activa
}

#if MU_VERSION < MU_VERSION_099
// 0x5B
void NetRecv_5B(BYTE* Msg, int Size, BYTE hdr, BYTE sub, bool bEncrypted)
{
    // El server reporta la clave de guild de cada entidad del viewport:
    //   [C2][size:2][0x5B][count][stride 4: id_hi id_lo guild_hi guild_lo]
    if (Size < 5) return;
    BYTE count = Msg[4];
    NetLog("NET:  → 0x5B EntityGuildList count=%d", count);
    const int stride = 4;
    if (Size < 5 + count * stride) return;
    BYTE* basePtr = (BYTE*)(uintptr_t)CharactersClient;
    for (int i = 0; i < count; ++i) {
        const BYTE* e = Msg + 5 + i * stride;
        WORD entityId = (WORD)((e[0] << 8) | e[1]) & 0x7FFF;
        const int guildKey = (e[2] << 8) | e[3];
        const int entitySlot = FindCharacterIndex(entityId);
        if (basePtr && entitySlot >= 0 && entitySlot < 400)
            GuildMark_AssociateEntity(basePtr + entitySlot * CHARACTER_STRIDE, entityId, guildKey);
    }
}
#endif

#if MU_VERSION >= MU_VERSION_099
// 0.99: cargos de guild, alianza y guild hostil (ui/GuildWindow.cpp).
void NetRecv_E1(BYTE* Msg, int Size, BYTE, BYTE, bool) { GuildWindow::OnAssignStatus(Msg, Size); }
void NetRecv_E5(BYTE* Msg, int Size, BYTE, BYTE, bool) { GuildWindow::OnRelationRequest(Msg, Size); }
void NetRecv_E6(BYTE* Msg, int Size, BYTE, BYTE, bool) { GuildWindow::OnRelationResult(Msg, Size); }
void NetRecv_E9(BYTE* Msg, int Size, BYTE, BYTE, bool) { GuildWindow::OnUnionList(Msg, Size); }
void NetRecv_EB(BYTE* Msg, int Size, BYTE, BYTE, bool) { GuildWindow::OnUnionKick(Msg, Size); }
#endif

#if MU_VERSION >= MU_VERSION_099
// 0.99: gremios a la vista (5.2: ReceiveGuildIDViewport, ReceiveGuildInfo y
// ReceiveUnionViewportNotify).  El 0x65 trae sólo el número de cada gremio; el
// nombre y la marca se piden una vez (GuildMark_AskInfo) y llegan en el 0x66.
// 0x65
void NetRecv_65(BYTE* Msg, int Size, BYTE hdr, BYTE sub, bool bEncrypted)
{
    if (Size < 5) return;
    const int count = Msg[4];
    if (Size < 5 + count * (int)sizeof(Proto::PMSG_VIEWPORT_GUILD)) return;
    static const BYTE noUnion[NetText::GuildNameSize] = {};
    BYTE* base = (BYTE*)(uintptr_t)CharactersClient;
    for (int i = 0; i < count; ++i) {
        Proto::PMSG_VIEWPORT_GUILD entry;
        memcpy(&entry, Msg + 5 + i * sizeof(entry), sizeof(entry));
        const int guildKey = (int)entry.number;
        const WORD entityId = (WORD)((entry.index[0] << 8) | entry.index[1]) & 0x7FFF;
        // Sin alianza hasta que lo diga el 0x67, que sale siempre detrás.
        const int row = GuildMark_FindRecordByKey(guildKey);
        if (row >= 0) GuildWindow::SetUnionName(row, noUnion);
        const int entitySlot = FindCharacterIndex(entityId);
        if (!base || entitySlot < 0 || entitySlot >= 400) {
            if (row < 0) GuildMark_AskInfo(guildKey);
            continue;
        }
        GuildWindow::SetEntity(entitySlot, entry.status, entry.relationship);
        GuildMark_AssociateEntity(base + entitySlot * CHARACTER_STRIDE, entityId, guildKey);
    }
    NetLog("NET: Guild viewport count=%d", count);
}

// 0x66
void NetRecv_66(BYTE* Msg, int Size, BYTE hdr, BYTE sub, bool bEncrypted)
{
    Proto::PMSG_GUILD_VIEWPORT_SEND info;
    if (Size < (int)sizeof(info)) return;
    memcpy(&info, Msg, sizeof(info));
    const int guildKey = (int)info.GuildNumber;
    const int row = GuildMark_UpsertRecord(guildKey, info.GuildName, info.Mark);
    GuildWindow::SetUnionName(row, info.UnionName);
    GuildMark_CompletePending(guildKey);
    NetLog("NET: GuildMark guild=%d row=%d", guildKey, row);
}

// 0x67
void NetRecv_67(BYTE* Msg, int Size, BYTE hdr, BYTE sub, bool bEncrypted)
{
    if (Size < 5) return;
    const int count = Msg[4];
    if (Size < 5 + count * (int)sizeof(Proto::PMSG_VIEWPORT_UNION)) return;
    for (int i = 0; i < count; ++i) {
        Proto::PMSG_VIEWPORT_UNION entry;
        memcpy(&entry, Msg + 5 + i * sizeof(entry), sizeof(entry));
        // La relación ya vino en el 0x65.  Un gremio que todavía no tiene fila
        // recibe el nombre de su alianza con el 0x66.
        const int row = GuildMark_FindRecordByKey((int)entry.number);
        if (row >= 0) GuildWindow::SetUnionName(row, entry.UnionName);
    }
    NetLog("NET: Guild viewport alianzas count=%d", count);
}

// 0x68: los gremios de una alianza, la cabeza primera.
//   [C2][size:2][68][alianza:32][count][nombre:32 x count]
void NetRecv_68(BYTE* Msg, int Size, BYTE hdr, BYTE sub, bool bEncrypted)
{
    constexpr int kHeader = 5 + NetText::GuildNameSize;
    if (Size < kHeader) return;
    const int count = Msg[kHeader - 1];
    if (Size < kHeader + count * (int)NetText::GuildNameSize) return;
    GuildWindow::SetUnionGuilds(Msg + 4, Msg + kHeader, count);
}
#else
// 0x65
void NetRecv_65(BYTE* Msg, int Size, BYTE hdr, BYTE sub, bool bEncrypted)
{
    // IDA: ProtocolCore no deriva 0x65 a ReceiveGuildList; el
    // listado nativo es exclusivamente C2:52 → FUN_004348B0.
    // MuEmu tampoco emite 0x65 para Guild. Se conserva el caso
    // aislado para no reinterpretar un paquete ajeno, pero no puede
    // modificar ni el staging de miembros ni la tabla de marks.
    NetLog("NET:  → 0x65 sin asociación a Guild, size=%d", Size);
}
#endif
