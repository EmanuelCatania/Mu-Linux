#include "stdafx.h"
#include "game/core/RenderDerivedState.h"
#include "render/Entity_Render_3D.h"
#include "render/EquipmentVisuals.h"
#include "game/core/RenderSnapshots.h"
#include "game/entity/ClothPresentation.h"
#include "game/core/RenderFxSnapshots.h"
#include "game/core/SimulationPreparation.h"
#include "game/core/MapManager.h"
#include "scenes/ObjectRegistry.h"
#include <cmath>
#include <cstdint>

namespace {
float Blend(float a, float b, float alpha) {
    if (alpha <= 0.0f) return a;
    if (alpha >= 1.0f) return b;
    return a + (b - a) * alpha;
}
float BlendAngle(float a, float b, float alpha) {
    if (alpha <= 0.0f) return a;
    if (alpha >= 1.0f) return b;
    // Los objetos quietos no requieren dos fmod por ángulo en cada draw.
    // Sólo el intervalo ya normalizado conserva exactamente el resultado;
    // los demás valores siguen el camino general (incluidos 360 y negativos).
    if (a==b && a>=0 && a<360 && std::isfinite(alpha)) return a+0.0f;
    // DESVIACION: fmod es identidad dentro de (-360, 360); evitar la
    // llamada sin alterar bordes, ceros con signo ni valores no finitos.
    float delta = b - a;
    if (!(delta > -360.0f && delta < 360.0f)) delta = std::fmod(delta, 360.0f);
    if (delta > 180.0f) delta -= 360.0f;
    if (delta < -180.0f) delta += 360.0f;
    float result = a + delta * alpha;
    if (!(result > -360.0f && result < 360.0f)) result = std::fmod(result, 360.0f);
    if (result < 0.0f) result += 360.0f;
    return result;
}
struct Sample {
    RenderPose pose;
    std::uint64_t generation = 0;
    std::uintptr_t owner = 0;
    int key = 0, type = 0, detail = 0;
    bool live = false;
    int teleport = 0;
};
struct Track {
    Sample previous, current;
    bool published = false, continuous = false;
};
Track characters[401], parts[401][11], items[1000], points[100];
// Objetos de escena con sus pistas en listas paralelas.  Se vuelven a armar
// sólo cuando cambia SceneObjects::Version() (se crea o se libera un objeto):
// en un mapa quieto la captura no toca ningún hash.  Antes cada captura
// buscaba cada objeto en un unordered_map y después barría los borrados, y
// Noria tiene ~9400 objetos (idea del port de Android 0.97k-mobile).
std::vector<const void*> objectNodes;
std::vector<std::uint64_t> objectGenerations;
std::vector<Track> objectTracks;
std::unordered_map<const void*,std::size_t> objectIndex;
std::uint64_t objectVersion = ~0ull;
std::vector<const void*> movingObjects;
std::uint64_t characterGeneration[401] = {}, itemGeneration[1000] = {}, pointGeneration[100] = {};
// El slot estaba libre y sus pistas muertas en la última captura (ver Capture).
bool characterIdle[401] = {}, itemIdle[1000] = {}, pointIdle[100] = {};
int scene = -1, world = -1;
RenderCameraPair camera;
bool cameraPublished=false, cameraLive=false;
const void* cameraOwner=nullptr;

bool SameCameraMode(const RenderCameraPose& a, const RenderCameraPose& b) {
    return a.mode==b.mode && !memcmp(a.viewport,b.viewport,sizeof(a.viewport));
}
void CaptureCamera(bool begin, bool sameScene) {
    RenderCameraPose pose;
    const bool live=Simulation_ReadCameraPose(pose);
    const void* owner=SceneFlag==5 ? Hero : nullptr;
    if (begin) {
        camera.continuous=sameScene && cameraPublished && cameraLive && live && cameraOwner==owner &&
            SameCameraMode(camera.current,pose);
        camera.previous=pose;
    } else {
        camera.continuous=camera.continuous && sameScene && cameraLive && live && cameraOwner==owner &&
            SameCameraMode(camera.previous,pose);
        camera.current=pose;
        cameraPublished=true;
    }
    cameraLive=live; cameraOwner=owner;
}

bool SamePose(const RenderPose& a, const RenderPose& b) {
    return !memcmp(a.position,b.position,sizeof(a.position)) && !memcmp(a.angle,b.angle,sizeof(a.angle)) &&
           !memcmp(a.headAngle,b.headAngle,sizeof(a.headAngle)) && a.animationFrame==b.animationFrame &&
           a.priorAnimationFrame==b.priorAnimationFrame && a.action==b.action && a.priorAction==b.priorAction &&
           a.scale==b.scale && a.alpha==b.alpha;
}
bool SameIdentity(const Sample& a, const Sample& b) {
    return a.live && b.live && a.generation == b.generation && a.owner == b.owner &&
           a.key == b.key && a.type == b.type && a.detail == b.detail;
}
// OBJECT::Teleport: 1 desvaneciendo, 2 oculto, 3 terminado. El 3 queda puesto
// tras CreateTeleportEnd y los skills de guerrero (igual que en el original), así
// que sólo el cambio de estado o el fundido cortan la interpolación.
bool TeleportStable(int state) { return state != 1 && state != 2; }
bool Same(const Sample& a, const Sample& b) {
    return SameIdentity(a, b) && a.teleport == b.teleport && TeleportStable(b.teleport);
}
// Un slot vacío que sigue vacío: el contenido de una muestra muerta no se lee
// nunca (Read y Same exigen live), así que no hace falta copiarla.  Son la
// mayoría de los ~6000 slots y se recorren dos veces por tick.
bool StillDead(const Track& track, const Sample& sample) {
    return !sample.live && track.published && !track.previous.live && !track.current.live;
}
void Begin(Track& track, const Sample& sample, bool sameScene) {
    if (StillDead(track, sample)) { track.continuous = false; return; }
    track.continuous = sameScene && track.published && Same(track.current, sample);
    track.previous = sample;
}
void End(Track& track, const Sample& sample, bool sameScene) {
    if (StillDead(track, sample)) { track.continuous = false; return; }
    track.continuous = track.continuous && sameScene && Same(track.previous, sample);
    track.current = sample;
    track.published = true;
}
CHARACTER* Character(int slot) {
    if (slot == 400) return (CHARACTER*)CharacterView;
    return CharactersClient ? ((CHARACTER*)CharactersClient) + slot : nullptr;
}
int CharacterSlot(const void* entity) {
    if (entity == CharacterView) return 400;
    const std::uintptr_t address = (std::uintptr_t)entity, base = (std::uintptr_t)CharactersClient;
    if (!base || address < base || address - base >= 400 * sizeof(CHARACTER)) return -1;
    const std::uintptr_t offset = address - base;
    return offset % sizeof(CHARACTER) == 0 ? (int)(offset / sizeof(CHARACTER)) : -1;
}
Sample ObjectSample(const OBJECT& object) {
    Sample sample;
    sample.live = object.Live != 0;
    if (!sample.live) return sample; // El payload de un slot libre puede no estar inicializado.
    sample.type = object.Type;
    sample.teleport = object.Teleport;
    memcpy(sample.pose.position, object.Position, sizeof(sample.pose.position));
    memcpy(sample.pose.angle, object.Angle, sizeof(sample.pose.angle));
    memcpy(sample.pose.headAngle, object.HeadAngle, sizeof(sample.pose.headAngle));
    sample.pose.animationFrame = object.AnimationFrame;
    sample.pose.priorAnimationFrame = object.PriorAnimationFrame;
    sample.pose.action = object.CurrentAction;
    sample.pose.priorAction = object.PriorAction;
    sample.pose.scale = object.Scale;
    sample.pose.alpha = object.Alpha;
    return sample;
}
Sample CharacterSample(int slot) {
    CHARACTER* character = Character(slot);
    if (!character) return {};
    Sample sample = ObjectSample(character->Object);
    sample.owner = (std::uintptr_t)character;
    sample.generation = characterGeneration[slot];
    if (sample.live) sample.key = character->Key;
    return sample;
}
PART_t* Part(CHARACTER& c, int part) {
    if (part < 6) return &c.BodyPart[part];
    if (part < 8) return &c.Weapon[part - 6];
    if (part == 8) return &c.Wing;
    if (part == 9) return &c.Helper;
    return &c.Flag;
}
// character: la muestra del personaje (CharacterSample), que Capture arma una
// sola vez por slot en lugar de una por pieza.
Sample PartSample(int slot, int index, const Sample& character_sample) {
    Sample sample = character_sample;
    CHARACTER* character = Character(slot);
    if (!character || !sample.live) return sample;
    const PART_t& part = *Part(*character, index);
    sample.live = part.Type != -1;
    if (!sample.live) return sample;
    sample.type = part.Type;
    // Cambiar nivel/opción/hueso sustituye la pieza aunque conserve el modelo.
    sample.detail = part.Level | (part.Option1 << 8) | (part.LinkBone << 16);
    sample.pose = {};
    sample.pose.animationFrame = part.AnimationFrame;
    sample.pose.priorAnimationFrame = part.PriorAnimationFrame;
    sample.pose.action = part.CurrentAction;
    sample.pose.priorAction = part.PriorAction;
    return sample;
}
Sample ItemSample(int slot) {
    Sample sample = ObjectSample(*(OBJECT*)(Items + slot * GROUND_ITEM_STRIDE + 72));
    sample.owner = (std::uintptr_t)Items;
    sample.generation = itemGeneration[slot];
    return sample;
}
Sample PointSample(int slot) {
    const DamagePoint& point = DAT_07c80110[slot];
    Sample sample;
    sample.live = point.Active != 0;
    if (!sample.live) return sample;
    sample.generation = pointGeneration[slot];
    sample.key = point.Value;
    memcpy(sample.pose.position, point.Position, sizeof(sample.pose.position));
    sample.pose.scale = point.Scale;
    sample.pose.alpha = point.LifeTime * 0.40000001f;
    return sample;
}
// Los objetos que siguen vivos conservan su pista (la interpolación no se
// corta); los nuevos arrancan vacíos y los liberados se descartan.  Al cambiar
// de escena o de mapa todas arrancan vacías.
void RebuildObjectCache(bool sameScene) {
    const auto& live = SceneObjects::Generations();   // mismas claves que LiveNodes()
    std::vector<const void*> nodes;
    std::vector<std::uint64_t> generations;
    std::vector<Track> tracks;
    std::unordered_map<const void*,std::size_t> index;
    nodes.reserve(live.size()); generations.reserve(live.size()); tracks.reserve(live.size());
    index.reserve(live.size());
    for (const auto& entry : live) {
        const auto old = sameScene ? objectIndex.find(entry.first) : objectIndex.end();
        index.emplace(entry.first, nodes.size());
        nodes.push_back(entry.first);
        generations.push_back(entry.second);
        if (old != objectIndex.end()) tracks.push_back(objectTracks[old->second]);
        else tracks.emplace_back();
    }
    objectNodes.swap(nodes);
    objectGenerations.swap(generations);
    objectTracks.swap(tracks);
    objectIndex.swap(index);
    objectVersion = SceneObjects::Version();
}
void Capture(bool begin) {
    const bool sameScene = scene == SceneFlag && world == gMapManager.GetCurrentMap();
    CaptureCamera(begin,sameScene);
    if (!sameScene || objectVersion != SceneObjects::Version()) RebuildObjectCache(sameScene);
    if (!begin) movingObjects.clear();
    for (std::size_t i = 0; i < objectNodes.size(); ++i) {
        const void *node=objectNodes[i];
        Sample sample=ObjectSample(*(const OBJECT *)node);
        sample.owner=(std::uintptr_t)node; sample.generation=objectGenerations[i];
        Track& track=objectTracks[i];
        if (begin) { Begin(track,sample,sameScene); continue; }
        End(track,sample,sameScene);
        if (!track.continuous || !SamePose(track.previous.pose,track.current.pose)) movingObjects.push_back(node);
    }
    // Un slot libre cuyas pistas ya quedaron muertas no cambia nada: Begin y End
    // saldrían por StillDead.  Se salta sin armar las 12 muestras del personaje
    // (son ~6000 slots, dos veces por tick, y casi todos están libres).
    for (int slot = 0; slot < 401; ++slot) {
        const CHARACTER* live = Character(slot);
        if (characterIdle[slot] && !(live && live->Object.Live)) continue;
        const Sample character = CharacterSample(slot);
        bool idle = StillDead(characters[slot], character);
        if (begin) Begin(characters[slot], character, sameScene);
        else End(characters[slot], character, sameScene);
        for (int part = 0; part < 11; ++part) {
            const Sample sample = PartSample(slot, part, character);
            idle = idle && StillDead(parts[slot][part], sample);
            if (begin) Begin(parts[slot][part], sample, sameScene);
            else End(parts[slot][part], sample, sameScene);
        }
        characterIdle[slot] = idle;
    }
    for (int slot = 0; slot < 1000; ++slot) {
        if (itemIdle[slot] && !((const OBJECT*)(Items + slot * GROUND_ITEM_STRIDE + 72))->Live) continue;
        const Sample sample = ItemSample(slot);
        itemIdle[slot] = StillDead(items[slot], sample);
        if (begin) Begin(items[slot], sample, sameScene);
        else End(items[slot], sample, sameScene);
    }
    for (int slot = 0; slot < 100; ++slot) {
        if (pointIdle[slot] && !DAT_07c80110[slot].Active) continue;
        const Sample sample = PointSample(slot);
        pointIdle[slot] = StillDead(points[slot], sample);
        if (begin) Begin(points[slot], sample, sameScene);
        else End(points[slot], sample, sameScene);
    }
    scene = SceneFlag; world = gMapManager.GetCurrentMap();
}
bool Read(const Track& track, const Sample& live, RenderPosePair& out) {
    if (!live.live) return false;
    out.previous = live.pose;
    out.current = live.pose;
    out.continuous = false;
    if (!track.published || scene != SceneFlag || world != gMapManager.GetCurrentMap() ||
        !SameIdentity(track.current, live)) return true;
    out.previous = track.previous.pose;
    out.current = track.current.pose;
    out.continuous = track.continuous && TeleportStable(live.teleport);
    return true;
}
void LimitDisplacement(RenderPosePair& pair, float maximum) {
    float square = 0.0f;
    for (int axis = 0; axis < 3; ++axis) {
        const float delta = pair.current.position[axis] - pair.previous.position[axis];
        square += delta * delta;
    }
    pair.continuous = pair.continuous && maximum >= 0.0f && square <= maximum * maximum;
}
}

float RenderSnapshots_Alpha(int remainder) {
    return remainder <= 0 ? 0.0f : remainder >= 40 ? 1.0f : remainder / 40.0f;
}
RenderPose RenderSnapshots_Interpolate(const RenderPosePair& pair, float alpha) {
    if (!pair.continuous || alpha >= 1.0f) return pair.current;
    RenderPose pose = pair.current;
    if (alpha < 0.0f) alpha = 0.0f;
    for (int axis = 0; axis < 3; ++axis) {
        pose.position[axis] = Blend(pair.previous.position[axis], pair.current.position[axis], alpha);
        pose.angle[axis] = BlendAngle(pair.previous.angle[axis], pair.current.angle[axis], alpha);
        pose.headAngle[axis] = BlendAngle(pair.previous.headAngle[axis], pair.current.headAngle[axis], alpha);
    }
    const bool sameAction = pair.previous.action == pose.action && pair.previous.priorAction == pose.priorAction;
    if (sameAction && pose.animationFrame >= pair.previous.animationFrame &&
        pose.priorAnimationFrame >= pair.previous.priorAnimationFrame) {
        pose.animationFrame = Blend(pair.previous.animationFrame, pose.animationFrame, alpha);
        // IDA: BMD__PlayAnimation (0x00440AA0) cambia PriorFrame al cruzar
        // una clave entera; BMD_Animation lo trunca para indexar esa clave.
        // DESVIACION: elegir el índice de la pareja correspondiente al frame
        // visual, sin interpolarlo como un contador continuo.
        pose.priorAnimationFrame = (int)pose.animationFrame == (int)pair.previous.animationFrame ?
            pair.previous.priorAnimationFrame : pair.current.priorAnimationFrame;
    }
    pose.scale = Blend(pair.previous.scale, pose.scale, alpha);
    pose.alpha = Blend(pair.previous.alpha, pose.alpha, alpha);
    return pose;
}
void RenderSnapshots_BeginStep() { ClothPresentation_BeginStep(); Capture(true); RenderFxSnapshots_BeginStep(); }
void RenderSnapshots_EndStep() { Capture(false); RenderFxSnapshots_EndStep(); }
// DESVIACION: generaciones externas identifican reuso incluso dentro del mismo
// paso, sin ampliar CHARACTER, PART_t, ITEM_t ni los pools del binario.
void RenderSnapshots_NewCharacter(const void* entity) {
    RenderDerivedState_Forget(entity);
    Equipment_Invalidate(entity);
    MoltSilhouette_Invalidate(entity);
    const int slot = CharacterSlot(entity);
    if (slot >= 0) ++characterGeneration[slot];
}
void RenderSnapshots_NewItem(int slot) {
    if (slot<0 || slot>=1000) return;
    RenderDerivedState_Forget((BYTE *)Items+slot*GROUND_ITEM_STRIDE+72);
    ++itemGeneration[slot];
}
void RenderSnapshots_NewDamagePoint(int slot) { if (slot >= 0 && slot < 100) ++pointGeneration[slot]; }
bool RenderSnapshots_Character(int slot, float maximum, RenderPosePair& out) {
    if (slot < 0 || slot >= 401 || !Read(characters[slot], CharacterSample(slot), out)) return false;
    LimitDisplacement(out, maximum);
    return true;
}
bool RenderSnapshots_Part(int slot, int part, float maximum, RenderPosePair& out) {
    if (slot < 0 || slot >= 401 || part < 0 || part >= 11 || !Read(parts[slot][part], PartSample(slot, part, CharacterSample(slot)), out))
        return false;
    RenderPosePair owner;
    if (!RenderSnapshots_Character(slot, maximum, owner)) return false;
    // Una pieza tampoco mezcla animación si su propietario saltó de posición.
    out.continuous = out.continuous && owner.continuous;
    return true;
}
bool RenderSnapshots_Item(int slot, float maximum, RenderPosePair& out) {
    if (slot < 0 || slot >= 1000 || !Read(items[slot], ItemSample(slot), out)) return false;
    LimitDisplacement(out, maximum);
    return true;
}
bool RenderSnapshots_DamagePoint(int slot, RenderPosePair& out) {
    return slot >= 0 && slot < 100 && Read(points[slot], PointSample(slot), out);
}

// DESVIACION: publicar cámara previa/actual sin aplicarla al render todavía.
bool RenderSnapshots_Camera(float maximum, RenderCameraPair& out) {
    RenderCameraPose live;
    if (!Simulation_ReadCameraPose(live)) return false;
    out.previous=out.current=live; out.continuous=false;
    if (!cameraPublished || !cameraLive || scene!=SceneFlag ||
        world!=gMapManager.GetCurrentMap() || !SameCameraMode(camera.current,live)) return true;
    out=camera;
    float square=0;
    for (int axis=0;axis<3;++axis) {
        const float delta=out.current.position[axis]-out.previous.position[axis];
        square+=delta*delta;
    }
    out.continuous=out.continuous && maximum>=0 && square<=maximum*maximum;
    // Un respawn/teleport del seguido corta también la pareja de cámara.
    if (SceneFlag==5) {
        RenderPosePair followed;
        const int slot=CharacterSlot(Hero);
        out.continuous=out.continuous && cameraOwner==Hero &&
            RenderSnapshots_Character(slot,maximum,followed) && followed.continuous;
    }
    return true;
}

const std::vector<const void*>& RenderSnapshots_MovingObjects() { return movingObjects; }
// Los nodos de CreateObject pueden liberarse entre pasos: validar antes de leer.
bool RenderSnapshots_Object(const void* node, float maximum, RenderPosePair& out) {
    if (!SceneObjects::Contains(node)) return false;
    Sample live=ObjectSample(*(const OBJECT *)node);
    live.owner=(std::uintptr_t)node; live.generation=SceneObjects::Generation(node);
    const auto found=objectIndex.find(node);
    static const Track empty;
    if (!Read(found!=objectIndex.end() ? objectTracks[found->second] : empty,live,out)) return false;
    LimitDisplacement(out,maximum);
    return true;
}
