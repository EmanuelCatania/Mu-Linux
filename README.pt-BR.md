# Mu Linux 97K

[![Site](https://img.shields.io/badge/site-mu--linux.com-0ea5e9?logo=googlechrome&logoColor=white)](https://mu-linux.com/pt-br/) [![XERJ Corpus Hub contributor](https://hub.xerj.org/contributors/EmanuelCatania/badge.svg)](https://hub.xerj.org/contributors/EmanuelCatania)

[![Docker Pulls](https://img.shields.io/docker/pulls/emapupi/mu-linux-97k?label=server&logo=docker)](https://hub.docker.com/r/emapupi/mu-linux-97k) [![Docker Pulls](https://img.shields.io/docker/pulls/emapupi/mu-linux-97k-web?label=web&logo=docker)](https://hub.docker.com/r/emapupi/mu-linux-97k-web) [![Docker Pulls](https://img.shields.io/docker/pulls/emapupi/mu-linux-97k-mu-editor?label=editor&logo=docker)](https://hub.docker.com/r/emapupi/mu-linux-97k-mu-editor) [![Docker Pulls](https://img.shields.io/docker/pulls/emapupi/mu-linux-97k-mysql?label=mysql&logo=docker)](https://hub.docker.com/r/emapupi/mu-linux-97k-mysql) 

[🇦🇷 Español](README.md) | [🇺🇸 English](README.en.md) | 🇧🇷 Português

Servidor e cliente do Mu Online 0.97k num único repositório. O servidor (Mu-Linux, baseado no MuEmu 0.97k) roda nativamente no Linux, com Docker, painel web e editor opcional; o cliente é reconstruído a partir do binário original e roda no Windows e no Linux.

| Pasta | O que contém |
|---|---|
| `server/` | Servidor: fontes (`Source/`), dados (`server/MuServer/`), CMake e Docker |
| `client/` | Cliente: veja o [README](client/README.pt-BR.md) |
| `web/`, `editor/` | Painel web e editor de dados |
| `pterodactyl/`, `Pterodactyl eggs/` | Runtime e eggs do Pterodactyl |
| `docs/` | Guias de migração |

Cliente e servidor compartilham a numeração e saem juntos em cada Release. Até a 0.97.40 o cliente ficava em [Mu-97k-Client-Source](https://github.com/EmanuelCatania/Mu-97k-Client-Source), onde continuam os Releases anteriores.

## Novidades e como atualizar

As novidades de cada versão e os passos para atualizar a partir da anterior estão no [histórico de mudanças](CHANGELOG.pt-BR.md). Os guias longos (firewall, launcher, MU-Guard, migrações, problemas frequentes) estão em [`docs/`](docs/).

## Imagens oficiais

- `emapupi/mu-linux-99` (server), `emapupi/mu-linux-99-web` (web).
- `emapupi/mu-linux-99-mu-editor` (API do editor), `emapupi/mu-linux-99-mysql` (MySQL/init),
  `emapupi/mu-linux-99-pterodactyl` (runtime do egg).
- Cada versão do jogo tem as suas: as da 0.97 são `mu-linux-97k*`. `latest` nunca passa para outra versão. Como são publicadas (em espanhol): [docs/releases.md](docs/releases.md).

São publicadas sozinhas ao publicar uma Release no GitHub
(`.github/workflows/release.yml`): amd64 e arm64, com o tag da Release e `latest`.
O mesmo workflow anexa à Release os arquivos do Pterodactyl e atualiza o overview
de cada imagem a partir de `.github/dockerhub/`. Dá para repetir para
um tag em *Actions > Release > Run workflow*.

Cada versão do jogo tem suas próprias imagens (`mu-linux-97k` e, a partir da 0.98, `mu-linux-98`, `mu-linux-99`...), assim `latest` nunca passa para outra versão. Como são publicadas (em espanhol): [docs/releases.md](docs/releases.md).

## Estado do cliente

O cliente baseado em injeção de DLL está totalmente descontinuado e foi removido deste repositório junto com suas fontes e o executável do Encoder. Use o [cliente baseado em sources](client/), que está neste repositório. Os arquivos antigos continuam disponíveis no histórico do Git. As tabelas de `server/MuServer/Data/Custom/Encoder/` são mantidas porque o catálogo do servidor as utiliza.

## Início rápido

1. Copie `.env.example` para `.env` e configure credenciais, `PUBLIC_IP` e secrets.
2. Inicie a stack:

   ```bash
   docker compose up -d --build
   ```

3. Abra `44405/tcp` e `55901/tcp`. Para limitar conexões por IP no firewall do host, veja [docs/firewall.md](docs/firewall.md) (em espanhol).

Para imagens publicadas sem build:

```bash
docker compose -f docker-compose.images.yml up -d
```

Em ARM com 1 GB de RAM ou menos, ative 2 GB de swap antes do primeiro build. `uname -m`: `x86_64` = amd64, `aarch64` = arm64.

Se algo não inicia (principalmente com o Docker Desktop no Windows: o `.env` que não é aplicado, o cliente parado em "conectando", o editor sem conexão), veja [Problemas frequentes na instalação](docs/problemas-frecuentes.md) (em espanhol).

## Ambiente

`.env` usa `.env.example` como base; altere os valores antes de produção.

- MySQL: `MYSQL_ROOT_PASSWORD`, `MYSQL_USER`, `MYSQL_PASSWORD`, `MYSQL_DATABASE`.
- Servidor: `DB_HOST`, `DB_USER`, `DB_PASS`, `DB_NAME`, `PUBLIC_IP`.
- Web: `WEB_PORT`, `SESSION_SECRET`, `TURNSTILE_SITE_KEY`, `TURNSTILE_SECRET_KEY`, `ADMIN_USER`, `ADMIN_PASS`, `TRUST_PROXY`. `GEOIP_ENABLED` e `ACQUISITION_TRACKING` ficam em `0`: bandeiras de país e origem do cadastro só ligam quando configurados. `GEOIP_ENABLED` precisa do pacote opcional `geoip-lite` (`INSTALL_GEOIP=1` ao construir a imagem). `GEOIP_HIDDEN_COUNTRIES` é uma lista vazia de códigos ISO. `RANKINGS_RESETS_FIRST=1` ordena as listas de nível e classe por resets antes do nível. `WEB_RATE_LIMIT_PER_MINUTE` (600 por padrão) limita as requisições por minuto e por IP; atrás de um proxy precisa de `TRUST_PROXY=1`, senão todos os visitantes compartilham o IP do proxy. `SMTP_HOST`, `SMTP_PORT`, `SMTP_SECURE`, `SMTP_USER`, `SMTP_PASS` e `SMTP_FROM` ativam os códigos por email; `PROTECTION_REMOVAL_HOURS` (72) é a espera para remover a proteção de uma conta quando não há email.
- Dados de teste: `SEED_TEST_DATA`; editor: `EDITOR_ENABLED`, `EDITOR_PORT`, `EDITOR_API_URL`, `EDITOR_MAX_BACKUPS`, `EDITOR_MAX_SNAPSHOTS`.
- Versão web: `MU_WEB_GATEWAY_KEY`, `MU_WEB_ORIGINS`, `MU_WEB_CLIENT_PATH` (veja "Versão web (/jugar)").

Depois de mudar credenciais MySQL, recrie o volume:

```bash
docker compose down -v
docker compose up -d --build
```

## Editor, painel web e notas

O editor opcional usa os volumes internos do `mu-server`:

```bash
docker compose -f docker-compose.yml -f docker-compose.editor.yml up -d --build
```

Todos os `docker compose` precisam usar os mesmos arquivos: um que sobe o `mu-web` sem `docker-compose.editor.yml` o recria sem o editor, e o painel mostra "Editor desabilitado". Para não repetir os `-f`, coloque-os no `.env` (no Windows o separador é `;`):

```bash
COMPOSE_FILE=docker-compose.yml:docker-compose.editor.yml
```

Com as imagens publicadas, `docker-compose.images.yml` já traz o editor e a versão web: `COMPOSE_FILE=docker-compose.images.yml`.

### Versão web (/jugar)

1. Gere uma chave com `openssl rand -hex 24` e coloque em `MU_WEB_GATEWAY_KEY` no `.env`. É a mesma para `mu-server` e `mu-web`; com menos de 16 caracteres o servidor não abre a ponte e a web não conecta.
2. Monte a pasta de `/jugar` no host com `client/tools/web/stage-site.py <build web> <pasta do cliente> web-client`. `MU_WEB_CLIENT_PATH` muda a pasta (por padrão `./web-client`).
3. Recrie os dois serviços com os arquivos de sempre: `docker compose up -d mu-server mu-web`.

A pasta é montada do host, então sobrevive a recriar o contêiner. Não a copie para dentro com `docker cp`: ela se perde na próxima vez que o `mu-web` for recriado, por exemplo ao ativar o editor.

Os dados do servidor (`/opt/mu/Data` e `/opt/mu/GameServer/Data`) ficam nos volumes `mu_data` e `mu_gameserver_data`, com ou sem o editor: o que se edita continua valendo com o editor desligado. Os volumes são preenchidos a partir da imagem ao serem criados e depois não se atualizam sozinhos; ao passar para outra versão, copie os arquivos novos de `Data` à mão, como com as imagens publicadas. Até a 0.97.50, compilando, o servidor usava esses volumes só com o editor ligado e sem ele usava os dados da imagem: se ligar o editor trouxer dados velhos (de uma instalação anterior na mesma pasta), confira a data com `docker volume inspect <projeto>_mu_data --format '{{.CreatedAt}}'` e atualize-os antes.

Ele mantém backups por arquivo e snapshots de `server/MuServer/Data` e `server/MuServer/GameServer/DATA`. `mu-web` oferece registro, login, rankings e notícias na porta externa `8085` (interna `8080`). Admin inicial: `admin / 123456`, com troca obrigatória no primeiro login.

- Senhas: o JoinServer e o painel as guardam com bcrypt (`PasswordHash=1` no `JoinServer.ini`). As antigas (texto ou MD5, conforme `MD5Encryption`) continuam entrando e são trocadas pelo hash no primeiro login de cada conta. `memb__pwd` precisa de 60 bytes: o painel ajusta ao iniciar, ou rode `Migrate-password-hash.sql`.
- `GlobalPassword` (entra em qualquer conta) vem vazia, ou seja, desligada. Se o seu `JoinServer.ini` ainda tiver `XwefDastoD`, apague: é um valor público.
- Salve os TXT do servidor em UTF-8 sem BOM. Desde a 0.97.40 o servidor não converte mais para Windows-1252: um arquivo em ANSI com acentos aparece errado no cliente. Shops ficam em `server/MuServer/Data/Shop/*.txt`; `-1 -1` posiciona `SlotX SlotY` automaticamente.
- Logs: `docker compose logs -f`. Pastas principais: `Source/`, `server/MuServer/`, `docker/`.

## Base e referência

Baseado nas sources do Kayito.

[![Ver README original do Kayito](https://img.shields.io/badge/README%20original-Kayito-181717?logo=github)](https://github.com/nicomuratona/MuEmu-0.97k-kayito#readme)

## Créditos e objetivos

- Kayito: sources base MuEmu 0.97k; Trifon Dinev: Simple MU Online Templates usado no `mu-web`.
- Servidor Linux nativo com epoll, MySQL sem MSSQL e Docker pronto para VPS.
