#include "stdafx.h"
#include "platform/Text.h"
#include "platform/IFileSystem.h"
#include "assets/text/ClientText.h"
#include "app/config/UserSettings.h"
#include "render/text/TextCore.h"
#include <string>

extern "C" void DbgLogPublic(const char* msg);

CClientText gClientText;
namespace {
// Cadenas UTF-8. Los literales se cortan después de los escapes hexadecimales
// para que la letra siguiente no se lea como parte del mismo byte.
const char* const English[] = {
    "%.10s || %s: %u || PING: %s || FPS: %.0f",
    "Success rate: pending",
    "Cost: pending",
    "Events",
    "Waiting for event information",
    "No scheduled events",
    "Disabled",
    "Open now",
    "In progress",
    "%lu days",
    "Teleport Window",
    "Map",
    "VIP",
    "Waiting for move information",
    "No destinations",
    "< Previous",
    "Next >",
    "Default",
    "Delete Weather",
    "Delete Glow",
    "World",
    "Effects",
    "Interface",
    "Windowed",
    "Full screen",
    "Borderless",
    "Bold",
    "Italic",
    "Smooth text", "Text shadow", "Text outline", "Color emoji",
    "FPS: %.0f",
    "Free render", "VSync", "FPS: %d", "FPS: unlimited", "VSync unavailable",
    "Gate to %s",
    "Zoom: %d",
    "Alpha: %d%%",
    "Reconnecting...",
    "Logging in...",
    "Waiting character list...",
    "Waiting character info...",
    "Could not initialize OpenGL 3.3 core. Check the graphics driver.",
    "Starts in %s",
    "Render: %s",
    "Applies on restart",
    "Textures: %s",
    "Sharpness: %s",
    "Antialiasing: %s",
    "Advanced",
    "Graphics",
    "HD textures",
    "Shadows: %s",
    "Depth fog",
    "Draw distance: %s",
    "Time left: %s", "Cast by: %s", "Damage +%d", "Defense +%d",
    "Damage taken -%d%%", "Max HP +%d%%",
    "%s: %d of %d alive",
    "Movement rejected by the server",
    "Attack too fast",
    "Skills cannot be used right now",
    "Skills cannot be used in a safe zone",
    "You do not have that skill",
    "The skill is not ready yet",
    "Your class cannot use that skill",
    "Skill rejected by the server",
    "Triple Shot needs a bow and arrows",
    "Too far to drop the item there",
    "No NPC is attending you",
    "The NPC is too far away",
    "That NPC does not repair",
    "Trade canceled: too far apart",
    "Open the shop to repair",
    "This server could not prove its identity. The connection was closed.",
    "Increase life gained when killing monsters +%d%% of max life",
    "Increase mana gained when killing monsters +%d%% of max mana",
    "Increase maximum AG +%d%%",
    "Attack power and magic power increased by %d%%",
    "Lighting",
    "Dynamic lights: %s",
    "Soft",
    "Contrasted",
    "Bloom: %s",
    "Sky (F10)",
    "Underwater: %s",
    "No wobble",
    "Improved water",
    "This server is played from the launcher, and it was not found in the game folder. Download it from the server website.",
    "MU-Guard protection is not active. Close the game and open it again.",
    "Mounts as pets in safe zones",
    "The server data did not arrive complete. Open the game and try again.",
    "Controls: %s",
    "Auto",
    "Classic",
    "Gamepad",
    "Touch",
    "Recipes",
    "No recipes",
    "Put the dyed item alone in the chaos box",
    "Set: def. rate +%d%%",
    "def. +%d%%",
    "Skins",
    "You unlocked the %s set +%d in skins",
    "You unlocked the %s color of the %s set in skins",
    "You unlocked the %s skin",
    "Code redeemed",
    "That code does not exist",
    "You already redeemed that code",
    "Try again in a moment",
    "None",
    "Sets",
    "Wings",
    "Redeem",
    "Skin code:",
    "No color",
    "Pets",
    "Weapons",
    "Excellent",
    "Normal",
    "Ring of Glory",
    "Dark Stone",
    "Skill Damage: %d~%d",
    "Friends",
    "Mail",
    "Mail (%d)",
    "Offline",
    "Server %d",
    "No friends yet",
    "No letters",
    "Friend requests",
    "Accept",
    "Reject",
    "Character name:",
    "Add",
    "Delete",
    "Write",
    "To:",
    "Subject:",
    "Send (%d zen)",
    "Cancel",
    "Reply",
    "Back",
    "From: %s",
    "Character not found",
    "%s is now your friend",
    "Friend request sent to %s",
    "Your friend list is full",
    "%s is already your friend",
    "You can't add yourself",
    "There is already a request with %s",
    "%s rejected your friend request",
    "%s wants to be your friend (F)",
    "%s was removed from your friends",
    "%s is online",
    "%s went offline",
    "Letter sent",
    "The letter could not be sent",
    "Recipient not found",
    "Not enough zen to send the letter",
    "You can't send a letter to yourself",
    "New letter from %s (F)",
    "Letter deleted",
    "My Friend",
    "Friends List",
    "Friend's Name",
    "Server",
    "Chat",
    "Add Friend",
    "Delete Friend",
    "Enter the name of the friend you'd like to add",
    "Do you really wish to delete this friend?",
    "%s wants to be your friend. Accept?",
    "Question",
    "Yes",
    "No",
    "OK",
    "Sender",
    "Date",
    "Title",
    "Read",
    "Write letter (Cost: %d zen)",
    "Read letter: %s",
    "Sender: %s (%s)",
    "Receiver:",
    "Title:",
    "Send",
    "Close",
    "Prev. Action",
    "Next Action",
    "Previous",
    "Next",
    "Enter the name of the receiver.",
    "Enter the title.",
    "Enter your message.",
    "Do you wish to quit writing this letter?",
    "Are you sure you want to delete the letter?",
    "Select the letter you'd like to delete",
    "Re: %s",
    "Wheel: Zoom In/Out",
    "Left Click: Rotation",
    "Right Click: Default",
    "Friend (F)",
    "Gift: %s",
    "%s zen",
    "Receive",
    "Received",
    "You received the gift.",
    "There is no room in the inventory.",
    "You would go over the zen limit.",
    "Close the other windows first.",
    "The gift is no longer available.",
    "This letter has a gift you did not receive. Delete it?",
    "Personal Shop",
    "Preparing",
    "Open",
    "Enter the shop name",
    "Open",
    "Apply",
    "Close shop",
    "Warning!",
    "Check the selling price",
    "Check the price of the item",
    "before confirming!",
    "In the personal shop,",
    "items already sold",
    "items already bought",
    "can't be returned.",
    "can't be refunded.",
    "All item trading",
    "is done only with zen.",
    "Do you want to buy the item?",
    "Right-click to set the price",
    "Selling price: %s zen",
    "The shop has no name or there are items without a price.",
    "The shop is not open.",
    "You can't open the shop now.",
    "The item was sold to %s.",
    "Available from level %d.",
    "Open personal shop (S)",
    "Close personal shop (S)",
    "The other player closed the shop.",
    "Enter the shop name.",
    "Enter the selling price.",
    "Invalid shop name.",
    "Do you want to open the shop?",
    "Do you want to set this price?",
    "[Shop] ",
    "The inventory is full.",
    "You don't have enough zen.",
    "Zen",
    "The price could not be set.",
    "Someone else is buying. Try again.",
    "That item is no longer for sale.",
    "Select a player with a shop and write /buy",
    "The maximum price is %s zen.",
    "Command Window",
    "Trade",
    "Buy",
    "Party",
    "Whisper",
    "Guild",
    "Add Friend",
    "Follow",
    "Duel",
    "Close (D)",
    "Choose a command and right-click a player.",
    "The player is too far away.",
    "You can't trade with a player who has a shop open.",
    "Duels are not available yet.",
    "Following %s. Click to stop."
};
constexpr size_t Count = (size_t)ClientTextId::Count;
static_assert(sizeof(English) / sizeof(English[0]) == Count, "Faltan textos en inglés");

// Textos del server, por id.  Vacío = no hay: se usa el inglés.
std::string s_ServerText[Count];

// Antes de conectar todavía no hay tabla del server. Las opciones deben
// respetar el idioma guardado también en esa pantalla.
const char* MenuFallback(ClientTextId id, int language)
{
    struct Entry { ClientTextId id; const char* spanish; const char* portuguese; };
    static const Entry entries[] = {
        { ClientTextId::LanguageDefault, "Predeterminado", "Padr\xC3\xA3" "o" },
        { ClientTextId::QuestRingOfGlory, "Anillo de Gloria", "Anel da Gl\xC3\xB3ria" },
        { ClientTextId::QuestDarkStone, "Piedra Oscura", "Pedra Sombria" },
        { ClientTextId::SkillDamage, "Da\xC3\xB1o del skill: %d~%d", "Dano da habilidade: %d~%d" },
        { ClientTextId::ScreenWindowed, "Ventana", "Janela" },
        { ClientTextId::ScreenFullscreen, "Pantalla completa", "Tela cheia" },
        { ClientTextId::ScreenBorderless, "Sin bordes", "Sem bordas" },
        { ClientTextId::RenderDecoupled, "Render libre", "Render livre" },
        { ClientTextId::RenderVSync, "VSync", "VSync" },
        { ClientTextId::RenderBackend, "Render: %s", "Render: %s" },
        { ClientTextId::TextureQuality, "Texturas: %s", "Texturas: %s" },
        { ClientTextId::Sharpness, "Nitidez: %s", "Nitidez: %s" },
        { ClientTextId::Antialiasing, "Antialiasing: %s", "Antialiasing: %s" },
        { ClientTextId::OptionsAdvanced, "Avanzado", "Avançado" },
        { ClientTextId::OptionsGraphics, "Gráficos", "Gráficos" },
        { ClientTextId::HDTextures, "Texturas HD", "Texturas HD" },
        { ClientTextId::Shadows, "Sombras: %s", "Sombras: %s" },
        { ClientTextId::DepthFog, "Niebla de profundidad", "N\xC3\xA9voa de profundidade" },
        { ClientTextId::DrawDistance, "Distancia: %s", "Dist\xC3\xA2ncia: %s" },
        { ClientTextId::OptionsLighting, "Iluminaci\xC3\xB3n", "Ilumina\xC3\xA7\xC3\xA3o" },
        { ClientTextId::DynamicLights, "Luces din\xC3\xA1micas: %s", "Luzes din\xC3\xA2micas: %s" },
        { ClientTextId::LightsConservative, "Suaves", "Suaves" },
        { ClientTextId::LightsContrast, "Contrastadas", "Contrastadas" },
        { ClientTextId::Bloom, "Resplandor: %s", "Brilho: %s" },
        { ClientTextId::Sky, "Cielo (F10)", "C\xC3\xA9u (F10)" },
        { ClientTextId::Underwater, "Bajo el agua: %s", "Debaixo d'\xC3\xA1gua: %s" },
        { ClientTextId::UnderwaterNoWobble, "Sin ondulaci\xC3\xB3n", "Sem ondula\xC3\xA7\xC3\xA3o" },
        { ClientTextId::WorldWater, "Agua mejorada", "\xC3\x81gua melhorada" },
        { ClientTextId::MountAsPet, "Monturas como pet en zona segura", "Montarias como pet na zona segura" },
        { ClientTextId::BuffTimeLeft, "Tiempo restante: %s", "Tempo restante: %s" },
        { ClientTextId::BuffCaster, "Lanzado por: %s", "Lan\xC3\xA7" "ado por: %s" },
        { ClientTextId::BuffDamage, "Da\xC3\xB1" "o +%d", "Dano +%d" },
        { ClientTextId::BuffDefense, "Defensa +%d", "Defesa +%d" },
        { ClientTextId::BuffDamageReduction, "Da\xC3\xB1" "o recibido -%d%%", "Dano recebido -%d%%" },
        { ClientTextId::BuffMaxLife, "Vida m\xC3\xA1" "xima +%d%%", "Vida m\xC3\xA1" "xima +%d%%" },
        { ClientTextId::InvasionAlive, "%s: %d de %d vivos", "%s: %d de %d vivos" },
        { ClientTextId::RenderBackendRestart, "Se aplica al reiniciar", "Aplica ao reiniciar" },
        { ClientTextId::RenderFps, "FPS: %d", "FPS: %d" },
        { ClientTextId::RenderUnlimited, "FPS: sin l\xC3\xAD" "mite", "FPS: sem limite" },
        { ClientTextId::RejectMove, "El server rechaz\xC3\xB3 el movimiento", "O servidor rejeitou o movimento" },
        { ClientTextId::RejectAttackSpeed, "Ataque demasiado r\xC3\xA1pido", "Ataque r\xC3\xA1pido demais" },
        { ClientTextId::RejectSkillState, "No se pueden usar skills ahora", "N\xC3\xA3o \xC3\xA9 poss\xC3\xADvel usar skills agora" },
        { ClientTextId::RejectSkillSafeZone, "No se pueden usar skills en zona segura", "N\xC3\xA3o \xC3\xA9 poss\xC3\xADvel usar skills na zona segura" },
        { ClientTextId::RejectSkillNotLearned, "No ten\xC3\xA9s ese skill", "Voc\xC3\xAA n\xC3\xA3o tem essa skill" },
        { ClientTextId::RejectSkillDelay, "El skill todav\xC3\xAD" "a no est\xC3\xA1 listo", "A skill ainda n\xC3\xA3o est\xC3\xA1 pronta" },
        { ClientTextId::RejectSkillClass, "Tu clase no puede usar ese skill", "Sua classe n\xC3\xA3o pode usar essa skill" },
        { ClientTextId::RejectSkillSequence, "El server rechaz\xC3\xB3 el skill", "O servidor rejeitou a skill" },
        { ClientTextId::RejectSkillNoArrows, "Triple Shot necesita arco y flechas", "Triple Shot precisa de arco e flechas" },
        { ClientTextId::RejectDropRange, "Demasiado lejos para tirar el item ah\xC3\xAD", "Longe demais para largar o item a\xC3\xAD" },
        { ClientTextId::RejectNpcMissing, "Ning\xC3\xBAn NPC te est\xC3\xA1 atendiendo", "Nenhum NPC est\xC3\xA1 te atendendo" },
        { ClientTextId::RejectNpcRange, "El NPC est\xC3\xA1 demasiado lejos", "O NPC est\xC3\xA1 longe demais" },
        { ClientTextId::RejectNpcNoRepair, "Ese NPC no repara", "Esse NPC n\xC3\xA3o conserta" },
        { ClientTextId::RejectTradeRange, "Trade cancelado: est\xC3\xA1n demasiado lejos", "Troca cancelada: longe demais" },
        { ClientTextId::RejectRepairNoShop, "Abr\xC3\xAD la tienda para reparar", "Abra a loja para consertar" },
        { ClientTextId::ServerKeyMismatch, "Este server no pudo demostrar su identidad. Se cerr\xC3\xB3 la conexi\xC3\xB3n.", "Este servidor n\xC3\xA3o conseguiu provar sua identidade. A conex\xC3\xA3o foi fechada." },
        { ClientTextId::ItemOptionHuntLife, "Incrementa la vida obtenida al matar monstruos +%d%% de la vida m\xC3\xA1" "xima", "Aumenta a vida obtida ao matar monstros +%d%% da vida m\xC3\xA1" "xima" },
        { ClientTextId::ItemOptionHuntMana, "Incrementa el mana obtenido al matar monstruos +%d%% del mana m\xC3\xA1" "ximo", "Aumenta a mana obtida ao matar monstros +%d%% da mana m\xC3\xA1" "xima" },
        { ClientTextId::ItemOptionMaxAG, "Incrementa el AG m\xC3\xA1" "ximo +%d%%", "Aumenta o AG m\xC3\xA1" "ximo +%d%%" },
        { ClientTextId::HelperDamageIncrease, "Poder de ataque y poder m\xC3\xA1" "gico incrementado en %d%%", "Poder de ataque e poder m\xC3\xA1" "gico aumentados em %d%%" },
        { ClientTextId::RenderVSyncUnavailable, "VSync no disponible", "VSync indispon\xC3\xAD" "vel" },
        { ClientTextId::LauncherRequired, "Este server se juega desde el launcher, y no se encontr\xC3\xB3 en la carpeta del juego. Bajalo del sitio del server.",
          "Este servidor \xC3\xA9 jogado pelo launcher, e ele n\xC3\xA3o foi encontrado na pasta do jogo. Baixe-o do site do servidor." },
        { ClientTextId::CatalogIncomplete, "Los datos del server no llegaron completos. Abr\xC3\xAD el juego y volv\xC3\xA9 a intentarlo.",
          "Os dados do servidor n\xC3\xA3o chegaram completos. Abra o jogo e tente novamente." },
        { ClientTextId::ControlMode, "Controles: %s", "Controles: %s" },
        { ClientTextId::ControlAuto, "Autom\xC3\xA1tico", "Autom\xC3\xA1tico" },
        { ClientTextId::ControlClassic, "Cl\xC3\xA1sico", "Cl\xC3\xA1ssico" },
        { ClientTextId::ControlGamepad, "Joystick", "Joystick" },
        { ClientTextId::ControlTouch, "T\xC3\xA1" "ctil", "Toque" },
        { ClientTextId::GuardRequired, "La protecci\xC3\xB3n MU-Guard no est\xC3\xA1 activa. Cerr\xC3\xA1 el juego y volv\xC3\xA9 a abrirlo.",
          "A prote\xC3\xA7\xC3\xA3o MU-Guard n\xC3\xA3o est\xC3\xA1 ativa. Feche o jogo e abra-o novamente." },
    };
    for (const Entry& entry : entries) {
        if (entry.id != id) continue;
        if (language == USER_LANG_SPANISH) return entry.spanish;
        if (language == USER_LANG_PORTUGUESE) return entry.portuguese;
        break;
    }
    return nullptr;
}
}

const char* CClientText::Get(ClientTextId id) const
{
    const size_t index = (size_t)id;
    if (index >= Count) return "";
    if (!s_ServerText[index].empty()) return s_ServerText[index].c_str();
    const char* local = MenuFallback(id, gUserSettings.GetLanguage());
    return local ? local : English[index];
}

bool CClientText::SetServerText(size_t id, const char* utf8)
{
    if (id >= Count || !utf8 || !*utf8) return false;
    // Un formato distinto del inglés rompería el printf del que lo usa.
    if (!TextEngine::SameFormatSpecifiers(utf8, English[id])) {
        char line[160];
        Platform::TextFormat(line, "ClientText: el texto %u del server no tiene los mismos especificadores que el ingl\xC3\xA9s, se descarta", (unsigned)id);
        DbgLogPublic(line);
        return false;
    }
    s_ServerText[id] = utf8;
    return true;
}

void CClientText::ClearServerTexts()
{
    for (std::string& text : s_ServerText) text.clear();
}

// DESVIACION (DLL Language.cpp): con [Language] LangSelection el archivo pasa a
// ser `<base>_<Eng|Spn|Por><ext>`.  Sin selección, o si ese archivo no está, se
// usa el nombre del 0.97k (`<base><ext>`).
const char* LocalizedDataPath(const char* base, const char* ext, char* out, size_t capacity)
{
    const char* suffix = CUserSettings::GetLanguageSuffix(gUserSettings.GetLanguage());
    if (suffix) {
        Platform::TextFormatSecure(out, capacity, "%s_%s%s", base, suffix, ext);
        if (Platform::GetFileSystem().Exists(out)) return out;
        char line[160];
        Platform::TextFormat(line, "Idioma: falta %s, se usa %s%s", out, base, ext);
        DbgLogPublic(line);
    }
    Platform::TextFormatSecure(out, capacity, "%s%s", base, ext);
    return out;
}
