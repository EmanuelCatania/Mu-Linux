# Compilar los clientes de tu server

Cada server reparte su propio `main.exe` (y `main` en Linux), porque lleva
compilada la dirección y la clave del server. `client/tools/compile/compile.sh`
hace eso sin tocar el código: pregunta unos datos, revisa que esté instalado lo
necesario y deja los ejecutables separados por sistema, listos para subir.

> [!IMPORTANT]
> Qué sale desde cada sistema:
>
> - **Desde Windows:** el cliente de Windows completo (DirectX + Vulkan) y su
>   launcher. El de Linux y su launcher se compilan solos en WSL.
> - **Desde Linux:** el cliente de Linux y su launcher. El de Windows sale con
>   MinGW: sólo con Vulkan, y el launcher sin el panel con la web del server.
> - El **cliente web**, desde cualquiera de los dos.
>
> Para el cliente de Windows completo, correr el script **desde Windows**.

## Correrlo

Linux (o WSL):

```bash
bash client/tools/compile/compile.sh
```

Windows: doble clic en `client\tools\compile\compile.cmd`, o desde una consola
de Git (Git Bash):

```bash
bash client/tools/compile/compile.sh
```

`compile.cmd` necesita Git para Windows (`winget install Git.Git`), que trae la
consola donde corre el script.

| Opción | |
|---|---|
| `--yes` | No pregunta: usa las respuestas de la vez anterior. Sirve para recompilar después de actualizar el repo. |
| `--check` | Sólo revisa qué falta instalar. |
| `--config <archivo>` | Otro archivo de respuestas (por defecto `client/tools/compile/compile.conf`). |

## Qué pregunta

| Dato | De dónde sale |
|---|---|
| IP o dominio | La dirección con la que entran los jugadores. Conviene un dominio: si el server se muda, no hay que recompilar. En Cloudflare, el registro va **sin proxy** ("DNS only"). |
| Puertos | ConnectServer (44405) y GameServer (55901), los de siempre. |
| Clave pública del server | El log del GameServer al arrancar: `[ServerIdentity] Clave publica: ...` (64 dígitos). Ver [identidad-del-server.md](identidad-del-server.md). Vacía, el cliente confía en el primer server al que se conecta. El launcher la necesita siempre. |
| CustomerName, ServerSerial, ServerVersion | Tienen que ser iguales a los de `GameServerInfo - StartUp.dat`. Si no, el cliente se queda en "conectando" o el server responde "versión incorrecta". |
| Clientes | Windows, Linux y web. |
| Launcher | Uno de los cinco diseños (fotos en [launcher.md](launcher.md)) y el título de la ventana, o `no`. |
| Cliente base | De dónde baja el launcher el cliente completo. `no`: los Releases de Mu-Linux, sin tus agregados (esos van como parche, ver [parches-del-launcher.md](parches-del-launcher.md)). Con un fork que publica su propia base: su repo (`dueño/repo`), el tag y la clave pública que la firma ([launcher.md](launcher.md)). |

Si el script corre en la carpeta del server con Docker (el VPS), toma de ahí los
valores por defecto: la IP de `PUBLIC_IP` del `.env`, la clave del log del
GameServer y los tres datos de `StartUp.dat`. Sin Docker, los tres datos salen
del `StartUp.dat` del repo.

Las respuestas quedan en `client/tools/compile/compile.conf`, que no se versiona.

## Qué hace falta

El script lo revisa y dice cómo instalar lo que falte:

- **Siempre:** CMake 3.25 o más nuevo, Git y Python 3.
- **Windows, cliente o launcher:** Visual Studio 2022 o más nuevo, con C++ (alcanzan las
  Build Tools) y vcpkg. Si no hay vcpkg, usa el que trae Visual Studio u ofrece
  bajarlo en `~/vcpkg`.
- **Linux:** Ninja, g++, pkg-config, las bibliotecas de desarrollo del
  escritorio y vcpkg. En Debian/Ubuntu, Arch y Fedora arma el comando de
  instalación y ofrece correrlo.
- **Linux desde Windows:** WSL con una distro (`wsl --install -d Ubuntu-24.04`).
  El script copia los fuentes al disco de Linux (compilar sobre `/mnt/c` es
  muchísimo más lento), corre ahí y revisa lo que falte en la distro igual que
  en un Linux.
- **Windows desde Linux:** MinGW-w64 con los headers 12 o más nuevos (Debian 13
  o Ubuntu 25.04; Ubuntu 24.04 trae los 11, con los que compila el launcher pero
  no el `main.exe`).
  Ese `main.exe` sale sólo con Vulkan (sin DirectX) y el launcher sin el panel
  con la web del server (WebView2 es sólo de Visual Studio); en Windows salen
  completos.
- **Web:** Emscripten (emsdk). Si no está, ofrece bajarlo en `~/emsdk`.

La primera compilación tarda: vcpkg compila Dawn (el renderer WebGPU) y lo deja
en caché para las siguientes.

## Qué deja

En `dist/clientes/<versión>/`:

```
windows/main.exe
windows/Launcher/launcher.exe
linux/main
linux/Launcher/launcher        (AppImage, si lo elegiste)
web/                           la carpeta de /jugar
LEEME.txt
```

- `main.exe` / `main` van en la carpeta del juego, junto a `Content/` y
  `System/`; el resto del cliente lo baja el launcher.
- El launcher va en `Launcher/` dentro de la carpeta del juego.
- `web/` es lo que sirve `mu-web` en `/jugar` (`MU_WEB_CLIENT_PATH`, ver el
  README del repo).

El `main.map` (para leer un crash) queda en `client/build/compile/<preset>/`;
no se reparte.

Sale un launcher por cada sistema con cliente elegido (con sólo el cliente web,
el del sistema donde corre el script). Para los dos sin instalar nada está el
workflow de GitHub ([launcher.md](launcher.md)).

## En el VPS

Si el script corre en la carpeta del server con Docker, al final ofrece:

- **Registrar los ejecutables en MU-Guard** (`mu-guard build`, ver
  [mu-guard.md](mu-guard.md)), así el server los reconoce.
- **Publicarlos como parche**: los copia a una carpeta nueva
  `Data/Patches/DDMMAAAA-N` y el server la publica para el launcher (hace falta
  `MU_UPDATE_ENABLED=1`, ver [parches-del-launcher.md](parches-del-launcher.md)).
- **Actualizar `/jugar`** con el cliente web.

En un VPS sin escritorio salen el cliente web, el de Linux y el de Windows con
MinGW, con sus launchers. El de Windows completo se compila en una PC con
Windows y se sube como parche desde el panel web.

## A mano, sin el script

Los datos del server se le pasan a CMake al configurar el cliente:

```bash
cmake --preset windows-sdl3-x64-release -B build/mi-server -DMU_CONNECT_SERVER=mu.miserver.com:44405 -DMU_GAME_SERVER=mu.miserver.com:55901 -DMU_SERVER_KEY=<64 dígitos> -DMU_CUSTOMER_NAME=MiServer -DMU_SERVER_SERIAL=<serial> -DMU_CLIENT_VERSION=0.97.40 -DMU_OUTPUT_DIR=C:/salida
```

```bash
cmake --build build/mi-server --config Release --target mu97k
```

Cada variable que se pasa pisa el valor de `client/src/app/config/ServerConfig.h`;
las que no, quedan como están ahí. `-DMU_SERVER_KEY=none` compila sin clave.
`MU_OUTPUT_DIR` cambia dónde queda el ejecutable (por defecto, `bin/Client`).
