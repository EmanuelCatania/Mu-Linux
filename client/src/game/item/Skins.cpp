#include "stdafx.h"
#include "game/core/CharacterClass.h"
#include "game/item/Skins.h"
#include "game/item/ItemGlow.h"
#include "game/item/ItemDefines.h"
#include "game/entity/EntityTypes.h"
#include "assets/data/ContentCatalog.h"
#include "assets/data/TomlLines.h"
#include "assets/text/ClientText.h"
#include "app/config/UserSettings.h"
#include "net/Network.h"
#include "platform/Text.h"
#include "globals.h"
#include "functions.h"

#include <cstring>
#include <map>
#include <algorithm>
#include <vector>

extern "C" void DbgLogPublic(const char* msg);

namespace Skins {

namespace {

constexpr int kEntities = 400;           // CharactersClient
constexpr int kBodyParts = 5;            // BodyPart[1..5]: casco .. botas
// Las partes de ContentCatalog (SetEntityPart): 0..4 el cuerpo, 5 y 6 las
// manos (Weapon[0], Weapon[1]), 7 las alas, 8 el helper.
constexpr int kWeaponPart = 5;
constexpr int kWingPart = 7;
constexpr int kHelperPart = 8;
constexpr int kParts = 9;

// Las categorías de arma de un skin.toml ("weapon = ..."): la sección del
// item, salvo los arcos, que separan arcos de ballestas y no cuentan las
// flechas (4/7) ni las saetas (4/15).
enum WeaponCategory { WeaponNone = -1, WeaponSword, WeaponAxe, WeaponMace, WeaponSpear, WeaponBow,
                      WeaponCrossbow, WeaponStaff, WeaponShield };
const char* const kWeaponCategories[] = { "sword", "axe", "mace", "spear", "bow", "crossbow", "staff", "shield" };

// Lo que la entidad tiene puesto de verdad, para devolverlo al sacar la skin.
struct Base {
    struct Piece { short type; BYTE level, option1, glow; };
    Piece body[kBodyParts];
    short logic[kParts];
    short own[kParts];
    short head;                          // BodyPart[0]: la cabeza de la clase
    BYTE weaponLevel[2];                 // Weapon[0..1].Level
    BYTE weaponOption[2];                // Weapon[0..1].Option1
    BYTE weaponGlow[2];                  // Weapon[0..1].Glow
};

struct Slot {
    int depth = 0;                       // WriteScope anidados
    bool applied = false;
    Base base{};
};

// Un skin de Content/skin/<clave>/skin.toml.  El .toml se lee la primera vez
// que se pide; los modelos aparte (ver Content).
struct ContentSkin {
    bool tried = false;
    bool loaded = false;
    int kind = KindNone;
    std::string name[3];                 // Eng, Spn, Por
    std::string files[kBodyParts];       // set
    std::string modelFile;               // alas, pet y arma
    int models[kBodyParts] = { -1, -1, -1, -1, -1 };
    int model = -1;
    int category = WeaponNone;           // arma
    int mounts = 0;                      // pet: monturas que reemplaza (bit 0 Uniria, bit 1 Dinorant)
    int helpers = 0;                     // pet volador: a quién reemplaza (bit 0 Angel, bit 1 Imp); 0 = a los dos
    bool ground = false;                 // pet: camina por el piso (movement = "ground")
    int walk = 1;                        // pet terrestre: acción al caminar (walk = N)
    std::vector<Proto::CATALOG_EFFECT> effects;   // [[effect]]: sprites en huesos del modelo
};

std::vector<Entry> s_List;
std::map<int, Proto::PMSG_SKIN_LOOK> s_Looks;   // por índice de red
Slot s_Slots[kEntities];
std::map<std::string, ContentSkin> s_Content;
bool s_HasSetBonus = false;
int s_SetBonusRate = 0;
int s_SetBonusDefense = 0;

int EntityIndex(const void* c)
{
    const std::uintptr_t base = CharactersClient;
    const std::uintptr_t ptr = (std::uintptr_t)c;
    if (!base || ptr < base) return -1;
    const std::uintptr_t off = ptr - base;
    if (off % CHARACTER_STRIDE != 0 || off / CHARACTER_STRIDE >= (std::uintptr_t)kEntities) return -1;
    return (int)(off / CHARACTER_STRIDE);
}

CHARACTER* EntityAt(int index)
{
    return AsCharacter((char*)(std::uintptr_t)CharactersClient + (size_t)index * CHARACTER_STRIDE);
}

std::string KeyOf(const char (&text)[Proto::SKIN_KEY_SIZE])
{
    return std::string(text, strnlen(text, sizeof(text)));
}

bool ValidKey(const std::string& key)
{
    if (key.empty() || key.size() >= (size_t)Proto::SKIN_KEY_SIZE) return false;
    for (char c : key)
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-')) return false;
    return true;
}

int Language()
{
    const int lang = gUserSettings.GetLanguage();
    return (lang >= 0 && lang < 3) ? lang : 0;
}

// [[effect]] de un skin.toml: un sprite (textura vanilla `bitmap`) en cada
// hueso de `bones`, con `color` y `scale`, puesto y en la grilla.  Las líneas
// de la misma tabla comparten `entry`.
void ParseEffect(ContentSkin& skin, const TomlLines::Line& line)
{
    if (skin.effects.empty() || line.entry != (int)skin.effects.back().Reserved) {
        Proto::CATALOG_EFFECT effect = {};
        effect.On = Proto::CATALOG_EFFECT_ON_EQUIPPED | Proto::CATALOG_EFFECT_ON_INVENTORY;
        effect.Type = Proto::CATALOG_EFFECT_SPRITE;
        effect.Bitmap = 0xFFFF;
        effect.Chance = 1;
        effect.Color[0] = effect.Color[1] = effect.Color[2] = 1.0f;
        effect.Scale = 1.0f;
        effect.Reserved = (std::uint8_t)line.entry;   // sólo para agrupar; se limpia abajo
        skin.effects.push_back(effect);
    }
    Proto::CATALOG_EFFECT& effect = skin.effects.back();
    std::vector<std::string> items;
    int number = 0;
    float real = 0.0f;
    if (line.key == "bitmap" && TomlLines::ParseInt(line.value, number)) effect.Bitmap = (std::uint16_t)number;
    else if (line.key == "scale" && TomlLines::ParseFloat(line.value, real)) effect.Scale = real;
    else if (line.key == "bones" && TomlLines::SplitArray(line.value, items)) {
        effect.BoneCount = 0;
        for (const std::string& item : items)
            if (effect.BoneCount < Proto::CATALOG_EFFECT_MAX_BONES && TomlLines::ParseInt(item, number))
                effect.Bones[effect.BoneCount++] = (std::uint8_t)number;
    }
    else if (line.key == "color" && TomlLines::SplitArray(line.value, items) && items.size() == 3) {
        for (int n = 0; n < 3; n++)
            if (TomlLines::ParseFloat(items[n], real)) effect.Color[n] = real;
    }
}

// `load` carga los modelos.  Sólo desde la red o la simulación, nunca desde el
// dibujo: con el render desacoplado (game/core/RenderDerivedState.cpp) el
// arreglo de modelos se guarda antes de dibujar y se restaura después, así que
// un modelo cargado mientras se dibuja queda vacío al terminar el frame.
const ContentSkin& Content(const std::string& key, bool load)
{
    ContentSkin& skin = s_Content[key];
    if (!ValidKey(key)) return skin;
    if (skin.tried) {
        if (load && !skin.loaded) {
            skin.loaded = true;
            const std::string folder = "Skin\\" + key + "\\";
            if (skin.kind != KindSet && !skin.modelFile.empty()) {
                skin.model = gContentCatalog.LoadClientModel(folder.c_str(), skin.modelFile.c_str());
                gContentCatalog.SetModelEffects(skin.model, skin.effects);
            }
            for (int n = 0; n < kBodyParts && skin.kind == KindSet; n++)
                if (!skin.files[n].empty()) skin.models[n] = gContentCatalog.LoadClientModel(folder.c_str(), skin.files[n].c_str());
        }
        return skin;
    }
    skin.tried = true;

    const std::string path = "Content/skin/" + key + "/skin.toml";
    std::vector<TomlLines::Line> lines;
    if (!TomlLines::Read(path.c_str(), lines)) {
        DbgLogPublic(("Skins: no se encontró " + path).c_str());
        return skin;
    }
    std::string kind;
    static const char* const kPieces[kBodyParts] = { "helm", "armor", "pants", "gloves", "boots" };
    for (const TomlLines::Line& line : lines) {
        if (line.section == "effect") {
            ParseEffect(skin, line);
            continue;
        }
        if (line.section.empty() && line.key == "walk") {
            TomlLines::ParseInt(line.value, skin.walk);
            continue;
        }
        std::string value;
        if (!line.section.empty() || !TomlLines::ParseString(line.value, value)) continue;
        if (line.key == "kind") kind = value;
        else if (line.key == "name") skin.name[0] = value;
        else if (line.key == "name_spn") skin.name[1] = value;
        else if (line.key == "name_por") skin.name[2] = value;
        else if (line.key == "model") skin.modelFile = value;
        else if (line.key == "movement") skin.ground = (value == "ground");
        else if (line.key == "mount") {
            // mount = "uniria", "dinorant" o las dos separadas por coma.
            if (value.find("uniria") != std::string::npos) skin.mounts |= 1;
            if (value.find("dinorant") != std::string::npos) skin.mounts |= 2;
        }
        else if (line.key == "pet") {
            // pet = "angel", "imp" o los dos separados por coma.
            if (value.find("angel") != std::string::npos) skin.helpers |= 1;
            if (value.find("imp") != std::string::npos) skin.helpers |= 2;
        }
        else if (line.key == "weapon") {
            for (int n = 0; n < (int)(sizeof(kWeaponCategories) / sizeof(kWeaponCategories[0])); n++)
                if (value == kWeaponCategories[n]) skin.category = n;
        }
        else for (int n = 0; n < kBodyParts; n++) if (line.key == kPieces[n]) skin.files[n] = value;
    }
    skin.kind = (kind == "wings") ? KindWings : (kind == "pet") ? KindPet : (kind == "weapon") ? KindWeapon : KindSet;
    for (Proto::CATALOG_EFFECT& effect : skin.effects) effect.Reserved = 0;
    if (load) return Content(key, true);
    return skin;
}

// La cabeza (el pelo) que se ve con ese casco: SetCharacterScale (0x45C050)
// la pone en BodyPart[0] sólo con los cascos que dejan ver la cara.
short HeadForHelm(const CHARACTER* c, short helm)
{
    if (helm == 0x270 || helm == 0x272 || (helm > 0x279 && helm < 0x27e))
        return (short)CharacterClass_BodyModel(c->Class, 0);
    return -1;
}

// La categoría del arma de ese modelo (el vanilla que imita, si es un agregado).
// Arco o ballesta no sale del índice (las versiones nuevas agregan arcos
// después de las ballestas, como el 4/17): sale de la mano, igual que en el
// server, el arco va en Weapon[1] y la ballesta en Weapon[0].
int WeaponCategoryOf(short model, int hand)
{
    if (model < 0) return WeaponNone;
    const int logic = gContentCatalog.LogicModel(model);
    if (logic < MODEL_SWORD || logic >= MODEL_HELM) return WeaponNone;
    const int section = (logic - ITEM_MODEL_BASE) / ITEM_MAX_TYPE_VANILLA;
    const int index = (logic - ITEM_MODEL_BASE) % ITEM_MAX_TYPE_VANILLA;
    if (section == 4) {
        if (index == 7 || index == 15) return WeaponNone;   // flechas y saetas
        return hand == 1 ? WeaponBow : WeaponCrossbow;
    }
    static const int kSection[7] = { WeaponSword, WeaponAxe, WeaponMace, WeaponSpear, WeaponNone, WeaponStaff, WeaponShield };
    return kSection[section];
}

// La categoría de un arma del juego (el arco y la ballesta, la de la mano
// derecha: van juntos).
int ItemWeaponCategory(int item)
{
    const int model = ItemEntityModel(item);
    return model < 0 ? WeaponNone : WeaponCategoryOf((short)model, 1);
}

// Cuál de las dos armas del juego elegidas va en esa mano (la de su misma
// categoría); -1 si ninguna.
int GameWeaponFor(const Proto::PMSG_SKIN_LOOK& look, short type, int hand)
{
    const int category = WeaponCategoryOf(type, hand);
    if (category == WeaponNone) return -1;
    for (int pick = 0; pick < 2; pick++) {
        if (look.gameWeapon[pick] == 0) continue;
        const int item = look.gameWeapon[pick] - 1;
        const int model = ItemEntityModel(item);
        if (model >= 0 && WeaponCategoryOf((short)model, hand) == category) return pick;
    }
    return -1;
}

// El pet de skin reemplaza a los que vuelan al lado: el Angel y el Imp.  Uno
// que camina (movement = "ground") reemplaza a los pets del catálogo, que van
// por el piso (el Rudolf).  Una montura sólo la reemplaza el skin hecho para
// ella (mount = "uniria"), porque el modelo tiene que llevar al personaje.
bool PetAccepts(short helper, const ContentSkin& skin)
{
    if (skin.mounts) return (helper == MODEL_HELPER + 2 && (skin.mounts & 1)) ||
                            (helper == MODEL_HELPER + 3 && (skin.mounts & 2));
    if (skin.ground) return gContentCatalog.GetPetByModel(helper) != nullptr;
    const int helpers = skin.helpers ? skin.helpers : 3;
    return (helper == MODEL_HELPER && (helpers & 1)) || (helper == MODEL_HELPER + 1 && (helpers & 2));
}

void SaveBase(int index, CHARACTER* c)
{
    Base& base = s_Slots[index].base;
    base.head = c->BodyPart[0].Type;
    for (int n = 0; n < kBodyParts; n++) {
        const PART_t& part = c->BodyPart[n + 1];
        base.body[n] = { part.Type, part.Level, part.Option1, part.Glow };
    }
    for (int n = 0; n < kParts; n++) gContentCatalog.GetEntityPartModels(c, n, base.logic[n], base.own[n]);
    for (int hand = 0; hand < 2; hand++) {
        base.weaponLevel[hand] = c->Weapon[hand].Level;
        base.weaponOption[hand] = c->Weapon[hand].Option1;
        base.weaponGlow[hand] = c->Weapon[hand].Glow;
    }
}

void RestoreBase(int index, CHARACTER* c)
{
    Slot& slot = s_Slots[index];
    if (!slot.applied) return;
    slot.applied = false;
    const Base& base = slot.base;
    c->BodyPart[0].Type = base.head;
    for (int n = 0; n < kBodyParts; n++) {
        PART_t& part = c->BodyPart[n + 1];
        part.Type = base.body[n].type;
        part.Level = base.body[n].level;
        part.Option1 = base.body[n].option1;
        part.Glow = base.body[n].glow;
    }
    for (int n = 0; n < kParts; n++) gContentCatalog.SetEntityPartModels(c, n, base.logic[n], base.own[n]);
    for (int hand = 0; hand < 2; hand++) {
        c->Weapon[hand].Level = base.weaponLevel[hand];
        c->Weapon[hand].Option1 = base.weaponOption[hand];
        c->Weapon[hand].Glow = base.weaponGlow[hand];
    }
}

// Cambia las piezas de `c` por las de la skin.  No guarda nada.  `look` va por
// valor: cargar un modelo bombea el socket y un viewport puede borrar la entrada.
bool ApplyLook(CHARACTER* c, const Proto::PMSG_SKIN_LOOK look)
{
    bool changed = false;
    if (look.setKind == KindGameSet) {
        for (int n = 0; n < kBodyParts; n++) {
            if (n == 0 && (c->Class & 7) == 3) continue;   // el MG no lleva casco
            const int type = GetItemIndex(7 + n, look.setIndex);
            if (type < 0 || ItemModel(type) < 0) continue;
            PART_t& part = c->BodyPart[n + 1];
            part.Type = (short)ItemEntityModel(type);
            part.Level = (BYTE)(look.setLevel & 0x0F);
            part.Option1 = look.setExcellent ? 1 : 0;   // cualquier bit de 0x3F da el brillo de excelente
            part.Glow = ItemGlow::Sanitize(look.setGlow);
            gContentCatalog.SetEntityPart(c, n, type);
            if (n == 0) c->BodyPart[0].Type = HeadForHelm(c, part.Type);
            changed = true;
        }
    } else if (look.setKind == KindSet) {
        const ContentSkin& skin = Content(KeyOf(look.setKey), true);
        for (int n = 0; n < kBodyParts && skin.kind == KindSet; n++) {
            if (skin.models[n] < 0) continue;
            if (n == 0) c->BodyPart[0].Type = -1;   // el casco propio tapa la cabeza
            PART_t& part = c->BodyPart[n + 1];
            part.Level = 0;
            part.Option1 = 0;
            part.Glow = ItemGlow::kNone;
            gContentCatalog.SetEntityPartModels(c, n, part.Type, (short)skin.models[n]);
            changed = true;
        }
    }
    const std::string wing = KeyOf(look.wingKey);
    if (!wing.empty() && c->Wing.Type != -1) {
        const ContentSkin& skin = Content(wing, true);
        if (skin.kind == KindWings && skin.model >= 0) {
            gContentCatalog.SetEntityPartModels(c, kWingPart, c->Wing.Type, (short)skin.model);
            changed = true;
        }
    }
    const std::string pet = KeyOf(look.petKey);
    if (!pet.empty()) {
        const ContentSkin& skin = Content(pet, true);
        if (skin.kind == KindPet && skin.model >= 0 && PetAccepts(c->Helper.Type, skin)) {
            gContentCatalog.SetEntityPartModels(c, kHelperPart, c->Helper.Type, (short)skin.model);
            changed = true;
        }
    }
    bool skinned[2] = { false, false };
    const std::string weapon = KeyOf(look.weaponKey);
    if (!weapon.empty()) {
        const ContentSkin& skin = Content(weapon, true);
        for (int hand = 0; hand < 2 && skin.kind == KindWeapon && skin.model >= 0; hand++) {
            const short type = c->Weapon[hand].Type;
            if (skin.category == WeaponNone || WeaponCategoryOf(type, hand) != skin.category) continue;
            gContentCatalog.SetEntityPartModels(c, kWeaponPart + hand, type, (short)skin.model);
            c->Weapon[hand].Level = (BYTE)((std::min)((int)look.weaponLevel, Proto::SKIN_WEAPON_MAX_LEVEL));
            skinned[hand] = true;
            changed = true;
        }
    }
    // Las armas del juego: sólo cambia el modelo que se dibuja; el arma real
    // (Weapon[n].Type) sigue decidiendo las animaciones y la pose.
    for (int hand = 0; hand < 2; hand++) {
        if (skinned[hand]) continue;
        const short type = c->Weapon[hand].Type;
        const int pick = GameWeaponFor(look, type, hand);
        if (pick < 0) continue;
        const int item = look.gameWeapon[pick] - 1;
        const int own = ItemModel(item);
        if (own < 0) continue;
        gContentCatalog.SetEntityPartModels(c, kWeaponPart + hand, type, own != type ? (short)own : (short)-1);
        c->Weapon[hand].Level = (BYTE)(look.gameWeaponLevel[pick] & 0x0F);
        c->Weapon[hand].Option1 = look.gameWeaponExcellent[pick] ? 1 : 0;
        c->Weapon[hand].Glow = ItemGlow::kNone;
        changed = true;
    }
    return changed;
}

void Reapply(int index)
{
    CHARACTER* c = EntityAt(index);
    Slot& slot = s_Slots[index];
    RestoreBase(index, c);
    SaveBase(index, c);
    auto it = s_Looks.find(c->Key);
    if (it != s_Looks.end() && ApplyLook(c, it->second)) slot.applied = true;
}

void Chat(const char* text)
{
    UIChatLogWindow_AddText("", text, 1);
}

} // namespace

int GameWeaponCategory(int itemIndex) { return ItemWeaponCategory(itemIndex); }

const std::vector<Entry>& List() { return s_List; }

Proto::PMSG_SKIN_LOOK HeroLook()
{
    Proto::PMSG_SKIN_LOOK look{};
    if (Hero) {
        auto it = s_Looks.find(AsCharacter(Hero)->Key);
        if (it != s_Looks.end()) look = it->second;
    }
    return look;
}

std::string SetName(int setIndex)
{
    const int type = GetItemIndex(8, setIndex);   // por su armadura
    return (type >= 0) ? gContentCatalog.GetItemName(type) : std::string();
}

std::string EntryName(const Entry& entry)
{
    if (entry.kind == KindGameSet) return SetName(entry.setIndex);
    if (entry.kind == KindGameWeapon) return gContentCatalog.GetItemName(entry.setIndex);
    const ContentSkin& skin = Content(entry.key, false);
    const int lang = Language();
    if (!skin.name[lang].empty()) return skin.name[lang];
    return skin.name[0].empty() ? entry.key : skin.name[0];
}

int PetTargets(const Entry& entry)
{
    if (entry.kind != KindPet) return 0;
    const ContentSkin& skin = Content(entry.key, false);
    if (skin.mounts) return skin.mounts & (PetUniria | PetDinorant);
    if (skin.ground) return PetGround;
    const int helpers = skin.helpers ? skin.helpers : 3;
    return ((helpers & 1) ? PetAngel : 0) | ((helpers & 2) ? PetImp : 0);
}

bool HeroCanUse(const Entry& entry)
{
    if (!Hero) return false;
    const int cls = AsCharacter(Hero)->Class & 7;
    return cls < 4 && (entry.classMask & (1 << cls)) != 0;
}

void ReceiveList(const unsigned char* msg, int size)
{
    s_List.clear();
    const int head = (int)sizeof(Proto::PMSG_SKIN_LIST_SEND);
    if (!msg || size < head) return;
    const int count = msg[offsetof(Proto::PMSG_SKIN_LIST_SEND, count)];
    const int stride = (int)sizeof(Proto::PMSG_SKIN_LIST_ENTRY);
    if (size < head + count * stride) return;
    for (int i = 0; i < count; i++) {
        Proto::PMSG_SKIN_LIST_ENTRY in;
        memcpy(&in, msg + head + i * stride, sizeof(in));
        Entry entry;
        entry.kind = in.kind;
        entry.level = in.level & 0x0F;
        entry.setIndex = in.setIndex;
        entry.glowMask = in.glowMask;
        entry.classMask = in.classMask;
        entry.key = KeyOf(in.key);
        if (entry.kind == KindGameSet || entry.kind == KindGameWeapon || ValidKey(entry.key)) s_List.push_back(entry);
    }
    // Los modelos de las skins de la cuenta, ahora (fuera del dibujo): la
    // ventana y la vista previa sólo los usan.  Se recorre una copia de las
    // claves: cargar un modelo bombea el socket (AccessModel) y otra lista que
    // llegue en ese momento vacía s_List a mitad del bucle.
    std::vector<std::string> keys;
    for (const Entry& entry : s_List)
        if (entry.kind != KindGameSet && entry.kind != KindGameWeapon) keys.push_back(entry.key);
    for (const std::string& key : keys) Content(key, true);
}

void ReceiveViewport(const unsigned char* msg, int size)
{
    if (!msg || size < (int)sizeof(Proto::PMSG_SKIN_VIEWPORT_SEND) || !CharactersClient) return;
    Proto::PMSG_SKIN_VIEWPORT_SEND in;
    memcpy(&in, msg, sizeof(in));
    const int key = ((in.index[0] & 0x7F) << 8) | in.index[1];
    if (in.look.setKind == KindNone && in.look.wingKey[0] == 0 && in.look.petKey[0] == 0 && in.look.weaponKey[0] == 0 &&
        in.look.gameWeapon[0] == 0 && in.look.gameWeapon[1] == 0)
        s_Looks.erase(key);
    else s_Looks[key] = in.look;
    const int index = FindCharacterIndex(key);
    if (index >= 0 && index < kEntities && s_Slots[index].depth == 0) Reapply(index);
}

void ReceiveUnlock(const unsigned char* msg, int size)
{
    if (!msg || size < (int)sizeof(Proto::PMSG_SKIN_UNLOCK_SEND)) return;
    Proto::PMSG_SKIN_UNLOCK_SEND in;
    memcpy(&in, msg, sizeof(in));
    char text[160];
    if (in.kind == KindGameSet) {
        const std::string name = SetName(in.setIndex);
        if (in.glow != ItemGlow::kNone)
            Platform::TextFormatSecure(text, gClientText.Get(ClientTextId::SkinUnlockedGlow), ItemGlow::ColorName(in.glow), name.c_str());
        else
            Platform::TextFormatSecure(text, gClientText.Get(ClientTextId::SkinUnlockedSet), name.c_str(), (int)in.level);
    } else {
        Entry entry;
        entry.kind = in.kind;
        entry.key = KeyOf(in.key);
        Platform::TextFormatSecure(text, gClientText.Get(ClientTextId::SkinUnlocked), EntryName(entry).c_str());
    }
    Chat(text);
}

void ReceiveCodeResult(const unsigned char* msg, int size)
{
    if (!msg || size < (int)sizeof(Proto::PMSG_SKIN_CODE_RESULT_SEND)) return;
    static const ClientTextId kResult[4] = {
        ClientTextId::SkinCodeOk, ClientTextId::SkinCodeInvalid, ClientTextId::SkinCodeUsed, ClientTextId::SkinCodeNotReady
    };
    const int result = msg[offsetof(Proto::PMSG_SKIN_CODE_RESULT_SEND, result)];
    if (result >= 0 && result < 4) Chat(gClientText.Get(kResult[result]));
}

void ReceiveSetBonus(const unsigned char* msg, int size)
{
    if (!msg || size < (int)sizeof(Proto::PMSG_ARMOR_SET_BONUS_SEND)) return;
    Proto::PMSG_ARMOR_SET_BONUS_SEND in;
    memcpy(&in, msg, sizeof(in));
    s_HasSetBonus = in.defenseRate != 0 || in.defense != 0;
    s_SetBonusRate = in.defenseRate;
    s_SetBonusDefense = in.defense;
}

bool GetSetBonus(int& defenseRate, int& defense)
{
    defenseRate = s_SetBonusRate;
    defense = s_SetBonusDefense;
    return s_HasSetBonus;
}

void SendSelect(const Proto::PMSG_SKIN_LOOK& look)
{
    BYTE pkt[sizeof(Proto::PMSG_SKIN_SELECT_RECV)] = {};
    Proto::PMSG_SKIN_SELECT_RECV out{};
    out.header.type = 0xC1;
    out.header.size = (std::uint8_t)sizeof(out);
    out.header.head = 0xF3;
    out.header.subh = 0xD8;
    out.look = look;
    memcpy(pkt, &out, sizeof(out));
    gNetwork.SendC1(pkt, sizeof(pkt));
}

void SendCode(const char* code)
{
    BYTE pkt[sizeof(Proto::PMSG_SKIN_CODE_RECV)] = {};
    Proto::PMSG_SKIN_CODE_RECV out{};
    out.header.type = 0xC1;
    out.header.size = (std::uint8_t)sizeof(out);
    out.header.head = 0xF3;
    out.header.subh = 0xD7;
    strncpy(out.code, code, sizeof(out.code) - 1);
    memcpy(pkt, &out, sizeof(out));
    gNetwork.SendC1(pkt, sizeof(pkt));
}

bool TryChatCommand(const char* text)
{
    if (!text || strncmp(text, "/skin", 5) != 0 || (text[5] != ' ' && text[5] != 0)) return false;
    const char* code = text + 5;
    while (*code == ' ') code++;
    char clean[Proto::SKIN_KEY_SIZE] = {};
    size_t n = 0;
    for (; code[n] && code[n] != ' ' && n + 1 < sizeof(clean); n++) clean[n] = code[n];
    if (n > 0) SendCode(clean);
    return true;
}

void Reset()
{
    s_List.clear();
    s_Looks.clear();
    for (Slot& slot : s_Slots) slot = Slot();
}

void ResetSession()
{
    Reset();
    s_HasSetBonus = false;
    s_SetBonusRate = s_SetBonusDefense = 0;
}

bool WingSkinned(const void* character)
{
    if (!character) return false;
    const CHARACTER* c = static_cast<const CHARACTER*>(character);
    if (c->Wing.Type < 0) return false;
    auto it = s_Looks.find(c->Key);
    if (it == s_Looks.end()) return false;
    const std::string wing = KeyOf(it->second.wingKey);
    if (wing.empty()) return false;
    const ContentSkin& skin = Content(wing, false);
    return skin.kind == KindWings && skin.model >= 0 && gContentCatalog.EntityDrawModel(c, c->Wing.Type) == skin.model;
}

bool WeaponSkinned(const void* character, short type)
{
    if (!character || type < 0) return false;
    const CHARACTER* c = static_cast<const CHARACTER*>(character);
    auto it = s_Looks.find(c->Key);
    if (it == s_Looks.end()) return false;
    const std::string weapon = KeyOf(it->second.weaponKey);
    if (!weapon.empty()) {
        const ContentSkin& skin = Content(weapon, false);
        if (skin.kind == KindWeapon && skin.model >= 0 && gContentCatalog.EntityDrawModel(c, type) == skin.model) return true;
    }
    // Un arma del juego elegida tampoco lleva los efectos del arma real.
    for (int hand = 0; hand < 2; hand++)
        if (c->Weapon[hand].Type == type && GameWeaponFor(it->second, type, hand) >= 0) return true;
    return false;
}

int GroundPetWalk(const void* character)
{
    if (!character) return -1;
    const CHARACTER* c = static_cast<const CHARACTER*>(character);
    auto it = s_Looks.find(c->Key);
    if (it == s_Looks.end()) return -1;
    const std::string pet = KeyOf(it->second.petKey);
    if (pet.empty()) return -1;
    const ContentSkin& skin = Content(pet, false);
    const bool on = skin.kind == KindPet && skin.ground && skin.model >= 0 &&
                    gContentCatalog.EntityHelperModel(c) == skin.model;
    return on ? skin.walk : -1;
}

int PetDrawModel(const void* character, short helper)
{
    if (!character) return -1;
    const CHARACTER* c = static_cast<const CHARACTER*>(character);
    auto it = s_Looks.find(c->Key);
    if (it == s_Looks.end()) return -1;
    const std::string pet = KeyOf(it->second.petKey);
    if (pet.empty()) return -1;
    const ContentSkin& skin = Content(pet, true);
    if (skin.kind != KindPet || skin.model < 0 || skin.mounts || skin.ground) return -1;
    return PetAccepts(helper, skin) ? skin.model : -1;
}

void Clear(void* character)
{
    const int index = EntityIndex(character);
    if (index >= 0) s_Slots[index] = Slot();
}

WriteScope::WriteScope(void* character) : m_Index(EntityIndex(character))
{
    if (m_Index < 0) return;
    Slot& slot = s_Slots[m_Index];
    if (slot.depth++ == 0) RestoreBase(m_Index, AsCharacter(character));
}

WriteScope::~WriteScope()
{
    if (m_Index < 0) return;
    Slot& slot = s_Slots[m_Index];
    if (--slot.depth == 0) {
        CHARACTER* c = EntityAt(m_Index);
        SaveBase(m_Index, c);
        auto it = s_Looks.find(c->Key);
        if (it != s_Looks.end() && ApplyLook(c, it->second)) slot.applied = true;
    }
}

bool HeroPreview(const Proto::PMSG_SKIN_LOOK& look, PreviewPiece (&out)[kPreviewPieces])
{
    for (PreviewPiece& piece : out) piece = PreviewPiece();
    if (!Hero) return false;
    CHARACTER* c = AsCharacter(Hero);
    const int index = EntityIndex(c);
    if (index < 0) return false;

    // Las piezas reales: las guardadas si ya tiene una skin aplicada.
    Base base{};
    if (s_Slots[index].applied) base = s_Slots[index].base;
    else {
        base.head = c->BodyPart[0].Type;
        for (int n = 0; n < kBodyParts; n++) {
            const PART_t& part = c->BodyPart[n + 1];
            base.body[n] = { part.Type, part.Level, part.Option1, part.Glow };
        }
        for (int n = 0; n < kParts; n++) gContentCatalog.GetEntityPartModels(c, n, base.logic[n], base.own[n]);
    }
    for (int n = 0; n < kBodyParts; n++) {
        const Base::Piece& piece = base.body[n];
        out[n].model = (base.logic[n] == piece.type && base.own[n] >= 0) ? base.own[n] : piece.type;
        out[n].level = piece.level;
        out[n].glow = piece.glow;
        out[n].option = piece.option1;
    }
    const short wingType = c->Wing.Type;
    if (wingType >= 0) {
        out[kBodyParts].model = (base.logic[kWingPart] == wingType && base.own[kWingPart] >= 0)
            ? base.own[kWingPart] : wingType;
        out[kBodyParts].level = c->Wing.Level;
        out[kBodyParts].glow = c->Wing.Glow;
    }
    out[kPreviewHead].model = base.head;

    // La skin encima, como ApplyLook.
    if (look.setKind == KindGameSet) {
        for (int n = 0; n < kBodyParts; n++) {
            if (n == 0 && (c->Class & 7) == 3) continue;
            const int type = GetItemIndex(7 + n, look.setIndex);
            if (type < 0 || ItemModel(type) < 0) continue;
            out[n].model = ItemModel(type);   // el propio, si es un agregado
            if (n == 0) out[kPreviewHead].model = HeadForHelm(c, (short)ItemEntityModel(type));
            out[n].level = look.setLevel & 0x0F;
            out[n].glow = ItemGlow::Sanitize(look.setGlow);
            out[n].option = look.setExcellent ? 1 : 0;
        }
    } else if (look.setKind == KindSet) {
        const ContentSkin& skin = Content(KeyOf(look.setKey), false);
        for (int n = 0; n < kBodyParts && skin.kind == KindSet; n++) {
            if (skin.models[n] < 0) continue;
            if (n == 0) out[kPreviewHead].model = -1;
            out[n] = { skin.models[n], 0, ItemGlow::kNone };
        }
    }
    const std::string wing = KeyOf(look.wingKey);
    if (!wing.empty() && out[kBodyParts].model >= 0) {
        const ContentSkin& skin = Content(wing, false);
        if (skin.kind == KindWings && skin.model >= 0) out[kBodyParts].model = skin.model;
    }

    // Las armas: las de verdad (sin flechas ni saetas) y el arma de skin en las
    // manos de su categoría.
    const ContentSkin* weaponSkin = nullptr;
    const std::string weapon = KeyOf(look.weaponKey);
    if (!weapon.empty()) {
        const ContentSkin& skin = Content(weapon, false);
        if (skin.kind == KindWeapon && skin.model >= 0) weaponSkin = &skin;
    }
    for (int hand = 0; hand < 2; hand++) {
        const short type = c->Weapon[hand].Type;
        if (type < 0 || type == MODEL_BOW + 7 || type == MODEL_BOW + 15) continue;
        PreviewPiece& piece = out[kPreviewWeapon + hand];
        const int part = kWeaponPart + hand;
        piece.model = (base.logic[part] == type && base.own[part] >= 0) ? base.own[part] : type;
        piece.level = s_Slots[index].applied ? base.weaponLevel[hand] : c->Weapon[hand].Level;
        piece.glow = c->Weapon[hand].Glow;
        piece.logic = type;
        if (s_Slots[index].applied) {
            piece.option = base.weaponOption[hand];
            piece.glow = base.weaponGlow[hand];
        } else piece.option = c->Weapon[hand].Option1;
        if (weaponSkin && weaponSkin->category != WeaponNone && WeaponCategoryOf(type, hand) == weaponSkin->category) {
            piece.model = weaponSkin->model;
            piece.level = (std::min)((int)look.weaponLevel, Proto::SKIN_WEAPON_MAX_LEVEL);
        }
        else if (const int pick = GameWeaponFor(look, type, hand); pick >= 0 && ItemModel(look.gameWeapon[pick] - 1) >= 0) {
            piece.model = ItemModel(look.gameWeapon[pick] - 1);
            piece.level = look.gameWeaponLevel[pick] & 0x0F;
            piece.option = look.gameWeaponExcellent[pick] ? 1 : 0;
            piece.glow = ItemGlow::kNone;
        }
    }
    return true;
}

} // namespace Skins
