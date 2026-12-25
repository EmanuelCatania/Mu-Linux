// DarkLordPets.cpp — Dark Horse y Dark Raven (0.99).  Ver DarkLordPets.h.
//
// Referencia: cliente de MU 5.2.  Caballo: GOBoid.cpp (MoveBug / RenderBug,
// case MODEL_DARK_HORSE) y ZzzObject.cpp (Draw_RenderObject).  Cuervo:
// CSPetSystem.cpp (CSPetDarkSpirit::MovePet / RenderPet / AttackEffect) y
// GIPetManager.cpp.  Protocolo: WSclient.cpp (0xA7, 0xA8, 0xA9).
//
// Lo que en 5.2 son joints y partículas con subtipos que este cliente no tiene
// (BITMAP_JOINT_SPIRIT 13, BITMAP_LIGHT 1 y 6, BITMAP_SPARK+1 5) acá son
// sprites de un frame, como en Skills099.cpp: se ven parecidos, no iguales.
#include "stdafx.h"
#include "structs.h"
#include "globals.h"
#include "functions.h"
#include "render/EffectIds.h"
#include "render/BMDDevice.h"
#include "render/Gfx.h"
#include "game/entity/DarkLordPets.h"

#if MU_VERSION >= MU_VERSION_099

#include "game/combat/Skills099.h"
#include "game/entity/EntityTypes.h"
#include "game/item/ItemTypes.h"
#include "game/core/MapManager.h"
#include "assets/model/ModelTypes.h"
#include "assets/data/ContentCatalog.h"
#include "assets/text/ClientText.h"
#include "app/core/Font.h"
#include "app/core/Window.h"
#include "net/Network.h"
#include "platform/ITimer.h"
#include "platform/Text.h"
#include "ui/ChaosStation.h"

#include <cmath>
#include <cstdlib>
#include <cstring>
#include <map>

extern "C" void __cdecl RenderBar(float, float, float, float, float, bool, bool);
extern "C" int dword_7EAA0CC, dword_7EAA0C8;      // origen del panel de mezclas
void __cdecl DeleteBug(intptr_t Owner);
void __cdecl CreateBug(int type, void* pos, void* owner, int subType);

namespace DarkLordPets {
namespace {

constexpr int kMaxEntities = 400;
constexpr int MODEL_PLAYER = 390;
constexpr int kPetMaxLevel = 50;
constexpr int kTrainerNpc = 226;

// Contenedores del C1:A9 (server: DarkLordPet.h, ePetInfoContainer).
enum { InfoInventory = 0, InfoWarehouse = 1, InfoTrade = 2, InfoChaosBox = 4, InfoLevelDown = 0xFD, InfoLevelUp = 0xFE };

// Estados del cuervo (5.2 _enum.h PET_FLYING..PET_ATTACK_MAGIC).
enum { PET_FLYING = 0, PET_FLY, PET_ESCAPE, PET_STAND, PET_STAND_START, PET_ATTACK, PET_ATTACK_MAGIC };

struct Raven {
    bool active;
    BYTE* owner;
    WORD key;
    OBJECT object;
    int ai;
    int lifeTime;       // 5.2 o->LifeTime: ticks en el estado
    int attackTime;     // 5.2 c->AttackTime
    int command;
    BYTE* target;
    WORD targetKey;
    int level;          // sólo se conoce el del cuervo propio
};

// Proyectil del ataque de área (5.2 BITMAP_JOINT_SPIRIT subtipo 13).
struct Bolt {
    bool active;
    float pos[3];
    BYTE* target;
    WORD key;
    int life;
};

struct PetData {
    int type;
    int level;
    unsigned experience;
    DWORD time;         // cuándo llegó
    DWORD asked;        // cuándo se pidió por última vez
    bool known;
};

Raven s_Ravens[48];
Bolt s_Bolts[32];
std::map<int, PetData> s_Info;      // clave: contenedor * 256 + casillero

int s_HeroCommand = CmdDefault;
bool s_PickTarget = false;          // esperando el click sobre el blanco (modo 3)
int s_TexCommands = -1;

float Rand01() { return (float)(rand() % 1000) * 0.001f; }

BYTE* Entity(int index)
{
    return (BYTE*)(uintptr_t)CharactersClient + (size_t)index * CHARACTER_STRIDE;
}

bool Alive(const BYTE* entity, WORD key)
{
    return entity && *entity && (WORD)AsCharacter((void*)entity)->Key == key;
}

bool IsPlayer(const BYTE* entity)
{
    const OBJECT& o = *AsObject((void*)entity);
    return o.Live && o.Type == MODEL_PLAYER && o.Kind == 1;
}

void Sprite(int type, const float* pos, float scale, float r, float g, float b, float angle = 0.0f)
{
    float p[3] = { pos[0], pos[1], pos[2] };
    float light[3] = { r, g, b };
    CreateSprite((unsigned short)type, p, scale, light, 0, angle, 0);
}

// Vector rotado por los ángulos de un objeto (5.2 AngleMatrix + VectorRotate).
void Rotate(const float* angles, float x, float y, float z, float* out)
{
    float a[3] = { angles[0], angles[1], angles[2] };
    float v[3] = { x, y, z };
    float matrix[12];
    Matrix_BuildFromEuler(a, matrix);
    Vector_Rotate(v, matrix, out);
}

// Punto del espacio de un hueso del jugador, en el mundo.  Con la escala y la
// posición de ESTA entidad (el BodyOrigin del modelo es el del último dibujado).
bool BonePosition(const BYTE* entity, int bone, float x, float y, float z, float* out)
{
    const OBJECT& object = *AsObject((void*)entity);
    if (!object.BoneMatrices) return false;
    void* model = (void*)(uintptr_t)(Models + object.Type * BMD_STRIDE);
    if (bone < 0 || bone >= AsModel(model)->NumBones) return false;
    float offset[3] = { x, y, z };
    float local[3];
    BMD_TransformPosition(model, (float*)((const float*)object.BoneMatrices + 12 * bone), offset, local, 0);
    out[0] = local[0] * object.Scale + object.Position[0];
    out[1] = local[1] * object.Scale + object.Position[1];
    out[2] = local[2] * object.Scale + object.Position[2];
    return true;
}

float MeshIndex(int mesh)
{
    // BMD__RenderMesh recibe el índice de malla en los BITS de un float.
    float out;
    memcpy(&out, &mesh, sizeof(out));
    return out;
}

void SetBodyLight(void* model, float r, float g, float b)
{
    AsModel(model)->BodyLight[0] = r;
    AsModel(model)->BodyLight[1] = g;
    AsModel(model)->BodyLight[2] = b;
}

// ── Caballo ──────────────────────────────────────────────────────────────────

OBJECT* FindHorse(const BYTE* owner)
{
    for (int i = 0; i < 10; ++i) {
        OBJECT& bug = Butterfles[i];
        if (bug.Live && bug.Type == MODEL_DARK_HORSE && (const BYTE*)bug.Owner == owner) return &bug;
    }
    return nullptr;
}

// Crea el caballo de quien lleva el Dark Horse puesto y apaga el de quien ya no.
void SyncHorses()
{
    if (!CharactersClient) return;
    for (int i = 0; i < 10; ++i) {
        OBJECT& bug = Butterfles[i];
        if (!bug.Live || bug.Type != MODEL_DARK_HORSE) continue;
        const BYTE* owner = (const BYTE*)bug.Owner;
        if (!owner || !IsPlayer(owner) ||
            *(const WORD*)&AsCharacter((void*)owner)->Helper.Type != MODEL_DARK_HORSE_ITEM)
            bug.Live = 0;
    }
    for (int i = 0; i < kMaxEntities; ++i) {
        BYTE* c = Entity(i);
        if (!IsPlayer(c)) continue;
        if (*(const WORD*)&AsCharacter(c)->Helper.Type != MODEL_DARK_HORSE_ITEM) continue;
        if (FindHorse(c)) continue;
        DeleteBug((intptr_t)c);
        CreateBug(MODEL_DARK_HORSE, (void*)AsObject(c)->Position, (void*)c, 0);
    }
}

// ── Cuervo ───────────────────────────────────────────────────────────────────

void SetAI(Raven& r, int ai)
{
    r.ai = ai;
    r.lifeTime = 0;
}

Raven* FindRaven(const BYTE* owner)
{
    for (Raven& r : s_Ravens) {
        if (r.active && r.owner == owner) return &r;
    }
    return nullptr;
}

void CreateRaven(BYTE* owner)
{
    for (Raven& r : s_Ravens) {
        if (r.active) continue;
        r = Raven{};
        r.active = true;
        r.owner = owner;
        r.key = (WORD)AsCharacter(owner)->Key;
        r.ai = PET_FLYING;
        r.level = 1;
        // 5.2 CreatePetPointer: nace 300 sobre el dueño, a escala 0.7.
        OBJECT& o = r.object;
        const OBJECT& ow = *AsObject(owner);
        o.Live = 1;
        o.Type = (short)MODEL_DARK_SPIRIT;
        o.Scale = 0.7f;
        o.Position[0] = ow.Position[0];
        o.Position[1] = ow.Position[1];
        o.Position[2] = ow.Position[2] + 300.0f;
        o.Angle[2] = ow.Angle[2];
        o.HiddenMesh = -1;
        o.BlendMesh = -1;
        o.BlendMeshLight = 1.0f;
        o.LightEnable = 1;
        o.Light[0] = o.Light[1] = o.Light[2] = 0.5f;
        o.Alpha = 1.0f;
        o.AlphaTarget = 1.0f;
        o.Velocity = 1.0f;
        o.Gravity = 13.0f;
        return;
    }
}

void SyncRavens()
{
    if (!CharactersClient) return;
    for (Raven& r : s_Ravens) {
        if (!r.active) continue;
        if (!Alive(r.owner, r.key) || !IsPlayer(r.owner) ||
            *(const WORD*)&AsCharacter(r.owner)->Weapon[1].Type != MODEL_DARK_RAVEN_ITEM)
            r.active = false;
    }
    for (int i = 0; i < kMaxEntities; ++i) {
        BYTE* c = Entity(i);
        if (!IsPlayer(c)) continue;
        if (*(const WORD*)&AsCharacter(c)->Weapon[1].Type != MODEL_DARK_RAVEN_ITEM) continue;
        if (!FindRaven(c)) CreateRaven(c);
    }
}

int ActionForState(int ai)
{
    // 5.2 MovePet: la acción se cambia sólo cuando termina la anterior.
    switch (ai) {
    case PET_FLY: return 0;
    case PET_FLYING: return 1;
    case PET_STAND: return 2;
    case PET_STAND_START: return 1;
    case PET_ATTACK:
    case PET_ESCAPE: return 3;
    default: return 0;
    }
}

void FireBolts(Raven& r)
{
    if (!Alive(r.target, r.targetKey)) return;
    int fired = 0;
    for (Bolt& b : s_Bolts) {
        if (b.active) continue;
        b = Bolt{};
        b.active = true;
        b.pos[0] = r.object.Position[0] + (float)(rand() % 60 - 30);
        b.pos[1] = r.object.Position[1] + (float)(rand() % 60 - 30);
        b.pos[2] = r.object.Position[2] + (float)(rand() % 40 - 20);
        b.target = r.target;
        b.key = r.targetKey;
        b.life = 10 + fired * 2;
        if (++fired >= 4) break;
    }
}

void TickBolts()
{
    for (Bolt& b : s_Bolts) {
        if (!b.active) continue;
        if (--b.life <= 0 || !Alive(b.target, b.key)) { b.active = false; continue; }
        const OBJECT& to = *AsObject(b.target);
        const float goal[3] = { to.Position[0], to.Position[1], to.Position[2] + 50.0f };
        const float previous[3] = { b.pos[0], b.pos[1], b.pos[2] };
        float delta[3] = { goal[0] - b.pos[0], goal[1] - b.pos[1], goal[2] - b.pos[2] };
        const float distance = sqrtf(delta[0] * delta[0] + delta[1] * delta[1] + delta[2] * delta[2]);
        const float step = (distance < 60.0f) ? distance : 60.0f;
        if (distance > 0.01f) {
            for (int i = 0; i < 3; ++i) b.pos[i] += delta[i] / distance * step;
        }
        // 5.2: luz (1, 0.6, 0.4) con cola.
        Sprite(BITMAP_LIGHT, b.pos, 1.6f, 1.0f, 0.6f, 0.4f, (float)(rand() % 360));
        Sprite(BITMAP_LIGHT, previous, 1.0f, 0.6f, 0.3f, 0.2f);
        if (distance < 30.0f) {
            Sprite(BITMAP_LIGHT, goal, 2.5f, 1.0f, 0.6f, 0.4f, (float)(rand() % 360));
            b.active = false;
        }
    }
}

void MoveRaven(Raven& r)
{
    OBJECT& o = r.object;
    const OBJECT& ow = *AsObject(r.owner);
    const CHARACTER& oc = *AsCharacter(r.owner);

    // 5.2 MovePet 2: en zona segura va a posarse; al salir vuelve a volar.
    if (oc.SafeZone) {
        if (r.ai != PET_STAND && r.ai != PET_STAND_START) {
            SetAI(r, PET_STAND_START);
            o.Velocity = 3.0f;
        }
    } else if (r.ai == PET_STAND || r.ai == PET_STAND_START) {
        SetAI(r, PET_FLYING);
    }

    // 5.2 MovePet 3: animación a 0.4; la acción cambia al terminar la anterior.
    void* model = (void*)(uintptr_t)(Models + o.Type * BMD_STRIDE);
    if (AsModel(model)->NumActions > 0) {
        AsModel(model)->CurrentAction = o.CurrentAction;
        if (!BMD__PlayAnimation(model, &o.AnimationFrame, &o.PriorAnimationFrame, &o.PriorAction, 0.4f)) {
            int action = ActionForState(r.ai);
            if (action >= AsModel(model)->NumActions) action = 0;
            SetAction(&o, action);
        }
    }

    // Alrededor de quién vuela: el blanco mientras ataca o en el modo 3.
    const bool chase = Alive(r.target, r.targetKey) &&
                       (r.ai == PET_ATTACK || r.ai == PET_ATTACK_MAGIC || r.ai == PET_ESCAPE || r.command == CmdTarget);
    const OBJECT& center = chase ? *AsObject(r.target) : ow;
    float target[3] = { center.Position[0], center.Position[1], center.Position[2] };
    const float dx = target[0] - o.Position[0];
    const float dy = target[1] - o.Position[1];
    const float distance = sqrtf(dx * dx + dy * dy);
    constexpr float kFlyRange = 150.0f;

    switch (r.ai) {
    case PET_FLY:
    case PET_FLYING: {
        // 5.2: una chispa azul por tick en un hueso al azar.
        if ((rand() & 1) == 0) {
            const float spark[3] = { o.Position[0] + (float)(rand() % 40 - 20),
                                     o.Position[1] + (float)(rand() % 40 - 20),
                                     o.Position[2] + (float)(rand() % 30 - 15) };
            Sprite(BITMAP_LIGHT, spark, 0.5f, 0.3f, 0.4f, 0.7f);
        }
        if (distance >= kFlyRange) {
            o.Angle[2] = TurnAngle2(o.Angle[2], CreateAngle(o.Position[0], o.Position[1], target[0], target[1]),
                                    (float)(rand() % 15 + 5));
        }
        float move[3];
        Rotate(o.Angle, o.Direction[0], o.Direction[1], o.Direction[2], move);
        for (int i = 0; i < 3; ++i) o.Position[i] += move[i];

        // 5.2: 250 sobre el blanco (350 si el dueño va a caballo).
        const float height = target[2] + (SkillFx099_OnDarkHorse(r.owner) ? 350.0f : 250.0f);
        int reroll;
        if (o.Position[2] < height) {
            reroll = 10;
            o.Angle[0] -= 2.0f;
            if (o.Angle[0] < -15.0f) o.Angle[0] = -15.0f;
        } else if (o.Position[2] > height + 100.0f) {
            reroll = 20;
            o.Angle[0] += 2.0f;
            if (o.Angle[0] > 15.0f) o.Angle[0] = 15.0f;
        } else {
            reroll = 28;
        }
        if (rand() % reroll == 0 || o.Direction[1] == 0.0f) {
            float speed;
            if (distance >= kFlyRange) {
                speed = -(float)(rand() % 64 + 128) * 0.1f;
            } else {
                speed = -(float)(rand() % 8 + 32) * 0.1f;
                o.Angle[2] += (float)(rand() % 60);
            }
            speed = (speed + o.Direction[1]) * 0.5f;
            o.Direction[0] = 0.0f;
            o.Direction[1] = speed;
            o.Direction[2] = (float)(rand() % 64 - 32) * 0.1f;
        }
        // Red de seguridad propia: que no quede por debajo de la cabeza del
        // blanco ni se pierda hacia arriba.
        if (o.Position[2] < target[2] + 120.0f) o.Position[2] += 6.0f;
        if (o.Position[2] > height + 300.0f) o.Position[2] -= 6.0f;
        r.ai = (o.Direction[1] < -12.0f) ? PET_FLYING : PET_FLY;
        break;
    }
    case PET_ATTACK: {
        // 5.2: embestida; gira hacia el blanco y acelera.
        target[2] += 50.0f;
        const float remaining = MoveHumming(o.Position, o.Angle, target, o.Velocity);
        float move[3];
        Rotate(o.Angle, 0.0f, -o.Velocity, 0.0f, move);
        for (int i = 0; i < 3; ++i) o.Position[i] += move[i];
        o.Velocity += o.Gravity;
        o.Gravity += 0.2f;
        if (o.Velocity > 60.0f) o.Velocity = 60.0f;
        ++r.lifeTime;
        if (remaining < 20.0f + o.Velocity || r.lifeTime > 20 || !chase) {
            SetAI(r, PET_ESCAPE);
            o.Angle[0] = -45.0f;
        }
        break;
    }
    case PET_ESCAPE: {
        float move[3];
        Rotate(o.Angle, 0.0f, -o.Velocity, 0.0f, move);
        for (int i = 0; i < 3; ++i) o.Position[i] += move[i];
        o.Velocity -= 1.0f;
        if (o.Velocity < 6.0f) o.Velocity = 6.0f;
        ++r.lifeTime;
        if (distance >= kFlyRange + 100.0f || r.lifeTime > 40) {
            SetAI(r, PET_FLYING);
            o.Angle[0] = 0.0f;
            o.Direction[0] = o.Direction[2] = 0.0f;
            o.Direction[1] = -8.0f;
        }
        break;
    }
    case PET_ATTACK_MAGIC:
        // 5.2: no se desplaza; gira hacia el blanco.
        o.Angle[2] = TurnAngle2(o.Angle[2], CreateAngle(o.Position[0], o.Position[1], target[0], target[1]), 40.0f);
        break;
    case PET_STAND: {
        // 5.2: posado en la mano izquierda del dueño (hueso 37, Bip01 L Hand).
        float hand[3];
        if (!BonePosition(r.owner, 37, -10.0f, 0.0f, 10.0f, hand)) {
            hand[0] = ow.Position[0];
            hand[1] = ow.Position[1];
            hand[2] = ow.Position[2] + 130.0f;
        }
        o.Position[0] = hand[0];
        o.Position[1] = hand[1];
        o.Position[2] = hand[2];
        o.Angle[0] = ow.Angle[0];
        o.Angle[1] = ow.Angle[1];
        o.Angle[2] = ow.Angle[2] - 120.0f;
        break;
    }
    case PET_STAND_START: {
        // 5.2: va hacia el hueso del arma izquierda (42) acelerando.
        float hand[3];
        if (!BonePosition(r.owner, 42, 0.0f, 0.0f, 0.0f, hand)) {
            hand[0] = ow.Position[0];
            hand[1] = ow.Position[1];
            hand[2] = ow.Position[2] + 130.0f;
        }
        const float remaining = MoveHumming(o.Position, o.Angle, hand, o.Velocity);
        float move[3];
        Rotate(o.Angle, 0.0f, -o.Velocity, 0.0f, move);
        for (int i = 0; i < 3; ++i) o.Position[i] += move[i];
        o.Velocity += 1.0f;
        if (o.Velocity > 40.0f) o.Velocity = 40.0f;
        ++r.lifeTime;
        if (remaining < 50.0f + o.Velocity || r.lifeTime > 60) {
            SetAI(r, PET_STAND);
            o.Angle[0] = 0.0f;
        }
        break;
    }
    default:
        SetAI(r, PET_FLYING);
        break;
    }

    // 5.2 AttackEffect (allá al dibujar; acá por tick).
    if (r.ai == PET_ATTACK) {
        if (r.attackTime <= 2) {
            for (int i = 0; i < 4; ++i) {
                const float p[3] = { o.Position[0] + (float)(rand() % 60 - 30),
                                     o.Position[1] + (float)(rand() % 60 - 30),
                                     o.Position[2] + (float)(rand() % 40 - 20) };
                Sprite(BITMAP_LIGHT, p, 0.8f + Rand01(), 1.0f, 0.8f, 0.6f, (float)(rand() % 360));
            }
        } else {
            Sprite(BITMAP_LIGHT, o.Position, 1.2f, 0.6f, 0.5f, 0.4f);
        }
    } else if (r.ai == PET_ATTACK_MAGIC) {
        if (r.attackTime <= 14) {
            for (int i = 0; i < 3; ++i) {
                const float p[3] = { o.Position[0] + (float)(rand() % 50 - 25),
                                     o.Position[1] + (float)(rand() % 50 - 25),
                                     o.Position[2] + (float)(rand() % 40 - 20) };
                Sprite(BITMAP_LIGHT, p, 1.3f, 1.0f, 0.6f, 0.4f, (float)(rand() % 360));
            }
        }
        if (r.attackTime >= 15) {
            FireBolts(r);
            SetAI(r, PET_FLYING);
        }
    }
    // 5.2 MovePet 10: AttackTime corre sólo mientras ataca, con tope 15.
    if (r.ai == PET_ATTACK || r.ai == PET_ATTACK_MAGIC) {
        if (r.attackTime < 15) ++r.attackTime;
    }

    // 5.2: graznido muy de vez en cuando.
    if (rand() % 100 == 0 && MoveSceneFrame % 60 == 0) PlayBuffer(SOUND_RAVEN_SHOUT, &o, 0);

    // 5.2 MovePet 12 (correa): si quedó muy lejos del dueño, vuelve sobre él.
    {
        const float lx = ow.Position[0] - o.Position[0];
        const float ly = ow.Position[1] - o.Position[1];
        if (lx * lx + ly * ly > 900.0f * 900.0f || o.Position[2] < ow.Position[2] - 200.0f) {
            o.Position[0] = ow.Position[0];
            o.Position[1] = ow.Position[1];
            o.Position[2] = ow.Position[2] + 250.0f;
            if (r.ai != PET_STAND && r.ai != PET_STAND_START) SetAI(r, PET_FLYING);
        }
    }
}

// ── Datos por casillero ──────────────────────────────────────────────────────

unsigned LevelExperience(int level)
{
    // Webzen: tabla[n] = (n + 10) * n^3 * 100 para n = 2..51 (server: DarkLordPet.cpp).
    if (level < 2) return 0;
    if (level > kPetMaxLevel + 1) level = kPetMaxLevel + 1;
    return (unsigned)(((unsigned long long)(level + 10)) * level * level * level * 100);
}

int SlotIndex(const ITEM* item, const BYTE* base, int count)
{
    if (!base) return -1;
    const uintptr_t address = (uintptr_t)item;
    const uintptr_t start = (uintptr_t)base;
    if (address < start || address - start >= (size_t)count * sizeof(ITEM)) return -1;
    if ((address - start) % sizeof(ITEM) != 0) return -1;
    return (int)((address - start) / sizeof(ITEM));
}

// Contenedor y casillero (los del C1:A9) del ítem de un pool conocido.  Las
// mascotas ocupan una celda, así que el índice de la celda es el casillero.
bool Locate(const ITEM* item, int& container, int& position)
{
    int index;
    if (CharacterMachine && (index = SlotIndex(item, (const BYTE*)CharacterMachine + 536, 12)) >= 0) {
        container = InfoInventory; position = index; return true;
    }
    if ((index = SlotIndex(item, OffsetInventoryItems, 64)) >= 0) {
        container = InfoInventory; position = 12 + index; return true;
    }
    if ((index = SlotIndex(item, OffsetWarehouseItems, 120)) >= 0) {
        container = InfoWarehouse; position = index; return true;
    }
    if ((index = SlotIndex(item, OffsetMixItems, 32)) >= 0) {
        container = InfoChaosBox; position = index; return true;
    }
    if ((index = SlotIndex(item, OffsetTradeItems, 32)) >= 0) {
        container = InfoTrade; position = index; return true;
    }
    return false;
}

void Ask(int type, int container, int position)
{
    // server: PMSG_PET_INFO_RECV = [C1][06][A9][tipo][contenedor][casillero].
    const BYTE packet[6] = { 0xC1, 0x06, 0xA9, (BYTE)(type == ITEM_DARK_HORSE ? 1 : 0), (BYTE)container, (BYTE)position };
    gNetwork.SendC1(packet, sizeof(packet));
}

const PetData* Lookup(const ITEM* item, bool ask)
{
    if (!item || !IsPetItem(item->Type)) return nullptr;
    int container, position;
    if (!Locate(item, container, position)) return nullptr;
    const int key = container * 256 + position;
    PetData& data = s_Info[key];
    const DWORD now = Platform::GetTimer().Ticks();
    // Si en el casillero hay otra mascota, lo guardado era de la anterior.
    if (data.known && data.type != item->Type) data.known = false;
    const bool stale = !data.known || now - data.time > 4000;
    if (ask && stale && (data.asked == 0 || now - data.asked > 1500)) {
        data.asked = now;
        Ask(item->Type, container, position);
    }
    return data.known ? &data : nullptr;
}

const ITEM* HeroItem(int slot)
{
    if (!CharacterMachine) return nullptr;
    return (const ITEM*)((const BYTE*)CharacterMachine + 536 + 68 * slot);
}

bool HeroHasRaven()
{
    const ITEM* item = HeroItem(1);
    return Hero && item && item->Type == ITEM_DARK_RAVEN;
}

// ── Interfaz ─────────────────────────────────────────────────────────────────

constexpr int kHudY = 4;
constexpr int kButtonW = 12, kButtonH = 16, kButtonGap = 1;

const ClientTextId kCommandText[CmdCount] = {
    ClientTextId::PetCmdDefault, ClientTextId::PetCmdRandom, ClientTextId::PetCmdOwner, ClientTextId::PetCmdTarget,
};

int HudX()
{
    // A la izquierda de la barra del helper (HUD_Pass2: GetScreenWidth - 50 -
    // party - 15), o en su lugar si el héroe no lleva uno.
    int x = GetScreenWidth() - 50 - ((PartyNumber > 0) ? 50 : 0) - 15;
    const WORD helper = Hero ? *(const WORD*)&AsCharacter(Hero)->Helper.Type : 0xFFFF;
    if (helper != 0xFFFF) x -= 60;
    if (SummonLife) x -= 60;
    return x;
}

int ButtonX(int i) { return HudX() + i * (kButtonW + kButtonGap); }
int ButtonY() { return kHudY + 17; }

bool Inside(int x, int y, int w, int h)
{
    return (int)MouseX >= x && (int)MouseX < x + w && (int)MouseY >= y && (int)MouseY < y + h;
}

void SendCommand(int command, int targetKey)
{
    // server: PMSG_PET_COMMAND = [C1][07][A7][tipo][modo][blanco hi][blanco lo].
    const BYTE packet[7] = { 0xC1, 0x07, 0xA7, 0, (BYTE)command, (BYTE)(targetKey >> 8), (BYTE)(targetKey & 0xFF) };
    gNetwork.SendC1(packet, sizeof(packet));
}

// Botón de reparar del entrenador, dentro del panel de mezclas.
constexpr int kRepairX = 124, kRepairY = 303, kRepairW = 52, kRepairH = 24;

bool TrainerOpen()
{
    return ChaosMixOpened && ChaosStation::Active() && ChaosStation::Npc() == kTrainerNpc;
}

}  // namespace

// ── Mundo ────────────────────────────────────────────────────────────────────

void Tick()
{
    SyncHorses();
    SyncRavens();
    for (Raven& r : s_Ravens) {
        if (r.active) MoveRaven(r);
    }
    TickBolts();

    // El cuervo propio se dibuja según su nivel (5.2 RenderPet).
    if (HeroHasRaven()) {
        if (Raven* own = FindRaven((const BYTE*)Hero)) {
            const PetData* data = Lookup(HeroItem(1), true);
            own->level = data ? data->level : 1;
            own->command = s_HeroCommand;
        }
    } else {
        s_HeroCommand = CmdDefault;
        s_PickTarget = false;
    }
}

void MoveHorse(char* bug, BYTE* owner)
{
    // 5.2 MoveBug, case MODEL_DARK_HORSE.
    OBJECT& o = *AsObject(bug);
    if (!owner) return;
    const OBJECT& ow = *AsObject(owner);
    o.Scale = 1.0f;                               // 5.2 RenderBug
    if (AsCharacter(owner)->SafeZone) {
        // En el pueblo no se ve; reaparece solo al salir.
        o.Alpha = 0.0f;
        return;
    }
    for (int i = 0; i < 3; ++i) {
        o.Position[i] = ow.Position[i];
        o.Angle[i] = ow.Angle[i];
    }
    const int action = (BYTE)ow.CurrentAction;
    if (action == PLAYER_ATTACK_DARKHORSE) {
        SetAction(&o, 3);
        o.Velocity = 0.34f;
        // Earthshake: onda que se abre bajo el caballo mientras golpea el piso.
        if (o.AnimationFrame >= 3.0f && o.AnimationFrame < 9.0f) {
            const float ground[3] = { o.Position[0], o.Position[1], o.Position[2] + 20.0f };
            Sprite(BITMAP_SHOCK_WAVE, ground, 2.0f + (o.AnimationFrame - 3.0f) * 1.2f, 1.0f, 0.7f, 0.4f);
        }
    } else if (action == PLAYER_RUN_RIDE_HORSE) {
        SetAction(&o, 1);
        o.Velocity = 0.34f;
        // Polvo, como las otras monturas.
        if ((rand() & 1) == 0 && gMapManager.GetCurrentMap() != MAP_ICARUS) {
            float light[3] = { 1.0f, 1.0f, 1.0f };
            float position[3] = { o.Position[0] + (float)(rand() % 64 - 32),
                                  o.Position[1] + (float)(rand() % 64 - 32),
                                  o.Position[2] + (float)(rand() % 32 - 16) };
            Particle_Spawn(gMapManager.GetCurrentMap() == MAP_DEVIAS ? BITMAP_SMOKE : BITMAP_SMOKE + 1,
                           position, o.Angle, light, 0, 1.0f, 0);
        }
        // Galope: 5.2 pide uno de los tres por tick y se van solapando; acá
        // uno por cada medio ciclo de la animación.
        const int beat = (int)(o.AnimationFrame * 0.5f);
        if (beat != o.PKKey) {
            o.PKKey = (short)beat;
            PlayBuffer(SOUND_HORSE_STEP + rand() % 3, &ow, 0);
        }
    } else if (action >= PLAYER_ATTACK_RIDE_STRIKE && action <= PLAYER_ATTACK_RIDE_ATTACK_MAGIC) {
        SetAction(&o, 2);
        o.Velocity = 0.34f;
    } else {
        SetAction(&o, 0);
        o.Velocity = 0.3f;
    }
    o.Live = ow.Live;
}

void Render()
{
    for (Raven& r : s_Ravens) {
        if (!r.active) continue;
        OBJECT& o = r.object;
        // 5.2: el cuervo se dibuja dentro del render de su dueño.
        if (!Alive(r.owner, r.key) || !AsObject(r.owner)->Visible) continue;
        o.Visible = TestFrustrum2D(o.Position[0] * 0.01f, o.Position[1] * 0.01f, -20.0f) ? 1 : 0;
        if (!o.Visible) continue;
        o.PKKey = (short)r.level;
        Entity_PrepareRender(&o, 0, 0, 0);
    }
}

bool DrawModel(void* object, void* model)
{
    const OBJECT& o = *AsObject(object);
    if (o.Type == MODEL_DARK_HORSE) {
        // 5.2 Draw_RenderObject: cuerpo a luz plena y, encima, las cuatro mallas
        // doradas (12..15) en chrome aditivo.
        SetBodyLight(model, 1.0f, 1.0f, 1.0f);
        BMD__RenderBody(model, 2, o.Alpha, o.BlendMesh, o.BlendMeshLight, o.BlendMeshTexCoordU,
                        o.BlendMeshTexCoordV, o.HiddenMesh, 0xffffffff);
        if (AsModel(model)->NumMeshs >= 16) {
            SetBodyLight(model, 1.0f, 0.8f, 0.3f);
            BMD__BeginRender();
            for (int mesh = 12; mesh <= 15; ++mesh)
                BMD__RenderMesh(model, MeshIndex(mesh), 0x44, o.Alpha, mesh, 1.0f,
                                o.BlendMeshTexCoordU, o.BlendMeshTexCoordV, 0xffffffff);
            BMDDevice::EndModel();
            SetBodyLight(model, 1.0f, 1.0f, 1.0f);
        }
        return true;
    }
    if (o.Type == MODEL_DARK_SPIRIT) {
        // 5.2 Draw_RenderObject: siempre la malla 3 (el cuerpo); la armadura
        // cambia con el nivel (menos de 20: malla 2; 20 a 39: malla 1; 40 o más:
        // malla 0, con brillo azul).  La malla 4 no se dibuja nunca.
        const int meshes = AsModel(model)->NumMeshs;
        const int level = o.PKKey;
        const int armor = (level >= 40) ? 0 : (level >= 20 ? 1 : 2);
        SetBodyLight(model, 1.0f, 1.0f, 1.0f);
        BMD__BeginRender();
        if (meshes > 3)
            BMD__RenderMesh(model, MeshIndex(3), 2, o.Alpha, -1, 1.0f, o.BlendMeshTexCoordU, o.BlendMeshTexCoordV, 0xffffffff);
        if (meshes > armor)
            BMD__RenderMesh(model, MeshIndex(armor), 2, o.Alpha, -1, 1.0f, o.BlendMeshTexCoordU, o.BlendMeshTexCoordV, 0xffffffff);
        if (level >= 40 && meshes > 0) {
            SetBodyLight(model, 0.3f, 0.6f, 1.0f);
            BMD__RenderMesh(model, MeshIndex(0), 0x44, o.Alpha, 0, 1.0f, o.BlendMeshTexCoordU, o.BlendMeshTexCoordV, 0xffffffff);
            SetBodyLight(model, 1.0f, 1.0f, 1.0f);
        }
        BMDDevice::EndModel();
        return true;
    }
    return false;
}

void Clear()
{
    for (Raven& r : s_Ravens) r.active = false;
    for (Bolt& b : s_Bolts) b.active = false;
    s_PickTarget = false;
}

// ── Red ──────────────────────────────────────────────────────────────────────

void OnCommand(const BYTE* msg, int size)
{
    // server: PMSG_PET_COMMAND = [C1][07][A7][tipo][modo][blanco hi][blanco lo].
    // Le llega sólo al dueño: es la confirmación (o el reset) de su modo.
    if (size < 7 || msg[3] != 0) return;
    const int command = (msg[4] < CmdCount) ? msg[4] : CmdDefault;
    const int key = (msg[5] << 8) | msg[6];
    s_HeroCommand = command;
    s_PickTarget = false;
    Raven* raven = Hero ? FindRaven((const BYTE*)Hero) : nullptr;
    if (!raven) return;
    raven->command = command;
    raven->target = nullptr;
    if (command == CmdTarget && key != 0xFFFF) {
        const int index = FindCharacterIndex(key);
        if (index >= 0 && index < kMaxEntities) {
            raven->target = Entity(index);
            raven->targetKey = (WORD)key;
        }
    }
}

void OnAttack(const BYTE* msg, int size)
{
    // server: PMSG_PET_ATTACK_SEND = [C1][09][A8][tipo][área][dueño hi][dueño lo][blanco hi][blanco lo].
    if (size < 9 || msg[3] != 0) return;
    const int ownerKey = (msg[5] << 8) | msg[6];
    const int targetKey = (msg[7] << 8) | msg[8];
    const int ownerIndex = FindCharacterIndex(ownerKey);
    const int targetIndex = FindCharacterIndex(targetKey);
    if (ownerIndex < 0 || ownerIndex >= kMaxEntities || targetIndex < 0 || targetIndex >= kMaxEntities) return;
    Raven* raven = FindRaven(Entity(ownerIndex));
    if (!raven) return;
    // 5.2 SetAttack.  Posado no ataca (el server tampoco lo manda en el pueblo).
    if (raven->ai == PET_STAND || raven->ai == PET_STAND_START) return;
    raven->target = Entity(targetIndex);
    raven->targetKey = (WORD)targetKey;
    raven->attackTime = 0;
    if (msg[4] == 0) {
        SetAI(*raven, PET_ATTACK);
        raven->object.Velocity = (float)(rand() % 10 + 20);
        raven->object.Gravity = 0.5f;
        PlayBuffer(SOUND_RAVEN_RUSH, nullptr, 0);
    } else {
        SetAI(*raven, PET_ATTACK_MAGIC);
        PlayBuffer(SOUND_RAVEN_MISSILE, nullptr, 0);
    }
}

void OnInfo(const BYTE* msg, int size)
{
    // server: PMSG_PET_INFO_SEND = [C1][0C][A9][tipo][contenedor][casillero][nivel][0][exp:4].
    if (size < 12) return;
    const int type = msg[3] ? ITEM_DARK_HORSE : ITEM_DARK_RAVEN;
    int container = msg[4];
    const int position = msg[5];
    const int level = msg[6];
    unsigned experience;
    memcpy(&experience, msg + 8, 4);

    // 0xFE / 0xFD: la mascota puesta (casillero 1 u 8) cambió de nivel.
    if (container == InfoLevelUp || container == InfoLevelDown) {
        const bool up = (container == InfoLevelUp);
        const ITEM_ATTRIBUTE* table = (const ITEM_ATTRIBUTE*)(uintptr_t)ItemAttribute_Base();
        char text[128];
        Platform::TextFormatTruncated(text, sizeof(text), Platform::TruncateText,
                                      gClientText.Get(up ? ClientTextId::PetLevelUp : ClientTextId::PetLevelDown),
                                      table ? table[type].Name : "", level);
        UIChatLogWindow_AddText("", text, up ? 1 : 2);
        if (up && Hero) {
            // 5.2 Eff_LevelUp: luces sobre la mascota.
            const OBJECT& hero = *AsObject(Hero);
            for (int i = 0; i < 6; ++i) {
                const float p[3] = { hero.Position[0] + (float)(rand() % 80 - 40),
                                     hero.Position[1] + (float)(rand() % 80 - 40),
                                     hero.Position[2] + 80.0f + (float)(rand() % 80) };
                Sprite(BITMAP_LIGHT, p, 1.5f + Rand01(), 1.0f, 0.8f, 0.4f, (float)(rand() % 360));
            }
        }
        container = InfoInventory;
    }

    PetData& data = s_Info[container * 256 + position];
    data.type = type;
    data.level = level;
    data.experience = experience;
    data.time = Platform::GetTimer().Ticks();
    data.known = true;
}

void Reset()
{
    Clear();
    s_Info.clear();
    s_HeroCommand = CmdDefault;
}

// ── Datos de una mascota ─────────────────────────────────────────────────────

bool GetInfo(const ITEM* item, Info& out)
{
    const PetData* data = Lookup(item, true);
    if (!data) return false;
    out.level = data->level;
    out.experience = data->experience;
    out.next = LevelExperience(data->level + 1);
    return true;
}

int RequireLevel(const ITEM* item)
{
    // server CItem::Convert: 218 + 2 por nivel de la mascota.
    if (!item || item->Type != ITEM_DARK_HORSE) return 0;
    const PetData* data = Lookup(item, false);
    return data ? 218 + data->level * 2 : 0;
}

int RequireLeadership(const ITEM* item)
{
    // server CItem::Convert: 185 + 15 por nivel de la mascota.
    if (!item || item->Type != ITEM_DARK_RAVEN) return 0;
    const PetData* data = Lookup(item, false);
    return data ? 185 + data->level * 15 : 0;
}

// ── Interfaz ─────────────────────────────────────────────────────────────────

int RenderHud()
{
    if (!HeroHasRaven()) return 0;
    const ITEM* item = HeroItem(1);
    const int x = HudX();

    const DWORD backupBack = SetBackgroundTextColor;
    const DWORD backupText = m_dwTextColor;
    gFont.SelectFont(gFont.GetTextDC(), gFont.GetFont(FONT_NORMAL));
    EnableAlphaTest(true);
    SetBackgroundTextColor = 0x80000000u;
    m_dwTextColor = 0xFFFFFFFFu;

    const ITEM_ATTRIBUTE* table = (const ITEM_ATTRIBUTE*)(uintptr_t)ItemAttribute_Base();
    char name[64];
    const PetData* data = Lookup(item, false);
    if (data) Platform::TextFormatTruncated(name, sizeof(name), Platform::TruncateText, "%s %d", table ? table[item->Type].Name : "", data->level);
    else Platform::TextFormatTruncated(name, sizeof(name), Platform::TruncateText, "%s", table ? table[item->Type].Name : "");
    RenderText(x - 15, kHudY, name, 80 * (int)gWindow.GetWidth() / 640, 1, nullptr);

    // Vida = durabilidad del ítem, sobre 255 (como el helper).
    RenderBar((float)x, (float)(kHudY + 12), 50.0f, 2.0f, (float)(50 * (int)item->Durability / 255), false, true);
    Gfx::Color3f(1.0f, 1.0f, 1.0f);

    // Los cuatro modos: íconos de Interface/command (celdas de 32 x 28).
    if (s_TexCommands < 0) s_TexCommands = gContentCatalog.LoadClientTexture("Interface/command.jpg");
    int hovered = -1;
    for (int i = 0; i < CmdCount; ++i) {
        const int bx = ButtonX(i), by = ButtonY();
        const bool current = (i == s_HeroCommand) || (i == CmdTarget && s_PickTarget);
        if (Inside(bx, by, kButtonW, kButtonH)) hovered = i;
        if (current) Gfx::Color3f(1.0f, 1.0f, 1.0f);
        else Gfx::Color3f(0.55f, 0.55f, 0.55f);
        EnableAlphaTest(true);
        if (s_TexCommands >= 0) {
            GL_DrawTexture(s_TexCommands, (float)bx, (float)by, (float)kButtonW, (float)kButtonH,
                           (float)(i * 32 + 6) / 256.0f, 3.0f / 256.0f, 20.0f / 256.0f, 27.0f / 256.0f, 1, 1);
        }
    }
    Gfx::Color3f(1.0f, 1.0f, 1.0f);
    if (hovered >= 0) RenderTipText(ButtonX(hovered), ButtonY() + kButtonH + 2, gClientText.Get(kCommandText[hovered]));
    else if (s_PickTarget) RenderTipText(x - 40, ButtonY() + kButtonH + 2, gClientText.Get(ClientTextId::PetPickTarget));

    SetBackgroundTextColor = backupBack;
    m_dwTextColor = backupText;
    return ButtonY() + kButtonH + 3;
}

void RenderTrainer(int panelX, int panelY)
{
    if (!TrainerOpen()) return;
    const int bx = panelX + kRepairX, by = panelY + kRepairY;
    EnableAlphaTest(true);
    Gfx::Color3f(1.0f, 1.0f, 1.0f);
    GL_DrawTexture(240, (float)bx, (float)by, (float)kRepairW, (float)kRepairH, 0.0f, 0.0f, 0.83203125f, 1.0f, 1, 1);
    const DWORD backupBack = m_dwBackColor;
    const DWORD backupText = m_dwTextColor;
    gFont.SelectFont(gFont.GetTextDC(), gFont.GetFont(FONT_NORMAL));
    m_dwBackColor = 0x00000000u;
    m_dwTextColor = 0xFFDCDCDCu;
    RenderText(bx, by + 7, const_cast<char*>(gClientText.Get(ClientTextId::PetRepair)), kRepairW * (int)gWindow.GetWidth() / 640, 1, nullptr);
    if (Inside(bx, by, kRepairW, kRepairH)) RenderTipText(bx - 60, by - 14, gClientText.Get(ClientTextId::PetRepairTip));
    m_dwBackColor = backupBack;
    m_dwTextColor = backupText;
}

bool Contains(int x, int y)
{
    if (!HeroHasRaven()) return false;
    const int bx = ButtonX(0), by = ButtonY();
    return x >= bx && x < bx + CmdCount * (kButtonW + kButtonGap) && y >= by && y < by + kButtonH;
}

void UpdateMouse()
{
    // Reparar en el entrenador: todas las mascotas que lleva encima.
    if (TrainerOpen() && Inside((int)dword_7EAA0C8 + kRepairX, (int)dword_7EAA0CC + kRepairY, kRepairW, kRepairH)) {
        MouseOnWindow = 1;
        if (IsClickPushed()) {
            MouseLButtonPush = 0;
            PlayBuffer(25, 0, 0);
            // PMSG_ITEM_REPAIR_RECV = [C1][05][34][casillero][tipo]; 0xFF = todas.
            const BYTE packet[5] = { 0xC1, 0x05, 0x34, 0xFF, 0 };
            gNetwork.Send(packet, sizeof(packet));
            // La vida nueva llega sola; el nivel y la experiencia no cambian.
        }
        return;
    }

    if (!HeroHasRaven()) return;

    // Modo 3: el próximo click sobre un personaje elige el blanco.
    if (s_PickTarget) {
        if (MouseRButtonPush) {
            s_PickTarget = false;
        } else if (IsClickPushed() && !Contains((int)MouseX, (int)MouseY)) {
            const int index = SelectedCharacter;
            if (index >= 0 && index < kMaxEntities) {
                const BYTE* target = Entity(index);
                if (*target && target != (const BYTE*)Hero) {
                    SendCommand(CmdTarget, (WORD)AsCharacter((void*)target)->Key);
                    MouseLButtonPush = 0;
                    MouseLButton = 0;
                }
            }
            s_PickTarget = false;
            return;
        }
    }

    if (!Contains((int)MouseX, (int)MouseY)) return;
    MouseOnWindow = 1;
    if (!IsClickPushed()) return;
    MouseLButtonPush = 0;
    for (int i = 0; i < CmdCount; ++i) {
        if (!Inside(ButtonX(i), ButtonY(), kButtonW, kButtonH)) continue;
        PlayBuffer(25, 0, 0);
        if (i == CmdTarget) {
            s_PickTarget = true;
        } else {
            s_PickTarget = false;
            SendCommand(i, 0xFFFF);
        }
        break;
    }
}

}  // namespace DarkLordPets

// ── Despacho de red ──────────────────────────────────────────────────────────
void NetRecv_A7(BYTE* Msg, int Size, BYTE, BYTE, bool) { DarkLordPets::OnCommand(Msg, Size); }
void NetRecv_A8(BYTE* Msg, int Size, BYTE, BYTE, bool) { DarkLordPets::OnAttack(Msg, Size); }
void NetRecv_A9(BYTE* Msg, int Size, BYTE, BYTE, bool) { DarkLordPets::OnInfo(Msg, Size); }

#endif
