// Skills098.cpp — efectos de Decay, Ice Storm y Nova (0.98).
//
// Referencia: cliente de MU 5.2.  Lo que el 0.97 no tiene (los subtipos 6 de
// MODEL_FIRE, 0/1 de MODEL_BLIZZARD, 1 de MODEL_CIRCLE y los joints 6/7 de
// BITMAP_JOINT_SPIRIT) se arma acá con sprites de un frame y partículas que ya
// existen, sin agregar casos a los ports de CreateEffect, MoveEffect ni
// MoveJoint.  Los modelos nuevos son Blizzard.bmd (MODEL_BLIZZARD = 258) y el
// combo del Dark Knight (combo.bmd, MODEL_COMBO = 256): se dibujan desde un slot
// del pool de efectos que mueve y apaga este módulo.
#include "stdafx.h"
#include "structs.h"
#include "globals.h"
#include "functions.h"
#include "render/EffectIds.h"
#include "game/combat/Skills098.h"
#include "assets/data/ContentCatalog.h"

#if MU_VERSION >= MU_VERSION_098

#include <algorithm>
#include <cmath>
#include <cstdlib>

extern int Entity_FindById(int id);   // 0x0045AC80

namespace {

constexpr int kMaxMeteors = 16;
constexpr int kMaxIce = 40;
constexpr int kMaxPending = 16;
constexpr int kMaxSparks = 1024;
constexpr int kMaxForces = 96;
constexpr int kMaxEntities = 400;
constexpr int MODEL_STONE1_098 = 197;         // Stone01.bmd; el 198 es Stone02.bmd
constexpr int kEffectLifetimeOffset = 0x60;   // DWORD
constexpr int kEffectBlendMeshOffset = 0x64;  // int con signo

struct PendingCast {
    bool active;
    int skill;
    int delay;          // frames hasta que nace el efecto (5.2: AttackTime 1 -> 15)
    float target[3];
    float angle;
};

// Decay: meteoro verde (5.2 MODEL_FIRE subtipo 6, malla oculta).
struct Meteor {
    bool active;
    int life;
    float pos[3];
    float dir[3];
    float scale;
};

// Ice Storm: trozo de hielo (5.2 MODEL_BLIZZARD subtipo 0 y su marca subtipo 1).
struct IcePiece {
    bool active;
    int delay;
    int life;
    bool landed;
    bool first;         // el primero de los 10 suena al apoyarse (5.2: PKKey == 1)
    float start[3];
    float pos[3];
    float gravity;
    float light;
    OBJECT* model;      // slot del pool de efectos con Blizzard.bmd, o null
};

// Nova: chispa del anillo (5.2 BITMAP_JOINT_SPIRIT subtipo 6).
struct Spark {
    bool active;
    int life;
    float pos[3];
    float dir[3];
    float velocity;
    float light;
    bool tail;          // 5.2: una de cada cinco chispas lleva cinta (PKKey == 0)
};

// Nova cargando: energía que converge sobre el personaje (5.2 CreateForce:
// BITMAP_JOINT_HEALING subtipo 8, 17 frames, 3 tramos de cola).
struct Force {
    bool active;
    int life;
    float start[3];
    float target[3];
    float blue;
};

// Combo del Dark Knight (5.2 MODEL_COMBO subtipo 0): 20 frames que crece y se apaga.
struct ComboFx {
    bool active;
    int life;
    float gravity;
    OBJECT* model;
};

// Infinity Arrow (5.2 CreateEffect MODEL_INFINITY_ARROW 0): las piezas 1-3
// siguen al personaje 40 frames y se apagan de a 5%; la 4 es un destello
// naranja de 15 frames donde se lanzó.
struct InfinityFx {
    bool active;
    int life;
    int type;
    bool follow;
    BYTE* owner;
    OBJECT* model;
};

// Anillo pendiente: emite durante tantos frames como nivel de carga (5.2 MODEL_CIRCLE 1).
struct NovaRing {
    bool active;
    int delay;          // frames hasta que estalla (5.2: AttackTime 1 -> 15)
    int emitLeft;
    float center[3];
};

PendingCast s_Pending[kMaxPending];
Meteor s_Meteors[kMaxMeteors];
IcePiece s_Ice[kMaxIce];
Spark s_Sparks[kMaxSparks];
NovaRing s_Rings[8];
Force s_Forces[kMaxForces];

// Muerte por Nova o combo (5.2 m_byDieType): el empujón dura 15 frames y las
// luces del Nova 30.
struct DeathPush {
    BYTE frames;        // 0 = inactivo
    bool nova;
    float speed;        // 5.2 Direction[1]: 40..54, baja Velocity por frame
    float brake;        // 5.2 Velocity: 1.0..1.4, +1 por frame
    float dir[2];       // unitario, del atacante al muerto
};
DeathPush s_Deaths[kMaxEntities];

// Luz que queda donde nació y se apaga sola (5.2 CreateParticle BITMAP_LIGHT
// subtipo 5: quieta, luz x0.9 y escala x0.95 por frame).
struct Glow {
    bool active;
    float pos[3];
    float scale;
    float light[3];
};
constexpr int kMaxGlows = 4000;
Glow s_Glows[kMaxGlows];
int s_GlowNext = 0;
ComboFx s_Combos[16];
InfinityFx s_Infinity[32];
BYTE s_NovaCount[kMaxEntities];
bool s_HeroCharging = false;

int EntitySlot(const BYTE* entity)
{
    const BYTE* base = (const BYTE*)(uintptr_t)CharactersClient;
    if (!entity || !base || entity < base) return -1;
    const intptr_t slot = (entity - base) / CHARACTER_STRIDE;
    return (slot >= 0 && slot < kMaxEntities) ? (int)slot : -1;
}

float Rand01() { return (float)(rand() % 1000) * 0.001f; }

void Sprite(int type, const float* pos, float scale, float r, float g, float b, float angle = 0.0f, int flag = 0)
{
    float p[3] = { pos[0], pos[1], pos[2] };
    float light[3] = { r, g, b };
    CreateSprite((unsigned short)type, p, scale, light, 0, angle, flag);
}

void AddGlow(const float* pos, float scale, float r, float g, float b)
{
    // Anillo: si se llena, pisa la más vieja (la más apagada).
    Glow& glow = s_Glows[s_GlowNext];
    s_GlowNext = (s_GlowNext + 1) % kMaxGlows;
    glow.active = true;
    glow.pos[0] = pos[0]; glow.pos[1] = pos[1]; glow.pos[2] = pos[2];
    glow.scale = scale;
    glow.light[0] = r; glow.light[1] = g; glow.light[2] = b;
}

void TickGlows()
{
    for (Glow& glow : s_Glows) {
        if (!glow.active) continue;
        Sprite(BITMAP_LIGHT, glow.pos, glow.scale, glow.light[0], glow.light[1], glow.light[2]);
        glow.scale *= 0.95f;
        glow.light[0] *= 0.9f; glow.light[1] *= 0.9f; glow.light[2] *= 0.9f;
        if (glow.light[2] < 0.12f) glow.active = false;
    }
}

void Particle(int type, const float* pos, float r, float g, float b, int subtype, float scale)
{
    float p[3] = { pos[0], pos[1], pos[2] };
    float angle[3] = { 0.0f, 0.0f, (float)(rand() % 360) };
    float light[3] = { r, g, b };
    Particle_Spawn(type, p, angle, light, subtype, scale, 0);
}

void AddLight098(const float* pos, float r, float g, float b, int range)
{
    float light[3] = { r, g, b };
    AddTerrainLight(pos[0], pos[1], light, range, (float*)PrimaryTerrainLight[0]);
}

// Primer slot libre del pool de efectos con un modelo que maneja este módulo.
OBJECT* SpawnEffectModel(int type, const float* pos, float angle)
{
    int free = -1;
    for (int i = 0; i < kEffectPoolSize; ++i) {
        if (*(char*)&Effects[i] == 0) { free = i; break; }
    }
    if (free < 0) return nullptr;
    float p[3] = { pos[0], pos[1], pos[2] };
    float a[3] = { 0.0f, 0.0f, angle };
    float light[3] = { 1.0f, 1.0f, 1.0f };
    CreateEffect(type, p, a, light, nullptr, nullptr, nullptr, nullptr, 0);
    OBJECT* o = &Effects[free];
    if (*(char*)o == 0 || o->Type != type) return nullptr;
    *(int*)((char*)o + kEffectLifetimeOffset) = 1000;   // lo apaga este módulo
    *(int*)((char*)o + kEffectBlendMeshOffset) = -2;    // 5.2: BlendMesh = -2 (todo aditivo)
    o->Scale = 0.5f;
    o->BlendMeshLight = 1.0f;
    o->Direction[0] = o->Direction[1] = o->Direction[2] = 0.0f;
    return o;
}

OBJECT* SpawnBlizzardModel(const float* pos, float angle)
{
    return SpawnEffectModel(MODEL_BLIZZARD, pos, angle);
}

void KillModel(OBJECT*& o, int type = MODEL_BLIZZARD)
{
    if (o && o->Type == type) *(char*)o = 0;
    o = nullptr;
}

// ── Combo ────────────────────────────────────────────────────────────────────
void TickCombos()
{
    for (ComboFx& f : s_Combos) {
        if (!f.active) continue;
        if (f.model && (*(char*)f.model == 0 || f.model->Type != MODEL_COMBO)) f.model = nullptr;
        // 5.2 MoveEffect MODEL_COMBO 0: después de los primeros frames crece
        // cada vez más rápido, y el brillo cae siempre.
        if (f.model) {
            if (f.life > 4) {
                f.model->Scale += f.gravity;
                f.gravity += 0.1f;
            }
            f.model->BlendMeshLight /= 1.4f;
        }
        if (--f.life <= 0) {
            KillModel(f.model, MODEL_COMBO);
            f.active = false;
        }
    }
}

// ── Infinity Arrow ───────────────────────────────────────────────────────────
void TickInfinity()
{
    for (InfinityFx& f : s_Infinity) {
        if (!f.active) continue;
        if (f.model && (*(char*)f.model == 0 || f.model->Type != f.type)) f.model = nullptr;
        if (f.model) {
            // 5.2 MoveEffect MODEL_INFINITY_ARROW1..3 subtipo 0: sigue al dueño
            // y el brillo cae un 5% por frame.
            if (f.follow && f.owner && *(char*)f.owner) {
                const OBJECT& owner = *AsObject(f.owner);
                f.model->Position[0] = owner.Position[0];
                f.model->Position[1] = owner.Position[1];
                f.model->Position[2] = owner.Position[2];
                f.model->Angle[2] = owner.Angle[2];
            }
            f.model->BlendMeshLight *= 0.95f;
        }
        if (--f.life <= 0) {
            KillModel(f.model, f.type);
            f.active = false;
        }
    }
}

bool SpawnInfinityPiece(BYTE* caster, int type, int life, bool follow, float r, float g, float b)
{
    for (InfinityFx& f : s_Infinity) {
        if (f.active) continue;
        const OBJECT& owner = *AsObject(caster);
        f.model = SpawnEffectModel(type, owner.Position, owner.Angle[2]);
        if (!f.model) return false;
        f.model->Scale = 1.0f;
        f.model->Velocity = 0.25f;          // velocidad de la animación (MoveEffect)
        f.model->Light[0] = r;
        f.model->Light[1] = g;
        f.model->Light[2] = b;
        f.active = true;
        f.life = life;
        f.type = type;
        f.follow = follow;
        f.owner = caster;
        return true;
    }
    return false;
}

// ── Decay ────────────────────────────────────────────────────────────────────
void StartDecay(const float* target)
{
    // 5.2 (ZzzCharacter.cpp:4250): dos meteoros de MODEL_FIRE subtipo 6.
    for (int n = 0; n < 2; ++n) {
        for (Meteor& m : s_Meteors) {
            if (m.active) continue;
            m.active = true;
            m.life = 40;
            m.scale = (float)(rand() % 8 + 15) * 0.1f;
            m.pos[0] = target[0] + (float)(rand() % 100 + 200);
            m.pos[1] = target[1] + (float)(rand() % 100 - 50);
            m.pos[2] = target[2] + (float)(rand() % 300 + 500);
            // Direction (0,0,-50-rand%50) girada por HeadAngle (0,20,0): cae en diagonal.
            const float speed = 50.0f + (float)(rand() % 50);
            const float tilt = 20.0f * 3.14159265f / 180.0f;
            m.dir[0] = -std::sin(tilt) * speed;
            m.dir[1] = 0.0f;
            m.dir[2] = -std::cos(tilt) * speed;
            break;
        }
    }
    PlayBuffer(SOUND098_DECAY1, nullptr, 0);
}

void DecayImpact(const float* pos)
{
    // 5.2: onda verde (MODEL_SKILL_INFERNO 2), 15 humos verdes, piedras y explosión.
    for (int i = 0; i < 15; ++i) {
        float p[3] = { pos[0] + (float)(rand() % 160 - 80), pos[1] + (float)(rand() % 160 - 80), pos[2] };
        Particle(BITMAP_SMOKE, p, 0.1f, 0.5f, 0.1f, 11, (float)(rand() % 32 + 80) * 0.025f);
    }
    // La onda que se abre en el piso: MODEL_SKILL_INFERNO subtipo 2, que el
    // 0.97k ya crea y mueve (12 frames, crece 0.04 por frame y se apaga).  La
    // 5.2 la pide con luz (0, 0.5, 0) y escala 30/100.
    {
        int free = -1;
        for (int i = 0; i < kEffectPoolSize; ++i) {
            if (*(char*)&Effects[i] == 0) { free = i; break; }
        }
        float p[3] = { pos[0], pos[1], pos[2] };
        float angle[3] = { 0.0f, 0.0f, 0.0f };
        float light[3] = { 0.0f, 0.5f, 0.0f };
        CreateEffect(MODEL_SKILL_INFERNO, p, angle, light, (float*)(uintptr_t)2, nullptr, nullptr, nullptr, 0);
        if (free >= 0) {
            OBJECT* wave = &Effects[free];
            if (*(char*)wave != 0 && wave->Type == MODEL_SKILL_INFERNO) {
                wave->Light[0] = 0.0f; wave->Light[1] = 0.5f; wave->Light[2] = 0.0f;
                wave->Scale = 0.3f;
            }
        }
    }
    // Seis piedras que saltan (5.2: MODEL_STONE1 + rand() % 2, teñidas de verde).
    for (int j = 0; j < 6; ++j) {
        float p[3] = { pos[0], pos[1], pos[2] };
        float angle[3] = { 0.0f, 0.0f, 0.0f };
        float light[3] = { 0.1f, 0.5f, 0.1f };
        CreateEffect(MODEL_STONE1_098 + rand() % 2, p, angle, light, nullptr, nullptr, nullptr, nullptr, 0);
    }
    Particle(BITMAP_EXPLOTION, pos, 0.0f, 0.5f, 0.0f, 0, 1.0f);
    AddLight098(pos, 0.1f, 0.6f, 0.1f, 4);
    PlayBuffer(SOUND098_DECAY2, nullptr, 0);
}

void TickMeteors()
{
    for (Meteor& m : s_Meteors) {
        if (!m.active) continue;
        m.pos[0] += m.dir[0];
        m.pos[1] += m.dir[1];
        m.pos[2] += m.dir[2];
        // 5.2 MoveEffect MODEL_FIRE 6/7/8: tres sprites por frame.
        Sprite(BITMAP_LIGHT, m.pos, 3.0f, 0.5f, 0.5f, 1.0f);
        Sprite(BITMAP_SHINY + 1, m.pos, 3.0f, 1.0f, 1.0f, 1.0f, (float)(rand() % 360), 1);
        Sprite(BITMAP_SHINY + 1, m.pos, 4.0f * m.scale * 0.6f, 0.8f, 0.5f, 0.1f, (float)(rand() % 360));
        // La estela.  En la 5.2 es un joint de humo con textura Flare: una cinta
        // de 20 tramos (los últimos 20 frames del recorrido) que sigue al
        // meteoro, de luz blanca, que con esa textura se ve dorada.  Acá no hay
        // cinta, así que se arma con sprites de un frame hacia atrás sobre la
        // trayectoria: larga y fina, más ancha y brillante junto a la cabeza.
        const float speed = std::sqrt(m.dir[0] * m.dir[0] + m.dir[1] * m.dir[1] + m.dir[2] * m.dir[2]);
        if (speed > 0.0f) {
            constexpr float kStep = 30.0f;
            constexpr int kMaxTrail = 60;
            const int frames = (std::min)(40 - m.life + 1, 20);      // tramos ya recorridos
            const int count = (std::min)((int)((float)frames * speed / kStep), kMaxTrail);
            for (int k = 1; k <= count; ++k) {
                const float fade = 1.0f - (float)k / (float)(count + 1);
                const float back = kStep * (float)k / speed;
                const float p[3] = { m.pos[0] - m.dir[0] * back, m.pos[1] - m.dir[1] * back, m.pos[2] - m.dir[2] * back };
                Sprite(BITMAP_LIGHT, p, 0.6f + 1.6f * fade, 1.0f * fade, 0.8f * fade, 0.25f * fade);
            }
        }
        const float ground = RequestTerrainHeight(m.pos[0], m.pos[1]);
        if (m.pos[2] < ground || --m.life <= 0) {
            float hit[3] = { m.pos[0], m.pos[1], ground };
            DecayImpact(hit);
            m.active = false;
        }
    }
}

// ── Ice Storm ────────────────────────────────────────────────────────────────
void StartIceStorm(const float* target, float angle)
{
    // 5.2 (ZzzCharacter.cpp:4270): diez MODEL_BLIZZARD apilados en altura.
    int placed = 0;
    for (int i = 0; i < 10; ++i) {
        for (IcePiece& p : s_Ice) {
            if (p.active) continue;
            p = IcePiece();
            p.active = true;
            p.first = (i == 0);
            p.life = rand() % 15 + 15;
            p.gravity = -20.0f - (float)(rand() % 30 + 10);
            p.start[0] = target[0] + (float)(rand() % 300 - 150) + 100.0f;
            p.start[1] = target[1] + (float)(rand() % 300 - 150);
            p.start[2] = target[2] + (float)((rand() % 50) * i) + 600.0f;
            p.pos[0] = p.start[0];
            p.pos[1] = p.start[1];
            p.pos[2] = p.start[2];
            p.model = SpawnBlizzardModel(p.pos, angle);
            ++placed;
            break;
        }
    }
    if (placed) PlayBuffer(SOUND098_ICE1, nullptr, 0);
}

void TickIce()
{
    for (IcePiece& p : s_Ice) {
        if (!p.active) continue;
        // El pool de efectos se limpia al cambiar de mapa: el slot pudo pasar a otro efecto.
        if (p.model && (*(char*)p.model == 0 || p.model->Type != MODEL_BLIZZARD)) p.model = nullptr;
        if (!p.landed) {
            // 5.2 MoveEffect MODEL_BLIZZARD 0: cae con temblor y se corre en X.
            p.pos[0] = p.start[0] + std::sin((float)(rand() % 1000) * 0.01f) * 10.0f;
            p.pos[1] = p.start[1] + std::sin((float)(rand() % 1000) * 0.01f) * 10.0f;
            p.pos[2] += p.gravity;
            p.gravity -= (float)(rand() % 5);
            p.start[0] -= 10.0f;
            Particle(BITMAP_SMOKE, p.pos, 0.6f, 0.7f, 1.0f, 0, 1.5f);
            if (rand() % 2 == 0) Particle(BITMAP_ENERGY, p.pos, 0.5f, 0.6f, 1.0f, 1, 0.5f);
            else Particle(BITMAP_FIRE + 2, p.pos, 0.4f, 0.5f, 1.0f, 7, 0.5f);
            if (p.light < 1.0f) p.light += 0.1f;
            Sprite(BITMAP_SHINY + 1, p.pos, (float)(rand() % 4 + 4) * 0.2f, p.light, p.light, p.light, (float)(rand() % 360));
            Sprite(BITMAP_LIGHT, p.pos, 1.0f, p.light, p.light, p.light, (float)(rand() % 360));
            if (p.model) {
                p.model->Position[0] = p.pos[0];
                p.model->Position[1] = p.pos[1];
                p.model->Position[2] = p.pos[2];
            }
            const float ground = RequestTerrainHeight(p.pos[0], p.pos[1]);
            if (p.pos[2] < ground) {
                float hit[3] = { p.pos[0], p.pos[1], ground + 50.0f };
                Particle(BITMAP_SMOKE, hit, 0.24f, 0.28f, 0.8f, 11, (float)(rand() % 32 + 80) * 0.025f);
                if (rand() % 5 == 0) {
                    float angle[3] = { 0.0f, 0.0f, (float)(rand() % 360) };
                    float light[3] = { 0.6f, 0.8f, 1.0f };
                    CreateEffect(MODEL_ICE_SMALL, hit, angle, light, nullptr, nullptr, nullptr, nullptr, 0);
                }
                AddLight098(hit, 0.2f, 0.3f, 0.8f, 3);
                // La marca en el suelo (5.2 subtipo 1): 20 frames apagándose.
                p.landed = true;
                p.life = 20;
                if (p.model) {
                    p.model->Position[2] = ground;
                    p.model->BlendMeshLight = 1.0f;
                }
            } else if (--p.life <= -40) {   // por si nunca toca el suelo (fuera del mapa)
                KillModel(p.model);
                p.active = false;
            }
            continue;
        }
        if (p.model) p.model->BlendMeshLight /= 1.1f;
        if (p.first && p.life == 18) PlayBuffer(SOUND098_ICE2, nullptr, 0);
        if (--p.life <= 0) {
            KillModel(p.model);
            p.active = false;
        }
    }
}

// ── Nova ─────────────────────────────────────────────────────────────────────
void EmitSpark(const float* center, float yawDegrees, float velocity)
{
    for (Spark& s : s_Sparks) {
        if (s.active) continue;
        const float yaw = yawDegrees * 3.14159265f / 180.0f;
        const float pitch = 10.0f * 3.14159265f / 180.0f;
        s.active = true;
        s.life = 20;
        s.velocity = velocity;
        s.light = 1.0f;
        s.tail = velocity >= 50.0f && rand() % 5 == 0;
        s.pos[0] = center[0];
        s.pos[1] = center[1];
        s.pos[2] = center[2];
        s.dir[0] = std::cos(yaw) * std::cos(pitch);
        s.dir[1] = std::sin(yaw) * std::cos(pitch);
        s.dir[2] = std::sin(pitch);
        return;
    }
}

void EmitRing(const float* center, bool last)
{
    // 5.2 MoveEffect MODEL_CIRCLE 1: 36 joints de espíritu (subtipo 6) hacia
    // afuera por frame, y en el último frame de emisión otros 36 lentos
    // (subtipo 7, Velocity 10) que quedan como anillo interior.
    for (int i = 0; i < 36; ++i) {
        EmitSpark(center, (float)(i * (10 + rand() % 10)), 50.0f);
        if (last) EmitSpark(center, (float)(i * 10), 10.0f);
    }
}

void TickNova()
{
    for (NovaRing& r : s_Rings) {
        if (!r.active) continue;
        if (r.delay > 0) {
            if (--r.delay == 0) {
                Sound_StopBuffer(SOUND098_NOVA1);
                PlayBuffer(SOUND098_NOVA2, nullptr, 0);
            }
            continue;
        }
        EmitRing(r.center, r.emitLeft <= 1);
        // DESVIACION: el estallido también ilumina (ver la carga).
        AddLight098(r.center, 0.5f, 0.5f, 1.0f, 6);
        if (--r.emitLeft <= 0) r.active = false;
    }
    for (Spark& s : s_Sparks) {
        if (!s.active) continue;
        // 5.2 MoveJoint BITMAP_JOINT_SPIRIT 6/7: Velocity += 5 y un sprite que crece.
        s.pos[0] += s.dir[0] * s.velocity;
        s.pos[1] += s.dir[1] * s.velocity;
        s.pos[2] += s.dir[2] * s.velocity;
        if (s.life < 10) s.light /= 1.2f;
        const float scale = 4.0f + (float)(20 - s.life) / 5.0f;
        Sprite(BITMAP_LIGHT, s.pos, scale,
               0.3f * s.light, 0.3f * s.light, 1.0f * s.light, (float)(rand() % 360));
        if (s.tail) {
            // La cinta ancha (5.2: Scale 60, 5 tramos = lo recorrido en los
            // últimos 5 frames), con sprites hacia atrás sobre esa distancia.
            const float length = 5.0f * s.velocity - 50.0f;
            constexpr int kSteps = 8;
            for (int k = 1; k <= kSteps; ++k) {
                const float back = length * (float)k / (float)kSteps;
                const float fade = s.light * (1.0f - (float)k / (float)(kSteps + 1));
                const float p[3] = { s.pos[0] - s.dir[0] * back, s.pos[1] - s.dir[1] * back, s.pos[2] - s.dir[2] * back };
                Sprite(BITMAP_LIGHT, p, scale * 0.6f, 0.3f * fade, 0.3f * fade, 1.0f * fade);
            }
        }
        s.velocity += 5.0f;
        if (--s.life <= 0) s.active = false;
    }
}

// 5.2 CreateForce: tres haces por frame que nacen a 500 de distancia, en una
// dirección al azar del hemisferio de arriba, y llegan al pecho en 17 frames.
void EmitForce(const float* center)
{
    for (int n = 0; n < 3; ++n) {
        for (Force& f : s_Forces) {
            if (f.active) continue;
            const float pitch = (float)(rand() % 90) * 3.14159265f / 180.0f;
            const float yaw = (float)(rand() % 360) * 3.14159265f / 180.0f;
            f.active = true;
            f.life = 17;
            f.blue = (float)(rand() % 128) / 255.0f + 0.5f;
            f.start[0] = center[0] + std::cos(yaw) * std::cos(pitch) * 500.0f;
            f.start[1] = center[1] + std::sin(yaw) * std::cos(pitch) * 500.0f;
            f.start[2] = center[2] + std::sin(pitch) * 500.0f + 120.0f;
            f.target[0] = center[0];
            f.target[1] = center[1];
            f.target[2] = center[2] + 100.0f;
            break;
        }
    }
}

void TickDeaths()
{
    const BYTE* base = (const BYTE*)(uintptr_t)CharactersClient;
    for (int i = 0; base && i < kMaxEntities; ++i) {
        DeathPush& d = s_Deaths[i];
        if (d.frames == 0) continue;
        BYTE* entity = (BYTE*)base + (size_t)i * CHARACTER_STRIDE;
        OBJECT& object = *AsObject(entity);
        if (!object.Live || AsCharacter(entity)->Dead == 0) { d.frames = 0; continue; }
        // 5.2 DeadCharacter: Dead < 15 -> Direction[1] -= Velocity; Velocity += 1.
        if (d.frames > 15 && d.speed > 0.0f) {
            d.speed -= d.brake;
            d.brake += 1.0f;
            if (d.speed > 0.0f) {
                object.Position[0] += d.dir[0] * d.speed;
                object.Position[1] += d.dir[1] * d.speed;
            }
        }
        // 5.2: Dead <= 30 y Nova -> 10 luces azules por frame en huesos al azar.
        if (d.nova && object.BoneMatrices) {
            void* model = (void*)(uintptr_t)(Models + object.Type * BMD_STRIDE);
            const int boneCount = AsModel(model)->NumBones;
            const float* bones = (const float*)object.BoneMatrices;
            for (int n = 0; n < 10 && boneCount > 0; ++n) {
                const int bone = rand() % (boneCount < 32 ? boneCount : 32);
                // La posición del hueso se arma a mano (columna de traslación
                // de su matriz por la escala, más la posición de la entidad).  BMD_TransformPosition
                // con traslación usa el origen que quedó en el modelo, que es
                // compartido por todas las entidades del mismo tipo: fuera del
                // render ese origen es el del último que se dibujó, y las luces
                // de todos los muertos caían sobre uno solo.
                const float* matrix = bones + 12 * bone;
                const float position[3] = { object.Scale * matrix[3] + object.Position[0],
                                            object.Scale * matrix[7] + object.Position[1],
                                            object.Scale * matrix[11] + object.Position[2] };
                AddGlow(position, 0.5f + (float)(rand() % 100) / 50.0f, 0.3f, 0.3f, 1.0f);
            }
        }
        --d.frames;
    }
}

void TickForces()
{
    // Emite para cada personaje que está cargando o soltando el Nova.
    const BYTE* base = (const BYTE*)(uintptr_t)CharactersClient;
    for (int i = 0; base && i < kMaxEntities; ++i) {
        const BYTE* entity = base + (size_t)i * CHARACTER_STRIDE;
        const OBJECT& object = *AsObject(entity);
        if (!object.Live || object.Type != 390) continue;
        const int action = (BYTE)object.CurrentAction;
        if (action != PLAYER_SKILL_HELL_BEGIN && action != PLAYER_SKILL_HELL_START) continue;
        EmitForce(object.Position);
        // DESVIACION: luz sobre el piso que crece con la carga.  La 5.2 no la
        // pide (allá el piso se aclara sólo por los sprites que se suman), pero
        // así la carga entra también en la iluminación dinámica.
        const int count = s_NovaCount[i];
        const float power = 0.3f + 0.07f * (float)count;
        AddLight098(object.Position, 0.3f * power, 0.3f * power, 1.0f * power, 2 + count / 3);
    }
    for (Force& f : s_Forces) {
        if (!f.active) continue;
        --f.life;
        // 5.2 MoveJoint BITMAP_JOINT_HEALING 8: arranca quieto y acelera 4 por
        // frame (recorre 2n(n+1) en n frames), en línea recta al pecho; en los
        // últimos 6 frames la luz cae a /1.8.
        const float dx = f.target[0] - f.start[0], dy = f.target[1] - f.start[1], dz = f.target[2] - f.start[2];
        const float total = std::sqrt(dx * dx + dy * dy + dz * dz);
        const int n = 17 - f.life;
        auto travelled = [total](int frames) {
            if (frames <= 0) return 0.0f;
            const float d = 2.0f * (float)frames * (float)(frames + 1);
            return d < total ? d : total;
        };
        const float head = travelled(n);
        const float tail = travelled(n - 3);          // 5.2: MaxTails = 3
        float light = 1.0f;
        for (int k = f.life; k < 5; ++k) light /= 1.8f;
        if (total > 0.0f) {
            // La cabeza (5.2: CreateSprite BITMAP_LIGHT de escala 1) y la cinta
            // fina (Scale 10) como sprites chicos sobre los tres tramos de cola.
            const float hp[3] = { f.start[0] + dx * head / total, f.start[1] + dy * head / total, f.start[2] + dz * head / total };
            Sprite(BITMAP_LIGHT, hp, 1.0f, 0.5f * light, 0.5f * light, f.blue * light);
            for (float d = head - 10.0f; d > tail; d -= 10.0f) {
                const float fade = light * (d - tail) / (head - tail);
                const float p[3] = { f.start[0] + dx * d / total, f.start[1] + dy * d / total, f.start[2] + dz * d / total };
                Sprite(BITMAP_LIGHT, p, 0.3f, 0.5f * fade, 0.5f * fade, f.blue * fade);
            }
        }
        if (f.life <= 0 || head >= total) f.active = false;
    }
}

void ReleaseNova(BYTE* caster)
{
    const int slot = EntitySlot(caster);
    const int count = (slot >= 0) ? s_NovaCount[slot] : 0;
    for (NovaRing& r : s_Rings) {
        if (r.active) continue;
        r.active = true;
        // 5.2: el anillo nace cuando la animación de soltar llega al golpe
        // (AttackTime 15) y emite mientras LifeTime > 44 - nivel: nivel + 1 frames.
        r.delay = 14;
        r.emitLeft = count + 1;
        r.center[0] = AsObject(caster)->Position[0];
        r.center[1] = AsObject(caster)->Position[1];
        r.center[2] = AsObject(caster)->Position[2] + 100.0f;
        break;
    }
}

} // namespace

// Webzen 0.99 lee las dos manos del héroe (CharacterMachine, wear slots 0 y 1)
// sea quien sea el que pega: es el sonido que oye el jugador.  Sección 4 =
// arcos, ballestas y flechas.
void SkillFx098_PlayHitSound(const void* object)
{
    bool missile = false;
    if (CharacterMachine) {
        const BYTE* cm = (const BYTE*)CharacterMachine;
        const int right = ItemBehaviorType(*(const short*)(cm + 536));
        const int left  = ItemBehaviorType(*(const short*)(cm + 604));
        missile = right >= 128 && right < 160 && left >= 128 && left < 160;
    }
    if (missile) PlayBuffer(SOUND098_MISSILE_HIT + rand() % 4, (OBJECT*)object, 0);
    else         PlayBuffer(SOUND098_MELEE_HIT + rand() % 5, (OBJECT*)object, 0);
}

void SkillFx098_OnAreaCast(BYTE* caster, int skill, int tileX, int tileY)
{
    if (!caster || (skill != SKILL098_DECAY && skill != SKILL098_ICE_STORM)) return;
    for (PendingCast& p : s_Pending) {
        if (p.active) continue;
        p.active = true;
        p.skill = skill;
        p.delay = 14;
        p.target[0] = ((float)tileX + 0.5f) * 100.0f;
        p.target[1] = ((float)tileY + 0.5f) * 100.0f;
        p.target[2] = RequestTerrainHeight(p.target[0], p.target[1]);
        p.angle = AsObject(caster)->Angle[2];
        break;
    }
    // Los demás jugadores animan el casteo (5.2 ReceiveMagicContinue: SetPlayerMagic).
    if (caster != (BYTE*)Hero) SetPlayerMagic(AsCharacter(caster));
}

void SkillFx098_OnDie(BYTE* entity, int skill, const BYTE* killer)
{
    const int slot = EntitySlot(entity);
    if (slot < 0) return;
    s_Deaths[slot].frames = 0;
    if (skill != SKILL098_NOVA && skill != SKILL098_COMBO) return;
    if (!killer || killer == entity) return;
    OBJECT& object = *AsObject(entity);
    const OBJECT& from = *AsObject(killer);
    const float dx = object.Position[0] - from.Position[0];
    const float dy = object.Position[1] - from.Position[1];
    const float length = std::sqrt(dx * dx + dy * dy);
    if (length < 1.0f) return;
    DeathPush& d = s_Deaths[slot];
    d.frames = 30;
    d.nova = (skill == SKILL098_NOVA);
    d.speed = (float)(rand() % 15) + 40.0f;
    d.brake = (float)(rand() % 5 + 10) * 0.1f;
    d.dir[0] = dx / length;
    d.dir[1] = dy / length;
    // 5.2: el muerto queda mirando al que lo mató.
    object.Angle[2] = CreateAngle(object.Position[0], object.Position[1], from.Position[0], from.Position[1]);
}

void SkillFx098_OnNovaPacket(BYTE* caster, int skill)
{
    if (!caster) return;
    const int slot = EntitySlot(caster);
    if (skill == SKILL098_NOVA_START) {
        // 5.2 ReceiveMagic: SetAction(HELL_BEGIN), sonido y contador a cero.
        SetAction(AsObject(caster), PLAYER_SKILL_HELL_BEGIN);
        if (slot >= 0) s_NovaCount[slot] = 0;
        PlayBuffer(SOUND098_NOVA1, nullptr, 0);
        return;
    }
    if (skill == SKILL098_NOVA) {
        SetAction(AsObject(caster), PLAYER_SKILL_HELL_START);
        if (caster == (BYTE*)Hero) {
            s_HeroCharging = false;
            MouseRButtonPush = 0;
            MouseRButton = 0;
        }
        ReleaseNova(caster);
        if (slot >= 0) s_NovaCount[slot] = 0;
    }
}

void SkillFx098_OnCombo(BYTE* caster)
{
    // 5.2 ReceiveMagic AT_SKILL_COMBO + CreateEffect MODEL_COMBO: 50 sobre el
    // personaje, sin rotación, todo aditivo y 20 frames de vida.
    if (!caster) return;
    PlayBuffer(SOUND098_COMBO, nullptr, 0);
    OBJECT& object = *AsObject(caster);
    for (ComboFx& f : s_Combos) {
        if (f.active) continue;
        float pos[3] = { object.Position[0], object.Position[1], object.Position[2] + 50.0f };
        f.model = SpawnEffectModel(MODEL_COMBO, pos, 0.0f);
        if (!f.model) return;
        f.model->Scale = 1.0f;
        f.active = true;
        f.life = 20;
        f.gravity = 0.1f;
        return;
    }
}

void SkillFx098_OnInfinityArrow(BYTE* caster)
{
    // 5.2 ReceiveMagic AT_SKILL_INFINITY_ARROW: CreateEffect(MODEL_INFINITY_ARROW, 0),
    // que a su vez crea las piezas 1..4.  La pieza 0 (arrowsre01) no tiene
    // mallas: en el 5.2 sólo marca el hueso 29, así que acá no hace falta.
    if (!caster) return;
    PlayBuffer(SOUND098_INFINITY_ARROW, nullptr, 0);
    SpawnInfinityPiece(caster, MODEL_INFINITY_ARROW1, 40, true, 1.0f, 1.0f, 1.0f);
    SpawnInfinityPiece(caster, MODEL_INFINITY_ARROW2, 40, true, 1.0f, 1.0f, 1.0f);
    SpawnInfinityPiece(caster, MODEL_INFINITY_ARROW3, 40, true, 1.0f, 1.0f, 1.0f);
    SpawnInfinityPiece(caster, MODEL_INFINITY_ARROW4, 15, false, 1.0f, 0.5f, 0.3f);
    // Los demás jugadores animan el casteo (5.2 ReceiveMagic: SetPlayerMagic).
    if (caster != (BYTE*)Hero) SetPlayerMagic(AsCharacter(caster));
}

void SkillFx098_OnNovaCount(int key, int count)
{
    const int index = Entity_FindById(key & 0x7FFF);
    if (index < 0 || index >= kMaxEntities) return;
    s_NovaCount[index] = (BYTE)(count < 0 ? 0 : (count > 12 ? 12 : count));
}

int SkillFx098_NovaCount(const BYTE* entity)
{
    const int slot = EntitySlot(entity);
    return slot >= 0 ? s_NovaCount[slot] : 0;
}

bool SkillFx098_HeroCharging() { return s_HeroCharging; }
void SkillFx098_SetHeroCharging(bool charging) { s_HeroCharging = charging; }

void SkillFx098_Tick()
{
    for (PendingCast& p : s_Pending) {
        if (!p.active || --p.delay > 0) continue;
        p.active = false;
        if (p.skill == SKILL098_DECAY) StartDecay(p.target);
        else StartIceStorm(p.target, p.angle);
    }
    TickMeteors();
    TickIce();
    TickNova();
    TickForces();
    TickDeaths();
    TickGlows();
    TickCombos();
    TickInfinity();
}

void SkillFx098_RenderCharacter(BYTE* entity)
{
    // 5.2 ZzzCharacter.cpp:5584: luces azules en los huesos pares mientras carga
    // o suelta, una más por nivel de carga.  Acá son sprites de un frame.
    if (!entity) return;
    OBJECT& object = *AsObject(entity);
    if (object.Type != 390) return;
    const int action = (BYTE)object.CurrentAction;
    if (action != PLAYER_SKILL_HELL_BEGIN && action != PLAYER_SKILL_HELL_START) return;
    if (!object.BoneMatrices) return;
    void* model = (void*)(uintptr_t)(Models + object.Type * BMD_STRIDE);
    const int boneCount = AsModel(model)->NumBones;
    const float* bones = (const float*)object.BoneMatrices;
    const int count = SkillFx098_NovaCount(entity);
    // 5.2: nivel + 1 partículas por hueso (BITMAP_LIGHT subtipo 6), que viven 2
    // frames y nacen con escala al azar entre la mitad y el total.  Como se
    // suman, el brillo del cuerpo crece con cada nivel de carga hasta estallar.
    // Acá son sprites de un frame: van el doble para igualar las que hay vivas.
    const int copies = 2 * (count + 1);
    const float glow = 1.3f + (float)count * 0.08f;
    float offset[3] = { 0.0f, 0.0f, 0.0f };
    for (int bone = 0; bone < 40 && bone < boneCount; bone += 2) {
        float position[3];
        BMD_TransformPosition(model, (float*)(bones + 12 * bone), offset, position, 1);
        for (int j = 0; j < copies; ++j)
            Sprite(BITMAP_LIGHT, position, glow * (float)(rand() % 50 + 50) * 0.01f, 0.3f, 0.3f, 1.0f, (float)(rand() % 360));
    }
}

void SkillFx098_Clear()
{
    for (IcePiece& p : s_Ice) {
        if (p.active) KillModel(p.model);
        p.active = false;
    }
    for (PendingCast& p : s_Pending) p.active = false;
    for (Meteor& m : s_Meteors) m.active = false;
    for (Spark& s : s_Sparks) s.active = false;
    for (NovaRing& r : s_Rings) r.active = false;
    for (Force& f : s_Forces) f.active = false;
    for (DeathPush& d : s_Deaths) d.frames = 0;
    for (Glow& glow : s_Glows) glow.active = false;
    for (ComboFx& f : s_Combos) {
        if (f.active) KillModel(f.model, MODEL_COMBO);
        f.active = false;
    }
    for (InfinityFx& f : s_Infinity) {
        if (f.active) KillModel(f.model, f.type);
        f.active = false;
    }
    for (BYTE& c : s_NovaCount) c = 0;
    s_HeroCharging = false;
}

#endif
