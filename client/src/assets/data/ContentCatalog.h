#pragma once
// ContentCatalog.h — definiciones de contenido que manda el server (0.97.20).
//
// DESVIACION: en el 0.97k las definiciones de items vivían en item.bmd y las
// de los "customs" en ClientInfo.bmd del DLL.  Acá el server es la autoridad:
// manda la tabla completa de items, monstruos y fog por mapa antes de la
// respuesta del login (F3/E7..EA, ver Net/Protocol/GameServerProtocol.h).
// Desde la 0.98 el catálogo es la única fuente de la tabla de items y de la de
// skills: el cliente ya no carga item.bmd ni skill.bmd, sólo resuelve los
// assets locales.

#include "platform/PlatformHeaders.h"
#include "game/item/ItemDefines.h"
#include "net/Protocol/GameServerProtocol.h"
#include <string>
#include <vector>

struct CatalogItemPose
{
    float PositionX;
    float PositionY;
    float RotationX;
    float RotationY;
    float RotationZ;
    float Scale;
};

// Ala custom (CustomWing.txt del server): índice que viaja en el CharSet y
// constantes de defensa y daño.
struct CatalogWing
{
    BYTE Index;          // 0..6
    WORD DefenseConstA;
    WORD IncDamageConstA;
    WORD IncDamageConstB;
    WORD DecDamageConstA;
    WORD DecDamageConstB;
};

struct CatalogMonster
{
    bool  Present;
    BYTE  Kind;          // 0 NPC, 1 monstruo, 0xFF = el vanilla
    bool  Golden;
    float Scale;         // 0 = la vanilla
    int   Model;         // slot de modelo, -1 = el vanilla
    char  Name[32];
};

class CContentCatalog
{
public:
    // Paquetes del server.
    void ReceiveItems(const BYTE* msg, int size);      // F3/E7
    void ReceiveMonsters(const BYTE* msg, int size);   // F3/E8
    void ReceiveMapFog(const BYTE* msg, int size);     // F3/E9
    void ReceiveEffects(const BYTE* msg, int size);    // F3/EC
    void ReceivePets(const BYTE* msg, int size);       // F3/EE
    void ReceiveTooltips(const BYTE* msg, int size);   // F3/EF
    void ReceiveTexts(const BYTE* msg, int size);      // F3/F0
    void LanguageChanged();                            // el cliente cambió de idioma
    // F3/F3: se aplica apenas llega completa (no espera al F3/EA), porque el
    // server la vuelve a mandar sola cuando recarga las gates.
    void ReceiveGates(const BYTE* msg, int size);
    // F3/F4: igual que las gates, se aplica apenas llega completa.
    void ReceiveSkills(const BYTE* msg, int size);
    // F3/E4: requisitos de las quests; se aplica al llegar.
    void ReceiveQuests(const BYTE* msg, int size);
    // F3/F7: música por mapa (Map.toml del server); se aplica al llegar.
    void ReceiveMapMusic(const BYTE* msg, int size);
    // F3/F8 y F3/F9: apilado y precios fijos de los items; se aplican al llegar.
    void ReceiveItemStacks(const BYTE* msg, int size);
    void ReceiveItemValues(const BYTE* msg, int size);
    void ReceiveItemOptions(const BYTE* msg, int size);   // F3/FD
    void ReceiveCombatRates(const BYTE* msg, int size);   // F3/FE
    void ReceiveItemSets(const BYTE* msg, int size);      // F3/DE (0.99)
    // F3/F5: lista del menú M; se aplica al llegar.
    void ReceiveMoveList(const BYTE* msg, int size);

    // Caché del catálogo en disco (Cache/<ip>_<puerto>/<sección>.bin).
    // SetServer: al conectarse a un GameServer.  SendCacheList: F1:06 con lo
    // que hay guardado.  ReceiveSync: F3:F6, carga de disco lo que el server
    // no va a mandar.
    void SetServer(const char* ip, unsigned int port);

    // Nombre de la carpeta de un server en User/Cache ("<ip>_<puerto>").
    static std::string CacheId(const char* ip, unsigned int port);
    void SendCacheList();
    void ReceiveSignature(const BYTE* msg, int size);   // F3/FC, antes del F3/F6
    void ReceiveSync(const BYTE* msg, int size);   // F3/F6
    void ReceiveEnd(const BYTE* msg, int size);        // F3/EA: valida y publica

    // Al desconectar: las tablas de items y de skills quedan vacías.
    void Clear();

    bool IsLoaded() const { return m_Loaded; }

    // Nivel mínimo de la gate según el server (16 bits: Gate.bmd sólo guarda
    // un byte), o `fallback` si el server no mandó gates.
    int GetGateLevel(int index, int fallback) const;

    // Vanilla cuyo comportamiento hardcodeado usa el item (el propio si no
    // tiene columna Behavior).
    int GetItemBehavior(int type) const;
    // -1: no catalog entry; 0: the catalog explicitly grants no skill.
    int GetItemSkill(int type) const;

    // Slot de modelo para dibujar el item: type + 400 para los vanilla,
    // el slot dinámico o el del comportamiento para los agregados.
    int GetItemModel(int type) const;
    // true si el catálogo le da al item un modelo propio.
    bool HasOwnModel(int type) const;

    // Item que se dibuja con ese slot de modelo, o -1.
    int GetModelItemType(int model) const;
    // Mallas de un modelo propio que traen caras invertidas (hechas para
    // dibujarse de los dos lados).
    bool IsTwoSidedMesh(int model, int mesh) const;

    bool GetItemGlow(int type, float rgb[3]) const;
    const CatalogItemPose* GetItemPose(int type) const;

    const CatalogWing* GetItemWing(int type) const;
    // Porcentajes de daño de alas y helpers (F3:FE), o nullptr si el server no
    // los mandó (el tooltip usa entonces los del 0.97k).
    const Proto::CATALOG_COMBAT_RATES* GetCombatRates() const;
    // Item del ala custom con ese índice del CharSet (0..6), o -1.
    int GetWingItem(int index) const;

    // Piezas puestas en un personaje.  La entidad guarda el modelo del
    // vanilla que imita el item (la lógica decide por esos rangos); acá se
    // recuerda con qué modelo propio se dibuja cada pieza.  part: 0 casco,
    // 1 armadura, 2 pantalones, 3 guantes, 4 botas, 5 mano izq., 6 mano der.,
    // 7 alas, 8 helper.
    void SetEntityPart(const void* c, int part, int itemType);
    void ClearEntityParts(const void* c);
    // Lo mismo, crudo: el modelo lógico y el propio de una pieza (-1 = sin
    // modelo propio).  Lo usan las skins para cambiar el modelo que se
    // dibuja y después devolver el de la pieza puesta.
    void GetEntityPartModels(const void* c, int part, short& logic, short& own) const;
    void SetEntityPartModels(const void* c, int part, short logic, short own);
    // Modelo a dibujar para una pieza cuyo modelo lógico es `model`.
    int  EntityDrawModel(const void* c, int model) const;
    // Modelo propio del helper puesto (pet o montura), o -1.
    int  EntityHelperModel(const void* c) const;
    // Modelo vanilla que imita un modelo dinámico (para la lógica de brillo
    // por nivel y los efectos por tipo); el mismo si no es del catálogo.
    int  LogicModel(int model) const;

    // Efectos del item dibujado con `model` sobre la entidad `c`, en los huesos
    // que dejó el último render del modelo (g_BoneScratch).  Se llama desde
    // RenderLinkObject después de dibujar la pieza.
    void RunEquippedEffects(const void* c, int model, void* modelPtr) const;
    // Lo mismo para un item tirado en el suelo (`object` es el del suelo) o
    // dibujado en una grilla (inventario, baúl, tienda, trade).  Se llama
    // después del RenderPartObject del item.  En la grilla los sprites se
    // dibujan en el momento, con la cámara de esa pasada, y escalados con el
    // modelo (`scale`, la escala del objeto de la grilla).
    void RunGroundEffects(const void* object, int model, void* modelPtr) const;
    void RunInventoryEffects(int model, void* modelPtr, float scale) const;
    // Efectos de un modelo que no es un item (los skins de Content/skin): se
    // disparan igual que los del item, buscados por el modelo dibujado.
    void SetModelEffects(int model, const std::vector<Proto::CATALOG_EFFECT>& effects);

    // Wear slot (0..11) de un agregado sin comportamiento vanilla (columna
    // Slot de Item.txt), o -1.
    int GetItemSlot(int type) const;
    // 0.99: clase Dark Lord del ítem (0 = no lo usa; 1 = sí) y el liderazgo
    // base que pide, que no entran en ITEM_ATTRIBUTE.
    int GetItemRequireClassDL(int type) const;
    int GetItemRequireLeadership(int type) const;

    // Pet custom del item, o nullptr.  Para un bug, por su modelo.
    const Proto::CATALOG_PET* GetPet(int itemType) const;

    // Líneas propias del tooltip del item.
    int GetTooltipCount(int itemType) const;
    const Proto::CATALOG_TOOLTIP* GetTooltipLine(int itemType, int index) const;
    const Proto::CATALOG_PET* GetPetByModel(int model) const;

    const CatalogMonster* GetMonster(int index) const;
    // Nombre traducido de un monstruo o NPC, o nullptr si el server no lo mandó.
    char* GetMonsterText(int index) const;
    // Nombre de un item o de un skill para mostrar: el que mandó el server si
    // no entra en el campo de la tabla del 0.97k (29 y 31 bytes), si no el de
    // la tabla.  Nunca devuelve nullptr.
    const char* GetItemName(int type) const;
    const char* GetSkillName(int index) const;
    // Sólo el nombre largo que mandó el server, o nullptr: para los lugares que
    // leen la tabla con su propio cuidado y sólo lo reemplazan si existe.
    const char* GetLongItemName(int type) const;
    const char* GetLongSkillName(int index) const;
    // Nombre propio de un nivel del item ("Lorencia Portal Scroll" para el Town
    // Portal +1), o nullptr: entonces es el del item con su "+N".
    const char* GetItemLevelName(int type, int level) const;
    // Línea `line` (desde 0) del tooltip de ese nivel, o nullptr si no hay más.
    const char* GetItemLevelTooltip(int type, int level, int line) const;
    // Daño de un skill que mandó el server (F3/F4), o -1: entonces vale el
    // byte +0x21 de SkillAttribute (un server viejo que no lo manda).
    int GetSkillDamage(int index) const;
    // 0.99: liderazgo que pide el skill (0 = no pide).
    int GetSkillRequireLeadership(int index) const;

    // Niebla del mapa: colores de día y de noche (0..1).  false = sin fila.
    bool GetMapFog(int map, float day[3], float night[3]) const;

    // DLL MapFog: hay niebla si el server mandó alguna fila.  El color del
    // mapa mezcla día y noche según la hora local; los mapas sin fila usan los
    // colores por defecto del DLL.  Se recalcula al cambiar de mapa o cada 10 s.
    bool HasMapFog() const { return m_HasFog; }
    // Distancias de la niebla del server (2000..2700 si no las manda).
    void GetFogRange(int map, float& start, float& end) const;
    void GetFogColor(int map, float rgba[4]);

    // Modelo propio del cliente (no del catálogo) en un slot dinámico; una vez por
    // ruta.  -1 si no se pudo cargar.
    int LoadClientModel(const char* folder, const char* name) { return LoadModel(folder, name, -1); }
    // Una textura suelta del cliente (ventanas propias); una vez por ruta.
    int LoadClientTexture(const char* path) { return LoadTexture(path); }
    // Texturas de un modelo ya cargado, en la región del catálogo: para las
    // listas de carga que se pasan de su rango (ver AssetList_Load).
    void OpenClientModelTextures(int slot, const char* folder);

private:
    void Publish();
    void ApplyGates();
    void ApplySkills();
    void ApplyQuests();
    void ApplyMapMusic();
    void ApplyItemStacks();
    void ApplyItemValues();
    void ApplyItemOptions();
    void ApplyCombatRates();
    void ApplyItemSets();
    void ApplyMoveList();
    void ApplyItem(const BYTE* record, int recordSize);
    int  LoadModel(const char* folder, const char* name, int fixedSlot);
    int  LoadItemModel(int index, const char* folder, const char* name, int fixedSlot);
    int  LoadTexture(const char* path);

    bool m_Loaded = false;
    bool m_HasFog = false;
    int  m_FogMap = -1;
    DWORD m_FogTick = 0;
    float m_FogColor[4] = {};
    int  m_NextDynamicModel = 0;
    int  m_NextTexture = 0;
};

extern CContentCatalog gContentCatalog;

// Slot de modelo de un item: type + 400 para los vanilla (el `Type + 400` del
// binario), el del catálogo para los agregados.
inline int ItemModel(int type) { return gContentCatalog.GetItemModel(type); }

// Tipo con el que la lógica hardcodeada (rangos de arco, ballesta, flechas…)
// trata al item: el vanilla que imita un agregado.  -1 sigue siendo -1.
inline int ItemBehaviorType(int type) { return (type < 0) ? type : gContentCatalog.GetItemBehavior(type); }

// Modelo LÓGICO de un item puesto en un personaje: el del vanilla que imita un
// agregado (>= 512).  Es el que guarda la entidad, así la lógica que mira el
// tipo de arma, ala o helper por rangos de modelo sigue igual.  El modelo
// propio se dibuja aparte (SetEntityPart / EntityDrawModel).
inline int ItemEntityModel(int type)
{
    if (type < ITEM_MAX_VANILLA) return ItemModel(type);
    const int behavior = gContentCatalog.GetItemBehavior(type);
    return (behavior >= 0 && behavior < ITEM_MAX_VANILLA) ? ItemModel(behavior)
                                                          : GetItemSection(type) * ITEM_MAX_TYPE_VANILLA + ITEM_MODEL_BASE;
}
