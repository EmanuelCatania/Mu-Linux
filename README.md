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

## Novedades y cómo actualizar

Las novedades de cada versión y los pasos para actualizar desde la anterior están en el [historial de cambios](CHANGELOG.md). Las guías largas (firewall, launcher, MU-Guard, migraciones, problemas frecuentes) están en [`docs/`](docs/).

## Objetivo

- Servidor Linux nativo con epoll y ajustes de compatibilidad.
- MySQL sin dependencias MSSQL.
- Docker listo para VPS y conexión desde el cliente.

## Imágenes oficiales

- `emapupi/mu-linux-99` (server), `emapupi/mu-linux-99-web` (web).
- `emapupi/mu-linux-99-mu-editor` (editor API), `emapupi/mu-linux-99-mysql` (MySQL e init),
  `emapupi/mu-linux-99-pterodactyl` (runtime del egg).
- Cada versión del juego tiene las suyas: las de la 0.97 son `mu-linux-97k*`. `latest` nunca pasa a otra versión. Cómo se publican: [docs/releases.md](docs/releases.md).

Se publican solas al publicar una Release en GitHub (`.github/workflows/release.yml`):
amd64 y arm64, con el tag de la Release y `latest`. El mismo workflow adjunta a la
Release los archivos de Pterodactyl y actualiza el overview de cada imagen desde
`.github/dockerhub/`. Se puede repetir para un tag desde *Actions >
Release > Run workflow*.

Cada versión del juego tiene sus propias imágenes (`mu-linux-97k`, y desde la 0.98 `mu-linux-98`, `mu-linux-99`...), así `latest` nunca pasa a otra versión. Cómo se publican: [docs/releases.md](docs/releases.md).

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

## Base y referencia

Basado en las sources de Kayito.

[![Ver README original de Kayito](https://img.shields.io/badge/README%20original-Kayito-181717?logo=github)](https://github.com/nicomuratona/MuEmu-0.97k-kayito#readme)

## Créditos

- Kayito: sources base MuEmu 0.97k.
- Trifon Dinev: Simple MU Online Templates usado en `mu-web`.
