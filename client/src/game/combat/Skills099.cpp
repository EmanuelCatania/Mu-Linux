// Skills099.cpp — skills del Dark Lord (0.99): Force, Fire Burst, Earthshake,
// Summon, Critical Damage y Electric Spike.
//
// Referencia: cliente de MU 5.2 (WSclient.cpp ReceiveMagic / ReceiveMagicContinue,
// ZzzCharacter.cpp AttackStage / MoveCharacter / RenderCharacter y ZzzEffect.cpp).
// Los modelos propios (m_Waves, m_Piercing, PierPart, DarkLordSkill y las dos
// copias de Circle) van en slots del cliente y se dibujan desde el pool de
// efectos; este módulo los mueve y los apaga.  Lo que en 5.2 son joints
// (BITMAP_PIERCING, BITMAP_FLARE_FORCE, BITMAP_JOINT_ENERGY) acá son sprites de
// un frame: se ven parecidos, no iguales.
#include "stdafx.h"
#include "structs.h"
#include "globals.h"
#include "functions.h"
#include "render/EffectIds.h"
#include "game/combat/Skills099.h"

#if MU_VERSION >= MU_VERSION_099

#include <cmath>
#include <cstdlib>

namespace {

constexpr int kMaxEntities = 400;
constexpr int kEffectLifetimeOffset = 0x60;   // DWORD
constexpr int kEffectBlendMeshOffset = 0x64;  // int con signo
constexpr int MODEL_PLAYER_099 = 390;
constexpr int MODEL_DARK_HORSE_ITEM = 820;    // MODEL_HELPER + 4

// Un skill en curso: del paquete hasta que sale su efecto.
struct Cast {
    bool active;
    BYTE* caster;
    WORD key;
    int skill;
    BYTE* target;
    WORD targetKey;
    int age;            // frames desde el paquete
    bool fired;         // ya salió el efecto principal
    bool charged;       // Electric Spike: ya empezó la carga
    bool flashed;       // Electric Spike: ya salió el destello del arma
};

enum FxKind { FX_WAVE, FX_PIERCING, FX_MISSILE, FX_FLASH, FX_CIRCLE, FX_CIRCLE_LIGHT };

// Modelo del pool de efectos que mueve este módulo.
struct ModelFx {
    bool active;
    int kind;
    int type;
    int life;
    int lifeMax;
    OBJECT* model;
    float grow;         // 5.2 Gravity / Velocity: lo que crece la escala por frame
    float growStep;
    float maxScale;
    float fade;         // divisor del brillo por frame
    int fadeBelow;      // se apaga cuando life < fadeBelow (0 = siempre)
    float speed;        // FX_PIERCING: 5.2 Direction[1]
    float turn;         // FX_MISSILE: 5.2 Velocity
    float loops;        // FX_MISSILE: 5.2 Gravity
    BYTE* target;
    WORD targetKey;
    float offset[3];
};

// Luz azul que sube (5.2 partícula BITMAP_FLARE_BLUE del círculo de Summon).
struct Rise {
    bool active;
    int life;
    float pos[3];
    float speed;
};

// Espiral en un arma (5.2 joints BITMAP_FLARE_FORCE 5..7 de Critical Damage).
struct Spiral {
    bool active;
    BYTE* owner;
    WORD key;
    int bone;
    int life;
};

// Carga de Electric Spike en la mano (5.2 BITMAP_GATHERING subtipo 2).
struct Gather {
    bool active;
    BYTE* owner;
    WORD key;
    int life;
};

// Rayo de Electric Spike (5.2 BITMAP_FLARE_FORCE subtipo 0: cinco joints).
struct Beam {
    bool active;
    int life;
    float start[3];
    float yaw;
};

constexpr int kBeamLife = 14;
constexpr int kSummonLife = 175;   // 5.2: 250; acá lo que dura la cuenta del server

Cast s_Casts[32];
ModelFx s_Models[96];
Rise s_Rises[160];
Spiral s_Spirals[32];
Gather s_Gathers[8];
Beam s_Beams[8];

float Rand01() { return (float)(rand() % 1000) * 0.001f; }

bool Alive(const BYTE* entity, WORD key)
{
    return entity && *entity && (WORD)AsCharacter((void*)entity)->Key == key;
}

void Sprite(int type, const float* pos, float scale, float r, float g, float b, float angle = 0.0f)
{
    float p[3] = { pos[0], pos[1], pos[2] };
    float light[3] = { r, g, b };
    CreateSprite((unsigned short)type, p, scale, light, 0, angle, 0);
}

void Particle(int type, const float* pos, float r, float g, float b, int subtype, float scale)
{
    float p[3] = { pos[0], pos[1], pos[2] };
    float angle[3] = { 0.0f, 0.0f, (float)(rand() % 360) };
    float light[3] = { r, g, b };
    Particle_Spawn(type, p, angle, light, subtype, scale, 0);
}

void AddLight(const float* pos, float r, float g, float b, int range)
{
    float light[3] = { r, g, b };
    AddTerrainLight(pos[0], pos[1], light, range, (float*)PrimaryTerrainLight[0]);
}

// Vector rotado por los tres ángulos de un objeto (5.2 AngleMatrix + VectorRotate).
void Rotate(const float* angles, float x, float y, float z, float* out)
{
    float a[3] = { angles[0], angles[1], angles[2] };
    float v[3] = { x, y, z };
    float matrix[12];
    Matrix_BuildFromEuler(a, matrix);
    Vector_Rotate(v, matrix, out);
}

// Posición de mundo de un punto en el espacio de un hueso.  Es BMD::TransformPosition
// con Translate, pero con la escala y la posición de ESTA entidad: el BodyOrigin
// del modelo compartido es el del último personaje dibujado.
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

// Punto en el arma de la mano `hand`; si no hay huesos, a media altura.
void WeaponPosition(const BYTE* entity, int hand, float* out)
{
    const int bone = AsCharacter((void*)entity)->Weapon[hand].LinkBone;
    if (BonePosition(entity, bone, 0.0f, 0.0f, 0.0f, out)) return;
    const OBJECT& object = *AsObject((void*)entity);
    out[0] = object.Position[0];
    out[1] = object.Position[1];
    out[2] = object.Position[2] + 100.0f;
}

// Primer slot libre del pool de efectos con un modelo que maneja este módulo.
OBJECT* SpawnModel(int type, const float* pos, float pitch, float roll, float yaw, float scale)
{
    int free = -1;
    for (int i = 0; i < kEffectPoolSize; ++i) {
        if (*(char*)&Effects[i] == 0) { free = i; break; }
    }
    if (free < 0) return nullptr;
    float p[3] = { pos[0], pos[1], pos[2] };
    float a[3] = { 0.0f, 0.0f, yaw };
    float light[3] = { 1.0f, 1.0f, 1.0f };
    CreateEffect(type, p, a, light, nullptr, nullptr, nullptr, nullptr, 0);
    OBJECT* o = &Effects[free];
    if (*(char*)o == 0 || o->Type != type) return nullptr;
    *(int*)((char*)o + kEffectLifetimeOffset) = 1000;   // lo apaga este módulo
    *(int*)((char*)o + kEffectBlendMeshOffset) = -2;    // 5.2: BlendMesh = -2 (todo aditivo)
    o->Angle[0] = pitch;
    o->Angle[1] = roll;
    o->Angle[2] = yaw;
    o->Scale = scale;
    o->BlendMeshLight = 1.0f;
    o->Velocity = 0.0f;                                 // MoveEffect: velocidad de la animación
    o->Direction[0] = o->Direction[1] = o->Direction[2] = 0.0f;
    return o;
}

ModelFx* AddModel(int kind, int type, int life, const float* pos, float pitch, float roll, float yaw, float scale)
{
    for (ModelFx& f : s_Models) {
        if (f.active) continue;
        OBJECT* model = SpawnModel(type, pos, pitch, roll, yaw, scale);
        if (!model) return nullptr;
        f = ModelFx{};
        f.active = true;
        f.kind = kind;
        f.type = type;
        f.life = life;
        f.lifeMax = life;
        f.model = model;
        f.maxScale = 1000.0f;
        f.fade = 1.0f;
        return &f;
    }
    return nullptr;
}

void KillModel(ModelFx& f)
{
    if (f.model && f.model->Type == f.type) *(char*)f.model = 0;
    f.model = nullptr;
    f.active = false;
}

void SetLight(OBJECT* o, float r, float g, float b)
{
    o->Light[0] = r;
    o->Light[1] = g;
    o->Light[2] = b;
}

// ── Force ────────────────────────────────────────────────────────────────────
// 5.2 MODEL_WAVES subtipo 2: el anillo que deja el proyectil.
void SpawnTrailWave(const float* pos, float yaw, int projectileLife)
{
    ModelFx* f = AddModel(FX_WAVE, MODEL_WAVES, 15, pos, 90.0f, 0.0f, yaw, (float)projectileLife * 0.05f);
    if (!f) return;
    f->grow = 0.01f;
    f->growStep = 0.01f;
    f->maxScale = 1.5f;
    f->fade = 1.5f;
}

void StartForce(BYTE* caster)
{
    const OBJECT& object = *AsObject(caster);
    const float yaw = object.Angle[2];
    // 5.2 MODEL_WAVES subtipo 1, dos veces: 130 sobre el piso, corrido al azar.
    for (int i = 0; i < 2; ++i) {
        float pos[3] = { object.Position[0] + (float)(rand() % 100 - 50),
                         object.Position[1] + (float)(rand() % 100 - 50),
                         object.Position[2] + 130.0f };
        ModelFx* f = AddModel(FX_WAVE, MODEL_WAVES, 15, pos, 90.0f, 0.0f, yaw,
                              0.1f + (float)(rand() % 50) * 0.01f);
        if (!f) break;
        f->grow = 0.01f;
        f->growStep = 0.07f;
        f->maxScale = 2.0f;
        f->fade = 1.5f;
        // 5.2 crea acá dos joints BITMAP_PIERCING (estelas hacia adelante): dos
        // destellos de un frame en su lugar.
        Sprite(BITMAP_LIGHT, pos, 2.0f, 1.0f, 0.8f, 0.6f);
    }
    // 5.2 MODEL_PIERCING2: el proyectil, que frena en seis frames.
    float pos[3] = { object.Position[0], object.Position[1], object.Position[2] + 130.0f };
    if (ModelFx* f = AddModel(FX_PIERCING, MODEL_PIERCING2, 10, pos, 0.0f, 0.0f, yaw, 2.0f)) {
        f->speed = -60.0f;
        f->fade = 1.6f;
    }
    PlayBuffer(SOUND099_FORCE, nullptr, 0);
}

// ── Fire Burst y los destellos del arma ──────────────────────────────────────
// 5.2 MODEL_DARKLORD_SKILL: subtipos 0 y 1 son los dos planos cruzados naranjas
// (Fire Burst, Critical Damage); el 2 es el violeta de Electric Spike.
void SpawnFlash(const float* pos, int subtype, float pitch, float roll, float yaw, float r, float g, float b)
{
    const bool spike = (subtype == 2);
    ModelFx* f = AddModel(FX_FLASH, MODEL_DARKLORD_SKILL, spike ? 12 : 10, pos, pitch, roll, yaw, 0.2f);
    if (!f) return;
    f->grow = spike ? 0.4f : 0.1f;
    f->growStep = spike ? -0.06f : 0.02f;
    f->fade = spike ? 1.5f : 1.8f;
    f->fadeBelow = spike ? 8 : 7;
    SetLight(f->model, r, g, b);
}

void SpawnCrossFlash(const float* pos, int subtype)
{
    // 5.2: Angle = (45, 45 - 90 * SubType, 0).
    SpawnFlash(pos, subtype, 45.0f, 45.0f - 90.0f * (float)subtype, 0.0f, 1.0f, 0.6f, 0.3f);
}

void StartFireBurst(BYTE* caster, BYTE* target)
{
    const OBJECT& object = *AsObject(caster);
    float start[3];
    // 5.2: (80, 0, 20) en el hueso 0.
    if (!BonePosition(caster, 0, 80.0f, 0.0f, 20.0f, start)) {
        start[0] = object.Position[0];
        start[1] = object.Position[1];
        start[2] = object.Position[2] + 100.0f;
    }
    if (target && *target) {
        // Tres misiles que buscan al objetivo: uno a la altura de la cabeza y dos
        // al medio (5.2 usa BoundingBoxMax del objetivo y su mitad).
        const float yaw[3] = { object.Angle[2] + 90.0f, object.Angle[2], object.Angle[2] - 90.0f };
        for (int i = 0; i < 3; ++i) {
            ModelFx* f = AddModel(FX_MISSILE, MODEL_PIER_PART, 20, start, 0.0f, 0.0f, yaw[i], 1.2f);
            if (!f) break;
            f->model->HiddenMesh = 1;
            f->turn = 10.0f;
            f->loops = 2.0f;
            f->target = target;
            f->targetKey = (WORD)AsCharacter(target)->Key;
            f->offset[2] = (i == 0) ? 120.0f : 60.0f;
        }
    }
    SpawnCrossFlash(start, 0);
    SpawnCrossFlash(start, 1);
}

void TickMissile(ModelFx& f)
{
    OBJECT& m = *f.model;
    if (!Alive(f.target, f.targetKey)) {
        f.life = 1;
        return;
    }
    const OBJECT& t = *AsObject(f.target);
    float goal[3] = { t.Position[0] + f.offset[0], t.Position[1] + f.offset[1], t.Position[2] + f.offset[2] };
    // 5.2 MoveEffect MODEL_PIER_PART subtipo 0: `for (i = 1; i < Gravity; ++i)`,
    // con Gravity de 2.0 en adelante: una vuelta al nacer y cada vez más.
    for (int i = 1; (float)i < f.loops; ++i) {
        if (rand() % 2 == 0) m.Angle[0] += (m.Angle[0] < -90.0f) ? 20.0f : -20.0f;
        MoveHumming(m.Position, m.Angle, goal, f.turn);
        f.turn += 0.4f;
        if (f.life < 10) f.turn += 0.1f;
        float step[3];
        Rotate(m.Angle, 0.0f, -26.0f, 0.0f, step);
        m.Position[0] += step[0];
        m.Position[1] += step[1];
        m.Position[2] += step[2];
        // 5.2 deja una copia del misil con fuego (subtipo 1): acá sólo el fuego.
        Particle(BITMAP_FIRE, m.Position, 1.0f, 0.6f, 0.3f, 0, 1.0f);
    }
    f.loops += 0.1f;
    AddLight(m.Position, 1.0f, 0.5f, 0.2f, 2);
    // 5.2 hace sonar la explosión en cada frame de cada misil.
    if (f.life % 4 == 0) PlayBuffer(SOUND099_FIRE_BURST_BOOM, nullptr, 0);
}

// ── Summon ───────────────────────────────────────────────────────────────────
void EnsureEmblemTexture()
{
    // 5.2 dibuja el círculo de Summon con BITMAP_MAGIC_EMBLEM en vez de la
    // textura de Circle01.  El slot MODEL_SUMMON_CIRCLE es una copia propia de
    // ese modelo: se le cambia la textura una vez.
    static bool done = false;
    if (done) return;
    BMD* model = AsModel((void*)(uintptr_t)(Models + MODEL_SUMMON_CIRCLE * BMD_STRIDE));
    if (!model || model->NumMeshs <= 0 || !model->IndexTexture) return;
    for (int mesh = 0; mesh < model->NumMeshs; ++mesh) model->IndexTexture[mesh] = (short)BITMAP_MAGIC_EMBLEM;
    done = true;
}

void StartSummon(BYTE* caster)
{
    const OBJECT& object = *AsObject(caster);
    EnsureEmblemTexture();
    // 5.2 MODEL_CIRCLE subtipo 2 y MODEL_CIRCLE_LIGHT subtipo 3.
    if (ModelFx* f = AddModel(FX_CIRCLE, MODEL_SUMMON_CIRCLE, kSummonLife, object.Position, 0.0f, 0.0f, object.Angle[2], 1.0f)) {
        f->model->BlendMeshLight = 0.0f;
        SetLight(f->model, 0.5f, 0.5f, 1.0f);
    }
    if (ModelFx* f = AddModel(FX_CIRCLE_LIGHT, MODEL_SUMMON_LIGHT, kSummonLife, object.Position, 0.0f, 0.0f, object.Angle[2], 1.0f)) {
        f->model->BlendMeshLight = 0.0f;
        SetLight(f->model, 0.5f, 0.5f, 1.0f);
    }
    PlayBuffer(SOUND099_SUMMON, &object, 0);
}

void AddRise(const float* pos)
{
    for (Rise& r : s_Rises) {
        if (r.active) continue;
        r.active = true;
        r.life = 30 + rand() % 10;
        r.pos[0] = pos[0]; r.pos[1] = pos[1]; r.pos[2] = pos[2];
        r.speed = (float)(rand() % 100) / 50.0f;
        return;
    }
}

void TickRises()
{
    for (Rise& r : s_Rises) {
        if (!r.active) continue;
        // 5.2 partícula BITMAP_FLARE_BLUE subtipo 0: sube cada vez más rápido y
        // se apaga en los últimos cinco frames.
        r.speed += 0.4f;
        if (r.speed > 8.0f) r.speed = 8.0f;
        r.pos[2] += r.speed;
        const float light = (r.life < 5) ? (float)r.life * 0.2f : 1.0f;
        Sprite(BITMAP_LIGHT, r.pos, 0.5f, 0.3f * light, 0.5f * light, 1.0f * light);
        if (--r.life <= 0) r.active = false;
    }
}

// ── Critical Damage ──────────────────────────────────────────────────────────
void AddSpiral(BYTE* owner, int hand)
{
    for (Spiral& s : s_Spirals) {
        if (s.active) continue;
        s.active = true;
        s.owner = owner;
        s.key = (WORD)AsCharacter(owner)->Key;
        s.bone = AsCharacter(owner)->Weapon[hand].LinkBone;
        s.life = 15;
        return;
    }
}

void TickSpirals()
{
    for (Spiral& s : s_Spirals) {
        if (!s.active) continue;
        float center[3];
        if (!Alive(s.owner, s.key) || !BonePosition(s.owner, s.bone, 0.0f, 20.0f, 0.0f, center)) {
            s.active = false;
            continue;
        }
        // 5.2 joints BITMAP_FLARE_FORCE 5, 6 y 7: tres brazos a 90 grados que
        // giran alrededor del arma y se cierran.
        const float age = (float)(15 - s.life);
        const float radius = 30.0f * (float)s.life / 15.0f;
        const float light = (float)s.life / 15.0f;
        for (int arm = 0; arm < 3; ++arm) {
            const float a = ((float)arm * 90.0f + age * 40.0f) * 0.017453292f;
            float pos[3] = { center[0] + cosf(a) * radius, center[1] + sinf(a) * radius, center[2] + age * 4.0f };
            Sprite(BITMAP_FLARE, pos, 0.5f, 1.0f * light, 0.8f * light, 0.5f * light);
        }
        if (--s.life <= 0) s.active = false;
    }
}

// El destello al lanzarlo y, cada tanto, mientras dura (5.2 MoveCharacter
// AT_SKILL_ADD_CRITICAL y RenderCharacter eBuff_AddCriticalDamage).
void CriticalFlash(BYTE* entity, bool flash, bool spiral)
{
    const CHARACTER& c = *AsCharacter(entity);
    float pos[3];
    // 5.2 saltea la mano del arco (MODEL_BOW + 15) y, en la otra, la ballesta
    // (MODEL_BOW + 7) y los escudos: un Dark Lord no lleva ninguno de los tres.
    for (int hand = 0; hand < 2; ++hand) {
        WeaponPosition(entity, hand, pos);
        if (spiral) AddSpiral(entity, hand);
        if (flash) SpawnCrossFlash(pos, hand);
    }
    (void)c;
    PlayBuffer(SOUND099_CRITICAL, AsObject(entity), 0);
}

void TickCriticalBuffs()
{
    // 5.2: cada 30 frames de escena, en cada jugador con el buff.
    if ((MoveSceneFrame % 30) != 0 || !CharactersClient) return;
    BYTE* base = (BYTE*)(uintptr_t)CharactersClient;
    for (int slot = 0; slot < kMaxEntities; ++slot) {
        BYTE* entity = base + slot * CHARACTER_STRIDE;
        if (!*entity) continue;
        const OBJECT& object = *AsObject(entity);
        if (object.Type != MODEL_PLAYER_099 || !object.Visible) continue;
        if ((*(DWORD*)(entity + 120) & SKILL099_CRITICAL_DAMAGE_STATE) == 0) continue;
        // 5.2: la espiral siempre, y una de cada veinte veces también el destello.
        CriticalFlash(entity, (rand() % 20) == 0, true);
    }
}

// ── Electric Spike ───────────────────────────────────────────────────────────
void StartGather(BYTE* owner)
{
    for (Gather& g : s_Gathers) {
        if (g.active) continue;
        g.active = true;
        g.owner = owner;
        g.key = (WORD)AsCharacter(owner)->Key;
        g.life = 20;
        break;
    }
    PlayBuffer(SOUND099_SPIKE_READY, nullptr, 0);
}

void TickGathers()
{
    for (Gather& g : s_Gathers) {
        if (!g.active) continue;
        float center[3];
        // 5.2: sigue al hueso 33 (la mano del arma) con (0, 0, 10).
        if (!Alive(g.owner, g.key) || !BonePosition(g.owner, 33, 0.0f, 0.0f, 10.0f, center)) {
            g.active = false;
            continue;
        }
        Sprite(BITMAP_SHINY + 1, center, (float)(rand() % 8 + 8) * 0.2f, 0.8f, 0.5f, 1.0f, (float)(rand() % 360));
        // Tres puntos al azar a 120 que caen hacia la mano (5.2: rayos finos).
        const float radius = 120.0f * (float)g.life / 20.0f;
        for (int i = 0; i < 3; ++i) {
            const float a = Rand01() * 6.2831853f;
            const float h = (Rand01() - 0.5f) * radius;
            float pos[3] = { center[0] + cosf(a) * radius, center[1] + sinf(a) * radius, center[2] + h };
            Sprite(BITMAP_ENERGY, pos, 0.6f, 0.8f, 0.6f, 1.0f, (float)(rand() % 360));
        }
        AddLight(center, 0.4f, 0.3f, 0.6f, 2);
        if (--g.life <= 0) g.active = false;
    }
}

void StartBeam(BYTE* caster)
{
    const OBJECT& object = *AsObject(caster);
    for (Beam& b : s_Beams) {
        if (b.active) continue;
        // 5.2: CalcAddPosition(o, 0, -90, -50) y el joint le suma 150 de altura.
        float forward[3];
        Rotate(object.Angle, 0.0f, -90.0f, 0.0f, forward);
        b.active = true;
        b.life = kBeamLife;
        b.yaw = object.Angle[2];
        b.start[0] = object.Position[0] + forward[0];
        b.start[1] = object.Position[1] + forward[1];
        b.start[2] = object.Position[2] + 100.0f;
        if ((BYTE)object.CurrentAction == PLAYER_ATTACK_RIDE_ATTACK_FLASH) b.start[2] += 80.0f;
        break;
    }
    PlayBuffer(SOUND099_SPIKE, &object, 0);
}

void TickBeams()
{
    for (Beam& b : s_Beams) {
        if (!b.active) continue;
        const float light = (float)b.life / (float)kBeamLife;
        const float angles[3] = { 0.0f, 0.0f, b.yaw };
        float step[3];
        Rotate(angles, 0.0f, -60.0f, 0.0f, step);
        // El rayo avanza: llega a las diez casillas del skill en cuatro frames.
        const int reach = (kBeamLife - b.life + 1) * 5;
        const int count = (reach > 16) ? 16 : reach;
        for (int i = 0; i < count; ++i) {
            float pos[3] = { b.start[0] + step[0] * (float)i + (float)(rand() % 30 - 15),
                             b.start[1] + step[1] * (float)i + (float)(rand() % 30 - 15),
                             b.start[2] + (float)(rand() % 30 - 15) };
            Sprite(BITMAP_LIGHT, pos, 3.0f * light, 0.8f * light, 0.6f * light, 1.0f * light);
            Sprite(BITMAP_ENERGY, pos, 1.5f, 1.0f * light, 0.8f * light, 1.0f * light, (float)(rand() % 360));
            if ((i & 3) == 0) AddLight(pos, 0.5f * light, 0.3f * light, 0.7f * light, 2);
        }
        if (--b.life <= 0) b.active = false;
    }
}

void SpikeFlash(BYTE* caster)
{
    // 5.2 RenderCharacter, frames 7..8: dos MODEL_DARKLORD_SKILL violetas en el arma.
    float pos[3];
    WeaponPosition(caster, 0, pos);
    SpawnFlash(pos, 2, 180.0f, 45.0f, 0.0f, 0.8f, 0.5f, 1.0f);
    SpawnFlash(pos, 2, 0.0f, 0.0f, AsObject(caster)->Angle[2], 0.8f, 0.5f, 1.0f);
}

// ── Modelos ──────────────────────────────────────────────────────────────────
void TickModels()
{
    for (ModelFx& f : s_Models) {
        if (!f.active) continue;
        if (f.model && (*(char*)f.model == 0 || f.model->Type != f.type)) f.model = nullptr;
        if (!f.model) {
            f.active = false;
            continue;
        }
        OBJECT& m = *f.model;
        switch (f.kind) {
        case FX_WAVE:
            m.Scale += f.grow;
            f.grow += f.growStep;
            if (m.Scale > f.maxScale) m.Scale = f.maxScale;
            m.BlendMeshLight /= f.fade;
            break;
        case FX_PIERCING: {
            // 5.2 MoveEffect MODEL_PIERCING2: Direction[1] += 12 hasta 0.
            f.speed += 12.0f;
            if (f.speed > 0.0f) f.speed = 0.0f;
            float step[3];
            Rotate(m.Angle, 0.0f, f.speed, 0.0f, step);
            m.Position[0] += step[0];
            m.Position[1] += step[1];
            m.Position[2] += step[2];
            if (f.life > 5) {
                m.BlendMeshLight /= f.fade;
                SpawnTrailWave(m.Position, m.Angle[2], f.life);
            }
            break;
        }
        case FX_MISSILE:
            TickMissile(f);
            break;
        case FX_FLASH:
            m.Scale += f.grow;
            f.grow += f.growStep;
            if (f.life < f.fadeBelow) m.BlendMeshLight /= f.fade;
            break;
        case FX_CIRCLE:
        case FX_CIRCLE_LIGHT: {
            // 5.2: el brillo sube en los primeros diez frames y cae en los últimos.
            const int age = f.lifeMax - f.life;
            float light = (age < 10) ? (float)age * 0.1f : (float)f.life * 0.1f;
            const float top = (f.kind == FX_CIRCLE) ? 1.0f : 0.5f;
            if (light > top) light = top;
            m.BlendMeshLight = light;
            if (f.kind == FX_CIRCLE_LIGHT) {
                m.BlendMeshTexCoordU = -(float)f.life * 0.01f;
                // 5.2: luces azules que suben desde un punto al azar del círculo.
                if (f.life > 30 && rand() % 2 == 0) {
                    const float a = Rand01() * 6.2831853f;
                    const float radius = (float)(rand() % 200);
                    float pos[3] = { m.Position[0] + cosf(a) * radius, m.Position[1] + sinf(a) * radius, m.Position[2] };
                    AddRise(pos);
                }
                AddLight(m.Position, 0.2f, 0.2f, 0.5f, 3);
            }
            break;
        }
        default:
            break;
        }
        if (--f.life <= 0) KillModel(f);
    }
}

// ── Skills en curso ──────────────────────────────────────────────────────────
Cast* AddCast(BYTE* caster, int skill, BYTE* target)
{
    Cast* slot = nullptr;
    for (Cast& c : s_Casts) {
        if (c.active && c.caster == caster) { slot = &c; break; }   // uno por personaje
        if (!c.active && !slot) slot = &c;
    }
    if (!slot) return nullptr;
    *slot = Cast{};
    slot->active = true;
    slot->caster = caster;
    slot->key = (WORD)AsCharacter(caster)->Key;
    slot->skill = skill;
    slot->target = target;
    slot->targetKey = target ? (WORD)AsCharacter(target)->Key : 0;
    return slot;
}

bool IsFlashAction(int action)
{
    return action == 88 || action == PLAYER_ATTACK_RIDE_ATTACK_FLASH;
}

void TickCasts()
{
    for (Cast& c : s_Casts) {
        if (!c.active) continue;
        if (!Alive(c.caster, c.key)) {
            c.active = false;
            continue;
        }
        ++c.age;
        const OBJECT& object = *AsObject(c.caster);
        const int action = (BYTE)object.CurrentAction;
        const float frame = object.AnimationFrame;
        switch (c.skill) {
        case SKILL099_FORCE:
        case SKILL099_FIRE_BURST: {
            // 5.2 AttackStage: el efecto sale en el frame 3 del golpe.
            const bool strike = (action == PLAYER_ATTACK_STRIKE || action == PLAYER_ATTACK_RIDE_STRIKE);
            if ((strike && frame >= 3.0f) || (!strike && c.age >= 3) || c.age >= 20) {
                if (c.skill == SKILL099_FORCE) StartForce(c.caster);
                else StartFireBurst(c.caster, Alive(c.target, c.targetKey) ? c.target : nullptr);
                c.active = false;
            }
            break;
        }
        case SKILL099_SUMMON:
            // 5.2 AttackStage: AttackTime > 5.
            if (c.age > 5) {
                StartSummon(c.caster);
                c.active = false;
            }
            break;
        case SKILL099_CRITICAL_DAMAGE:
            // 5.2: sin rama en AttackStage, sale cuando AttackTime llega solo a 15.
            if (c.age >= 14) {
                CriticalFlash(c.caster, true, false);
                c.active = false;
            }
            break;
        case SKILL099_ELECTRIC_SPIKE: {
            const bool flash = IsFlashAction(action);
            // 5.2 RenderCharacter: la carga arranca entre los frames 1.2 y 1.6.
            if (!c.charged && ((flash && frame >= 1.2f) || c.age >= 8)) {
                c.charged = true;
                StartGather(c.caster);
            }
            // 5.2 AttackStage: el rayo sale en el frame 5.5.
            if (!c.fired && ((flash && frame >= 5.5f) || !flash || c.age >= 60)) {
                c.fired = true;
                StartBeam(c.caster);
            }
            if (!c.flashed && flash && frame >= 7.0f) {
                c.flashed = true;
                SpikeFlash(c.caster);
            }
            if (c.fired && (c.flashed || !flash || c.age >= 90)) c.active = false;
            break;
        }
        default:
            c.active = false;
            break;
        }
    }
}

int StrikeAction(const BYTE* entity)
{
    return SkillFx099_OnDarkHorse(entity) ? PLAYER_ATTACK_RIDE_STRIKE : PLAYER_ATTACK_STRIKE;
}

void StartAction(BYTE* entity, int action)
{
    OBJECT& object = *AsObject(entity);
    if (object.Type != MODEL_PLAYER_099) return;
    void* model = (void*)(uintptr_t)(Models + object.Type * BMD_STRIDE);
    if (AsModel(model)->NumActions < PLAYER_ACTIONS_099 && action >= PLAYER_DARKLORD_STAND) return;
    SetAction(&object, action);
    object.AnimationFrame = 0.0f;
    AsCharacter(entity)->Movement = 0;
}

} // namespace

bool SkillFx099_OnDarkHorse(const BYTE* entity)
{
    if (!entity) return false;
    const CHARACTER& c = *AsCharacter((void*)entity);
    return *(const WORD*)&c.Helper.Type == MODEL_DARK_HORSE_ITEM && !c.SafeZone;
}

void SkillFx099_OnMagic(BYTE* caster, int skill, BYTE* target)
{
    if (!caster) return;
    OBJECT& object = *AsObject(caster);
    if (target && target != caster && AsObject(target)->Visible) {
        object.Angle[2] = CreateAngle(object.Position[0], object.Position[1],
                                      AsObject(target)->Position[0], AsObject(target)->Position[1]);
    }
    switch (skill) {
    case SKILL099_FORCE:
    case SKILL099_FORCE_WAVE:
        // 5.2 ReceiveMagic AT_SKILL_STRONG_PIER.
        if (caster == (BYTE*)Hero) SetAttackSpeed();
        StartAction(caster, StrikeAction(caster));
        PlayBuffer(82, nullptr, 0);                       // sKnightSkill1.wav (5.2 SOUND_SKILL_SWORD1)
        AddCast(caster, SKILL099_FORCE, target);
        break;
    case SKILL099_FIRE_BURST:
        // 5.2 ReceiveMagic AT_SKILL_LONGPIER_ATTACK.
        if (caster == (BYTE*)Hero) SetAttackSpeed();
        StartAction(caster, StrikeAction(caster));
        PlayBuffer(SOUND099_FIRE_BURST, nullptr, 0);
        AddCast(caster, skill, target);
        break;
    case SKILL099_SUMMON:
        // 5.2 ReceiveMagic AT_SKILL_PARTY_TELEPORT.
        StartAction(caster, SkillFx099_OnDarkHorse(caster) ? PLAYER_ATTACK_RIDE_TELEPORT : PLAYER_ATTACK_TELEPORT);
        AddCast(caster, skill, nullptr);
        break;
    case SKILL099_CRITICAL_DAMAGE:
        // 5.2 ReceiveMagic AT_SKILL_ADD_CRITICAL.  El server manda un 0x19 por
        // cada jugador que recibe el buff: anima y destella sólo el que lo
        // lanza, que es el primero (objetivo él mismo).
        if (target && target != caster) break;
        if (caster == (BYTE*)Hero) SetAttackSpeed();
        StartAction(caster, SkillFx099_OnDarkHorse(caster) ? PLAYER_ATTACK_RIDE_ATTACK_MAGIC : 82);
        AddCast(caster, skill, nullptr);
        break;
    default:
        break;
    }
}

void SkillFx099_HeroCast(BYTE* hero, int skill)
{
    if (!hero) return;
    if (skill == SKILL099_ELECTRIC_SPIKE) {
        StartAction(hero, SkillFx099_OnDarkHorse(hero) ? PLAYER_ATTACK_RIDE_ATTACK_FLASH : 88);
        AddCast(hero, skill, nullptr);
    } else if (skill == SKILL099_EARTHSHAKE) {
        StartAction(hero, PLAYER_ATTACK_DARKHORSE);
        PlayBuffer(SOUND099_EARTHSHAKE, nullptr, 0);
    }
}

void SkillFx099_OnContinue(BYTE* caster, int skill)
{
    // 5.2 ReceiveMagicContinue: la animación sólo se le pone a los demás; el
    // que lo lanza ya la tiene.
    if (!caster || caster == (BYTE*)Hero) return;
    if (skill == SKILL099_ELECTRIC_SPIKE) {
        // 5.2: a los demás se los ve siempre con la animación de a pie.
        StartAction(caster, 88);
        AddCast(caster, skill, nullptr);
    } else if (skill == SKILL099_EARTHSHAKE) {
        StartAction(caster, PLAYER_ATTACK_DARKHORSE);
        PlayBuffer(SOUND099_EARTHSHAKE, nullptr, 0);
    }
}

void SkillFx099_WriteActionSpeeds(char* actions, int count, int attackSpeed, int magicSpeed)
{
    if (!actions || count < PLAYER_ACTIONS_099) return;
    // 5.2 SetAttackSpeed: AttackSpeed1 = AttackSpeed * 0.004, MagicSpeed2 = MagicSpeed * 0.002.
    const float attack = (float)attackSpeed * 0.004f;
    const float magic = (float)magicSpeed * 0.002f;
    ModelActionSpeed(actions, PLAYER_ATTACK_STRIKE) = 0.25f + attack;
    ModelActionSpeed(actions, PLAYER_ATTACK_TELEPORT) = 0.28f;
    ModelActionSpeed(actions, PLAYER_ATTACK_RIDE_STRIKE) = 0.20f + attack;
    ModelActionSpeed(actions, PLAYER_ATTACK_RIDE_TELEPORT) = 0.30f;
    ModelActionSpeed(actions, PLAYER_ATTACK_RIDE_HORSE_SWORD) = 0.25f + attack;
    ModelActionSpeed(actions, PLAYER_ATTACK_RIDE_ATTACK_FLASH) = 0.40f + magic;
    ModelActionSpeed(actions, PLAYER_ATTACK_RIDE_ATTACK_MAGIC) = 0.30f + magic;
    ModelActionSpeed(actions, PLAYER_ATTACK_DARKHORSE) = 0.30f;
}

float SkillFx099_AnimationSpeed(const BYTE* entity, float speed)
{
    if (!entity) return speed;
    const OBJECT& object = *AsObject((void*)entity);
    if (object.Type != MODEL_PLAYER_099) return speed;
    const int action = (BYTE)object.CurrentAction;
    const float frame = object.AnimationFrame;
    // 5.2 CharacterAnimation: la pose de Summon se sostiene.
    if ((action == PLAYER_ATTACK_TELEPORT || action == PLAYER_ATTACK_RIDE_TELEPORT) && frame > 5.5f)
        return speed / 10.0f;
    // 5.2: la carga de Electric Spike, cuatro veces más larga con party.  Sólo
    // se sabe del party propio, así que a los demás se los ve con la corta.
    if (IsFlashAction(action) && (AsCharacter((void*)entity)->Class & 7) == 4 && frame > 1.0f && frame < 3.0f) {
        const bool party = (entity == (const BYTE*)Hero && PartyNumber > 0);
        return speed / (party ? 8.0f : 2.0f);
    }
    return speed;
}

void SkillFx099_Tick()
{
    TickCasts();
    TickModels();
    TickRises();
    TickSpirals();
    TickGathers();
    TickBeams();
    TickCriticalBuffs();
}

void SkillFx099_RenderCharacter(BYTE* entity)
{
    // 5.2 MoveCharacter: mientras sostiene la pose de Summon, luces azules en la
    // mano (hueso 42).  Acá es un sprite de un frame.
    if (!entity) return;
    const OBJECT& object = *AsObject(entity);
    if (object.Type != MODEL_PLAYER_099 || !object.BoneMatrices) return;
    const int action = (BYTE)object.CurrentAction;
    if (action != PLAYER_ATTACK_TELEPORT && action != PLAYER_ATTACK_RIDE_TELEPORT) return;
    void* model = (void*)(uintptr_t)(Models + object.Type * BMD_STRIDE);
    if (AsModel(model)->NumBones <= 42) return;
    float offset[3] = { 0.0f, 0.0f, 0.0f };
    float position[3];
    BMD_TransformPosition(model, (float*)((const float*)object.BoneMatrices + 12 * 42), offset, position, 1);
    Sprite(BITMAP_LIGHT, position, 1.0f + Rand01(), 0.3f, 0.5f, 1.0f, (float)(rand() % 360));
}

void SkillFx099_Clear()
{
    for (ModelFx& f : s_Models) {
        if (f.active) KillModel(f);
    }
    for (Cast& c : s_Casts) c.active = false;
    for (Rise& r : s_Rises) r.active = false;
    for (Spiral& s : s_Spirals) s.active = false;
    for (Gather& g : s_Gathers) g.active = false;
    for (Beam& b : s_Beams) b.active = false;
}

#endif
