# Mu Linux 97K

[![Website](https://img.shields.io/badge/website-mu--linux.com-0ea5e9?logo=googlechrome&logoColor=white)](https://mu-linux.com/en/) [![XERJ Corpus Hub contributor](https://hub.xerj.org/contributors/EmanuelCatania/badge.svg)](https://hub.xerj.org/contributors/EmanuelCatania)

[![Docker Pulls](https://img.shields.io/docker/pulls/emapupi/mu-linux-97k?label=server&logo=docker)](https://hub.docker.com/r/emapupi/mu-linux-97k) [![Docker Pulls](https://img.shields.io/docker/pulls/emapupi/mu-linux-97k-web?label=web&logo=docker)](https://hub.docker.com/r/emapupi/mu-linux-97k-web) [![Docker Pulls](https://img.shields.io/docker/pulls/emapupi/mu-linux-97k-mu-editor?label=editor&logo=docker)](https://hub.docker.com/r/emapupi/mu-linux-97k-mu-editor) [![Docker Pulls](https://img.shields.io/docker/pulls/emapupi/mu-linux-97k-mysql?label=mysql&logo=docker)](https://hub.docker.com/r/emapupi/mu-linux-97k-mysql) 

[🇦🇷 Español](README.md) | 🇺🇸 English | [🇧🇷 Português](README.pt-BR.md)

Mu Online 0.97k server and client in a single repository. The server (Mu-Linux, based on MuEmu 0.97k) runs natively on Linux, with Docker, a web panel and an optional editor; the client is rebuilt from the original binary and runs on Windows and Linux.

| Folder | Contents |
|---|---|
| `server/` | Server: sources (`Source/`), data (`server/MuServer/`), CMake and Docker |
| `client/` | Client: see its [README](client/README.en.md) |
| `web/`, `editor/` | Web panel and data editor |
| `pterodactyl/`, `Pterodactyl eggs/` | Pterodactyl runtime and eggs |
| `docs/` | Migration guides |

Client and server share the version numbers and ship together in each Release. Up to 0.97.40 the client lived in [Mu-97k-Client-Source](https://github.com/EmanuelCatania/Mu-97k-Client-Source), where its earlier Releases remain.

## What's new in 0.99 (in development)

The 0.99 line adds what Webzen shipped between 0.99.00 and 0.99.60: the Dark
Lord and everything that came with it. It is built with `MU_VERSION_099`; the
0.97 and 0.98 lines are still available with `MU_VERSION_097` and
`MU_VERSION_098`.

- **Dark Lord:** the fifth class, with Leadership as a fifth stat, its
  scepters, its sets and the Cape of Lord. It can be created once the account
  has a character of the level set in `DLCreateLevel_AL*` (220).
- **Dark Lord skills:** Force, Fire Burst, Earthshake, Summon, Critical Damage,
  Electric Spike and Force Wave.
- **Dark Horse and Dark Raven:** the horse is a mount and the raven attacks on
  its own; both level up, and the pet trainer heals and revives them.
- **Kalima:** six levels. Five Symbols of Kundun of the same level make the
  Lost Map, which opens the portal when dropped. Kundun waits on level 6.
- **Ancient sets:** items with a set name and bonuses by number of pieces, with
  their own window. They drop from Kundun.
- **+12 and +13 items,** with their Chaos mixes.
- **Guild:** new three-tab window, ranks (sub-master and battle masters),
  guild **alliances** and **hostile guild**. Commands `/alliance`, `/hostility`
  and `/endhostility`; alliance chat with `@@`.
- **Character selection screen** from 0.99.15.
- **Heart of Dark Lord** (drops in Lorencia, Devias and Noria for low-level
  characters) and **Moon Cake** (off by default).
- A character that belongs to a guild cannot be deleted
  (`CharacterDeleteGuildBlock`).
- The monster class is now 16 bits: indexes no longer stop at 255.
- **Web:** *Daedalus · Dark Lord* theme (the template's original background,
  with the Dark Lord on his horse) and the Dark Lord in the rankings.

**Compatibility:** client and server must both be 0.99.

### Upgrading from 0.98 or 0.97

A 0.98 or 0.97.57 server can be upgraded keeping accounts and characters.

1. **Back up** the database and the volumes.
2. **Images:** the `0.99` tag (`docker-compose.images.yml` already has it).
3. **Database:** nothing to do by hand. On start-up the DataServer creates the
   new tables and columns (Leadership, pets, temporary vault, alliances).
4. **Data:** no files to copy either. On start-up `mu-data upgrade` brings the
   new files, rows and keys into your volumes without overwriting what you
   edited, and works out by itself whether the volume comes from 0.97 or 0.98.
   The summary goes to the container log and the detail to
   `Data/.mu-data/upgrade.log`. See [docs/actualizar-datos.md](docs/actualizar-datos.md).
5. **Taken indexes:** if you had added your own monsters, items or skills on an
   index this version uses for something else (Kalima takes monsters 144–149,
   160, 161, 174–179, 183–197 and 260–275), the log says so on every start-up,
   with the name of your row and the version's. Your row is left alone, but the
   new spawns and bags that name that index will use it: move yours to a free
   index (no version uses 900 and up) together with the spawns and bags that
   name it, and copy the version's row into the taken index (it is in
   `/opt/mu/Factory/Data/`).
6. **From a 0.97 older than 0.97.57:** follow that version's guide first
   (below); the TOML data in `Data/Maps` and `Data/Items` must exist before
   this step.
7. **Client:** ship the 0.99 client through the launcher or by hand.

## What's new in 0.98 (in development)

The 0.98 line reproduces what Webzen added between 0.97.12 and 0.99.00, before
the Dark Lord ("0.97+99"). It is built with `MU_VERSION_098`; the 0.97 line is
still available with `MU_VERSION_097`.

- **Dark Wizard skills:** Decay, Ice Storm and Nova (charged by holding the
  button), with their scrolls.
- **Marlon quests:** *Gain Hero Status* (DW, DK and FE with second class,
  level 220) and *Secret of the Dark Stone* (Blade Knight), which unlocks the
  Dark Knight **combo**. Marlon moves to another map every 20 minutes.
- **0.99 sets:** Dark Soul, Hurricane and Red Spirit, with the Dark Reign
  Blade, the Arrow Viper Bow and the Staff of Kundun. Also the Great Reign
  Crossbow and the four-arrow Triple Shot with the large crossbows.
- **Dark Lord sets for DW and DK:** Light Plate, Adamantine, Dark Steel and
  Dark Master can be worn by wizards and knights. Dark Master needs the second
  class and is not a monster drop.
- **White Wizard event:** an invasion every 4 hours in Lorencia, Devias or
  Noria with destructive ogres; the wizard drops the Wizard's Ring.
- **Friends and mail (F key or the bar button):** Webzen's 0.99 windows, with
  the friend list and online status, friend requests and letters between
  characters showing the writer's animated photo (24 poses). Each letter costs
  1000 zen and is deleted after 30 days (`[Friend] MailDays` in
  `DataServer.ini`). There are no chat rooms: the Chat button opens a whisper.
- Skill tooltip with damage for DK, elf and MG, and a level-up sound.
- 256-entry skill table and a larger icon atlas.
- Docker Hub images with new names: `mu-linux-server`, `-db`, `-web`,
  `-editor` and `-pterodactyl`, with the line tag `0.98`. The web panel warns
  when the server version is not its own.

**Compatibility:** client and server must both be 0.98; a 0.97 client cannot
join a 0.98 server, nor the other way around.

### Upgrading from 0.97

A 0.97 server can be upgraded, keeping accounts and characters, or you can
start from scratch with new volumes. To upgrade:

1. **Back up** the database.
2. **Images:** the new names with the `0.98` tag (`docker-compose.images.yml`
   already uses them).
3. **Database:** no manual steps. On startup the DataServer creates
   `MuServerInfo`, `Friend`, `FriendRequest` and `FriendMail`. Elves with the
   +7 to +10 orb summons are migrated when loaded (those skills move from
   37–40 to 160–163).
4. **Volumes:** `Data/` is a volume, so new files do not arrive on their own.
   Copy from this version:
   - `Data/Skill/Skill.txt`;
   - `Data/Item/Item.txt`, `ItemOption.txt` and `ItemMove.txt`, and in
     `Data/Items/` the files `00-swords`, `04-bows`, `05-staffs`, `07` to `11`
     and `13-helpers`;
   - `Data/Monster/Monster.txt` and `Data/Monster/MonsterMove.txt`;
   - `Data/Quest/` (`Quest.txt`, `QuestObjective.txt` and `QuestReward.txt`);
   - `Data/Events/Invasions/Invasions.toml` and `Spawns.toml`;
   - `Data/EventItemBagManager.txt` and `Data/EventItemBag/037 - White Wizard.txt`;
   - `Data/Text/*/Client.txt`.

   `GameServerInfo - StartUp.dat` is fixed on startup (0.98.00) and
   `DataServer.ini` works without the `[Friend]` section (30 days).
5. **Client:** distribute the 0.98 client through the launcher or by hand.
## What's new in 0.97.57

- **Minotaur Exile event:** Exile becomes a labyrinth for 30 minutes, at 10:00 and 22:00 (server time). Players enter by talking to Daedalus in Lorencia and must reach Theseus at the far end of the map. While it runs, `/move` and the wizard's teleport don't work in Exile.
  - **Monsters:** 5 Asterions that kill in one hit, 20 Minotaurs that take half of the max life per hit (a potion between hits resets the count) and 100 Bone Minotaurs that freeze and slow. None of them can be killed; all of them patrol and chase whoever they see.
  - **Reward:** +5 levels, a Kundun +3, 5 Bless, 5 Soul and 1 Life.
  - Configured in `Data/Events/Minotaur/Minotaur.toml` (schedule, duration, minimum level, monsters, reward). `/minotaurstart` starts it by hand.
- **`compile.sh` to build your server's clients:** it asks for the IP or domain, the server key, which clients (Windows, Linux, web) and which launcher, checks that the tools are installed and leaves the executables split by system. On the VPS it also registers them in MU-Guard and publishes them as a patch. See [docs/compilar-clientes.md](docs/compilar-clientes.md) (Spanish).
- **Wizard's Teleport:** no longer gets stuck if the server doesn't answer the request.
- **Added monsters:** they can borrow another model's sounds and have their own walking speed (`sounds` and `speed` in `Content/monster/spawn.toml`), and they no longer get up after dying. A monster that teleports appears with a fade and a flash.
- **Added textures:** with many added items or sets, the dragon heads of the widescreen bar are no longer drawn with another item's texture.
- **Performance:** less work per frame on maps with many objects (in Noria, capturing the scene takes half as long) and particles grouped by texture. It shows most in the web client on phones.

**Compatibility:** the protocol stays at version 16. The 0.97.56 client can join a 0.97.57 server, but the event needs the 0.97.57 client (it brings the minotaur models).

### How to update from 0.97.56

1. **Images:** `pull`, or the images tagged `0.97.57`, and `docker compose up -d`.
2. **Volumes:** `Data/` is a volume, so new files don't arrive on their own. Copy from this version:
   - `Data/Events/Minotaur/` (the event);
   - `Data/Maps/05-Exile/Spawns.toml` and `Gates.toml`, and `Data/Maps/00-Lorencia/Spawns.toml` (Daedalus);
   - `Data/Monster/Monster.txt` and `Data/Text/*/Monster.txt` (the new monsters and NPCs);
   - `Data/Custom/Encoder/CustomMonster.txt` (the minotaur models);
   - `Data/Command.txt` (`/minotaurstart`);
   - `Data/Message_*.txt`, optional: the event messages are built into the server.

   If you changed any of those files, merge the differences by hand instead of overwriting it.
3. **Client:** ship the 0.97.57 client through the launcher or by hand. With MU-Guard, register the new executable first and rebuild `Data/Guard/Files.txt`.

**Pterodactyl:** select `0.97.57` in `MU_RELEASE_TAG` and copy the same `Data/` files.

If you are coming from an earlier version, also follow the 0.97.56 steps.

## What's new in 0.97.56

- **Web:** in 0.97.55, opening "My account" shut down the web panel and the site answered 502. Fixed.
- An error in a panel page no longer shuts down the site: that page answers 500 and the details go to the log.
- **Site title and server information** (*Settings* in the admin panel): the site name shown in the tab, the menu and the footer, and a sliding strip on the home page with up to 12 facts (version, experience, drop, level cap...), each with an optional detail.
- The web shows map 6 as Stadium and map 17 as Duel Arena.

**Compatibility:** the protocol stays at version 16. The 0.97.56 client and server are compatible with 0.97.55 ones.

### How to update from 0.97.55

1. **Images:** `pull`, or the images tagged `0.97.56`, and `docker compose up -d`. There is no new data, tables or compose files. Updating the web is enough.
2. **Client:** no update needed.

If you are coming from an earlier version, also follow the 0.97.55 steps.

## What's new in 0.97.55

- **Secondary password (optional):** each account can have none, its own password or an authenticator app (2FA with QR). It is asked for once per session, before deleting a character, using the vault, trading, selling, dropping items or leaving the guild.
- **Account from the login screen:** create the account, recover the password and change it without leaving the client. Another button goes back to the server list.
- **Duels:** `/duel` challenges the targeted or named player (level 10 or above). There are three modes: item or zen bet, ranking points and practice. The fight takes place in its own arena, up to 15 points.
- **Portal scrolls per map:** they are the Town Portal Scroll from +1 to +9 and lead to Lorencia, Noria, Devias, Dungeon, Lost Tower, Atlans, Tarkan, Stadium and Icarus.
  - They ignore the map's level requirement but keep the others: no Uniria or Dinorant in Atlans, wings or Dinorant for Icarus.
  - They drop in Devil Square. The ones for the higher maps only drop from the higher level monsters, and less often.
  - Destination, name and tooltip are set per level in `Data/Items/14-potions.toml`.
- **Web panel:**
  - 2FA, backup codes and account recovery;
  - vault unlock and stat point redistribution;
  - duel ranking;
  - the email can be confirmed with a code, if SMTP is configured.
- **Lost phone:** removing the protection with a backup code also asks for a code sent by email. Without SMTP, it waits 72 hours. The game warns on login if there is a pending request, and `/2fa` cancels it.
- **Language:** changing it with the game open also updates the texts sent by the server.
- **Invasions:** the name shown in the notices can be translated.
- Fixes:
  - glowing weapons on the back were covered by the body;
  - notices in the center of the screen were split in the middle of a word;
  - panel items were drawn on top of the skins window;
  - web panel dependencies with known security issues (`nodemailer`, `geoip-lite`).

**Compatibility:** the protocol moves to version 16. **Client and server must be updated together:** a 0.97.54 client cannot log in to a 0.97.55 server, or the other way around.

### How to update from 0.97.54

The database needs no steps: the new tables (`MEMB_SECURITY`, `MEMB_SECURITY_REMOVAL` and `RankingDuel`) are created on startup.

1. **Images:** `pull`, or the images tagged `0.97.55`.
2. **Volumes:** `Data/` is a volume, so new files do not arrive on their own. Copy from this version:
   - `Data/Terrain/Terrain18.att` and `Data/Maps/17-DuelArena/` (duel arena);
   - `Data/Items/14-potions.toml` and `Data/Maps/09-DevilSquare1/Drops.toml` (portals and their drops);
   - `Data/Text/*/Client.txt` and `Data/Message_*.txt` (texts);
   - `Data/Events/Invasions/Invasions.toml`, optional: the translated name of the Golden invasion.

   If you changed any of those files, merge the differences by hand instead of overwriting it.
3. **`.env` (optional):** `SMTP_*` for the email codes and `PROTECTION_REMOVAL_HOURS` for the wait. The new `docker-compose.yml` is required.
4. **JoinServer (optional):** the `[AccountSecurity]` section of `JoinServer.ini` controls accounts created from the client: `ClientRegister` (`0` turns it off), `MaxAccountsPerIp` (3) and `RegisterWindowHours` (24).
5. **Client:** distribute the 0.97.55 client through the launcher or by hand, together with the server. With MU-Guard, register the new executable first and rebuild `Data/Guard/Files.txt`.

**Pterodactyl:** select `0.97.55` in `MU_RELEASE_TAG`, replace the binaries as in 0.97.54 and copy the same `Data/` files.

## What's new in 0.97.54

- **Experience bar:** uses the server's experience curve. It goes back to 0 on
  level up instead of staying stuck at 9.
- **High level cap:** with `MaxCharacterLevel` at 1000 there are no more white
  squares on the life and mana orbs, the AG bar and the buttons, in either the
  desktop or the web client. Experience is shown unsigned past level ~800.
- **Map (Tab):** double-click a walkable spot and the character walks there on
  its own. A click on the world, a skill or a map change cancels it.
- **Blood Castle:** the Linux server builds the event result packet correctly.

**Compatibility:** the protocol stays at version 15. The 0.97.54 client and
server are compatible with 0.97.53 ones.

### How to update from 0.97.53

1. **Images:** `pull`, or the images tagged `0.97.54`, and
   `docker compose up -d`. There is no new data, tables or compose files.
2. **Client:** distribute the 0.97.54 client through the launcher or by hand.

**Pterodactyl:** select `0.97.54` in `MU_RELEASE_TAG` and replace the binaries
as in 0.97.53.

## What's new in 0.97.53

- **No more `item.bmd` or `skill.bmd`:** the client takes item and skill names
  and data only from the catalog the server sends (`Item.txt` and `Skill.txt`).
  Changes made on the server show up in the client without touching client
  files. Fixes empty tooltips on added items and skill damage that did not match
  the server's.
- **Web editor:** the shop and inventory editors list every item in the
  server's `Item.txt`, added ones included. Items without an image are shown as
  a "(?)" of the item's real size.
- **Web client:** leaving the tab in the background no longer disconnects or
  speeds up the game when you come back.
- Fixes: a client crash when skins loaded while server packets were arriving.

**Compatibility:** the protocol stays at version 15, but **the 0.97.53 client
needs a 0.97.53 server**: skill names and the long names of vanilla items now
arrive in the catalog. A 0.97.53 server accepts 0.97.52 clients.

### How to update from 0.97.52

1. **Images:** `pull`, or the images tagged `0.97.53`, and
   `docker compose up -d`. There is no new data, tables or compose files.
   Update the server **before** the clients.
2. **Client:** distribute the 0.97.53 client through the launcher or by hand. If
   `item.bmd` or `skill.bmd` remain in `Content/`, they are no longer used.

**Pterodactyl:** select `0.97.53` in `MU_RELEASE_TAG` and replace the binaries
as in 0.97.52.

## What's new in 0.97.52

- **Live server logs** in the web panel (*Server editor > Server logs*):
  GameServer, ConnectServer, JoinServer and DataServer, with a filter and
  follow mode. It includes a console to request reloads (`common`, `shop`,
  `all`...) without entering the container.
- **Monitor resolutions:** the desktop client and the launcher only offer the
  resolutions the monitor has. If the saved one is missing, the largest one that
  fits is used on startup. This avoids a cut-off screen and a mouse that cannot
  reach the bottom edge.
- **Troubleshooting guide** ([docs/problemas-frecuentes.md](docs/problemas-frecuentes.md),
  in Spanish, and on the [site](https://mu-linux.com/en/docs/troubleshooting/)),
  plus a [Docker Desktop on Windows](https://mu-linux.com/en/docs/docker-desktop/)
  guide. The server warns on startup when `PUBLIC_IP` is empty.
- Fixes: saving the **general CFG** from the panel did not reload it.

**Compatibility:** the protocol stays at version 15. 0.97.51 and 0.97.52
clients and servers mix without problems.

### How to update from 0.97.51

1. **Compose files:** get this version's (`docker-compose.images.yml` or
   `docker-compose.editor.yml`): the editor now mounts the log volume.
2. **Images:** `pull`, or the images tagged `0.97.52`, and
   `docker compose up -d`. There is no new data or tables.
3. **Client:** distribute the 0.97.52 client through the launcher or by hand.

**Pterodactyl:** select `0.97.52` in `MU_RELEASE_TAG` and replace the binaries
as in 0.97.51.

## What's new in 0.97.51

- **Skins.** They change how a character looks, not its stats. Pick them in the
  K window (K key), with tabs for sets, wings, pets and weapons and a rotating
  preview.
  - Completing a game set unlocks it for the account; weapons and shields
    unlock when equipped.
  - Skins in `Content/skin` unlock with a code (`/skin <code>` or from the
    window). Included: Rainbow Spirit wings, the six Blue Eye weapons and the
    Butterfree pet (codes `arcoiris`, `blueeye` and `butterfree`).
  - Configured in `Data/Skins/Skins.toml`, also from the web panel
    (*Server editor > Skins and codes*).
- **Celestial Warden**, a new mixing NPC in Noria (185, 105).
  - Adds a skill to a weapon or shield that lacks one.
  - Tints the glow of +7 or higher items with **Glow Crystals**: 24 colors,
    mixes between crystals and a recipe to remove the color. The base crystal
    drops from the Blood Castle bags.
  - Mixing NPCs are defined in `Data/ChaosMix/Npcs.toml`, and each recipe in
    `Recipes.toml` says which NPC offers it. The chaos box has a **Recipes**
    button with the combination guide.
- **`/ware` warehouses from the panel:** with more than one warehouse, the title
  shows the number and two arrows switch to the previous or next one.
- **Full set bonus** shown in the C panel, with an optional extra for excellent
  sets (`ArmorSetExcellent*` in `GameServerInfo - Common.dat`; at 0 it stays as
  in 0.97k).
- `MU_VERSION` identifies the Webzen version being built (see the
  [client README](client/README.en.md)).
- Fixes:
  - NPCs froze when they came back into the viewport (blacksmith, chaos goblin);
  - emoji showed as boxes in the web version;
  - the web version's screenshot left the frame undrawn;
  - `docker-compose.images.yml` did not include the web version.

**Compatibility:** the protocol stays at version 15, so a 0.97.50 client can
join a 0.97.51 server. The new features use new packets: they need both client
and server at 0.97.51.

### Upgrading from 0.97.50

The database needs no steps: the skin tables (`AccountSkin`, `AccountSkinCode`
and `CharacterSkin`) are created on start.

1. **Images:** `pull`, or the images tagged `0.97.51`.
2. **Volumes:** `Data/` is a volume, so new files do not arrive on their own.
   Copy from this version:
   - `Data/ChaosMix/Npcs.toml` and `Data/ChaosMix/Recipes.toml`;
   - `Data/Skins/Skins.toml`;
   - `Data/Item/Item.txt`, `Data/Monster/Monster.txt` and
     `Data/Custom/Encoder/CustomMonster.txt`;
   - `Data/Maps/03-Noria/Spawns.toml`;
   - `Data/EventItemBag/017` to `022` (Blood Castle);
   - `Data/Text/*/` (`Client.txt`, `Item.txt`, `Monster.txt`).

   The new keys in `GameServerInfo - Common.dat` (`ArmorSetExcellent*`) default
   to 0 if missing.
3. **Client:** hand out the 0.97.51 client through the launcher or by hand.

**Pterodactyl:** select `0.97.51` in `MU_RELEASE_TAG` and replace the binaries
as in 0.97.50.

## What's new in 0.97.50 — end of Phase 5

0.97.50 completes Phase 5: content shared by client and server, server
authority and security.

- **Launcher and updater.** The client is installed and updated with the
  launcher (Windows and Linux, AppImage). The base, the music and the HD pack
  come signed from the project's Releases. Each server's own patches are
  published from `Data/Patches`, or without commands from the web panel, in
  *Server editor > Version and patches*. You can play while it downloads. The
  launcher ships five themes and learns the website, news and servers from the
  ConnectServer. With `RequireLauncher` the client only opens from the
  launcher. See [Launcher](docs/launcher.en.md) and
  [Launcher patches](docs/parches-del-launcher.md).
- **MU-Guard**, client protection (off by default):
  - ticket at login and a guardian that watches the process;
  - tool detections and accepted builds with a memory challenge;
  - file check against `Data/Guard/Files.txt`;
  - limit of open games per PC;
  - warnings and bans with their panel in the website.

  The GameServer adds `CheckClockHack`, which detects speedhack from the pace
  of the client clock. See [MU-Guard](docs/mu-guard.md).
- **Server authority.** The server decides:
  - Chaos recipes, with added recipes in `Data/ChaosMix/Recipes.toml` and
    their editor in the panel;
  - item requirements, durability and prices;
  - skill damage and the real requirements of scrolls and orbs;
  - quests;
  - the warehouse tax (`WarehouseTaxRate`, `WarehouseLockTax`);
  - the physical damage in the character panel.
- **Encrypted content.** The `.toml` files of `Content/` travel in encrypted
  packs.
- **64-bit client only**, with SDL3 and WebGPU (OpenGL as fallback) on
  Windows and Linux.
- **Web version of the client** at the site's `/jugar`, with touch and gamepad
  controls, and login with the site session.
- **Control mode and settings for the Steam Deck.**
- No word filter in chat or names.
- Fixes:
  - the Dinorant lifted the character in the safe zone;
  - dropping from the warehouse left the item in the inventory;
  - armor pieces on the ground showed at another height;
  - the hit quota of area skills did not add up;
  - two textures that were never released.

**Compatibility: the protocol moves to version 15.** CSimpleModulus is removed
from C3/C4 packets, so a client older than 0.97.50 cannot join this server, nor
a 0.97.50 client an older server. With the launcher, players update on their
own.

### Upgrading from 0.97.46

The database needs no steps: the new tables (MU-Guard and the website) are
created on start.

1. **Images:** `pull` as in 0.97.46, or the images tagged `0.97.50`.
   `docker-compose.yml` adds the `mu_patches` volume and the `MU_UPDATE_*`,
   `MU_LAUNCHER_*`, `MU_GUARD_*` and `MU_WEB_GATEWAY_KEY` variables. All of
   them start off.
2. **Volumes:** `Data/` is a volume, so new files do not arrive on their own.
   Copy from this version:
   - `Data/Text/*/` (`Client.txt`, `Item.txt`, `Skill.txt` and the new
     `GlobalText.txt`);
   - `Data/ChaosMix/Recipes.toml`, optional: without it there are no added
     recipes.

   The new keys in `GameServerInfo - Common.dat` (`CheckClockHack*`,
   `WarehouseTax*`) and `ConnectServer.ini` (`[Launcher]`) have defaults if
   missing.
3. **Client:** hand out the 0.97.50 client, built with `ServerPublicKey`,
   through the launcher or by hand. Older clients cannot join.

**Pterodactyl:** import this version's egg, which brings the launcher and
MU-Guard variables. Then select `0.97.50` in `MU_RELEASE_TAG` and replace the
binaries as in 0.97.46.

## What's new in 0.97.46

- **Security: server identity.** Four client flaws present since 0.97.45 are
  fixed, so you should hand out the new client:
  - an edited `server.pub` in `User/Cache` replaced the key compiled in
    `ServerPublicKey`;
  - a fake refusal before the handshake left the connection unencrypted, with
    the account and password readable, with or without a compiled key;
  - with a compiled key, the ConnectServer could answer unencrypted;
  - on a clean install, first contact did not save the key.

  Build the client with your server's key in `ServerPublicKey`: without it, a
  proxy set up by the player can impersonate the server. See
  [Server identity](docs/identidad-del-server.md).
- **Item tooltip from the server.** Item options (`ItemOption.txt`) and wing and
  helper percentages (`GameServerInfo - Character.dat`) come in the catalog.
  Luck no longer shows `+0%`, and reflect, 2nd level wings, life and mana on
  kill and the Dinorant show what the server applies (#203).
- **Improved water and lighting (WebGPU):** login sea with waves and
  reflections, map water with ripples and reflections, per-pixel lights, bloom,
  sky with the 3D camera and underwater effects in Atlans. Per-map profiles are
  in `Content/map/maps.toml`, and everything can be turned off in
  *Advanced > Lighting*.
- Fixes, also with OpenGL: after a map change, Atlans fish and Devias rocks were
  left floating; Mana Shield width; Flame strips and the Hellfire outline.
  Lights last one tick, as in 0.97k.

**Compatibility:** the protocol does not change (version 13). A 0.97.45 client
can join a 0.97.46 server (without the new tooltips) and a 0.97.46 client a
0.97.45 server (with the 0.97k values). The security fixes are in the client.

### Upgrading from 0.97.45

The database does not change.

1. **Images:** `pull` as in 0.97.45, or the images tagged `0.97.46`.
2. **Volumes (optional):** copy `Data/Text/*/Client.txt` from this version
   (texts 81 to 93: tooltips and lighting options). Without them the client
   uses its built-in texts.
3. **Client:** build it with `ServerPublicKey`, the key the GameServer writes to
   its log on start (`[ServerIdentity] Clave publica`).

**Pterodactyl:** select `0.97.46` in `MU_RELEASE_TAG` and replace the binaries
as in 0.97.45.

## What's new in 0.97.45 — Phase 5, first part

This version brings the first half of Phase 5: content shared between client
and server, server authority and security. 0.97.50 completes it.

- **Encrypted channel.** Traffic between the client and the GameServer, and also
  with the ConnectServer, is encrypted and authenticated (XChaCha20-Poly1305
  with X25519 keys signed with Ed25519). Each server has its own identity in
  `Data/Keys/ServerIdentity.key`, which the GameServer generates by itself the
  first time; the client remembers each server's public key and also uses it to
  verify the catalog. See [Server identity](docs/identidad-del-server.md).
- **The client is organized by content.** `Data/` becomes `Content/` (one folder
  per item, monster, NPC, set, map and effect, each with its own `.toml`) and
  `System/` (the minimum needed to start). The player's settings, cache and logs
  go to `User/`. Player packs go in `Packs/`, and the `-hd` and `-uhd` versions
  of a texture sit next to the classic one. The client now ships a ×2 HD texture
  pack. An old installation is moved over with `client/tools/migrar_data.py`
  (see below).
- **Client content from the server.** On the logo screen, the client compares
  its `.toml` files with the ones in the server's `Data/ClientContent` and
  downloads the ones that differ. If the ConnectServer does not answer, it keeps
  what it has.
- **More data in the catalog:** gates, mana, AG and range of skills, item
  stacking and prices, the `/move` list and music per map. The client keeps a
  cache and the server only sends what changed.
- **Server data in TOML.** Per map in `Data/Maps/NN-Name/` (`Map.toml`,
  `Zones.toml`, `Gates.toml`, `Spawns.toml`, `Drops.toml`), items per section in
  `Data/Items/` and invasions in `Data/Events/Invasions/`. The usual `.txt`
  files are still read when the TOML files are missing. Spawns are hot-reloaded
  only on the maps that changed.
- **Server authority:** movement budget, attack speed and auto-potion checks, a
  packets-per-second cap per connection, optional line of sight for area
  skills, explicit rejections the client displays, `AllowableIpList` on Linux
  too and escaped SQL queries.
- **Richer packets:** monster life, expanded CharSet for custom items, stats in
  a single block, details of your own buffs (the C panel shows what each one
  adds), event schedules and the attack speed of other players.
- **GM and administrator sign** above the head, based on the level in
  `Util/GameMaster.txt`: 1 is GM and 2 or more is administrator.
- **Elf summons:** scaling, +7 to +10 orbs and a panel in the admin.
- **Web panel:** per-map editor, with spawns in visual and text mode.
- **Added Chaos recipes** in `Data/ChaosMix/Recipes.toml`, with their own page
  in the web panel.
- **Fonts:** `.ttc` collections, system CJK fonts and simulated bold when the
  family has none.
- **Release builds without test tools.** `debug.log` and `fonts.log` live in
  `User/` and are deleted on exit if the session had no errors, like the
  original `MuError.log`.
- Fixes: Atlans fish, a long name overwrote the character class on x64, arrow
  auto-equip left a ghost pack, pickup with a full inventory, position after a
  `/move`, the close button of the guild panel and the Arena Guard at the
  stadium entrance.

**Compatibility: server 0.97.45 ↔ client 0.97.45.** The protocol moved to
version 13 and is negotiated on connect: with a client or server of another
version, login shows *"wrong version"*. Update both together.

### Upgrading from 0.97.43

The database does not change.

1. **Images.** With the published images compose:

   ```bash
   docker compose -f docker-compose.images.yml pull mu-server mu-web mu-editor
   docker compose -f docker-compose.images.yml up -d
   ```

   To pin the version, use the images tagged `0.97.45`.
2. **Volumes.** You don't need to touch them for the server to work: everything
   new is optional and what is missing keeps the old values. From this
   version's files you can merge:
   - `GameServer/DATA/GameServerInfo - Common.dat`: the authority checks
     (`MoveCheck=2` with `MoveCheckBudget` and `MoveCheckTileTime`,
     `CheckSpeedHack=1`, `CheckAutoPotionHack=1`, `AttackCheck=2`,
     `SkillLineCheck`, `PacketRateCheck` and `PacketRateMax`). The values in the
     file were measured against the client.
   - `Data/Maps/`, `Data/Items/` and `Data/Events/Invasions/`: the data in TOML.
     To move yours without losing changes, generate them from your `.txt` files
     with `mu-data import-maps`, `import-zones`, `import-gates`,
     `import-spawns`, `import-drops`, `import-items` and `import-invasions`, and
     review them with the matching `check-` command.
   - `Data/ClientContent/`: only if you want to hand out client `.toml` files
     from the server. See `Data/ClientContent/LEEME.md`.
   - `Data/Text/*/Client.txt`: new client texts.
   - `Data/Skill/Skill.txt`: elf summons 37 to 40.
3. **Client.** Build it from `client/` with your address and options, as usual
   (see the [client README](client/README.en.md)). The new client no longer
   ships `Data/`, but `Content/` and `System/`. If you had distributed a client
   with `Data/` and your own changes inside it, put that `Data/` next to
   `main.exe` in the new client folder and run
   `python client/tools/migrar_data.py --cliente <that folder>`: without other
   options it shows what it would do, and with `--aplicar` it does it. Whatever
   matches an official version is deleted, and what you changed moves to
   `Packs/datos-anteriores/`, which the client keeps reading. Without migrating,
   an old `Data/` is still read as the last layer, for compatibility.

**Pterodactyl:** select `0.97.45` in `MU_RELEASE_TAG`. The runtime image does
not change. With the server stopped, extract your architecture's archive into a
temporary folder, replace the binaries (`ConnectServer`, `JoinServer`,
`DataServer`, `GameServer`, `mu-data`, `mu-trace`) and `start.sh`, and keep your
`Data/` and INI files.

## What's new in 0.97.43

- **UTF-8 translated texts.** The `.bmd` files in `Data/Local` were always
  converted from Windows-1252, so a UTF-8 translation (Chinese, for example)
  came out broken. UTF-8 is now kept (#48).
- **Passwords with bcrypt.** New accounts and changed passwords are stored with
  bcrypt; old ones are converted on the next login. `GlobalPassword` ships
  empty (disabled).
- **More server checks:** NPC windows, repairing, dropping items and confirming
  a trade require being close; the client's path and the normal attack interval
  are validated, in observe mode.
- **Spawns per map (optional)** in `Data/Maps/NN-Name/Spawns.toml`, with
  invasions in `Data/Events/Invasions/Spawns.toml`, editable from the panel.
- **Invasions:** a chat notice for each monster killed, live monsters per map in
  the events panel (H) and the golden monsters' bags fixed.
- **Emotes** from 5.2 and `/fortnite`, with sound; **`mu-trace`** to inspect the
  GameServer's packets and decisions (Linux); **MinGW** for the server and the
  client.

**Compatibility:** the protocol does not change; older clients get in. The
`memb__pwd` column grows to 60 bytes (`Migrate-password-hash.sql` or the panel).

## What's new in 0.97.42

- **Server exploits:** zen duplication in trade, the Chaos Machine without its
  NPC or with flag 5, walking with items loaded in the machine and kicking
  members of another guild.
- **Area skills without a target cap.** Evil Spirit, Triple Shot, Twisting
  Slash, Rageful Blow, Death Stab, Power Slash and Fire Slash hit everything in
  their radius, not the first 10 on the list. Monster area attacks stay at 5
  players.
- **`/makemob` mobs:** when they die they no longer fill nearby players' target
  lists for 30 minutes.
- **Client:** bigger effect, joint, particle and sprite pools; with many
  monsters on screen, attacks stopped showing.

**Compatibility:** the protocol does not change. Hitting more than 5 targets per
packet needs the 0.97.42 client.

## What's new in 0.97.41

First monorepo Release: client and server ship from the same repository.

- **WebGPU:** with 100 characters casting skills, the client goes from 40 to
  about 80 FPS (item glow on the GPU, indexed draw data and its own staging
  buffer).
- **Graphics errors** in `debug.log` with a fixed code (`[WGPU-E1]` to
  `[WGPU-L2]`); `GraphicsValidation=1` in `[Window]` to report them.
- **Web panel** without known vulnerabilities (15 alerts closed) and on
  **Node 24**.
- **Compose:** on a fresh install, the database was left without tables.

**Compatibility:** with the 0.97.40 server; the protocol does not change.

## What's new in 0.97.40 — Phase 4 completed

- **UTF-8 text end to end.** The server no longer converts to Windows-1252:
  what the player types is what gets stored and what others see. Character and
  guild names in any script (10 and 8 characters, validated and normalized to
  NFC), and chat, whispers, guild notices and `/post` up to 200 bytes. The
  database moves to `utf8mb4`.
- **0.97.40 protocol.** 40-byte character names, 32-byte guild names and
  200-byte chat. Packets that go over 255 bytes with those lengths (character
  list, party, Devil Square ranking) use a C2 header.
- **Translated texts sent by the server.** On entering, each client receives in
  its language the item, monster and skill names, the tooltip lines of custom
  items and the client's own texts. See [Texts and languages](#texts-and-languages).
- **Web panel:** translation editor (`Data/Text`) and custom item editor
  (effects, pose, tooltip and pets in `Data/Custom/Items` and
  `Data/Custom/Pets`), both with the same validation as the server; password
  change, Turnstile and account sorting in the admin panel.
- **Client buff bar:** the server sends each player the time left on each
  effect, its values and who cast it (F3:F1).
- **Per-map fog:** besides the colors, `MapFog.txt` accepts the start and end
  distance of each map's fog (F3:E9).
- **MySQL through the C API.** JoinServer and DataServer use `mysql.h`: on
  Linux, `libmysqlclient`; on Windows, MariaDB Connector/C built statically. No
  MySQL DLL is left next to the servers.
- Fixes: the Blood Castle ranking score arrived two bytes off; the recall packet
  (C3:B0) had the wrong layout with GCC; Rena and Stone stack (`ItemStack.txt`).

**Compatibility: server 0.97.40 ↔ [client 0.97.40](https://github.com/EmanuelCatania/Mu-97k-Client-Source/releases/tag/0.97.40).**
Update both together: the 0.97.30 client reads the packets with the old lengths
and can't get into a 0.97.40 server, and vice versa.

### How to upgrade from 0.97.30

This version **changes the database**. Back it up before starting.

1. **Database.** Follow the [utf8mb4 migration guide](docs/utf8mb4-migracion.md)
   (in Spanish): back up, stop `mu-server` and `mu-web`, and run
   `Migrate-utf8mb4.sql`, `Migrate-0.97.40.sql` and `Procedures.sql`. If your
   database was already `utf8mb4`, the last two are enough. The script stops
   without touching anything if two names would become equal under the new
   collation.
2. **Images.** With the published-images compose:

   ```bash
   docker compose -f docker-compose.images.yml pull mu-server mu-web mu-editor
   docker compose -f docker-compose.images.yml up -d
   ```

   To pin the version, use the images tagged `0.97.40`.
3. **Volumes.** Pulling does not update a persistent volume. From this
   version's files, merge into yours:
   - `GameServer/Data/GameServerInfo - StartUp.dat`: set `ServerVersion` to
     `0.97.40`. **Without it, the new client can't get in** (*"wrong version"*).
   - `Data/Text/`: the whole folder (`Eng`, `Spn`, `Por`). Everything works
     without it, just without translations.
   - `Data/Message_Spn.txt` and `Data/Message_Por.txt`: they are now UTF-8. If
     you modified them, convert your copy from Windows-1252 to UTF-8.
   - `Data/Item/ItemStack.txt`: the `14,021` row (Rena and Stone).
   - `Data/Custom/Encoder/MapFog.txt`: optional, the new distance block.
     Without it, each map uses 2000 to 2700 as before.

**Pterodactyl:** select `0.97.40` in `MU_RELEASE_TAG` and also update the
runtime image, which now installs `libmysqlclient21`. With the server stopped,
extract the archive for your architecture into a temporary folder, replace the
four binaries and `start.sh`, and merge the Data files above, keeping your INI
files. The database migration is the same.

### Texts and languages

The client tells the server its language on connecting (the client's
`[Language] LangSelection`: `Eng`, `Spn` or `Por`), and the server sends it that
language's translations along with the content catalog. They live in
`server/MuServer/Data/Text/<language>/`:

| File | What it translates | Index |
|---|---|---|
| `Item.txt` | item names | section and index from `Item/Item.txt` |
| `Monster.txt` | monster and NPC names | index from `Monster/Monster.txt` |
| `Skill.txt` | skill names | index from `Skill/Skill.txt` |
| `Tooltip.txt` | tooltip lines of custom items | item and line number of the `Custom/Items` JSON |
| `Client.txt` | the client's own texts (options, event panel, buff bar, window title) | each text's number; the comment above says which one it is |
| `GlobalText.txt` | the original interface texts (the client's `Text.bmd`: windows, NPCs, Chaos, notices) | the `Text.bmd` row; the originals are in `Data/Text/Reference/<language>/GlobalText.txt` |

Anything not translated is resolved by the client from its own files, so an
empty file breaks nothing. Rules, which the server and the editor check:

- UTF-8 without BOM, one line per text, no quotes or line breaks inside.
- Up to 63 bytes per monster name, 59 per tooltip line and 299 per
  `GlobalText.txt` row. Item and skill names and `Client.txt` texts have no
  limit.
- In `Client.txt`, each line's `%d`/`%s`/`%u` must be the same as the English
  ones and in the same order: otherwise the client discards the line. In
  `GlobalText.txt`, those of the original row in the same language.
- The texts shown before connecting (login, server select) always come from the
  client's `Text.bmd`: the server only sends them once you enter.

They can be edited by hand or from the web panel's **translation editor**,
which shows the current name next to the translation and reloads the server on
save.

## What's new in 0.97.30 — Phase 3 completed

- The server builds with CMake on Windows x64, Linux x64 and Linux ARM64 (64-bit only). CI covers all three in Debug and Release.
- MySQL Connector/C++ is downloaded at configure time with a pinned version and hash; its binaries are no longer committed.
- Pointer-width fixes in socket, IOCP and timer callbacks, needed for x64.
- Larger send queue for the item catalog the server sends at login.
- GM commands to bring forward Blood Castle, Devil Square, Golden Archer Bingo and invasions without restarting the server.

**Compatibility: server 0.97.30 ↔ [client 0.97.30](https://github.com/EmanuelCatania/Mu-97k-Client-Source/releases/tag/0.97.30).**

### Upgrading from 0.97.20

With Docker, update only the server:

```bash
docker compose -f docker-compose.images.yml pull mu-server
docker compose -f docker-compose.images.yml up -d --no-deps mu-server
```

To pin the version, use the `emapupi/mu-linux-97k:0.97.30` image (amd64 and arm64). Pulling does not update a persistent volume: add the four rows of the new GM commands to your `Data/Command.txt`, as explained in [Administration](#administration-gm-events-and-reloads). MySQL, the website and the editor do not change.

**Building from source (`docker-compose.yml`):** its MySQL service moves from the `mysql:5.7` image to `mysql:8.4.11`, the same version as the published image. A volume created with 5.7 does not start with 8.4: before upgrading, follow the [8.4 migration guide](docs/mysql-8.4-upgrade.md). The published-images compose file already used 8.4 and does not change.

**Pterodactyl:** select `0.97.30` in `MU_RELEASE_TAG`. For existing installations, with the server stopped, extract the archive for your architecture from this Release into a temporary folder, replace the four binaries and `start.sh`, and add the `Command.txt` rows, keeping your INI and Data files.

### Build and run on Windows (without Docker)

1. Requirements: Visual Studio 2022 or 2026 with "Desktop development with C++" (v143 toolset, includes CMake) and MySQL 8.
2. Build from the `server` folder:

   ```
   cmake --preset windows-x64-release
   cmake --build --preset windows-x64-release --parallel 4
   ```

   The executables end up in `server/Source/MuServer/bin/Release/`.
3. Copy each executable into its `server/MuServer/` folder, next to its `.ini`:
   - `ConnectServer/ConnectServer.exe` → `server/MuServer/ConnectServer/`
   - `GameServer/GameServer.exe` → `server/MuServer/GameServer/` (reads data from `server/MuServer/Data/`)
   - `MYSQL/JoinServer/JoinServer.exe` → `server/MuServer/MySQL/JoinServer/`
   - `MYSQL/DataServer/DataServer.exe` → `server/MuServer/MySQL/DataServer/`

   No MySQL DLLs need to be copied: the connector is built into JoinServer and DataServer.
4. Database: run `server/MuServer/MySQL/DB/CreateDatabase.sql` and then `PoblateDatabase.sql`. The default user is `admin` / `asd123`; if you use another one, change it in `DataServer.ini` and `JoinServer.ini`.
5. In `server/MuServer/ConnectServer/ServerList.dat`, set the server IP (`127.0.0.1` to test on the same PC).
6. Start them in this order: DataServer, JoinServer, ConnectServer and GameServer.

The client has the address `mu.server-pups.space` compiled in. To point it at your own server without rebuilding, add the line `127.0.0.1 mu.server-pups.space` to `C:\Windows\System32\drivers\etc\hosts` (as administrator), and remove it when you are done.

#### Windows dependencies

The server only builds as 64-bit: the original MuEmu x86 builds (and its MSBuild solution) were removed. `windows-x64-debug` is also available. JoinServer and DataServer talk to MySQL through the C API (`mysql.h`): CMake downloads the source of **MariaDB Connector/C 3.4.11** (SHA256 pinned in `server/cmake/MuMySQLPackages.cmake`) and builds it as a static library, with Schannel for TLS. Being a C API, it works the same with MSVC and MinGW. MySQL 8.4 authenticates with `caching_sha2_password`, which requires TLS; the connector requests it without verifying the server's self-signed certificate. On Linux the system `libmysqlclient-dev` (or `libmariadb-dev`) is used. Initial configuration requires access to GitHub.

CI builds all four services for Windows x64 and Linux x64/ARM64, Debug and Release. ARM64 remains build-only, without gameplay validation. Phase 3 fixes pointer widths in callbacks, IOCP and timers, and provides a 256 KiB pending send buffer for the login catalog; individual packets remain limited to 8 KiB. Local Windows x64 testing covered login, gameplay, reset, buying/selling and Chaos mixing; it was not a load test.

#### Building with MinGW

The four services and `mu-data` also build with MinGW-w64 (GCC), for x64. The preset cross-compiles from Linux; on Debian/Ubuntu you need `g++-mingw-w64-x86-64-posix` and `ninja-build`:

```sh
cd server
cmake --preset mingw-x64-release
cmake --build --preset mingw-x64-release --parallel 4
```

The `.exe` files end up in `server/out/build/mingw-x64-release/bin/` and are fully static: they don't need the toolchain DLLs. Copy them into `server/MuServer/` just like the MSVC ones. Building with MSYS2 on Windows is not tested yet.

### Administration: GM events and reloads

GM level 1 or higher only, through in-game chat:

| Command | Event |
| --- | --- |
| `/tamastart` | Tamachan |
| `/bcstart` | Blood Castle, all levels |
| `/dsstart` | Devil Square, all levels |
| `/bingostart` | Golden Archer Bingo |
| `/invasionstart <index>` | The invasion `index` in `server/MuServer/Data/Events/Invasions/Invasions.toml` (or, on a server without that file, the index in `Event/InvasionManager.dat`) |

These schedule a single occurrence roughly two minutes later, without editing configured schedules or resetting active events. BC/DS also reject requests while entry is open. Starting an invasion does not reset other invasions. The event must be enabled. New commands record the request and result in `COMMAND_LOG`.

For existing installations, append the four new rows from `server/MuServer/Data/Command.txt` after `/tamastart` and before `end`, in this order: bcstart, dsstart, bingostart, invasionstart. Row order determines command IDs; preserve other configuration.

#### Example: reload shops through Docker

Typing only `shop` or `/reload shops` in the console **does not work**: Linux GameServer does not read commands from stdin. From the host terminal, in the Compose directory:

```sh
docker compose exec -T mu-server sh -c 'printf "shop\n" > "${MU_DATA_PATH:-/opt/mu/Data}/EditorReload.flag"'
```

If you are already inside the server container shell:

```sh
printf 'shop\n' > "${MU_DATA_PATH:-/opt/mu/Data}/EditorReload.flag"
```

The server consumes `EditorReload.flag` within about 10 seconds. Look for `Shop reloaded by editor flag` in the log. For image deployments, add `-f docker-compose.images.yml` to `docker compose`. Without Compose, replace `docker compose exec -T mu-server` with `docker exec <container>`.

Supported tokens: `all`, `common`, `shop`, `monster`, `move`/`gate`, `quest`, `util`, `item`, `skill`, `event`, `eventitembag`, `chaosmix`, `command`, `custom`, `character`, `map`, `hack`. Separate multiple tokens with spaces or commas. Wait for one request to be consumed before sending another. `event` and `all` reinitialize events: do not use them to start an event early or during an active event. Windows retains its reload menu.

## What's new in 0.97.20 — Phase 2 completed

**Compatibility: server 0.97.20 ↔ [client 0.97.20](https://github.com/EmanuelCatania/Mu-97k-Client-Source/releases/tag/0.97.20).** Upgrade both together: the extended item format is incompatible with older clients and the historical Main.dll.

- At login, the server sends the catalog of items, monsters, effects, pets and tooltips. The client receives definitions while keeping model and texture assets locally.
- Each item section supports new indices 32..511 and a 7-byte format. The **Behavior** column reuses a classic item's logic in attacks, skills, mixes and events.
- Item JSON files define effects, inventory poses and tooltip text. Custom equipment also appears on other players and in character selection.
- Pets are configured through JSON. **Pet Rudolph (13,400)** is included: it flies to nearby zen and collects it under server control.
- The DLL Encoder's custom configuration files remain supported as catalog inputs.
- The section/index parsing order in `ItemOption.txt` is fixed for GCC, restoring Triple Shot availability.

### Upgrading from 0.97.00

Back up your Data files before integrating the examples. Do not delete volumes or replace your full custom configurations.

With Docker and the image compose file, update only the server:

```bash
docker compose -f docker-compose.images.yml pull mu-server
# Integrate the Data files listed below before starting the new server.
docker compose -f docker-compose.images.yml up -d --no-deps mu-server
```

The compose file uses `latest`; to pin the version, change only the `mu-server` image to `emapupi/mu-linux-97k:0.97.20`. Images support `linux/amd64` and `linux/arm64`.

**Pulling an image does not update a persistent volume.** From this release's `server/MuServer/Data`, integrate these files into your `/opt/mu/Data` volume:

- `Custom/Items/`: `03_000.json` (Light Spear pose) and `13_400.json` (Rudolph pose and tooltip).
- `Custom/Pets/13_400.json`: Rudolph movement and zen pickup.
- `Custom/Encoder/`: `CustomBow.txt`, `CustomGlow.txt`, `CustomItem.txt`, `CustomMonster.txt`, `ItemPosition.txt` and `MapFog.txt`. Merge existing custom entries instead of overwriting them.
- `Item/Item.txt`: add this release's row **400 inside section 13**, unless already present. Preserve all other rows. If you already use 13,400, resolve that conflict before adding the example.

Install matching assets in client 0.97.20 too. Restart the server and check `[ContentCatalog]` messages, including `13_400.json`, its tooltip and inventory pose. Startup must show `MU Linux server 0.97.20` and the compatible client link.

**MySQL, the web and the editor are unchanged in this release:** no schema migration or image rebuild is required for them. If your installation still uses MySQL 8.0, the [earlier 8.4 migration](docs/mysql-8.4-upgrade.md) is a separate task.

**Pterodactyl:** import the updated server egg, which accepts `0.97.20` without a `v`, and set `MU_RELEASE_TAG` accordingly. The Pterodactyl runtime image only contains dependencies: updating it does not update binaries in the volume. For existing installations, stop the server and extract this Release's `mu-linux-97k-server-amd64.tar.gz` or `mu-linux-97k-server-arm64.tar.gz` into a temporary directory; update the four binaries and `start.sh`, then integrate Data as above while preserving your INI files. Do not blindly reinstall: the installer also extracts configuration and data files. Web and MySQL eggs need no changes. Architecture-specific archives must be attached to the Release before installing this version.

### Adding custom items

The server owns the definitions; the client only needs `.bmd` models and their textures. The source-based client does not require regenerating `item.bmd` or `ClientInfo.bmd`.

1. Add the item row to its section in `Data/Item/Item.txt`. For indices 32..511, specify the classic item to imitate in **Behavior** (for example `00,020`). Copy a complete row from the section and adjust its stats; do not use an abbreviated row containing `...`.
2. Everything else about the item (model, glow, bow, wing, pose, effects, tooltip, pet, stacking and price) goes in `Data/Items/NN-section.toml`, in a table named by its index: `[020]` is item `0,20`. Each file's header lists the keys; `13-helpers.toml` has the full Rudolph example (`13,400`).
3. The model goes in the client, in the item's folder: `Data/Item/NN-section/III/` (the `.bmd` and its textures). With `model = { name = "..." }` the server looks for it there.
4. Check with `mu-data validate /opt/mu/Data`, restart the server and log in again to receive the catalog. With GM permissions, test Rudolph using `/make 13 400`.

A server with the old files (`Custom/Encoder`, `CustomWing.txt`, `ItemStack.txt`, `ItemValue.txt`, `Custom/Items` and `Custom/Pets`) keeps reading them as long as `Data/Items` has no section file. To move them to the new format: `mu-data import-items /opt/mu/Data` and `mu-data check-items /opt/mu/Data`.

See the [complete examples and client asset paths](client/README.en.md#how-to-add-custom-items).

## Base and reference

Based on Kayito's sources.

[![View Kayito's original README](https://img.shields.io/badge/original%20README-Kayito-181717?logo=github)](https://github.com/nicomuratona/MuEmu-0.97k-kayito#readme)

## Credits and goals

- Kayito: MuEmu 0.97k base sources; Trifon Dinev: Simple MU Online Templates used by `mu-web`.
- Native Linux server with epoll and compatibility fixes, MySQL instead of MSSQL, and Docker for VPS deployment.

## Official images

- `emapupi/mu-linux-server` (server), `emapupi/mu-linux-web` (web).
- `emapupi/mu-linux-editor` (editor API), `emapupi/mu-linux-db` (MySQL/init),
  `emapupi/mu-linux-pterodactyl` (egg runtime).
- From 0.98 on the images use these names; the `mu-linux-97k*` ones keep the
  0.97 line, and their 0.97 tags are also copied to the new ones. Use the line
  tag (`0.97` or `0.98`) instead of `latest`.

They are published automatically when a GitHub Release is published
(`.github/workflows/release.yml`): amd64 and arm64, with the Release tag and
`latest`. The same workflow attaches the Pterodactyl files to the Release and updates each
image's overview from `.github/dockerhub/`. It can
be re-run for a tag from *Actions > Release > Run workflow*.

## Update 1 (2026-02-20)

- Web editor for data, accounts, characters, shops, spawns, gates, configuration, items, monsters, drops, backups and snapshots.
- Optional `mu-editor` service with `EditorReload.flag` automatic reload.

## Update 2 (2026-03-26)

- Client fixes for staffs, Character Info, guild, macros and quests; Divine drop and Crystal Sword/Morning Star fixes.

## Update 3 (2026-09-20)

- Server: Blood Castle fix and Tamachan jewel-rain event (the source-based client is required to see it fully).
- `MonsterSetBase.txt`: restored missing normal spawn points and required NPCs in reported maps.
- Docker: CMake uses one job (`-j1`) to prevent OOM on low-memory hosts.
- Architectures: native `linux/amd64` and `linux/arm64` support, using MySQL 8.4 LTS on both.
- Database: upgraded to MySQL 8.4 LTS. Read the [migration guide](docs/mysql-8.4-upgrade.md) before reusing an existing volume.
- ARM64: fixed script parsing and inherited `char` semantics, preventing parsing errors and incorrect disconnects.
- CI: every push, pull request and manual run validates a `linux/arm64` image and startup smoke test.

## Client status

The DLL injection-based client is fully deprecated and has been removed from this repository along with its sources and Encoder executable. Use the [source-based client](client/), which lives in this repository. Old files remain available in Git history. The tables in `server/MuServer/Data/Custom/Encoder/` are retained because the server catalog uses them.

## Quick start

1. Copy `.env.example` to `.env` and set credentials, `PUBLIC_IP` and secrets.
2. Start the stack:

   ```bash
   docker compose up -d --build
   ```

3. Open `44405/tcp` and `55901/tcp`. To limit connections per IP in the host firewall, see [docs/firewall.md](docs/firewall.md) (in Spanish).

For published images without a build:

```bash
docker compose -f docker-compose.images.yml up -d
```

On ARM with 1 GB RAM or less, enable 2 GB swap before the first build. `uname -m`: `x86_64` = amd64, `aarch64` = arm64.

If something does not start (especially with Docker Desktop on Windows: the `.env` not being applied, the client stuck connecting, the editor offline), see [Common installation problems](docs/problemas-frecuentes.md) (in Spanish).

## Environment

`.env` is based on `.env.example`; change values before production.

- MySQL: `MYSQL_ROOT_PASSWORD`, `MYSQL_USER`, `MYSQL_PASSWORD`, `MYSQL_DATABASE`.
- Server: `DB_HOST`, `DB_USER`, `DB_PASS`, `DB_NAME`, `PUBLIC_IP`.
- Web: `WEB_PORT`, `SESSION_SECRET`, `TURNSTILE_SITE_KEY`, `TURNSTILE_SECRET_KEY`, `ADMIN_USER`, `ADMIN_PASS`, `TRUST_PROXY`. `GEOIP_ENABLED` and `ACQUISITION_TRACKING` stay `0`: country flags and registration source stay off until configured. `GEOIP_ENABLED` needs the optional `geoip-lite` package (`INSTALL_GEOIP=1` when building the image). `GEOIP_HIDDEN_COUNTRIES` is an empty list of ISO codes. `RANKINGS_RESETS_FIRST=1` sorts the level and class lists by resets before level. `WEB_RATE_LIMIT_PER_MINUTE` (600 by default) caps requests per minute per IP; behind a proxy it needs `TRUST_PROXY=1`, or every visitor shares the proxy's IP. `SMTP_HOST`, `SMTP_PORT`, `SMTP_SECURE`, `SMTP_USER`, `SMTP_PASS` and `SMTP_FROM` enable the email codes; `PROTECTION_REMOVAL_HOURS` (72) is the wait before an account's protection is removed when there is no email.
- Test data: `SEED_TEST_DATA`; editor: `EDITOR_ENABLED`, `EDITOR_PORT`, `EDITOR_API_URL`, `EDITOR_MAX_BACKUPS`, `EDITOR_MAX_SNAPSHOTS`.
- Web version: `MU_WEB_GATEWAY_KEY`, `MU_WEB_ORIGINS`, `MU_WEB_CLIENT_PATH` (see "Web version (/jugar)").

After changing MySQL credentials, recreate the volume:

```bash
docker compose down -v
docker compose up -d --build
```

## Editor, web panel and notes

The optional editor uses `mu-server` internal volumes:

```bash
docker compose -f docker-compose.yml -f docker-compose.editor.yml up -d --build
```

Every `docker compose` command must use the same files: one that brings up `mu-web` without `docker-compose.editor.yml` recreates it without the editor, and the panel shows "Editor disabled". To avoid repeating the `-f` flags, put them in `.env` (on Windows the separator is `;`):

```bash
COMPOSE_FILE=docker-compose.yml:docker-compose.editor.yml
```

With the published images, `docker-compose.images.yml` already includes the editor and the web version: `COMPOSE_FILE=docker-compose.images.yml`.

### Web version (/jugar)

1. Generate a key with `openssl rand -hex 24` and put it in `MU_WEB_GATEWAY_KEY` in `.env`. The same key is used by `mu-server` and `mu-web`; with fewer than 16 characters the server does not open the bridge and the web version cannot connect.
2. Build the `/jugar` folder on the host with `client/tools/web/stage-site.py <web build> <client folder> web-client`. `MU_WEB_CLIENT_PATH` changes the folder (`./web-client` by default).
3. Recreate both services with your usual files: `docker compose up -d mu-server mu-web`.

The folder is mounted from the host, so it survives recreating the container. Do not copy it inside with `docker cp`: it is lost the next time `mu-web` is recreated, for example when enabling the editor.

The server data (`/opt/mu/Data` and `/opt/mu/GameServer/Data`) lives in the `mu_data` and `mu_gameserver_data` volumes, with or without the editor: what you edit still applies with the editor off. The volumes are filled from the image when created and are not updated afterwards; when moving to another version, copy the new `Data` files by hand, as with the published images. Up to 0.97.50, when building from source, the server used those volumes only with the editor on and took the image data without it: if enabling the editor brings old data (from an earlier install in the same folder), check its date with `docker volume inspect <project>_mu_data --format '{{.CreatedAt}}'` and update it first.

It keeps per-file backups and snapshots of `server/MuServer/Data` and `server/MuServer/GameServer/DATA`. `mu-web` provides registration, login, rankings and news on external port `8085` (internal `8080`). Initial admin is `admin / 123456` and must change password at first login.

- Passwords: the JoinServer and the web panel store them with bcrypt (`PasswordHash=1` in `JoinServer.ini`). Old ones (plain text or MD5, per `MD5Encryption`) still log in and are replaced by the hash the first time each account logs in. `memb__pwd` must hold 60 bytes: the panel widens it on startup, or run `Migrate-password-hash.sql`.
- `GlobalPassword` (logs into any account) now ships empty, i.e. disabled. If your `JoinServer.ini` still has `XwefDastoD`, remove it: it is a public value.
- Save server TXT files as UTF-8 without BOM. Since 0.97.40 the server no longer converts to Windows-1252: an ANSI file with accents looks wrong in the client. Shops live in `server/MuServer/Data/Shop/*.txt`; `-1 -1` auto-places `SlotX SlotY`.
- Use `docker compose logs -f` for logs. Main folders: `Source/`, `server/MuServer/`, `docker/`.

## Website and editor 0.97.20

First visit to /admin: mandatory password change and setup for the default language (ES/EN/PT/UK; the stored default remains ES), classic, Elf, Dark Knight or Dark Wizard theme, and editor connection status. Later changes are available at /admin/settings. Visitors can select their own language using the flags; this does not change the admin/editor language or translate news and game data.

Settings are automatically stored in MySQL (web_site_settings); preserve its volume. Update only emapupi/mu-linux-97k-web:0.97.20 and emapupi/mu-linux-97k-mu-editor:0.97.20 and recreate those services. No server or MySQL rebuild is needed. Editor screens are served by the website; the editor API retains its previous behavior.
