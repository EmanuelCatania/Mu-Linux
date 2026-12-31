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

## What's new and how to upgrade

What's new in each version and the steps to upgrade from the previous one are in the [changelog](CHANGELOG.en.md). The long guides (firewall, launcher, MU-Guard, migrations, common problems) are in [`docs/`](docs/).

## Official images

- `emapupi/mu-linux-98` (server), `emapupi/mu-linux-98-web` (web).
- `emapupi/mu-linux-98-mu-editor` (editor API), `emapupi/mu-linux-98-mysql` (MySQL/init),
  `emapupi/mu-linux-98-pterodactyl` (egg runtime).
- Each game version has its own: the 0.97 ones are `mu-linux-97k*`. `latest` never moves to another version. How they are published (in Spanish): [docs/releases.md](docs/releases.md).

They are published automatically when a GitHub Release is published
(`.github/workflows/release.yml`): amd64 and arm64, with the Release tag and
`latest`. The same workflow attaches the Pterodactyl files to the Release and updates each
image's overview from `.github/dockerhub/`. It can
be re-run for a tag from *Actions > Release > Run workflow*.

Each game version has its own images (`mu-linux-97k`, and from 0.98 on `mu-linux-98`, `mu-linux-99`...), so `latest` never moves to another version. How they are published (in Spanish): [docs/releases.md](docs/releases.md).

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

## Base and reference

Based on Kayito's sources.

[![View Kayito's original README](https://img.shields.io/badge/original%20README-Kayito-181717?logo=github)](https://github.com/nicomuratona/MuEmu-0.97k-kayito#readme)

## Credits and goals

- Kayito: MuEmu 0.97k base sources; Trifon Dinev: Simple MU Online Templates used by `mu-web`.
- Native Linux server with epoll and compatibility fixes, MySQL instead of MSSQL, and Docker for VPS deployment.
