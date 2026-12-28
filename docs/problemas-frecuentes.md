# Problemas frecuentes al instalar

Lo que más se repite al armar un server propio con Docker, sobre todo con
Docker Desktop en Windows. Los nombres de contenedor de los ejemplos son los de
un proyecto llamado `mu-linux` (`mu-linux-mu-server-1`, `mu-linux-mysql-1`,
`mu-linux-mu-web-1`); los tuyos salen de `docker ps -a`.

## Docker Desktop y el `.env`

- **El `.env` lo lee `docker compose`, no Docker Desktop.** Tiene que estar en la
  misma carpeta que el `docker-compose*.yml`. Docker Desktop no tiene un botón
  para cargarlo.
- **Las variables se fijan al crear el contenedor.** Reiniciar desde Docker
  Desktop (o con `docker restart`) no relee el `.env`. Después de editarlo, en la
  carpeta del compose:

  ```
  docker compose -f docker-compose.images.yml up -d
  ```

  Compose recrea sólo los contenedores cuya configuración cambió y conserva los
  volúmenes.
- **Usá siempre la misma carpeta y el mismo archivo de compose.** De la carpeta
  sale el nombre del proyecto y de ahí los volúmenes, donde viven la base, los
  datos y la clave del server. Si una vez levantás con
  `docker-compose.images.yml` y otra con `docker-compose.yml` (o desde otra
  carpeta), el server arranca con volúmenes vacíos: genera otra clave y no
  encuentra las cuentas. Para no repetir el `-f`, poné `COMPOSE_FILE` en el
  `.env` (ver el README).
- **No uses el botón *Run* de Docker Desktop sobre las imágenes.** Crea
  contenedores sueltos, con nombres al azar (`brave_feistel`), fuera de la red
  del compose. Se borran con `docker rm <nombre>`.
- **No uses `docker compose down -v`** salvo que quieras empezar de cero: la `-v`
  borra los volúmenes, con la base, las cuentas y la clave del server.
- **PowerShell y las comillas.** `docker compose` busca el `docker-compose.yml`
  en la carpeta actual: si sale "no configuration file provided", estás parado en
  otra (por ejemplo `C:\Windows\system32`). Si no te acordás de cuál era:

  ```
  docker inspect mu-linux-mu-server-1 -f '{{index .Config.Labels "com.docker.compose.project.working_dir"}}'
  ```

  Las plantillas de `docker inspect -f` van entre comillas **simples**: con
  dobles, PowerShell reemplaza los `$` y la plantilla llega rota.

## El server

- **"Waiting for MySQL at mysql:3306..." en el log no es un error.** El panel de
  logs de Docker Desktop sólo muestra el arranque. Después el GameServer escribe
  en sus propios archivos, en `/opt/mu/GameServer/LOG`. Para ver si los cuatro
  procesos están arriba:

  ```
  docker exec mu-linux-mu-server-1 sh -c "pgrep -a GameServer; pgrep -a ConnectServer"
  ```

- **El cliente se queda en "conectando al GameServer".** El ConnectServer manda
  al cliente a la IP de `ConnectServer/ServerList.dat`, y esa IP sale de
  `PUBLIC_IP`. Con `PUBLIC_IP` vacío el archivo queda con la IP de ejemplo
  (`192.168.0.86`), que en tu red no existe. Poné en el `.env`
  `PUBLIC_IP=127.0.0.1` para jugar en la misma PC (o la IP de tu red, o la
  pública), recreá con `up -d` y comprobalo:

  ```
  docker exec mu-linux-mu-server-1 cat /opt/mu/ConnectServer/ServerList.dat
  ```

- **La clave pública del server** (la que va en `ServerPublicKey` del cliente) se
  saca del log del GameServer:

  ```
  docker exec mu-linux-mu-server-1 sh -c "grep -rh 'Clave publica' /opt/mu/GameServer/LOG | tail -1"
  ```

  Son los 64 caracteres después de `Clave publica: `. Cambiar la IP o el `.env`
  no la cambia; sólo cambia si el server arranca con otro volumen de datos (ver
  arriba). Más detalles en [Identidad del server](identidad-del-server.md).

## El cliente

- **"Este server no pudo demostrar su identidad".** El cliente se conectó a un
  server cuya clave no es la que trae compilada. Revisá en
  `client/src/app/config/ServerConfig.h` las **dos** direcciones
  (`ConnectServerIP` y `GameServerIP`) y `ServerPublicKey`, y recompilá.
- **El exe que abriste no es el que compilaste.** En `User/debug.log` la línea
  `ServerConfig:` dice a qué server apunta el exe que corrió. Si sigue mostrando
  `mu.server-pups.space`, es un exe viejo: abrí directo el `main.exe` de
  `client/bin/Client`, no el launcher, que se actualiza contra el server de
  referencia y puede reemplazarlo.
- **El `debug.log` se borra al cerrar el juego si no hubo errores.** Para leerlo
  mientras está el cartel de error, no lo cierres:

  ```
  Get-ChildItem User\debug*.log | Sort-Object LastWriteTime | Select-Object -Last 1 | Get-Content
  ```

- **Compilación:** el cliente es el x64 con SDL3 y WebGPU, con el preset
  `windows-sdl3-x64-release` (ver [client/README.md](../client/README.md)). El
  `mu97k.sln` de versiones anteriores armaba un cliente x86 que ya no se usa.

## La web y el editor

- **"Editor deshabilitado".** `EDITOR_ENABLED=1` en el `.env` y recrear con
  `up -d`. Se comprueba con
  `docker exec mu-linux-mu-web-1 env | Select-String "EDITOR"`.
- **"fetch failed" o "Editor sin conexión".** `EDITOR_API_URL` tiene que ser
  `http://mu-editor:8090`. Dentro de Docker, `localhost` es el propio contenedor
  de la web, no el del editor.
- **Recargar el server sin el editor.** Los editores de la web recargan solos
  (tardan unos segundos). Para hacerlo a mano, en la pestaña **Exec** del
  contenedor del server en Docker Desktop (o con `docker exec`):

  ```
  printf 'common\n' > /opt/mu/Data/EditorReload.flag
  ```

  La palabra es lo que se recarga: `all`, `common`, `shop`, `monster`,
  `move`/`gate`, `quest`, `util`, `item`, `skill`, `event`, `eventitembag`,
  `chaosmix`, `command`, `custom`, `character`, `map` o `hack`. Ver
  "Administración: eventos GM y recargas" en el [historial de cambios](../CHANGELOG.md#administración-eventos-gm-y-recargas).
