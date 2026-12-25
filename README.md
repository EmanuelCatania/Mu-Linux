# Mu Linux 97K

[![Sitio web](https://img.shields.io/badge/sitio%20web-mu--linux.com-0ea5e9?logo=googlechrome&logoColor=white)](https://mu-linux.com/es/) [![XERJ Corpus Hub contributor](https://hub.xerj.org/contributors/EmanuelCatania/badge.svg)](https://hub.xerj.org/contributors/EmanuelCatania)

[![Docker Pulls](https://img.shields.io/docker/pulls/emapupi/mu-linux-97k?label=server&logo=docker)](https://hub.docker.com/r/emapupi/mu-linux-97k) [![Docker Pulls](https://img.shields.io/docker/pulls/emapupi/mu-linux-97k-web?label=web&logo=docker)](https://hub.docker.com/r/emapupi/mu-linux-97k-web) [![Docker Pulls](https://img.shields.io/docker/pulls/emapupi/mu-linux-97k-mu-editor?label=editor&logo=docker)](https://hub.docker.com/r/emapupi/mu-linux-97k-mu-editor) [![Docker Pulls](https://img.shields.io/docker/pulls/emapupi/mu-linux-97k-mysql?label=mysql&logo=docker)](https://hub.docker.com/r/emapupi/mu-linux-97k-mysql) 

🇦🇷 Español | [🇺🇸 English](README.en.md) | [🇧🇷 Português](README.pt-BR.md)

Servidor y cliente de Mu Online 0.97k en un solo repositorio. El servidor (Mu-Linux, basado en MuEmu 0.97k) corre de forma nativa en Linux, con Docker, panel web y editor opcional; el cliente está reconstruido desde el binario original y corre en Windows y Linux.

| Carpeta | Qué tiene |
|---|---|
| `server/` | Servidor: fuentes (`Source/`), datos (`server/MuServer/`), CMake y Docker |
| `client/` | Cliente: ver su [README](client/README.md) |
| `web/`, `editor/` | Panel web y editor de datos |
| `pterodactyl/`, `Pterodactyl eggs/` | Runtime y eggs de Pterodactyl |
| `docs/` | Guías de migración |

Cliente y servidor comparten la numeración y salen juntos en cada Release. Hasta 0.97.40 el cliente estaba en [Mu-97k-Client-Source](https://github.com/EmanuelCatania/Mu-97k-Client-Source), donde siguen sus Releases anteriores.

## Novedades de 0.99 (en desarrollo)

La línea 0.99 suma lo que Webzen agregó entre la 0.99.00 y la 0.99.60: el Dark
Lord y todo lo que llegó con él. Se compila con `MU_VERSION_099`; las líneas
0.97 y 0.98 siguen disponibles con `MU_VERSION_097` y `MU_VERSION_098`.

- **Dark Lord:** la quinta clase, con Liderazgo como quinto stat, sus cetros,
  sus sets y la Capa del Lord. Se crea cuando la cuenta tiene un personaje del
  nivel que diga `DLCreateLevel_AL*` (220).
- **Skills del Dark Lord:** Force, Fire Burst, Earthshake, Summon, Critical
  Damage, Electric Spike y Force Wave.
- **Dark Horse y Dark Raven:** el caballo se monta y el cuervo ataca solo; los
  dos suben de nivel, y el entrenador de mascotas los cura y los revive.
- **Kalima:** seis niveles. Cinco Símbolos de Kundun del mismo nivel hacen el
  Mapa Perdido, que al tirarlo abre el portal. En el nivel 6 está Kundun.
- **Sets ancient:** ítems con nombre de set y bonos por cantidad de piezas, con
  su ventana. Caen de Kundun.
- **Ítems +12 y +13,** con sus mezclas del Chaos.
- **Guild:** ventana nueva de tres pestañas, cargos (sub-maestro y maestros de
  batalla), **alianzas** entre guilds y **guild hostil**. Comandos `/alianza`,
  `/hostil` y `/finhostil`; chat de alianza con `@@`.
- **Pantalla de selección de personaje** de la 0.99.15.
- **Corazón del Dark Lord** (cae en Lorencia, Devias y Noria para personajes
  de nivel bajo) y **torta de luna** (apagada por defecto).
- No se puede borrar un personaje que está en un guild
  (`CharacterDeleteGuildBlock`).
- La clase de monstruo pasa a 16 bits: los índices ya no terminan en 255.
- **Web:** tema *Daedalus · Dark Lord* (el fondo original del template, con
  el Dark Lord a caballo) y el Dark Lord en los rankings.

**Compatibilidad:** cliente y server tienen que ser los dos 0.99.

### Cómo actualizar desde 0.98 o 0.97

Se puede actualizar un server 0.98 o 0.97.57 conservando cuentas y personajes.

1. **Backup** de la base y de los volúmenes.
2. **Imágenes:** el tag `0.99` (`docker-compose.images.yml` ya lo trae).
3. **Base de datos:** no hay pasos a mano. Al arrancar, el DataServer crea las
   tablas y columnas nuevas (Liderazgo, mascotas, baúl temporal, alianzas).
4. **Datos:** tampoco hay archivos para copiar. Al arrancar, `mu-data upgrade`
   trae a tus volúmenes los archivos, filas y claves nuevas sin pisar lo que
   editaste, y reconoce solo si el volumen viene de la 0.97 o de la 0.98. El
   resumen sale en el log del contenedor y el detalle queda en
   `Data/.mu-data/upgrade.log`. Ver [docs/actualizar-datos.md](docs/actualizar-datos.md).
5. **Índices ocupados:** si habías agregado monstruos, ítems o skills propios
   en un índice que esta versión usa para otra cosa (Kalima ocupa los
   monstruos 144–149, 160, 161, 174–179, 183–197 y 260–275), el log lo avisa
   en cada arranque con el nombre de tu fila y el de la versión. Tu fila no se
   toca, pero los spawns y bolsas nuevas que nombran ese índice van a usarla:
   mové la tuya a un índice libre (del 900 en adelante no los usa ninguna
   versión) junto con los spawns y bolsas que la nombran, y copiá en el índice
   ocupado la fila de la versión (está en `/opt/mu/Factory/Data/`).
6. **Desde una 0.97 anterior a la 0.97.57:** hacé primero los pasos de su guía
   (más abajo); los datos en TOML de `Data/Maps` y `Data/Items` tienen que
   existir antes de este paso.
7. **Cliente:** repartí el cliente 0.99 por el launcher o a mano.

## Novedades de 0.98 (en desarrollo)

La línea 0.98 reproduce lo que Webzen agregó entre la 0.97.12 y la 0.99.00,
antes del Dark Lord ("0.97+99"). Se compila con `MU_VERSION_098`; la línea 0.97
sigue disponible con `MU_VERSION_097`.

- **Skills del Dark Wizard:** Decay, Ice Storm y Nova (se carga manteniendo el
  botón), con sus pergaminos.
- **Quests de Marlon:** *Gain Hero Status* (DW, DK y FE con segunda clase,
  nivel 220) y *Secret of the Dark Stone* (Blade Knight), que habilita el
  **combo** del Dark Knight. Marlon cambia de mapa cada 20 minutos.
- **Sets de la 0.99:** Dark Soul, Hurricane y Red Spirit, con la Dark Reign
  Blade, el Arrow Viper Bow y el Staff of Kundun. También la Great Reign
  Crossbow y el Triple Shot de cuatro flechas con las ballestas grandes.
- **Sets del Dark Lord para DW y DK:** Light Plate, Adamantine, Dark Steel y
  Dark Master los pueden usar el mago y el caballero. Dark Master pide segunda
  clase y no cae de monstruos.
- **Evento del White Wizard:** invasión cada 4 horas en Lorencia, Devias o
  Noria con ogros destructivos; el mago suelta el Wizard's Ring.
- **Amigos y correo (tecla F o el botón de la barra):** las ventanas de la
  0.99 de Webzen, con la lista de amigos y su estado, pedidos de amistad y
  cartas entre personajes con la foto animada del que la escribe (24 poses).
  Cada carta cuesta 1000 zen y se borra a los 30 días (`[Friend] MailDays` en
  `DataServer.ini`). No hay salas de chat: el botón Chat abre un susurro.
- Tooltip de skill con el daño para DK, elfa y MG, y sonido al subir de nivel.
- Tabla de skills de 256 y atlas de íconos más grande.
- Imágenes de Docker Hub con nombre nuevo: `mu-linux-server`, `-db`, `-web`,
  `-editor` y `-pterodactyl`, con el tag de línea `0.98`. El panel web avisa si
  la versión del server no es la suya.

**Compatibilidad:** cliente y server tienen que ser los dos 0.98; un cliente
0.97 no entra a un server 0.98 ni al revés.

### Cómo actualizar desde 0.97

Se puede actualizar un server 0.97, conservando cuentas y personajes, o empezar
de cero con volúmenes nuevos. Para actualizar:

1. **Backup** de la base.
2. **Imágenes:** los nombres nuevos con el tag `0.98`
   (`docker-compose.images.yml` ya los trae).
3. **Base de datos:** no hay pasos a mano. Al arrancar, el DataServer crea
   `MuServerInfo`, `Friend`, `FriendRequest` y `FriendMail`. Los elfos con
   invocaciones del orbe +7 a +10 se migran solos al cargarse (esos skills
   pasan de 37–40 a 160–163).
4. **Volúmenes:** `Data/` es un volumen, así que los archivos nuevos no llegan
   solos. Copiá de esta versión:
   - `Data/Skill/Skill.txt`;
   - `Data/Item/Item.txt`, `ItemOption.txt` e `ItemMove.txt`, y en
     `Data/Items/` los archivos `00-swords`, `04-bows`, `05-staffs`, `07` a `11`
     y `13-helpers`;
   - `Data/Monster/Monster.txt` y `Data/Monster/MonsterMove.txt`;
   - `Data/Quest/` (`Quest.txt`, `QuestObjective.txt` y `QuestReward.txt`);
   - `Data/Events/Invasions/Invasions.toml` y `Spawns.toml`;
   - `Data/EventItemBagManager.txt` y `Data/EventItemBag/037 - White Wizard.txt`;
   - `Data/Text/*/Client.txt`.

   `GameServerInfo - StartUp.dat` se corrige solo al arrancar (0.98.00) y
   `DataServer.ini` funciona sin la sección `[Friend]` (30 días).
5. **Cliente:** repartí el cliente 0.98 por el launcher o a mano.
## Novedades de 0.97.57

- **Evento Minotaur Exile:** Exile se vuelve un laberinto durante 30 minutos, a las 10:00 y a las 22:00 (hora del server). Se entra hablando con Dédalo en Lorencia y hay que llegar hasta Teseo, al final del mapa. Mientras dura, en Exile no andan `/move` ni el teleport del mago.
  - **Monstruos:** 5 Asterión que matan de un golpe, 20 Minotauros que sacan la mitad de la vida máxima por golpe (una poción entre golpes reinicia la cuenta) y 100 Minotauros de hueso que congelan y dejan lento. Ninguno se puede matar; todos patrullan y persiguen a quien ven.
  - **Premio:** +5 niveles, un Kundun +3, 5 Bless, 5 Soul y 1 Life.
  - Se configura en `Data/Events/Minotaur/Minotaur.toml` (horarios, duración, nivel mínimo, monstruos, premio). `/minotaurstart` lo arranca a mano.
- **`compile.sh` para armar los clientes de tu server:** pregunta la IP o dominio, la clave del server, qué clientes (Windows, Linux, web) y qué launcher, revisa que esté instalado lo necesario y deja los ejecutables separados por sistema. En el VPS además los registra en MU-Guard y los publica como parche. Ver [docs/compilar-clientes.md](docs/compilar-clientes.md).
- **Teleport del mago:** ya no queda trabado si el server no responde al pedido.
- **Monstruos agregados:** pueden tomar los sonidos de otro modelo y tener velocidad propia al caminar (`sounds` y `speed` en `Content/monster/spawn.toml`), y ya no se levantan después de morir. Un monstruo que se teletransporta aparece con fundido y destello.
- **Texturas agregadas:** con muchos items o sets agregados, las cabezas de dragón de la barra en pantalla ancha ya no se dibujan con la textura de otro item.
- **Rendimiento:** menos trabajo por cuadro en mapas con muchos objetos (en Noria, la captura de la escena tarda la mitad) y partículas agrupadas por textura. Se nota más en el cliente web desde el celular.

**Compatibilidad:** el protocolo sigue en la versión 16. El cliente 0.97.56 entra a un server 0.97.57, pero para ver el evento hace falta el cliente 0.97.57 (trae los modelos de los minotauros).

### Cómo actualizar desde 0.97.56

1. **Imágenes:** `pull`, o las imágenes con tag `0.97.57`, y `docker compose up -d`.
2. **Volúmenes:** `Data/` es un volumen, así que los archivos nuevos no llegan solos. Copiá de esta versión:
   - `Data/Events/Minotaur/` (el evento);
   - `Data/Maps/05-Exile/Spawns.toml` y `Gates.toml`, y `Data/Maps/00-Lorencia/Spawns.toml` (Dédalo);
   - `Data/Monster/Monster.txt` y `Data/Text/*/Monster.txt` (los monstruos y NPC nuevos);
   - `Data/Custom/Encoder/CustomMonster.txt` (los modelos de los minotauros);
   - `Data/Command.txt` (`/minotaurstart`);
   - `Data/Message_*.txt`, opcional: los mensajes del evento ya vienen incorporados en el server.

   Si cambiaste alguno de esos archivos, pasá las diferencias a mano en vez de pisarlo.
3. **Cliente:** repartí el cliente 0.97.57 por el launcher o a mano. Con MU-Guard, registrá antes el ejecutable nuevo y rehacé `Data/Guard/Files.txt`.

**Pterodactyl:** seleccioná `0.97.57` en `MU_RELEASE_TAG` y copiá los mismos archivos de `Data/`.

Si venís de una versión anterior, seguí también los pasos de 0.97.56.

## Novedades de 0.97.56

- **Web:** en la 0.97.55, abrir "Mi cuenta" cerraba el panel web y el sitio respondía 502. Corregido.
- Un error en una página del panel ya no cierra el sitio: esa página responde 500 y el detalle queda en el log.
- **Título e información del servidor** (*Configuración* del panel de admin): el nombre del sitio, que se ve en la pestaña, el menú y el pie, y una franja deslizante en el inicio con hasta 12 datos (versión, experiencia, drop, nivel máximo...), cada uno con un detalle opcional.
- La web muestra el mapa 6 como Stadium y el 17 como Duel Arena.

**Compatibilidad:** el protocolo sigue en la versión 16. Cliente y server 0.97.56 son compatibles con los 0.97.55.

### Cómo actualizar desde 0.97.55

1. **Imágenes:** `pull`, o las imágenes con tag `0.97.56`, y `docker compose up -d`. No hay datos, tablas ni archivos de compose nuevos. Alcanza con actualizar la web.
2. **Cliente:** no hace falta actualizarlo.

Si venís de una versión anterior, seguí también los pasos de 0.97.55.

## Novedades de 0.97.55

- **Contraseña secundaria (opcional):** cada cuenta puede elegir entre no tener, una contraseña propia o una app autenticadora (2FA con QR). Se pide una vez por sesión, antes de borrar un personaje, usar el baúl, comerciar, vender, tirar items o salir del guild.
- **Cuenta desde el login:** crear la cuenta, recuperar la contraseña y cambiarla sin salir del cliente. Otro botón vuelve a la lista de servers.
- **Duelos:** `/duel` reta al jugador apuntado o nombrado (nivel 10 o más). Hay tres modos: apuesta de items o zen, puntos para el ranking y práctica. Se pelea en una arena propia hasta 15 puntos.
- **Pergaminos de portal por mapa:** son el Town Portal Scroll de +1 a +9 y llevan a Lorencia, Noria, Devias, Dungeon, Lost Tower, Atlans, Tarkan, Stadium e Icarus.
  - No piden el nivel del mapa, pero sí sus otros requisitos: Atlans sin Uniria ni Dinorant, Icarus con alas o Dinorant.
  - Caen en el Devil Square. Los de los mapas altos, sólo con los monstruos de más nivel y con menos probabilidad.
  - Destino, nombre y tooltip se configuran por nivel en `Data/Items/14-potions.toml`.
- **Panel web:**
  - 2FA, códigos de respaldo y recuperación de la cuenta;
  - desbloqueo del baúl y redistribución de puntos;
  - ranking de duelos;
  - el email se puede confirmar con un código, si se configura el SMTP.
- **Teléfono perdido:** quitar la protección con un código de respaldo pide además un código por mail. Sin SMTP, espera 72 horas. El juego avisa al entrar si hay un pedido pendiente, y `/2fa` lo cancela.
- **Idioma:** cambiarlo con el juego abierto actualiza también los textos que manda el server.
- **Invasiones:** el nombre de los avisos se puede traducir, y la Golden se muestra como "Invasión de Dorados".
- Correcciones:
  - las armas con brillo en la espalda quedaban tapadas por el cuerpo;
  - los avisos del centro de la pantalla se cortaban en medio de una palabra;
  - los items de los paneles se dibujaban encima de la ventana de skins;
  - dependencias del panel web con fallas de seguridad conocidas (`nodemailer`, `geoip-lite`).

**Compatibilidad:** el protocolo pasa a la versión 16. **Cliente y server se actualizan juntos:** un cliente 0.97.54 no entra a un server 0.97.55, ni al revés.

### Cómo actualizar desde 0.97.54

La base de datos no requiere pasos: las tablas nuevas (`MEMB_SECURITY`, `MEMB_SECURITY_REMOVAL` y `RankingDuel`) se crean solas al arrancar.

1. **Imágenes:** `pull`, o las imágenes con tag `0.97.55`.
2. **Volúmenes:** `Data/` es un volumen, así que los archivos nuevos no llegan solos. Copiá de esta versión:
   - `Data/Terrain/Terrain18.att` y `Data/Maps/17-DuelArena/` (arena de duelos);
   - `Data/Items/14-potions.toml` y `Data/Maps/09-DevilSquare1/Drops.toml` (portales y su drop);
   - `Data/Text/*/Client.txt` y `Data/Message_*.txt` (textos);
   - `Data/Events/Invasions/Invasions.toml`, opcional: el nombre traducido de la Golden.

   Si cambiaste alguno de esos archivos, pasá las diferencias a mano en vez de pisarlo.
3. **`.env` (opcional):** `SMTP_*` para los códigos por mail y `PROTECTION_REMOVAL_HOURS` para la espera. Hace falta el `docker-compose.yml` nuevo.
4. **JoinServer (opcional):** la sección `[AccountSecurity]` de `JoinServer.ini` ajusta las cuentas creadas desde el cliente: `ClientRegister` (`0` lo apaga), `MaxAccountsPerIp` (3) y `RegisterWindowHours` (24).
5. **Cliente:** repartí el cliente 0.97.55 por el launcher o a mano, junto con el server. Con MU-Guard, registrá antes el ejecutable nuevo y rehacé `Data/Guard/Files.txt`.

**Pterodactyl:** seleccioná `0.97.55` en `MU_RELEASE_TAG`, reemplazá los binarios como en 0.97.54 y copiá los mismos archivos de `Data/`.

## Novedades de 0.97.54

- **Barra de experiencia:** usa la curva de experiencia del server. Vuelve a 0
  al subir de nivel en vez de quedar clavada en 9.
- **Tope de nivel alto:** con `MaxCharacterLevel` en 1000 ya no aparecen
  cuadros blancos en las esferas de vida y mana, la barra de AG y los botones,
  ni en el cliente de escritorio ni en el web. La experiencia se muestra sin
  signo pasado el nivel ~800.
- **Mapa (Tab):** doble click sobre una zona caminable y el personaje camina
  solo hasta ahí. Un click al mundo, un skill o cambiar de mapa lo cancelan.
- **Blood Castle:** el server en Linux arma bien el paquete con el resultado
  del evento.

**Compatibilidad:** el protocolo sigue en la versión 15. Cliente y server
0.97.54 son compatibles con los 0.97.53.

### Cómo actualizar desde 0.97.53

1. **Imágenes:** `pull`, o las imágenes con tag `0.97.54`, y
   `docker compose up -d`. No hay datos, tablas ni archivos de compose nuevos.
2. **Cliente:** repartí el cliente 0.97.54 por el launcher o a mano.

**Pterodactyl:** seleccioná `0.97.54` en `MU_RELEASE_TAG` y reemplazá los
binarios como en 0.97.53.

## Novedades de 0.97.53

- **Sin `item.bmd` ni `skill.bmd`:** el cliente toma los nombres y datos de items
  y skills sólo del catálogo que manda el server (`Item.txt` y `Skill.txt`). Lo
  que se cambia en el server se ve en el cliente sin tocar archivos del cliente.
  Corrige los tooltips vacíos de items agregados y el daño de skills que no
  coincidía con el del server.
- **Editor web:** el editor de shops y el de inventario listan todos los items
  del `Item.txt` del server, incluidos los agregados. Los que no tienen imagen
  se muestran con un "(?)" del tamaño real del item.
- **Cliente web:** dejar la pestaña en segundo plano ya no desconecta ni acelera
  el juego al volver.
- Correcciones: un cierre del cliente al cargar skins mientras llegaban paquetes
  del server.

**Compatibilidad:** el protocolo sigue en la versión 15, pero **el cliente
0.97.53 necesita un server 0.97.53**: los nombres de los skills y los nombres
largos de los items vanilla llegan ahora en el catálogo. Un server 0.97.53
acepta clientes 0.97.52.

### Cómo actualizar desde 0.97.52

1. **Imágenes:** `pull`, o las imágenes con tag `0.97.53`, y
   `docker compose up -d`. No hay datos, tablas ni archivos de compose nuevos.
   Actualizá el server **antes** que los clientes.
2. **Cliente:** repartí el cliente 0.97.53 por el launcher o a mano. Si quedan
   `item.bmd` o `skill.bmd` en `Content/`, ya no se usan.

**Pterodactyl:** seleccioná `0.97.53` en `MU_RELEASE_TAG` y reemplazá los
binarios como en 0.97.52.

## Novedades de 0.97.52

- **Logs del server en vivo** en el panel web (*Editor servidor > Logs del
  server*): GameServer, ConnectServer, JoinServer y DataServer, con filtro y
  seguimiento. Incluye una consola para pedir recargas (`common`, `shop`,
  `all`...) sin entrar al contenedor.
- **Resoluciones del monitor:** el cliente de escritorio y el launcher sólo
  ofrecen las resoluciones que tiene el monitor. Si la guardada no está, al
  iniciar se usa la más grande que entra. Evita la pantalla cortada y el mouse
  que no llega al borde de abajo.
- **Guía de problemas frecuentes** ([docs/problemas-frecuentes.md](docs/problemas-frecuentes.md)
  y en el [sitio](https://mu-linux.com/es/docs/problemas-frecuentes/)), más una
  guía de [Docker Desktop en Windows](https://mu-linux.com/es/docs/docker-desktop/).
  El server avisa al arrancar si `PUBLIC_IP` está vacío.
- Correcciones: guardar el **CFG general** desde el panel no lo recargaba.

**Compatibilidad:** el protocolo sigue en la versión 15. Cliente y server
0.97.51 y 0.97.52 se mezclan sin problema.

### Cómo actualizar desde 0.97.51

1. **Archivos de compose:** traé los de esta versión (`docker-compose.images.yml`
   o `docker-compose.editor.yml`): el editor monta ahora el volumen de logs.
2. **Imágenes:** `pull`, o las imágenes con tag `0.97.52`, y
   `docker compose up -d`. No hay datos ni tablas nuevas.
3. **Cliente:** repartí el cliente 0.97.52 por el launcher o a mano.

**Pterodactyl:** seleccioná `0.97.52` en `MU_RELEASE_TAG` y reemplazá los
binarios como en 0.97.51.

## Novedades de 0.97.51

- **Skins.** Cambian cómo se ve el personaje, no sus estadísticas. Se eligen en
  la ventana K (tecla K), con pestañas de sets, alas, pets y armas y vista previa
  giratoria.
  - Completar un set del juego lo desbloquea para la cuenta; las armas y escudos
    se desbloquean al equiparlos.
  - Las skins de `Content/skin` se desbloquean con un código (`/skin <código>` o
    desde la ventana). Vienen las alas Rainbow Spirit, las seis armas Blue Eye y
    el pet Butterfree (códigos `arcoiris`, `blueeye` y `butterfree`).
  - Se configuran en `Data/Skins/Skins.toml`, también desde el panel web
    (*Editor servidor > Skins y códigos*).
- **Celestial Warden**, nuevo NPC de mezclas en Noria (185, 105).
  - Agrega un skill a un arma o escudo que no lo tenga.
  - Tiñe el brillo de los +7 o más con **Glow Crystals**: 24 colores, mezclas
    entre cristales y una receta para quitar el color. El cristal base sale de
    las bolsas de Blood Castle.
  - Los NPC de mezclas se definen en `Data/ChaosMix/Npcs.toml` y cada receta de
    `Recipes.toml` dice qué NPC la ofrece. El chaos box tiene un botón
    **Recetas** con la guía de combinaciones.
- **Baúles de `/ware` desde el panel:** con más de un baúl, el título muestra el
  número y dos flechas pasan al anterior o al siguiente.
- **Bonus de set completo** visible en el panel C, con un extra opcional para
  sets excellent (`ArmorSetExcellent*` en `GameServerInfo - Common.dat`; en 0
  queda como en el 0.97k).
- `MU_VERSION` identifica la versión de Webzen que se compila (ver el
  [README del cliente](client/README.md)).
- Correcciones:
  - los NPC se congelaban al volver a entrar al viewport (herrero, chaos goblin);
  - en la versión web los emoji salían como cuadraditos;
  - la captura de pantalla de la versión web dejaba el cuadro sin dibujar;
  - `docker-compose.images.yml` no tenía la versión web.

**Compatibilidad:** el protocolo sigue en la versión 15, así que un cliente
0.97.50 entra a un server 0.97.51. Las funciones nuevas usan paquetes nuevos:
para tenerlas hacen falta cliente y server 0.97.51.

### Cómo actualizar desde 0.97.50

La base de datos no requiere pasos: las tablas de skins (`AccountSkin`,
`AccountSkinCode` y `CharacterSkin`) se crean solas al arrancar.

1. **Imágenes:** `pull`, o las imágenes con tag `0.97.51`.
2. **Volúmenes:** `Data/` es un volumen, así que los archivos nuevos no llegan
   solos. Copiá de esta versión:
   - `Data/ChaosMix/Npcs.toml` y `Data/ChaosMix/Recipes.toml`;
   - `Data/Skins/Skins.toml`;
   - `Data/Item/Item.txt`, `Data/Monster/Monster.txt` y
     `Data/Custom/Encoder/CustomMonster.txt`;
   - `Data/Maps/03-Noria/Spawns.toml`;
   - `Data/EventItemBag/017` a `022` (Blood Castle);
   - `Data/Text/*/` (`Client.txt`, `Item.txt`, `Monster.txt`).

   Las claves nuevas de `GameServerInfo - Common.dat` (`ArmorSetExcellent*`)
   valen 0 si faltan.
3. **Cliente:** repartí el cliente 0.97.51 por el launcher o a mano.

**Pterodactyl:** seleccioná `0.97.51` en `MU_RELEASE_TAG` y reemplazá los
binarios como en 0.97.50.

## Novedades de 0.97.50 — cierre de la Fase 5

La 0.97.50 completa la Fase 5: contenido compartido entre cliente y server,
autoridad del server y seguridad.

- **Launcher y actualizador.** El cliente se instala y se actualiza con el
  launcher (Windows y Linux, AppImage). La base, la música y el pack HD
  salen firmados de las Releases del proyecto. Los parches propios de cada
  server se publican desde `Data/Patches`, o sin comandos desde el panel web,
  en *Editor servidor > Versión y parches*. Se puede jugar mientras baja. El launcher
  trae cinco temas y aprende del ConnectServer la web, las noticias y los
  servers. Con `RequireLauncher` el cliente sólo abre desde el launcher.
  Ver [Launcher](docs/launcher.md) y
  [Parches del launcher](docs/parches-del-launcher.md).
- **MU-Guard**, protección del cliente (apagada por defecto):
  - ticket en el login y guardián que vigila el proceso;
  - detecciones de herramientas y builds aceptados con desafío de memoria;
  - control de archivos contra `Data/Guard/Files.txt`;
  - límite de juegos abiertos por PC;
  - avisos y bans con su panel en la web.

  El GameServer suma `CheckClockHack`, que detecta speedhack por el ritmo del
  reloj del cliente. Ver [MU-Guard](docs/mu-guard.md).
- **Autoridad del server.** El server decide:
  - las recetas del Chaos, con recetas agregadas en
    `Data/ChaosMix/Recipes.toml` y su editor en el panel;
  - requisitos, durabilidad y precios de los items;
  - el daño de los skills y los requisitos reales de pergaminos y orbes;
  - las quests;
  - el impuesto del baúl (`WarehouseTaxRate`, `WarehouseLockTax`);
  - el daño físico del panel de personaje.
- **Contenido cifrado.** Los `.toml` de `Content/` viajan en packs cifrados.
- **Cliente sólo de 64 bits**, con SDL3 y WebGPU (OpenGL de respaldo) en
  Windows y Linux.
- **Versión web del cliente** en `/jugar` del sitio, con controles táctiles y
  mando, e ingreso con la sesión del sitio.
- **Modo de control y ajustes para la Steam Deck.**
- Sin filtro de palabras en el chat ni en los nombres.
- Correcciones:
  - el Dinorant levantaba al personaje en zona segura;
  - tirar al suelo desde el baúl dejaba el item en el inventario;
  - las piezas de armadura en el suelo salían a otra altura;
  - el cupo de impactos de los skills de área no se acumulaba;
  - dos texturas que nunca se liberaban.

**Compatibilidad: el protocolo pasa a la versión 15.** Se quita CSimpleModulus
de los paquetes C3/C4, así que un cliente anterior a 0.97.50 no entra a este
server, ni un cliente 0.97.50 a un server anterior. Con el launcher, los
jugadores actualizan solos.

### Cómo actualizar desde 0.97.46

La base de datos no requiere pasos: las tablas nuevas (MU-Guard y la web) se
crean solas al arrancar.

1. **Imágenes:** `pull` como en 0.97.46, o las imágenes con tag `0.97.50`.
   El `docker-compose.yml` agrega el volumen `mu_patches` y las variables
   `MU_UPDATE_*`, `MU_LAUNCHER_*`, `MU_GUARD_*` y `MU_WEB_GATEWAY_KEY`. Todas
   arrancan apagadas.
2. **Volúmenes:** `Data/` es un volumen, así que los archivos nuevos no llegan
   solos. Copiá de esta versión:
   - `Data/Text/*/` (`Client.txt`, `Item.txt`, `Skill.txt` y el nuevo
     `GlobalText.txt`);
   - `Data/ChaosMix/Recipes.toml`, opcional: sin él no hay recetas agregadas.

   Las claves nuevas de `GameServerInfo - Common.dat` (`CheckClockHack*`,
   `WarehouseTax*`) y de `ConnectServer.ini` (`[Launcher]`) tienen valores por
   defecto si faltan.
3. **Cliente:** repartí el cliente 0.97.50, compilado con `ServerPublicKey`,
   por el launcher o a mano. Los clientes anteriores no entran.

**Pterodactyl:** importá el egg de esta versión, que trae las variables del
launcher y de MU-Guard. Después seleccioná `0.97.50` en `MU_RELEASE_TAG` y
reemplazá los binarios como en 0.97.46.

## Novedades de 0.97.46

- **Seguridad: identidad del server.** Se corrigen cuatro fallas del cliente que
  venían de 0.97.45, así que conviene repartir el cliente nuevo:
  - un `server.pub` editado en `User/Cache` reemplazaba la clave compilada en
    `ServerPublicKey`;
  - un rechazo falso antes del saludo dejaba la conexión sin cifrar, con la
    cuenta y la contraseña legibles, con o sin clave compilada;
  - con clave compilada, el ConnectServer podía contestar sin cifrar;
  - en una instalación limpia, el primer contacto no guardaba la clave.

  Compilá el cliente con la clave de tu server en `ServerPublicKey`: sin ella,
  un proxy armado por el propio jugador puede hacerse pasar por el server. Ver
  [Identidad del server](docs/identidad-del-server.md).
- **Tooltip de items desde el server.** Las opciones de los items
  (`ItemOption.txt`) y los porcentajes de alas y helpers
  (`GameServerInfo - Character.dat`) llegan en el catálogo. La Suerte ya no
  muestra `+0%`, y el reflejo, las alas de 2.º nivel, la vida y el maná al
  matar y el Dinorant muestran lo que aplica el server (#203).
- **Agua e iluminación mejoradas (WebGPU):** mar del login con olas y reflejos,
  agua de los mapas con ondas y reflejos, luces por píxel, resplandor, cielo con
  la cámara 3D y efectos bajo el agua en Atlans. Los perfiles por mapa están en
  `Content/map/maps.toml` y todo se apaga en *Avanzado > Iluminación*.
- Correcciones, también con OpenGL: al cambiar de mapa quedaban peces de Atlans
  y rocas flotando en Devias; el ancho de Mana Shield; franjas de Flame y el
  contorno de Hellfire. Las luces duran un tick, como en el 0.97k.

**Compatibilidad:** el protocolo no cambia (versión 13). Un cliente 0.97.45 entra
a un server 0.97.46 (sin los tooltips nuevos) y un cliente 0.97.46 a un server
0.97.45 (con los valores del 0.97k). Los arreglos de seguridad están en el
cliente.

### Cómo actualizar desde 0.97.45

La base de datos no cambia.

1. **Imágenes:** `pull` como en 0.97.45, o las imágenes con tag `0.97.46`.
2. **Volúmenes (opcional):** copiá `Data/Text/*/Client.txt` de esta versión
   (textos 81 a 93: tooltips y opciones de iluminación). Sin ellos, el cliente
   usa sus textos incorporados.
3. **Cliente:** compilalo con `ServerPublicKey`, la clave que el GameServer
   escribe en su log al arrancar (`[ServerIdentity] Clave publica`).

**Pterodactyl:** seleccioná `0.97.46` en `MU_RELEASE_TAG` y reemplazá los
binarios como en 0.97.45.

## Novedades de 0.97.45 — Fase 5, primera parte

Esta versión trae la primera mitad de la Fase 5: contenido compartido entre
cliente y server, autoridad del server y seguridad. La 0.97.50 la cierra.

- **Canal cifrado.** El tráfico entre el cliente y el GameServer, y también con
  el ConnectServer, va cifrado y autenticado (XChaCha20-Poly1305 con claves
  X25519 firmadas con Ed25519). Cada server tiene su identidad en
  `Data/Keys/ServerIdentity.key`, que el GameServer genera solo la primera vez;
  el cliente recuerda la clave pública de cada server y con ella verifica
  también el catálogo. Ver [Identidad del server](docs/identidad-del-server.md).
- **El cliente se ordena por contenido.** `Data/` pasa a `Content/` (una carpeta
  por item, monstruo, NPC, set, mapa y efecto, cada una con su `.toml`) y
  `System/` (lo mínimo para arrancar). La configuración, la caché y los logs del
  jugador van a `User/`. Los packs del jugador van en `Packs/` y las versiones
  `-hd` y `-uhd` de una textura, al lado de la clásica. El cliente trae ahora un
  pack de texturas HD ×2. Una instalación vieja se pasa con
  `client/tools/migrar_data.py` (ver abajo).
- **Contenido del cliente desde el server.** En la pantalla del logo, el
  cliente compara sus `.toml` con los de `Data/ClientContent` del server y baja
  los que no coinciden. Si el ConnectServer no responde, sigue con lo que tiene.
- **Más datos en el catálogo:** gates, maná, AG y rango de los skills, apilado y
  precios de items, lista de `/move` y música por mapa. El cliente guarda una
  caché y el server sólo le manda lo que cambió.
- **Datos del server en TOML.** Por mapa en `Data/Maps/NN-Nombre/` (`Map.toml`,
  `Zones.toml`, `Gates.toml`, `Spawns.toml`, `Drops.toml`), items por sección en
  `Data/Items/` e invasiones en `Data/Events/Invasions/`. Los `.txt` de siempre
  se siguen leyendo cuando no están los TOML. Los spawns se recargan en caliente
  sólo en los mapas que cambiaron.
- **Autoridad del server:** presupuesto de movimiento, control de velocidad de
  ataque y de auto-pociones, tope de paquetes por segundo por conexión, línea de
  visión opcional para los skills de área, rechazos explícitos que el cliente
  muestra, `AllowableIpList` también en Linux y consultas SQL escapadas.
- **Paquetes más completos:** vida de los monstruos, CharSet expandido para los
  items custom, stats en un solo bloque, detalle de los buffs propios (el panel
  C muestra lo que suma cada uno), horarios de eventos y velocidad de ataque de
  los demás jugadores.
- **Signo de GM y administrador** sobre la cabeza, según el nivel de
  `Util/GameMaster.txt`: 1 es GM y 2 o más, administrador.
- **Invocaciones de la elfa:** escalado, orbes +7 a +10 y panel en el admin.
- **Panel web:** editor por mapa, con los spawns en modo visual y en texto.
- **Recetas del Chaos agregadas** en `Data/ChaosMix/Recipes.toml`, con su página
  en el panel web.
- **Fuentes:** colecciones `.ttc`, fuentes CJK del sistema y negrita simulada
  cuando la familia no la trae.
- **Release sin herramientas de prueba.** `debug.log` y `fonts.log` quedan en
  `User/` y se borran al salir si la sesión no tuvo errores, como el
  `MuError.log` del original.
- Correcciones: peces de Atlans, un nombre largo pisaba la clase del personaje
  en x64, el auto-equipado de flechas dejaba un pack fantasma, pickup con el
  inventario lleno, posición después de un `/move`, botón de cierre del panel de
  guild y el Arena Guard en la entrada del estadio.

**Compatibilidad: server 0.97.45 ↔ cliente 0.97.45.** El protocolo pasó a la
versión 13 y se negocia al conectar: con un cliente o un server de otra versión,
el login muestra *"versión incorrecta"*. Actualizá los dos juntos.

### Cómo actualizar desde 0.97.43

La base de datos no cambia.

1. **Imágenes.** Con el compose de imágenes publicadas:

   ```bash
   docker compose -f docker-compose.images.yml pull mu-server mu-web mu-editor
   docker compose -f docker-compose.images.yml up -d
   ```

   Para fijar la versión, usá las imágenes con tag `0.97.45`.
2. **Volúmenes.** No hace falta tocarlos para que el server ande: lo nuevo es
   opcional y lo que falta usa los valores de antes. Desde los archivos de esta
   versión podés integrar:
   - `GameServer/DATA/GameServerInfo - Common.dat`: los controles de autoridad
     (`MoveCheck=2` con `MoveCheckBudget` y `MoveCheckTileTime`,
     `CheckSpeedHack=1`, `CheckAutoPotionHack=1`, `AttackCheck=2`,
     `SkillLineCheck`, `PacketRateCheck` y `PacketRateMax`). Los valores que
     trae el archivo están medidos contra el cliente.
   - `Data/Maps/`, `Data/Items/` y `Data/Events/Invasions/`: los datos en TOML.
     Para pasar los tuyos sin perder cambios, generalos desde tus `.txt` con
     `mu-data import-maps`, `import-zones`, `import-gates`, `import-spawns`,
     `import-drops`, `import-items` e `import-invasions`, y revisalos con el
     `check-` de cada uno.
   - `Data/ClientContent/`: sólo si querés repartir `.toml` del cliente desde el
     server. Ver `Data/ClientContent/LEEME.md`.
   - `Data/Text/*/Client.txt`: textos nuevos del cliente.
   - `Data/Skill/Skill.txt`: las invocaciones 37 a 40 de la elfa.
3. **Cliente.** Compilalo desde `client/` con tu dirección y tus opciones, como
   siempre (ver el [README del cliente](client/README.md)). El cliente nuevo ya
   no trae `Data/`, sino `Content/` y `System/`. Si tenías distribuido un cliente
   con `Data/` y cambios tuyos adentro, poné ese `Data/` al lado de `main.exe` en
   la carpeta del cliente nuevo y corré
   `python client/tools/migrar_data.py --cliente <esa carpeta>`: sin más opciones
   muestra qué haría y con `--aplicar` lo hace. Lo que sea igual a una versión
   oficial se borra, y lo que hayas cambiado pasa a `Packs/datos-anteriores/`,
   que el cliente sigue leyendo. Sin migrar, un `Data/` viejo se sigue leyendo
   como última capa, por compatibilidad.

**Pterodactyl:** seleccioná `0.97.45` en `MU_RELEASE_TAG`. La imagen de runtime
no cambia. Con el servidor detenido, extraé el archivo de tu arquitectura en una
carpeta temporal, reemplazá los binarios (`ConnectServer`, `JoinServer`,
`DataServer`, `GameServer`, `mu-data`, `mu-trace`) y `start.sh`, y conservá tu
`Data/` y tus INI.

## Novedades de 0.97.43

- **Textos traducidos en UTF-8.** Los `.bmd` de `Data/Local` se convertían
  siempre desde Windows-1252 y una traducción en UTF-8 (por ejemplo, en chino)
  salía rota. Ahora el UTF-8 se respeta (#48).
- **Contraseñas con bcrypt.** Las cuentas nuevas y las que cambian de contraseña
  se guardan con bcrypt; las viejas se convierten solas en el próximo login.
  `GlobalPassword` viene vacía (apagada).
- **Más controles del server:** ventanas de NPC, reparar, tirar items y
  confirmar un trade exigen estar cerca; el camino del cliente y el intervalo
  del ataque normal se validan, en modo observar.
- **Spawns por mapa (opcional)** en `Data/Maps/NN-Nombre/Spawns.toml`, con las
  invasiones en `Data/Events/Invasions/Spawns.toml`, editables desde el panel.
- **Invasiones:** aviso en el chat de cada monstruo muerto, vivos por mapa en el
  panel de eventos (H) y las bolsas de los dorados corregidas.
- **Emotes** de la 5.2 y `/fortnite`, con sonido; **`mu-trace`** para ver los
  paquetes y las decisiones del GameServer (Linux); **MinGW** para el server y
  el cliente.

**Compatibilidad:** el protocolo no cambia, los clientes anteriores entran. La
columna `memb__pwd` pasa a 60 bytes (`Migrate-password-hash.sql` o el panel).

## Novedades de 0.97.42

- **Exploits del server:** duplicar zen en el trade, la Chaos Machine sin su NPC
  o con el flag 5, caminar con items cargados en la máquina y expulsar miembros
  de otro guild.
- **Skills de área sin tope de blancos.** Evil Spirit, Triple Shot, Twisting
  Slash, Rageful Blow, Death Stab, Power Slash y Fire Slash le pegan a todo lo
  que está en su radio, no a los primeros 10 de la lista. El ataque de área de
  los monstruos sigue en 5 jugadores.
- **Mobs de `/makemob`:** al morir ya no ocupan la lista de blancos de los
  jugadores cercanos durante 30 minutos.
- **Cliente:** pools de efectos, joints, partículas y sprites más grandes; con
  muchos monstruos en pantalla dejaban de verse los ataques.

**Compatibilidad:** el protocolo no cambia. Para pegarle a más de 5 blancos por
paquete hace falta el cliente 0.97.42.

## Novedades de 0.97.41

Primera Release del monorepo: cliente y server salen del mismo repositorio.

- **WebGPU:** con 100 personajes lanzando skills, el cliente pasa de 40 a unos
  80 FPS (brillo de los items en la GPU, datos de dibujo indexados y buffer de
  staging propio).
- **Errores gráficos** en `debug.log` con un código fijo (`[WGPU-E1]` a
  `[WGPU-L2]`); `GraphicsValidation=1` en `[Window]` para reportarlos.
- **Panel web** sin vulnerabilidades conocidas (15 alertas cerradas) y en
  **Node 24**.
- **Compose:** en una instalación nueva, la base quedaba sin tablas.

**Compatibilidad:** con el server 0.97.40; el protocolo no cambia.

## Novedades de 0.97.40 — cierre de la Fase 4

- **Texto en UTF-8 de punta a punta.** El server deja de convertir a
  Windows-1252: lo que el jugador escribe es lo que se guarda y lo que ven los
  demás. Nombres de personaje y guild en cualquier escritura (10 y 8
  caracteres, validados y normalizados a NFC), y chat, susurros, avisos de guild
  y `/post` de hasta 200 bytes. La base pasa a `utf8mb4`.
- **Protocolo 0.97.40.** Nombres de personaje de 40 bytes y de guild de 32, y
  chat de 200. Los paquetes que con esos largos pasan de 255 bytes (lista de
  personajes, party, ranking de Devil Square) van con header C2.
- **Textos traducidos que manda el server.** Al entrar, cada cliente recibe en
  su idioma los nombres de items, monstruos y skills, las líneas de tooltip de
  los items custom y los textos propios del cliente. Ver
  [Textos e idiomas](#textos-e-idiomas).
- **Panel web:** editor de traducciones (`Data/Text`) y editor de items custom
  (efectos, pose, tooltip y pets de `Data/Custom/Items` y `Data/Custom/Pets`),
  los dos con la misma validación que el server; cambio de contraseña, Turnstile
  y orden de cuentas en el panel de administración.
- **Barra de buffs del cliente:** el server le manda a cada jugador el tiempo
  que le queda a cada efecto, sus valores y quién lo lanzó (F3:F1).
- **Niebla por mapa:** `MapFog.txt` acepta, además de los colores, la distancia
  de inicio y fin de la niebla de cada mapa (F3:E9).
- **MySQL con la API en C.** JoinServer y DataServer usan `mysql.h`: en Linux,
  `libmysqlclient`; en Windows, MariaDB Connector/C compilado estático. Ya no
  queda ninguna DLL de MySQL junto a los servers.
- Correcciones: el puntaje del ranking de Blood Castle llegaba corrido dos
  bytes; el paquete de recall (C3:B0) tenía el layout equivocado con GCC; Rena y
  Stone se apilan (`ItemStack.txt`).

**Compatibilidad: server 0.97.40 ↔ [cliente 0.97.40](https://github.com/EmanuelCatania/Mu-97k-Client-Source/releases/tag/0.97.40).**
Actualizá los dos juntos: el cliente 0.97.30 lee los paquetes con los largos
viejos y no entra a un server 0.97.40, y al revés.

### Cómo actualizar desde 0.97.30

Esta versión **cambia la base de datos**. Hacé un backup antes de empezar.

1. **Base de datos.** Seguí la [guía de migración a utf8mb4](docs/utf8mb4-migracion.md):
   backup, detener `mu-server` y `mu-web`, y correr `Migrate-utf8mb4.sql`,
   `Migrate-0.97.40.sql` y `Procedures.sql`. Si tu base ya estaba en `utf8mb4`,
   alcanza con los dos últimos. El script se detiene sin tocar nada si dos
   nombres pasarían a ser iguales con la collation nueva.
2. **Imágenes.** Con el compose de imágenes publicadas:

   ```bash
   docker compose -f docker-compose.images.yml pull mu-server mu-web mu-editor
   docker compose -f docker-compose.images.yml up -d
   ```

   Para fijar la versión, usá las imágenes con tag `0.97.40`.
3. **Volúmenes.** Un volumen persistente no se actualiza con el pull. Integrá
   en el tuyo, desde los archivos de esta versión:
   - `GameServer/Data/GameServerInfo - StartUp.dat`: cambiá `ServerVersion` a
     `0.97.40`. **Sin esto, el cliente nuevo no entra** (*"versión incorrecta"*).
   - `Data/Text/`: la carpeta completa (`Eng`, `Spn`, `Por`). Sin ella todo
     funciona, pero sin traducciones.
   - `Data/Message_Spn.txt` y `Data/Message_Por.txt`: ahora están en UTF-8. Si
     los modificaste, convertí tu copia de Windows-1252 a UTF-8.
   - `Data/Item/ItemStack.txt`: la fila `14,021` (Rena y Stone).
   - `Data/Custom/Encoder/MapFog.txt`: opcional, el bloque nuevo de
     distancias. Sin él, cada mapa usa 2000 a 2700 como antes.

**Pterodactyl:** seleccioná `0.97.40` en `MU_RELEASE_TAG` y actualizá también la
imagen de runtime, que ahora instala `libmysqlclient21`. Con el servidor
detenido, extraé el archivo de tu arquitectura en una carpeta temporal,
reemplazá los cuatro binarios y `start.sh`, e integrá los archivos de Data de
arriba conservando tus INI. La migración de la base es la misma.

### Textos e idiomas

El cliente le dice al server su idioma al conectarse (`[Language]
LangSelection` del cliente: `Eng`, `Spn` o `Por`), y el server le manda las
traducciones de ese idioma junto con el catálogo de contenido. Están en
`server/MuServer/Data/Text/<idioma>/`:

| Archivo | Qué traduce | Índice |
|---|---|---|
| `Item.txt` | nombres de items | sección e índice de `Item/Item.txt` |
| `Monster.txt` | nombres de monstruos y NPCs | índice de `Monster/Monster.txt` |
| `Skill.txt` | nombres de skills | índice de `Skill/Skill.txt` |
| `Tooltip.txt` | líneas del tooltip de los items custom | item y número de línea del JSON de `Custom/Items` |
| `Client.txt` | textos propios del cliente (opciones, panel de eventos, barra de buffs, título de la ventana) | el número de cada texto; el comentario de arriba dice cuál es |
| `GlobalText.txt` | textos de la interfaz original (los del `Text.bmd` del cliente: ventanas, NPCs, Chaos, avisos) | la fila del `Text.bmd`; las originales están en `Data/Text/Reference/<idioma>/GlobalText.txt` |

Lo que no está traducido lo resuelve el cliente con sus propios archivos, así
que un archivo vacío no rompe nada. Reglas, que el server y el editor
verifican:

- UTF-8 sin BOM, una línea por texto, sin comillas ni saltos de línea adentro.
- Hasta 63 bytes por nombre de monstruo, 59 por línea de tooltip y 299 por fila
  de `GlobalText.txt`. Los nombres de items y skills y los textos de
  `Client.txt` no tienen máximo.
- En `Client.txt`, los `%d`/`%s`/`%u` de cada línea tienen que ser los mismos que
  los del inglés y en el mismo orden: si no, el cliente descarta la línea. En
  `GlobalText.txt`, los de la fila original del mismo idioma.
- Los textos de antes de conectarse (login, selección de server) salen siempre
  del `Text.bmd` del cliente: el server los manda recién al entrar.

Se pueden editar a mano o desde el **editor de traducciones** del panel web,
que muestra el nombre actual al lado de la traducción y recarga el server al
guardar.

## Novedades de 0.97.30 — cierre de la Fase 3

- El server compila con CMake en Windows x64, Linux x64 y Linux ARM64 (sólo 64 bits). El CI cubre las tres en Debug y Release.
- MySQL Connector/C++ se descarga en el configure con versión y hash fijos; sus binarios ya no se versionan.
- Correcciones del ancho de puntero en callbacks de sockets, IOCP y timers, necesarias para x64.
- Cola de envío ampliada para el catálogo de items que el server manda al iniciar sesión.
- Comandos GM para adelantar Blood Castle, Devil Square, Golden Archer Bingo e invasiones sin reiniciar el server.

**Compatibilidad: server 0.97.30 ↔ [cliente 0.97.30](https://github.com/EmanuelCatania/Mu-97k-Client-Source/releases/tag/0.97.30).**

### Cómo actualizar desde 0.97.20

Con Docker, actualizá únicamente el server:

```bash
docker compose -f docker-compose.images.yml pull mu-server
docker compose -f docker-compose.images.yml up -d --no-deps mu-server
```

Para fijar la versión, usá la imagen `emapupi/mu-linux-97k:0.97.30` (amd64 y arm64). Un volumen persistente no se actualiza con el pull: agregá en tu `Data/Command.txt` las cuatro filas de los comandos GM nuevos, como se explica en [Administración](#administración-eventos-gm-y-recargas). MySQL, la web y el editor no cambian.

**Compilando desde el código (`docker-compose.yml`):** su servicio MySQL pasa de la imagen `mysql:5.7` a `mysql:8.4.11`, la misma versión que la imagen publicada. Un volumen creado con 5.7 no arranca con 8.4: antes de actualizar, seguí la [guía de migración a 8.4](docs/mysql-8.4-upgrade.md). El compose de imágenes publicadas ya usaba 8.4 y no cambia.

**Pterodactyl:** seleccioná `0.97.30` en `MU_RELEASE_TAG`. En instalaciones existentes, con el servidor detenido, extraé el archivo de tu arquitectura de este Release en una carpeta temporal, reemplazá los cuatro binarios y `start.sh`, y agregá las filas de `Command.txt`, conservando tus INI y Data.

### Compilar y correr en Windows (sin Docker)

1. Requisitos: Visual Studio 2022 o 2026 con "Desarrollo para el escritorio con C++" (toolset v143, incluye CMake) y MySQL 8.
2. Compilar desde la carpeta `server`:

   ```
   cmake --preset windows-x64-release
   cmake --build --preset windows-x64-release --parallel 4
   ```

   Los ejecutables quedan en `server/Source/MuServer/bin/Release/`.
3. Copiar cada ejecutable a su carpeta de `server/MuServer/`, junto a su `.ini`:
   - `ConnectServer/ConnectServer.exe` → `server/MuServer/ConnectServer/`
   - `GameServer/GameServer.exe` → `server/MuServer/GameServer/` (lee los datos de `server/MuServer/Data/`)
   - `MYSQL/JoinServer/JoinServer.exe` → `server/MuServer/MySQL/JoinServer/`
   - `MYSQL/DataServer/DataServer.exe` → `server/MuServer/MySQL/DataServer/`

   No hace falta copiar ninguna DLL de MySQL: el conector queda compilado dentro de JoinServer y DataServer.
4. Base de datos: ejecutar `server/MuServer/MySQL/DB/CreateDatabase.sql` y después `PoblateDatabase.sql`. El usuario por defecto es `admin` / `asd123`; si usás otro, cambialo en `DataServer.ini` y `JoinServer.ini`.
5. En `server/MuServer/ConnectServer/ServerList.dat`, poner la IP del server (`127.0.0.1` para probar en la misma PC).
6. Arrancar en este orden: DataServer, JoinServer, ConnectServer y GameServer.

El cliente trae compilada la dirección `mu.server-pups.space`. Para apuntarlo a un server propio sin recompilar, agregar en `C:\Windows\System32\drivers\etc\hosts` (como administrador) la línea `127.0.0.1 mu.server-pups.space`, y sacarla al terminar.

#### Dependencias en Windows

El server sólo se compila en 64 bits: los builds x86 del MuEmu original (y su solución MSBuild) se quitaron. También está `windows-x64-debug`. JoinServer y DataServer hablan con MySQL por la API en C (`mysql.h`): CMake descarga el código fuente de **MariaDB Connector/C 3.4.11** (SHA256 fijado en `server/cmake/MuMySQLPackages.cmake`) y lo compila como biblioteca estática, con Schannel para TLS. Al ser API en C sirve igual con MSVC y con MinGW. MySQL 8.4 autentica con `caching_sha2_password`, que necesita TLS; el conector lo pide sin verificar el certificado autofirmado del server. En Linux se usa `libmysqlclient-dev` (o `libmariadb-dev`) del sistema. El primer configure requiere acceso a GitHub.

Los cuatro servicios compilan en el CI para Windows x64 y Linux x64/ARM64, Debug y Release. ARM64 sigue como compilado, no probado en partida. Fase 3 incluye correcciones del ancho de puntero en callbacks, IOCP y timers, y una cola de envío de 256 KiB para el catálogo de login; el límite individual sigue en 8 KiB. La prueba local de Windows x64 cubrió login, partida, reset, compra/venta y Chaos; no equivale a una prueba de carga.

#### Compilar con MinGW

Los cuatro servicios y `mu-data` también compilan con MinGW-w64 (GCC), en x64. El preset es para compilación cruzada desde Linux; en Debian/Ubuntu hacen falta `g++-mingw-w64-x86-64-posix` y `ninja-build`:

```sh
cd server
cmake --preset mingw-x64-release
cmake --build --preset mingw-x64-release --parallel 4
```

Los `.exe` quedan en `server/out/build/mingw-x64-release/bin/` y salen estáticos: no piden las DLL del toolchain. Se copian a `server/MuServer/` igual que los de MSVC. Compilar con MSYS2 desde Windows todavía no está probado.

### Administración: eventos GM y recargas

Sólo GM nivel 1 o superior, desde el chat del juego:

| Comando | Evento |
| --- | --- |
| `/tamastart` | Tamachan |
| `/bcstart` | Blood Castle, todos los niveles |
| `/dsstart` | Devil Square, todos los niveles |
| `/bingostart` | Golden Archer Bingo |
| `/invasionstart <indice>` | `index` de la invasión en `server/MuServer/Data/Events/Invasions/Invasions.toml` (o, en un server sin ese archivo, el índice de `Event/InvasionManager.dat`) |

Programan una sola ejecución aproximadamente dos minutos después, sin modificar los horarios del archivo ni reiniciar eventos activos. BC/DS también rechazan el pedido con la entrada abierta. Iniciar una invasión no reinicia las demás. El evento debe estar habilitado. Los nuevos comandos registran el pedido y resultado en `COMMAND_LOG`.

En instalaciones existentes, agregar las cuatro filas nuevas de `server/MuServer/Data/Command.txt` después de `/tamastart` y antes de `end`, en este orden: bcstart, dsstart, bingostart, invasionstart. El orden determina el ID; conservar el resto de la configuración.

#### Ejemplo: recargar tiendas desde Docker

Escribir sólo `shop` o `/reload shops` en la consola **no funciona**: el GameServer Linux no lee órdenes desde stdin. Desde la terminal del host, en la carpeta del Compose:

```sh
docker compose exec -T mu-server sh -c 'printf "shop\n" > "${MU_DATA_PATH:-/opt/mu/Data}/EditorReload.flag"'
```

Si ya estás dentro de la shell del contenedor del servidor:

```sh
printf 'shop\n' > "${MU_DATA_PATH:-/opt/mu/Data}/EditorReload.flag"
```

El servidor consume `EditorReload.flag` en unos 10 segundos. Confirmar `Shop reloaded by editor flag` en el log. En despliegues con `docker-compose.images.yml`, agregar `-f docker-compose.images.yml` a `docker compose`. Sin Compose, usar `docker exec <contenedor>` en lugar de `docker compose exec -T mu-server`.

Tokens disponibles: `all`, `common`, `shop`, `monster`, `move`/`gate`, `quest`, `util`, `item`, `skill`, `event`, `eventitembag`, `chaosmix`, `command`, `custom`, `character`, `map`, `hack`. Se pueden separar con espacios o comas. Esperar a que se consuma un pedido antes de enviar otro. `event` y `all` reinicializan eventos: no usarlos para adelantar uno ni durante un evento activo. Windows conserva las recargas del menú.

## Novedades de 0.97.20 — cierre de la Fase 2

**Compatibilidad: server 0.97.20 ↔ [cliente 0.97.20](https://github.com/EmanuelCatania/Mu-97k-Client-Source/releases/tag/0.97.20).** Actualizá ambos juntos: el formato extendido de items no es compatible con clientes anteriores ni con el Main.dll histórico.

- El servidor envía al iniciar sesión el catálogo de items, monstruos, efectos, pets y tooltips. El cliente recibe sus definiciones y conserva los modelos y texturas en sus archivos.
- Cada sección admite items nuevos con índices 32..511 y formato de 7 bytes. La columna **Comportamiento** permite reutilizar la lógica de un item clásico en ataques, skills, mezclas y eventos.
- Los JSON de items permiten definir efectos, pose en el inventario y textos del tooltip. El equipo custom se muestra también en otros jugadores y en la selección de personajes.
- Los pets se configuran en JSON. Se incluye **Pet Rudolph (13,400)**, que vuela hacia el zen cercano y lo recoge bajo control del servidor.
- Se conservan los archivos de customs del Encoder del DLL como entrada del catálogo.
- Se corrige la lectura de sección e índice en `ItemOption.txt` con GCC, que impedía que apareciera Triple Shot.

### Cómo actualizar desde 0.97.00

Hacé un backup de tus archivos de Data antes de integrar los ejemplos. No borres los volúmenes ni reemplaces tus configuraciones personalizadas completas.

Con Docker y el compose de imágenes, actualizá únicamente el server:

```bash
docker compose -f docker-compose.images.yml pull mu-server
# Integrá los archivos de Data indicados abajo antes de iniciar el server nuevo.
docker compose -f docker-compose.images.yml up -d --no-deps mu-server
```

El compose usa `latest`; para fijar la versión, cambiá sólo la imagen de `mu-server` a `emapupi/mu-linux-97k:0.97.20`. Hay imágenes para `linux/amd64` y `linux/arm64`.

**Un volumen persistente no se actualiza con el pull.** Desde los archivos de esta versión en `server/MuServer/Data`, integrá en tu volumen `/opt/mu/Data`:

- `Custom/Items/`: `03_000.json` (pose de Light Spear) y `13_400.json` (pose y tooltip de Rudolph).
- `Custom/Pets/13_400.json`: movimiento y recogida de zen de Rudolph.
- `Custom/Encoder/`: `CustomBow.txt`, `CustomGlow.txt`, `CustomItem.txt`, `CustomMonster.txt`, `ItemPosition.txt` y `MapFog.txt`. Si ya tenés customs, fusioná sus entradas; no los sobrescribas.
- `Item/Item.txt`: agregá la fila **400 dentro de la sección 13** de esta versión, si no existe. Conservá el resto de tus filas. Si ya usás 13,400, resolvé ese conflicto antes de incorporar el ejemplo.

Instalá también los assets correspondientes en el cliente 0.97.20. Reiniciá el server y comprobá los mensajes `[ContentCatalog]`, incluyendo `13_400.json`, su tooltip y su pose. El inicio debe mostrar `MU Linux server 0.97.20` y el enlace al cliente compatible.

**MySQL, la web y el editor no cambian en esta entrega:** no hay migración de esquema ni se requiere reconstruir sus imágenes. Si tu instalación aún usa MySQL 8.0, la [migración previa a 8.4](docs/mysql-8.4-upgrade.md) es un trabajo separado.

**Pterodactyl:** importá el egg de server actualizado, que admite el tag `0.97.20` sin `v`, y seleccioná ese valor en `MU_RELEASE_TAG`. La imagen de runtime de Pterodactyl sólo contiene dependencias: actualizarla no cambia los binarios del volumen. En instalaciones existentes, con el servidor detenido, extraé el archivo `mu-linux-97k-server-amd64.tar.gz` o `mu-linux-97k-server-arm64.tar.gz` de este Release en una carpeta temporal; actualizá los cuatro binarios y `start.sh`, e integrá Data como arriba conservando tus INI. No reinstales a ciegas: el instalador extrae también configuraciones y datos. Los eggs de web y MySQL no necesitan cambios. Los archivos por arquitectura deben estar adjuntos al Release antes de instalar esta versión.

### Cómo agregar items custom

El servidor es la fuente de las definiciones; el cliente sólo necesita los modelos `.bmd` y sus texturas. No se regenera `item.bmd` ni `ClientInfo.bmd` para el cliente basado en sources.

1. Agregá la fila del item en su sección de `Data/Item/Item.txt`. Para índices 32..511, indicá el item clásico que imita en **Comportamiento** (por ejemplo `00,020`). Copiá una fila completa de la sección y ajustá sus estadísticas; no uses una fila abreviada con `...`.
2. Lo demás del item (modelo, brillo, arco, ala, pose, efectos, tooltip, pet, apilado y precio) va en `Data/Items/NN-sección.toml`, en una tabla con su índice: `[020]` es el item `0,20`. El encabezado de cada archivo lista las claves; `13-helpers.toml` tiene el ejemplo completo de Rudolph (`13,400`).
3. El modelo va en el cliente, en la carpeta del item: `Data/Item/NN-sección/III/` (el `.bmd` y sus texturas). Con `model = { name = "..." }` el server lo busca ahí.
4. Revisá con `mu-data validate /opt/mu/Data`, reiniciá el servidor y volvé a iniciar sesión para recibir el catálogo. Con permisos GM, probá `/make 13 400` para Rudolph.

Un server con los archivos de antes (`Custom/Encoder`, `CustomWing.txt`, `ItemStack.txt`, `ItemValue.txt`, `Custom/Items` y `Custom/Pets`) los sigue leyendo mientras `Data/Items` no tenga ningún archivo de sección. Para pasarlos al formato nuevo: `mu-data import-items /opt/mu/Data` y `mu-data check-items /opt/mu/Data`.

Consultá los [ejemplos completos y las rutas de assets del cliente](client/README.md#cómo-agregar-items-custom).

## Base y referencia

Basado en las sources de Kayito.

[![Ver README original de Kayito](https://img.shields.io/badge/README%20original-Kayito-181717?logo=github)](https://github.com/nicomuratona/MuEmu-0.97k-kayito#readme)

## Créditos

- Kayito: sources base MuEmu 0.97k.
- Trifon Dinev: Simple MU Online Templates usado en `mu-web`.

## Objetivo

- Servidor Linux nativo con epoll y ajustes de compatibilidad.
- MySQL sin dependencias MSSQL.
- Docker listo para VPS y conexión desde el cliente.

## Imágenes oficiales

- `emapupi/mu-linux-server` (server), `emapupi/mu-linux-web` (web).
- `emapupi/mu-linux-editor` (editor API), `emapupi/mu-linux-db` (MySQL e init),
  `emapupi/mu-linux-pterodactyl` (runtime del egg).
- Desde la 0.98 las imágenes se llaman así; las `mu-linux-97k*` quedan con la
  línea 0.97 y sus tags 0.97 también están copiados en las nuevas. Usá el tag de
  la línea (`0.97` o `0.98`) en vez de `latest`.

Se publican solas al publicar una Release en GitHub (`.github/workflows/release.yml`):
amd64 y arm64, con el tag de la Release y `latest`. El mismo workflow adjunta a la
Release los archivos de Pterodactyl y actualiza el overview de cada imagen desde
`.github/dockerhub/`. Se puede repetir para un tag desde *Actions >
Release > Run workflow*.

## Update 1 (2026-02-20)

- Editor web de data, cuentas, personajes, shops, spawns, gates, CFG, items, monsters, drops, backups y snapshots.
- Servicio opcional `mu-editor` con recarga automática mediante `EditorReload.flag`.

## Update 2 (2026-03-26)

- Fixes de cliente para staffs, Character Info, guild, macros y quests; drop Divine y Crystal Sword/Morning Star.

## Update 3 (2026-09-20)

- Server: corrección de Blood Castle y evento de lluvia de joyas con Tamachan (requiere cliente basado en sources para verse completo).
- `MonsterSetBase.txt`: restaurados spawn points normales faltantes y NPCs necesarios en los mapas reportados.
- Docker: CMake limitado a un trabajo (`-j1`) para evitar OOM en hosts con poca memoria.
- Arquitecturas: soporte nativo `linux/amd64` y `linux/arm64`, con MySQL 8.4 LTS para ambas.
- Base de datos: actualización a MySQL 8.4 LTS. Consultá la [guía de migración](docs/mysql-8.4-upgrade.md) antes de reutilizar un volumen existente.
- ARM64: corrección de lectura de scripts y semántica heredada de `char`, evitando errores de parseo y desconexiones incorrectas.
- CI: cada push, PR y ejecución manual valida una imagen `linux/arm64` y un smoke test de inicio.

## Estado del cliente

El cliente basado en inyección de DLL está completamente deprecado y fue retirado de este repositorio junto con sus fuentes y el Encoder ejecutable. Usá el [cliente basado en sources](client/), que está en este repositorio. Los archivos antiguos siguen disponibles en la historia de Git. Las tablas de `server/MuServer/Data/Custom/Encoder/` se conservan porque las consume el catálogo del servidor.

## Inicio rápido

1. Copiá `.env.example` a `.env` y ajustá credenciales, `PUBLIC_IP` y secretos.
2. Levantá el stack:

   ```bash
   docker compose up -d --build
   ```

3. Abrí `44405/tcp` y `55901/tcp`. Para limitar conexiones por IP desde el firewall del host, ver [docs/firewall.md](docs/firewall.md).

Para imágenes publicadas sin build:

```bash
docker compose -f docker-compose.images.yml up -d
```

En ARM con 1 GB de RAM o menos, habilitá 2 GB de swap antes del primer build. `uname -m`: `x86_64` = amd64, `aarch64` = arm64.

Si algo no arranca (sobre todo con Docker Desktop en Windows: el `.env` que no se aplica, el cliente que se queda conectando, el editor sin conexión), ver [Problemas frecuentes al instalar](docs/problemas-frecuentes.md).

## Variables de entorno

`.env` se basa en `.env.example`. Cambiá los valores antes de producción.

- MySQL: `MYSQL_ROOT_PASSWORD`, `MYSQL_USER`, `MYSQL_PASSWORD`, `MYSQL_DATABASE`.
- Servidor: `DB_HOST`, `DB_USER`, `DB_PASS`, `DB_NAME`, `PUBLIC_IP`.
- Web: `WEB_PORT`, `SESSION_SECRET`, `TURNSTILE_SITE_KEY`, `TURNSTILE_SECRET_KEY`, `ADMIN_USER`, `ADMIN_PASS`, `TRUST_PROXY`. `GEOIP_ENABLED` y `ACQUISITION_TRACKING` quedan en `0`: las banderas de país y el origen del registro no se activan hasta configurarlos. `GEOIP_ENABLED` necesita el paquete opcional `geoip-lite` (`INSTALL_GEOIP=1` al construir la imagen). `GEOIP_HIDDEN_COUNTRIES` es una lista vacía de códigos ISO. `RANKINGS_RESETS_FIRST=1` ordena las listas de nivel y clase por resets antes que por nivel. `WEB_RATE_LIMIT_PER_MINUTE` (600 por defecto) es el tope de peticiones por minuto y por IP; detrás de un proxy necesita `TRUST_PROXY=1`, o todos los visitantes comparten la IP del proxy. `SMTP_HOST`, `SMTP_PORT`, `SMTP_SECURE`, `SMTP_USER`, `SMTP_PASS` y `SMTP_FROM` activan los códigos por mail; `PROTECTION_REMOVAL_HOURS` (72) es la espera para quitar la protección de una cuenta cuando no hay mail.
- Datos de prueba: `SEED_TEST_DATA` (`1` carga cuentas, `0` deja DB limpia).
- Editor: `EDITOR_ENABLED`, `EDITOR_PORT`, `EDITOR_API_URL`, `EDITOR_MAX_BACKUPS`, `EDITOR_MAX_SNAPSHOTS`.
- Versión web: `MU_WEB_GATEWAY_KEY`, `MU_WEB_ORIGINS`, `MU_WEB_CLIENT_PATH` (ver "Versión web (/jugar)").

Al cambiar credenciales MySQL tras el primer inicio, recreá el volumen:

```bash
docker compose down -v
docker compose up -d --build
```

## Editor y panel web

El editor es opcional y usa los volúmenes internos de `mu-server`:

```bash
docker compose -f docker-compose.yml -f docker-compose.editor.yml up -d --build
```

Todos los `docker compose` tienen que llevar los mismos archivos: uno que levanta `mu-web` sin `docker-compose.editor.yml` lo recrea sin el editor y el panel muestra "Editor deshabilitado". Para no repetir los `-f`, ponelos en el `.env` (en Windows el separador es `;`):

```bash
COMPOSE_FILE=docker-compose.yml:docker-compose.editor.yml
```

Con las imágenes publicadas, `docker-compose.images.yml` ya trae el editor y la versión web: `COMPOSE_FILE=docker-compose.images.yml`.

### Versión web (/jugar)

1. Generá una clave con `openssl rand -hex 24` y ponela en `MU_WEB_GATEWAY_KEY` del `.env`. Es la misma para `mu-server` y `mu-web`; con menos de 16 caracteres el server no abre el puente y la web no conecta.
2. Armá la carpeta de `/jugar` en el host con `client/tools/web/stage-site.py <build web> <carpeta del cliente> web-client`. `MU_WEB_CLIENT_PATH` cambia la carpeta (por defecto `./web-client`).
3. Recreá los dos servicios con los archivos de siempre: `docker compose up -d mu-server mu-web`.

La carpeta se monta desde el host, así que sobrevive a recrear el contenedor. No la copies adentro con `docker cp`: se pierde la próxima vez que `mu-web` se recree, por ejemplo al activar el editor.

Los datos del server (`/opt/mu/Data` y `/opt/mu/GameServer/Data`) viven en los volúmenes `mu_data` y `mu_gameserver_data`, con o sin el editor: lo que se edita sigue valiendo con el editor apagado. Los volúmenes se llenan desde la imagen al crearse y después no se actualizan solos; al pasar a otra versión, los archivos nuevos de `Data` se copian a mano, como con las imágenes publicadas. Hasta 0.97.50, compilando, el server usaba esos volúmenes sólo con el editor prendido y sin él tomaba los datos de la imagen: si prender el editor trae datos viejos (de una instalación anterior en la misma carpeta), revisá la fecha con `docker volume inspect <proyecto>_mu_data --format '{{.CreatedAt}}'` y actualizalos antes de seguir.

Mantiene backups por archivo y snapshots de `server/MuServer/Data` y `server/MuServer/GameServer/DATA`. `mu-web` ofrece registro, login, rankings y noticias en el puerto externo `8085` (interno `8080`). Admin inicial: `admin / 123456`, con cambio obligatorio al primer login. Incluye editores gráficos para cuentas, personajes, inventario, shops, spawns, gates, configuración, GM, eventos, drops y customs.

## Datos, seguridad y logs

- Contraseñas: el JoinServer y el panel las guardan con bcrypt (`PasswordHash=1` en `JoinServer.ini`). Las viejas (texto o MD5, según `MD5Encryption`) siguen entrando y se reemplazan por el hash la primera vez que cada cuenta entra. Hace falta `memb__pwd` de 60 bytes: el panel lo ajusta al arrancar, o corré `Migrate-password-hash.sql`.
- `GlobalPassword` (entra a cualquier cuenta) viene vacía, o sea apagada. Si tu `JoinServer.ini` todavía tiene `XwefDastoD`, borrala: es un valor público.
- Guardá los TXT del servidor en UTF-8 sin BOM. Desde 0.97.40 el server ya no convierte a Windows-1252: un archivo en ANSI con acentos se ve mal en el cliente.
- Shops: `server/MuServer/Data/Shop/*.txt`; `SlotX SlotY` en `-1 -1` autoubica el ítem.
- Mensajes: `server/MuServer/Data/Message_Eng.txt`, `Message_Spn.txt`, `Message_Por.txt` y `server/MuServer/Data/Util/Notice.txt`.
- Logs: `docker compose logs -f`.

Estructura: `server/Source/` (fuentes), `server/MuServer/` (data), `server/docker/` (imágenes y scripts) y `client/` (cliente).

## Web y editor 0.97.20

Primer inicio en /admin: cambio obligatorio de contraseña y asistente de idioma predeterminado (ES/EN/PT/UK, el valor inicial sigue siendo ES), diseño clásico, Elf, Dark Knight o Dark Wizard y estado de conexión del editor. Después se modifica desde /admin/settings. Cada visitante puede elegir su idioma con las banderas; no cambia el idioma del admin/editor ni traduce noticias o datos del juego.

La configuración se guarda automáticamente en MySQL (web_site_settings); conserve su volumen. Actualice únicamente las imágenes emapupi/mu-linux-97k-web:0.97.20 y emapupi/mu-linux-97k-mu-editor:0.97.20 y recree esos servicios. No hace falta reconstruir el servidor ni MySQL. Las pantallas del editor se sirven desde la web; su API conserva el comportamiento anterior.
