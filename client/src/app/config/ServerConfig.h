#pragma once
// ServerConfig.h — conexión e identidad del server, compiladas en el cliente.
//
// Como en MU 5.2 (ZzzScene.cpp / WSclient.cpp), la dirección y la identidad del
// server van en el source: no hay archivo de configuración que distribuir ni que
// pueda editarse por fuera del build. Para apuntar a otro server se editan los
// valores de abajo y se recompila.
//
// La dirección puede ser una IP o un nombre de host: Net_Connect prueba
// inet_addr y, si no es una IP, resuelve con gethostbyname, igual que el binario
// original (que trae de fábrica connect.muonline.co.kr y otros, en 0x558ED8).
// Usar un nombre evita dejar una IP pública fija en el código.
//
// Los tres valores de identidad tienen que coincidir con
// `MuServer/GameServer/DATA/GameServerInfo - StartUp.dat` del GameServer:
//   - CustomerName y ServerSerial derivan la clave de encriptación
//     (GameServer/HackCheck.cpp::InitHackCheck). Si no coinciden, el cliente
//     conecta pero se queda en "conectando al GameServer".
//   - ServerSerial y ClientVersion además se comparan en el login F1/01; si no
//     coinciden, el server responde "versión incorrecta".

// Valores de un build: el CMake los genera desde -DMU_CONNECT_SERVER y
// compañía (ver client/CMakeLists.txt y tools/compile/compile.sh).  Cada uno
// que traiga pisa el de abajo; los que no, quedan como están acá.
#include "MuVersion.h"

#ifdef MU_SERVER_CONFIG_LOCAL
#include "ServerConfigLocal.h"
#endif

#ifndef MU_CFG_CONNECT_SERVER_IP
#define MU_CFG_CONNECT_SERVER_IP   "192.168.100.200"
#define MU_CFG_CONNECT_SERVER_PORT 44406
#endif
#ifndef MU_CFG_GAME_SERVER_IP
#define MU_CFG_GAME_SERVER_IP      "192.168.100.200"
#define MU_CFG_GAME_SERVER_PORT    55902
#endif
#ifndef MU_CFG_CUSTOMER_NAME
#define MU_CFG_CUSTOMER_NAME       "MuLinux"
#endif
#ifndef MU_CFG_SERVER_SERIAL
#define MU_CFG_SERVER_SERIAL       "TbYehR2hFUPBKgZj"
#endif
// La versión de login sale de la línea que se compila (MuVersion.h): "0.99.00"
// con MU_VERSION_099, "0.98.00" con MU_VERSION_098.  El GameServer de la misma
// línea usa esa versión aunque su StartUp.dat traiga la de otra
// (ServerInfo.cpp, ReadStartupInfo).
#ifndef MU_CFG_CLIENT_VERSION
#define MU_CFG_CLIENT_VERSION      MU_VERSION_NAME ".00"
#endif
#ifndef MU_CFG_SERVER_PUBLIC_KEY
#define MU_CFG_SERVER_PUBLIC_KEY   "833f46a15d5868668ad59a817b4a470fb212e0defdfc5431c32a75e60fc1a528"
#endif

namespace ServerConfig {

// ConnectServer: lista de servers y ocupación (F4/02), redirect al GameServer
// (F4/03). Con puerto 0 no se usa: el cliente conecta directo al GameServer y el
// select-server muestra una entrada fija.
constexpr char           ConnectServerIP[]   = MU_CFG_CONNECT_SERVER_IP;
constexpr unsigned short ConnectServerPort   = MU_CFG_CONNECT_SERVER_PORT;

// GameServer: destino directo cuando no hay ConnectServer, y fallback si el
// ConnectServer no responde. Con ConnectServer, el GameServer al que se salta lo
// manda el server en el redirect F4/03 (sale de su ServerList.dat).
constexpr char           GameServerIP[]      = MU_CFG_GAME_SERVER_IP;
constexpr unsigned short GameServerPort      = MU_CFG_GAME_SERVER_PORT;

// Identidad del server (ver arriba). ClientVersion acepta "0.97.11" o "09711".
constexpr char           CustomerName[]      = MU_CFG_CUSTOMER_NAME;
constexpr char           ServerSerial[]      = MU_CFG_SERVER_SERIAL;
constexpr char           ClientVersion[]     = MU_CFG_CLIENT_VERSION;

// Clave pública de identidad del server (Fase 5, C3), en hex de 64 dígitos. Es la
// que el GameServer escribe en su log al arrancar ("[ServerIdentity] Clave
// publica: ..."). Vacía: el cliente fija la del primer contacto y la guarda en
// User/Cache/<server>/server.pub, que se puede editar.  Con clave, ésa es la
// raíz y ningún archivo la pisa; si está mal escrita no se conecta a ningún
// server (ver net/ServerTrust.h).
constexpr char           ServerPublicKey[]   = MU_CFG_SERVER_PUBLIC_KEY;

} // namespace ServerConfig
