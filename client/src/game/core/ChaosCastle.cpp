// ChaosCastle.cpp
// Chaos Castle de la 0.98: ver game/core/ChaosCastle.h.  Port del cliente de
// MU 5.2 (CSChaosCastle.cpp y NewChaosCastleSystem.cpp) sobre las piezas del
// 0.97: partículas, joints, ParentMatrix de los objetos y los mismos carteles
// que Blood Castle.

#include "stdafx.h"
#include "game/core/CharacterClass.h"
#include "structs.h"
#include "globals.h"
#include "functions.h"
#include "assets/model/ModelTypes.h"
#include "assets/model/MonsterModelTable.h"
#include "assets/data/ContentCatalog.h"
#include "assets/text/ClientText.h"
#include "game/core/ChaosCastle.h"
#include "game/core/MapManager.h"
#include "game/core/MapNumber.h"
#include "net/Net.h"
#include "platform/ITimer.h"
#include "platform/Text.h"
#include "render/EffectIds.h"
#include "render/Gfx.h"
#include "render/ResourceTables.h"
#include "ui/DialogMessage.h"

#if MU_VERSION >= MU_VERSION_098

#include <cstdlib>
#include <cstring>

extern "C" SIZE* __cdecl RenderCenteredText(int iPos_x, int iPos_y, const char* pszText);

namespace {

// Sonidos del evento (Content/audio/sound/sounds.toml, [map.18..23]).
constexpr int SOUND_CHAOS_ENVIR = 24;          // aChaos.wav, ambiente en bucle
constexpr int SOUND_CHAOS_END = 36;            // aChaosEnd.wav
constexpr int SOUND_CHAOSCASTLE = 47;          // iChaosCastle.wav, música del evento
constexpr int SOUND_CHAOS_FALLING_STONE = 59;  // eWallFall.wav
constexpr int SOUND_CHAOS_MOB_BOOM1 = 74;      // eMonsterBoom1.wav
constexpr int SOUND_CHAOS_MOB_BOOM2 = 99;      // eMonsterBoom2.wav
constexpr int SOUND_CHAOS_FALLING = 75;        // pMaleScream1.wav (5.2 usa pMaleScream.wav)

constexpr int TW_NOGROUND = 0x08;
constexpr int PLAYER_RUSH1 = 128;              // la misma acción que arranca Blood Castle

// Slots del cliente para los soldados (Monster71..73.bmd).  El 340 de
// OpenMonsterModel(70) es Caren la Tabernera, así que no se usa la ruta normal.
constexpr int MODEL_CC_KNIGHT = 966;    // Monster71: dos Sword of Destruction
constexpr int MODEL_CC_ARCHER = 967;    // Monster72: Great Reign Crossbow
constexpr int MODEL_CC_WIZARD = 968;    // Monster73: Legendary Staff

// Armas fijas por clase (5.2 ChangeChaosCastleUnit), en modelos lógicos.
constexpr int MODEL_SWORD_OF_DESTRUCTION = 400 + 0 * 32 + 16;   // 0,16
constexpr int MODEL_LEGENDARY_STAFF = 400 + 5 * 32 + 5;         // 5,5
constexpr int ITEM_GREAT_REIGN_CROSSBOW = 4 * 32 + 19;          // 4,19 (catálogo)
constexpr int MODEL_SAINT_CROSSBOW = 400 + 4 * 32 + 16;         // 4,16, si el server no manda el 4,19

// Zonas de aviso de los tres anillos: cuatro rectángulos (x0, y0, x1, y1).
const int kLimitArea[3][16] = {
    { 23, 75, 44, 76, 43, 77, 44, 108, 23, 107, 42, 108, 23, 77, 24, 106 },
    { 25, 77, 42, 78, 41, 79, 42, 106, 25, 105, 40, 106, 25, 79, 26, 104 },
    { 27, 79, 40, 80, 39, 81, 40, 104, 27, 103, 38, 104, 27, 81, 28, 102 },
};

// Estado del castillo (5.2 g_byCurrCastleLevel): 255 sin partida, 0/3/6 aviso
// del anillo, 1/4/7 el anillo cae, 2/5/8 el anillo ya cayó.
BYTE s_Level = 255;
bool s_ActionMatch = true;
// Animación del derrumbe (5.2 g_iActionTime / g_fActionObjectVelocity).  Propia:
// los globals de SetActionObject son de la puerta de Blood Castle.
int s_ActionTime = -1;
float s_ActionVelocity = -1.0f;
// Estado de anillo más alto recibido (8/9/10) que todavía no empezó a caer.
// Con pocos jugadores el server puede mandar dos anillos casi juntos, y el
// segundo llega mientras el primero cae: no se descarta, se encola.
BYTE s_PendingRing = 0;
// Rayos: un objeto 3 al azar entre los visibles (5.2 MoveChaosCastleObjectSetting).
int s_ThunderCount = 0;
int s_VisibleObjects = 0;
int s_VisibleCounting = 0;
int s_LastMap = -1;

// Item con el que se pidió la entrada (5.2 GetStandbyItem).
int s_StandbyLevel = -1;
int s_StandbySlot = -1;
// Cartel de entrada.
char s_DialogLine[2][128];
// Resultado (0x93 con flag 0xFE).
bool s_ResultPending = false;
BYTE s_ResultSuccess = 0;
char s_ResultName[41];
unsigned int s_ResultMonsterKill = 0;
unsigned int s_ResultExp = 0;
unsigned int s_ResultUserKill = 0;
// Quieto sobre un tile sin piso (5.2 CalcStopTime).
int s_StopX = -1, s_StopY = -1;
unsigned int s_StopTick = 0;
// Muertes ya atendidas, por slot de CharactersClient.
BYTE s_DeadSeen[400];

bool InCastle()
{
    return IsChaosCastleMap(gMapManager.GetCurrentMap());
}

CHARACTER* Character(int index)
{
    return reinterpret_cast<CHARACTER*>(CharactersClient + (std::uintptr_t)index * CHARACTER_STRIDE);
}

bool ModelLoaded(int slot)
{
    if (!Models || slot < 0 || (std::size_t)slot >= ResourceTables::ModelCount()) return false;
    return AsModel(Models + (std::uintptr_t)slot * BMD_STRIDE)->NumMeshs > 0;
}

void ClearActionObject()
{
    s_ActionTime = -1;
    s_ActionVelocity = -1.0f;
}

void SetActionObject(int time, int velocity)
{
    s_ActionTime = time;
    s_ActionVelocity = (float)velocity;
}

// Al entrar o salir de un castillo.
void ResetCastle()
{
    s_Level = 255;
    s_PendingRing = 0;
    s_ActionMatch = true;
    ClearActionObject();
    s_ThunderCount = s_VisibleObjects = s_VisibleCounting = 0;
    s_StopX = s_StopY = -1;
    memset(s_DeadSeen, 0, sizeof(s_DeadSeen));
}

void OnMapChanged(int oldMap, int newMap)
{
    const bool wasIn = IsChaosCastleMap(oldMap);
    const bool isIn = IsChaosCastleMap(newMap);
    ResetCastle();
    // 5.2 ReceiveTeleport: entrar al castillo pone el ambiente y vuelve a armar
    // al héroe; salir corta la música del evento y le devuelve su equipo.
    if (isIn) {
        StopBuffer(SOUND_CHAOSCASTLE, 1);
        PlayBuffer(SOUND_CHAOS_ENVIR, nullptr, 1);
    } else if (wasIn) {
        StopBuffer(SOUND_CHAOSCASTLE, 1);
        StopBuffer(SOUND_CHAOS_ENVIR, 1);
        if (Hero) SetCharacterClass(AsCharacter(Hero));
    }
}

// Partícula de humo/polvo para el aviso y el derrumbe (5.2 BITMAP_SMOKE+4, que
// el 0.97 no tiene: el polvo del derrumbe de la puerta de Blood Castle).
void Dust(float x, float y, float z, float* angle)
{
    float position[3] = { x, y, z };
    float light[3] = { 1.0f, 1.0f, 1.0f };
    Particle_Spawn(BITMAP_SMOKE + 1, position, angle, light, 1, 1.5f, 0);
}

// 5.2 RenderTerrainVisual: humo sobre las casillas del anillo que va a caer.
// El original lo hace por casilla dibujada; acá, por casilla del anillo cerca
// del héroe, con la misma probabilidad.
void WarningSmoke()
{
    const int* area = nullptr;
    if (s_Level == 0) area = kLimitArea[0];
    else if (s_Level == 3) area = kLimitArea[1];
    else if (s_Level == 6) area = kLimitArea[2];
    if (!area || !Hero) return;

    const OBJECT* hero = &AsCharacter(Hero)->Object;
    const int hx = (int)(hero->Position[0] * 0.01f);
    const int hy = (int)(hero->Position[1] * 0.01f);
    float angle[3] = { 0.0f, 0.0f, 0.0f };
    for (int r = 0; r < 4; ++r) {
        const int* rect = area + r * 4;
        for (int y = rect[1]; y <= rect[3]; ++y) {
            for (int x = rect[0]; x <= rect[2]; ++x) {
                if (abs(x - hx) > 12 || abs(y - hy) > 12) continue;
                if (rand() % 8) continue;
                Dust((float)x * 100.0f + (float)(rand() % 30 - 15),
                     (float)y * 100.0f + (float)(rand() % 30 - 15),
                     hero->Position[2], angle);
                if (rand() % 5 == 0) EarthQuake = (float)(rand() % 3 - 3) * 0.1f;
            }
        }
    }
}

// 5.2 MoveChaosCastleAllObject: los muros del anillo que cae.
void FallWall(OBJECT* o, BYTE fallingLevel)
{
    if (s_Level != fallingLevel || s_ActionTime < 0) return;
    if (s_ActionTime >= 30) {
        Dust(o->Position[0] + (float)(rand() % 300 - 150), o->Position[1],
             AsCharacter(Hero)->Object.Position[2], o->Angle);
        EarthQuake = (float)(rand() % 3 - 3) * 0.1f;
    } else if (s_ActionTime <= 0) {
        o->HiddenMesh = -2;
        s_Level = (BYTE)(fallingLevel + 1);
        ClearActionObject();
    } else {
        o->Position[2] = o->StartPosition[2] - (float)(30 - s_ActionTime) * s_ActionVelocity;
        s_ActionVelocity += 0.4f;
    }
}

void ActionObject(OBJECT* o)
{
    if (s_ActionTime < 0 || !Hero) return;
    switch (o->Type) {
    case 24: case 25: case 26: case 27: case 28: case 29:
        FallWall(o, 7);
        break;
    case 30: case 31: case 32: case 33: case 34: case 35:
        FallWall(o, 4);
        break;
    case 0: case 1: case 2: case 3: case 4: case 5:
    case 13: case 14: case 15: case 16: case 17:
        FallWall(o, 1);
        break;
    }
}

// Los muros del anillo: se esconden según el estado del castillo.
void WallVisibility(OBJECT* o)
{
    switch (o->Type) {
    case 18: case 19: case 20: case 21:
        o->HiddenMesh = (s_Level == 7 || s_Level == 8) ? -1 : -2;
        break;
    case 24: case 25: case 26: case 27: case 28: case 29:
        if (s_Level == 4 || s_Level == 5) o->HiddenMesh = -1;
        else if (s_Level >= 8 && s_Level != 255) o->HiddenMesh = -2;
        break;
    case 30: case 31: case 32: case 33: case 34: case 35:
        if (s_Level == 1 || s_Level == 2) o->HiddenMesh = -1;
        else if (s_Level >= 5 && s_Level != 255) o->HiddenMesh = -2;
        break;
    case 0: case 1: case 2: case 3: case 4: case 5:
    case 13: case 14: case 15: case 16: case 17:
        if (s_Level >= 2 && s_Level != 255) o->HiddenMesh = -2;
        break;
    }
}

// 5.2 RenderChaosCastleVisual: nubes de los objetos 6..12.
void Clouds(OBJECT* o, int subtype, int count, float gray, float blue)
{
    if (o->HiddenMesh != -2) {
        float light[3] = { gray, gray, blue };
        for (int i = 0; i < count; ++i)
            Particle_Spawn(BITMAP_CLOUD, o->Position, o->Angle, light, subtype, o->Scale, (intptr_t)o);
    }
    o->HiddenMesh = -2;
}

// Rayo sobre el hueso 1 de un objeto 0..3 (5.2 BITMAP_JOINT_THUNDER+1 subtipo 2;
// en el 0.97 la tormenta de Icarus usa el 1255 subtipo 9, que cae del cielo).
void Thunder(OBJECT* o)
{
    if (!o->PKKey || o->HiddenMesh == -2) return;
    if (o->LifeTime == 10) {
        void* model = (void*)(Models + (std::uintptr_t)o->Type * BMD_STRIDE);
        float zero[3] = { 0.0f, 0.0f, 0.0f };
        float target[3];
        BMD_TransformPosition(model, (float*)(g_BoneScratch + 1 * 0x30), zero, target, '\0');
        float start[3] = { target[0] + (float)(rand() % 200 - 100),
                           target[1] + (float)(rand() % 200 - 100),
                           target[2] + 800.0f };
        float angle[3] = { 0.0f, 0.0f, 0.0f };
        Joint_Create(BITMAP_JOINT_THUNDER + 1, start, target, angle, 9, 0,
                     (float)(rand() % 10) + 60.0f, -1, 0);
        // Sin sonido: el 0.99B pide eElec1/eElec2.wav (5.2 SOUND_CHAOS_THUNDER01)
        // pero ningún cliente los trae, así que en el original el rayo no suena.
        // aThunder01 es el mismo archivo que el Lightning (eThunder).
    }
    if (o->LifeTime < 5) o->PKKey = 0;
    else --o->LifeTime;
}

// 5.2 ClearChaosCastleHelper + ChangeChaosCastleUnit: sin alas, sin helper y con
// las armas fijas de la clase.  Se aplica en cada tick: el equipo real vuelve a
// entrar por el viewport (ChangeCharacterExt) y por SetCharacterClass.
void ChangeUnit(CHARACTER* c)
{
    if (c->Helper.Type != -1) DeleteBug((intptr_t)c);   // el pet es un bug
    gContentCatalog.ClearEntityParts(c);
    c->Wing.Type = -1;
    c->Wing.Level = 0;
    c->Helper.Type = -1;
    c->Helper.Level = 0;
    c->EtcPart = 0;
    for (PART_t& weapon : c->Weapon) {
        weapon.Type = -1;
        weapon.Level = 0;
        weapon.Option1 = 0;
    }
    switch (c->Class & 7) {
    case 1:   // Dark Knight
    case 3:   // Magic Gladiator
    case 4:   // Dark Lord (0.99; 5.2 lo arma como al caballero)
        c->Weapon[0].Type = MODEL_SWORD_OF_DESTRUCTION;
        c->Weapon[1].Type = MODEL_SWORD_OF_DESTRUCTION;
        break;
    case 2: { // Elfa
        gContentCatalog.SetEntityPart(c, 5, ITEM_GREAT_REIGN_CROSSBOW);
        short logic = -1, own = -1;
        gContentCatalog.GetEntityPartModels(c, 5, logic, own);
        c->Weapon[0].Type = (own >= 0 && logic >= 0) ? logic : (short)MODEL_SAINT_CROSSBOW;
        break;
    }
    default:  // Dark Wizard
        c->Weapon[0].Type = MODEL_LEGENDARY_STAFF;
        break;
    }
}

// 5.2 FallingCharacter (la variante de Chaos Castle de FallingStartCharacter).
void Falling(OBJECT* o)
{
    float matrix[12];
    float local[3] = { 0.0f, o->Direction[1], 0.0f };
    float rotated[3];
    Matrix_BuildFromEuler(o->DownAngle, matrix);
    Vector_Rotate(local, matrix, rotated);
    o->Direction[1] += o->Direction[0];
    o->Gravity += o->Velocity;
    o->Velocity -= o->Direction[2];
    o->Angle[0] -= 5.0f;
    o->Position[0] = o->DeadPosition[0] + rotated[0];
    o->Position[1] = o->DeadPosition[1] + rotated[1];
    o->Position[2] = o->DeadPosition[2] + o->Gravity;
}

// 5.2 CalcStopTime: diez segundos quieto sobre un tile sin piso piden reubicarse.
void CheckStopTime()
{
    if (!Hero) return;
    const OBJECT* hero = &AsCharacter(Hero)->Object;
    const int x = (int)(hero->Position[0] * 0.01f);
    const int y = (int)(hero->Position[1] * 0.01f);
    const unsigned int now = Platform::GetTimer().Ticks();
    if (x != s_StopX || y != s_StopY) {
        s_StopX = x;
        s_StopY = y;
        s_StopTick = now;
        return;
    }
    if (now - s_StopTick < 10000) return;
    s_StopTick = now;
    if (x < 0 || y < 0 || x > 255 || y > 255) return;
    if ((TerrainWall[(y << 8) | x] & TW_NOGROUND) != TW_NOGROUND) return;
    const BYTE pkt[6] = { 0xC1, 0x06, 0xAF, 0x02, (BYTE)x, (BYTE)y };
    gNetwork.SendC1(pkt, sizeof(pkt));
}

void OpenSoldierModel(int slot, int number)
{
    if (ModelLoaded(slot)) return;
    AccessModel(slot, "Data/Monster/", "Monster", number);
    BMD* model = AsModel(Models + (std::uintptr_t)slot * BMD_STRIDE);
    if (model->NumMeshs == 0) return;
    // 5.2 OpenMonsterModel: en Chaos Castle las texturas salen de Npc.
    OpenTexture(slot, "Npc/", 0x2600, '\x01');
    void* actions = model->Actions;
    const MonsterModelDefaults& defaults = MonsterModel_Defaults();
    for (std::size_t action = 0; action < defaults.Speeds.size() && (int)action < model->NumActions; ++action)
        ModelActionSpeed(actions, (int)action) = defaults.Speeds[action];
    for (int action : defaults.Loops)
        if (action < model->NumActions)
            *(static_cast<std::uint8_t*>(actions) + action * sizeof(ModelAnimationAction)) = 1;
}

void CenterText(int y, const char* text)
{
    tagSIZE size = {};
    HDC hdc = (HDC)(uintptr_t)gFont.GetTextDC();
    gFont.MeasureText(hdc, text, Platform::TextLength(text), &size);
    const int cx = (int)((unsigned int)(size.cx * 0x280) / gWindow.GetWidth() >> 1);
    UI_RenderText(0x140 - cx, y, text, (LPSIZE)0, '\0', 0);
}

} // namespace

// ── Red ─────────────────────────────────────────────────────────────────────

void ChaosCastle_RequestOpenTime(int itemLevel, int inventorySlot)
{
    s_StandbyLevel = itemLevel;
    s_StandbySlot = inventorySlot;
    const BYTE pkt[5] = { 0xC1, 0x05, 0x91, 0x04, (BYTE)itemLevel };
    gNetwork.SendC1(pkt, sizeof(pkt));
}

void ChaosCastle_OnOpenTime(const BYTE* msg, int size)
{
    if (size < 7) return;
    const int minutes = msg[6] | (msg[4] << 8);   // MAKEWORD(RemainTimeL, RemainTimeH)
    const int entered = msg[5];
    // 5.2 ReceiveEventZoneOpenTime (Value == 4): el mismo cartel con OK y
    // Cancelar en los dos casos; OK manda el pedido de entrada aunque falte.
    if (minutes == 0) {
        Platform::TextFormatTruncated(s_DialogLine[0], sizeof(s_DialogLine[0]), Platform::TruncateText,
                                      "%s", gClientText.Get(ClientTextId::CcOpenNow));
        Platform::TextFormatTruncated(s_DialogLine[1], sizeof(s_DialogLine[1]), Platform::TruncateText,
                                      gClientText.Get(ClientTextId::CcEntered), entered, 70);
    } else {
        Platform::TextFormatTruncated(s_DialogLine[0], sizeof(s_DialogLine[0]), Platform::TruncateText,
                                      gClientText.Get(ClientTextId::CcOpensIn), minutes / 60, minutes % 60);
        Platform::TextFormatTruncated(s_DialogLine[1], sizeof(s_DialogLine[1]), Platform::TruncateText,
                                      "%s", gClientText.Get(ClientTextId::CcEnterAnyway));
    }
    SetErrorMessage(MESSAGE_CHAOS_CASTLE_ENTER);
}

void ChaosCastle_ConfirmEnter()
{
    if (s_StandbySlot < 0) return;
    const BYTE pkt[6] = { 0xC1, 0x06, 0xAF, 0x01, (BYTE)s_StandbyLevel, (BYTE)s_StandbySlot };
    gNetwork.SendC1(pkt, sizeof(pkt));
}

void ChaosCastle_OnPacketAF(const BYTE* msg, int size)
{
    if (size < 5 || msg[3] != 0x01) return;
    const BYTE result = msg[4];
    ClientTextId text;
    switch (result) {
    case 0: return;   // el server mueve al personaje
    case 1: text = ClientTextId::CcErrRequirements; break;
    case 2: text = ClientTextId::CcErrClosed; break;
    case 5: text = ClientTextId::CcErrFull; break;
    case 7: text = ClientTextId::CcErrZen; break;
    case 8: text = ClientTextId::CcErrPk; break;
    default: text = ClientTextId::CcErrOther; break;
    }
    char line[160];
    Platform::TextFormatTruncated(line, sizeof(line), Platform::TruncateText,
                                  gClientText.Get(text), (int)result);
    CreateOkMessageBox(line);
}

namespace {
// El anillo `ring` (0..2) sin piso: los cuatro rectángulos de kLimitArea.
void MarkRing(int ring)
{
    const int* r = kLimitArea[ring];
    for (int n = 0; n < 4; ++n, r += 4)
        Terrain_UpdateTileAttributeRect(r[0], r[1], r[2] - r[0] + 1, r[3] - r[1] + 1, TW_NOGROUND, 1);
}

// Arranca el derrumbe del siguiente anillo pendiente si el anterior ya cayó.
// El aviso (0/3/6) puede no haberse visto: de más de 46 a 40 entre dos ticks.
void StartPendingRing()
{
    int ring = -1;
    if (s_PendingRing >= 8 && (s_Level == 0 || s_Level == 255)) ring = 0;
    else if (s_PendingRing >= 9 && (s_Level == 2 || s_Level == 3)) ring = 1;
    else if (s_PendingRing >= 10 && (s_Level == 5 || s_Level == 6)) ring = 2;
    if (ring < 0) return;
    s_Level = (BYTE)(3 * ring + 1);
    SetActionObject(40, 1);
    PlayBuffer(SOUND_CHAOS_FALLING_STONE, nullptr, 0);
}
}

// 5.2 CNewChaosCastleSystem::SetMatchGameCommand.
void ChaosCastle_OnMatchState(BYTE state, int remainTime, int maxMonster, int curMonster)
{
    switch (state) {
    case 5:
        s_ActionMatch = true;
        s_Level = 255;
        s_PendingRing = 0;
        Characters_SetActionAll(PLAYER_RUSH1);
        StopBuffer(SOUND_CHAOS_ENVIR, 1);
        PlayBuffer(SOUND_CHAOSCASTLE, nullptr, 1);
        break;
    case 6:
        SetMatchInfo((BYTE)(state + 1), 15 * 60, remainTime, maxMonster, curMonster);
        // 5.2 RenderMatchTimes: el aviso de cada anillo según los que quedan.
        // Sólo avanza: un anillo que ya cayó no vuelve al aviso.
        if (curMonster <= 46 && curMonster > 40 && s_Level == 255) s_Level = 0;
        else if (curMonster <= 36 && curMonster > 30 && s_Level == 2) s_Level = 3;
        else if (curMonster <= 26 && curMonster > 20 && s_Level == 5) s_Level = 6;
        break;
    case 7:
        clearMatchInfo();
        StopBuffer(SOUND_CHAOSCASTLE, 1);
        if (InCastle()) {
            PlayBuffer(SOUND_CHAOS_ENVIR, nullptr, 1);
            PlayBuffer(SOUND_CHAOS_END, nullptr, 0);
        }
        break;
    case 8:
    case 9:
    case 10:
        // Los tiles del anillo quedan sin piso ya mismo, como en el server; el
        // derrumbe de los muros se dibuja cuando termina el anillo anterior.
        for (int ring = 0; ring <= state - 8; ++ring) MarkRing(ring);
        if (state > s_PendingRing) s_PendingRing = state;
        StartPendingRing();
        break;
    }
}

void ChaosCastle_OnResult(BYTE success, const BYTE* record, int size)
{
    if (size < 52) return;
    memcpy(s_ResultName, record, 40);
    s_ResultName[40] = '\0';
    memcpy(&s_ResultMonsterKill, record + 40, 4);
    memcpy(&s_ResultExp, record + 44, 4);
    memcpy(&s_ResultUserKill, record + 48, 4);
    s_ResultSuccess = success;
    s_ResultPending = true;
    // El cartel de resultado de Blood Castle (GuildMemberList_Add 0x51DA80):
    // mismo marco y mismo botón OK.
    if (ErrorMessage == MESSAGE_NONE) ErrorMessage = MESSAGE_BLOOD_CASTLE_RESULT;
    else NextErrorMessage = MESSAGE_BLOOD_CASTLE_RESULT;
    const DWORD desc[5] = { 1, 0x47, 0x82, 0x46, 0x15 };
    for (int i = 0; i < 5; ++i) DAT_083a42f8[i] = desc[i];
}

// ── Interfaz ───────────────────────────────────────────────────────────────

const char* ChaosCastle_CountDownText(int type)
{
    switch (type) {
    case 11: return gClientText.Get(ClientTextId::CcCountClose);
    case 12: return gClientText.Get(ClientTextId::CcCountStart);
    case 13: return gClientText.Get(ClientTextId::CcCountEnd);
    case 14: return gClientText.Get(ClientTextId::CcCountShut);
    }
    return nullptr;
}

const char* ChaosCastle_DialogLine(int line)
{
    return (line == 0 || line == 1) ? s_DialogLine[line] : "";
}

bool ChaosCastle_ResultPending()
{
    return s_ResultPending;
}

void ChaosCastle_ClearResult()
{
    s_ResultPending = false;
}

// 5.2 CNewChaosCastleSystem::RenderMatchResult, con los campos del resultado de
// Mu-Linux: experiencia, monstruos y jugadores muertos.
int ChaosCastle_RenderResult()
{
    char buf[160];
    HDC hdc = (HDC)(uintptr_t)gFont.GetTextDC();
    Gfx::Color3f(1.0f, 1.0f, 1.0f);
    gFont.SelectFont(hdc, (HGDIOBJ)gFont.GetFont(FONT_BOLD));
    m_dwTextColor = 0xff80ff80;
    CenterText(0x46, gClientText.Get(s_ResultSuccess ? ClientTextId::CcResultWin : ClientTextId::CcResultLose));
    m_dwTextColor = 0xffffffff;
    CenterText(0x56, s_ResultName);

    m_dwTextColor = 0xffd2ffd2;
    Platform::TextFormatTruncated(buf, sizeof(buf), Platform::TruncateText,
                                  gClientText.Get(ClientTextId::CcResultExp), s_ResultExp);
    CenterText(0x6a, buf);
    m_dwTextColor = 0xffd2d2ff;
    Platform::TextFormatTruncated(buf, sizeof(buf), Platform::TruncateText,
                                  gClientText.Get(ClientTextId::CcResultMonsters), s_ResultMonsterKill);
    CenterText(0x82, buf);
    m_dwTextColor = 0xffffd2d2;
    Platform::TextFormatTruncated(buf, sizeof(buf), Platform::TruncateText,
                                  gClientText.Get(ClientTextId::CcResultPlayers), s_ResultUserKill);
    CenterText(0x9a, buf);
    return 0;
}

// Render_MapLoadText_ (sub_4BF2D0) para el castillo: los que quedan, el rótulo
// y el reloj, en el mismo lugar que Blood Castle.
void ChaosCastle_RenderSidePanel()
{
    if (m_byMatchType != 7 || m_iMatchTime <= 0) return;
    GL_ResetState();
    EnableAlphaTest(false);
    Gfx::Color3f(1.0f, 1.0f, 1.0f);
    m_dwBackColor = 0;
    // 5.2 CNewUIChaosCastleTime: naranja (255, 150, 0); el reloj en rojo
    // (255, 32, 32) los últimos 5 minutos.  Blood Castle sigue en azul.
    m_dwTextColor = 0xFF0096FFu;

    CHAR text[256];
    gFont.SelectFont(gFont.GetTextDC(), gFont.GetFont(FONT_BOLD));
    Platform::TextFormatTruncated(text, sizeof(text), Platform::TruncateText,
                                  gClientText.Get(ClientTextId::CcRemaining), m_iKillMonster);
    RenderCenteredText(570, 345, text);
    Platform::TextFormat(text, GlobalText[865]);
    RenderCenteredText(570, 357, text);

    const int minutes = m_iMatchTime / 60;
    Platform::TextFormat(text, " %.2d : %.2d", minutes, m_iMatchTime - 60 * minutes);
    if (minutes < 5) m_dwTextColor = 0xFF2020FFu;
    gFont.SelectFont(gFont.GetTextDC(), gFont.GetFont(FONT_BIG));
    RenderCenteredText(570, 367, text);
}

// ── Mundo ──────────────────────────────────────────────────────────────────

void ChaosCastle_MoveObjectsBegin()
{
    const int map = gMapManager.GetCurrentMap();
    if (map != s_LastMap) {
        OnMapChanged(s_LastMap, map);
        s_LastMap = map;
    }
    if (!InCastle()) return;
    // 5.2 MoveChaosCastleObjectSetting: un rayo de vez en cuando sobre un objeto
    // visible al azar.  (El espíritu de aviso alrededor del héroe, BITMAP_JOINT_SPIRIT2
    // subtipo 9, no existe en el 0.97 y queda afuera.)
    s_VisibleObjects = s_VisibleCounting;
    s_VisibleCounting = 0;
    if (rand() % 10 == 0 && s_VisibleObjects > 0) s_ThunderCount = rand() % s_VisibleObjects;
    StartPendingRing();
    WarningSmoke();
}

void ChaosCastle_MoveObject(OBJECT* o, bool visible)
{
    if (!InCastle() || !o) return;
    // 5.2 MoveChaosCastleObject: los objetos 3 sueltan el rayo.
    if (visible && o->Type == 3) {
        ++s_VisibleCounting;
        if (s_ActionMatch) {
            o->LifeTime = 10;
            o->PKKey = 1;
            s_ActionMatch = false;
        } else if (s_ThunderCount) {
            o->LifeTime = 10;
            o->PKKey = 0;
            if (--s_ThunderCount == 0) o->PKKey = 1;
        }
    }
    ActionObject(o);
}

void ChaosCastle_MoveObjectsEnd()
{
    if (!InCastle()) return;
    if (s_ActionTime >= 0) --s_ActionTime;
}

void ChaosCastle_CreateObject(OBJECT& o, int type)
{
    switch (type) {
    case 18: case 19: case 20: case 21:
    case 24: case 25: case 26: case 27: case 28: case 29:
    case 30: case 31: case 32: case 33: case 34: case 35:
        o.HiddenMesh = -2;
        memcpy(o.StartPosition, o.Position, sizeof(o.StartPosition));
        break;
    case 0: case 1: case 2: case 3: case 4: case 5:
    case 13: case 14: case 15: case 16: case 17:
        // DESVIACION: 5.2 no guarda el origen de estos muros y caen desde z = 0.
        memcpy(o.StartPosition, o.Position, sizeof(o.StartPosition));
        break;
    }
}

void ChaosCastle_ObjectVisual(OBJECT* o)
{
    if (!InCastle() || !o) return;
    switch (o->Type) {
    case 6:  Clouds(o, 0, 10, 0.05f, 0.1f); break;
    case 7:  Clouds(o, 1, 10, 0.05f, 0.1f); break;
    case 8:  Clouds(o, 2, 10, 0.05f, 0.1f); break;
    case 9:  Clouds(o, 3, 5, 0.05f, 0.1f); break;
    case 10: Clouds(o, 4, 5, 0.05f, 0.1f); break;
    case 11: Clouds(o, 5, 5, 0.05f, 0.1f); break;
    case 12: Clouds(o, 7, 7, 0.3f, 0.3f); break;
    case 0: case 1: case 2: case 3:
        Thunder(o);
        WallVisibility(o);
        break;
    default:
        WallVisibility(o);
        break;
    }
}

void ChaosCastle_TickCharacters()
{
    if (!InCastle() || !CharactersClient) return;
    for (int i = 0; i < 400; ++i) {
        CHARACTER* c = Character(i);
        OBJECT* o = &c->Object;
        if (!o->Live) { s_DeadSeen[i] = 0; continue; }

        if (o->Type == 390 && o->Kind == 1) {
            ChangeUnit(c);
            c->Run = 40;   // 5.2 MoveCharacter: velocidad fija (15) en el castillo
        }

        if (!c->Dead) { s_DeadSeen[i] = 0; continue; }
        // 5.2 SetPlayerDie: en el castillo todos mueren con una explosión.
        if (!s_DeadSeen[i]) {
            s_DeadSeen[i] = 1;
            PlayBuffer(rand() % 2 ? SOUND_CHAOS_MOB_BOOM2 : SOUND_CHAOS_MOB_BOOM1, o, 0);
        }
        // 5.2 MoveCharacter: la caída y las explosiones del cuerpo.
        int startDeadTime = 25;
        if (o->ActionStart) {
            Falling(o);
            startDeadTime = 15;
        }
        if (c->Dead <= startDeadTime && c->Dead >= startDeadTime - 10 && (c->Dead % 2)) {
            float position[3] = { o->Position[0] + (float)(rand() % 160 - 80),
                                  o->Position[1] + (float)(rand() % 160 - 80),
                                  o->Position[2] + (float)(rand() % 160 - 80) + 50.0f };
            CreateBomb(position, 1);
        }
    }
    CheckStopTime();
}

// 5.2 FallingStartCharacter, rama de Chaos Castle.
void ChaosCastle_OnDie(CHARACTER* c)
{
    if (!InCastle() || !c) return;
    OBJECT* o = &c->Object;
    const int x = (int)(o->Position[0] * 0.01f) & 0xFF;
    const int y = (int)(o->Position[1] * 0.01f) & 0xFF;
    o->ActionStart = 0;
    if ((TerrainWall[(y << 8) | x] & TW_NOGROUND) == TW_NOGROUND) {
        c->StormTime = 0;
        o->ActionStart = 1;
        o->Gravity = (float)(rand() % 10) + 10.0f;
        o->Velocity -= (float)(rand() % 3) + 3.0f;
        o->Direction[0] = 0.0f;
        o->Direction[1] = 0.0f;
        o->Direction[2] = 1.0f;
        memcpy(o->DeadPosition, o->Position, sizeof(o->DeadPosition));
        PlayBuffer(SOUND_CHAOS_FALLING, nullptr, 0);
    }
    if (Hero && c == AsCharacter(Hero)) clearMatchInfo();
}

bool ChaosCastle_DrawsAsAngel(const CHARACTER* c)
{
    return c && InCastle() && c->Object.Type == 390 && c->Object.Kind == 1 &&
           ModelLoaded(MODEL_CHAOS_CASTLE_ANGEL);
}

// ── Monstruos 162..173 ─────────────────────────────────────────────────────

bool ChaosCastle_IsMonster(int type)
{
    return type >= 162 && type <= 173 && InCastle();
}

int ChaosCastle_RangedKind(const CHARACTER* c)
{
    if (!c || !InCastle()) return 0;
    const int index = c->MonsterIndex;
    if (index < 163 || index > 173 || (index & 1) == 0) return 0;
    if (c->Object.Type == MODEL_CC_ARCHER) return 1;
    if (c->Object.Type == MODEL_CC_WIZARD) return 2;
    return 0;
}

// 5.2 CreateMonster, 162..173: los pares con dos espadas, los impares con
// ballesta o báculo al azar.  Escala 0.9.
CHARACTER* ChaosCastle_CreateMonster(int type, int key, int x, int y)
{
    int model = MODEL_CC_KNIGHT;
    int number = 71;
    if (type & 1) {
        const bool archer = (rand() % 2) == 0;
        model = archer ? MODEL_CC_ARCHER : MODEL_CC_WIZARD;
        number = archer ? 72 : 73;
    }
    OpenSoldierModel(model, number);
    CHARACTER* c = CreateCharacter(key, model, (unsigned char)x, (unsigned char)y, 0.0f);
    if (!c) return nullptr;
    c->Object.Scale = 0.9f;
    gContentCatalog.ClearEntityParts(c);
    if (model == MODEL_CC_KNIGHT) {
        c->Weapon[0].Type = MODEL_SWORD_OF_DESTRUCTION;
        c->Weapon[1].Type = MODEL_SWORD_OF_DESTRUCTION;
    } else if (model == MODEL_CC_ARCHER) {
        gContentCatalog.SetEntityPart(c, 5, ITEM_GREAT_REIGN_CROSSBOW);
        short logic = -1, own = -1;
        gContentCatalog.GetEntityPartModels(c, 5, logic, own);
        c->Weapon[0].Type = (own >= 0 && logic >= 0) ? logic : (short)MODEL_SAINT_CROSSBOW;
    } else {
        c->Weapon[0].Type = MODEL_LEGENDARY_STAFF;
    }
    return c;
}

#endif
