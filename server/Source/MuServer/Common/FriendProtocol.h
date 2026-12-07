#pragma once

// Amigos y correo (0.98, Webzen 0.97.26): mensajes entre el GameServer y el
// DataServer (cabecera 0x09).  Las tablas las crea el DataServer al arrancar
// (DataServer/Friend.cpp):
//   Friend         una fila por cada lado de una amistad (Name tiene a FriendName)
//   FriendRequest  pedidos sin responder (Name tiene que responderle a FromName)
//   FriendMail     cartas; sin tope de cantidad, se borran a los MailDays días.
//                  Las que manda el admin desde la web pueden traer un regalo
//                  (zen y un ítem); las de los jugadores no.
//
// Todo el estado lo lleva el DataServer: sabe qué personaje está conectado en
// qué GameServer (CharacterManager), así un aviso cruza de un server a otro.
// Los mensajes que van a un personaje llevan su índice y su nombre: el
// GameServer descarta el mensaje si ese índice ya es de otro personaje.

#include "ProtocolDefines.h"
#include "TextLimits.h"

#define FRIEND_MAX_COUNT 50                // amigos por personaje (Webzen: 50)
#define FRIEND_MAIL_SUBJECT_SIZE 64        // UTF-8 (Webzen: 32 bytes de ANSI)
#define FRIEND_MAIL_BODY_SIZE 1000
#define FRIEND_MAIL_DATE_SIZE 20           // "AAAA-MM-DD HH:MM:SS" + 0
#define FRIEND_SERVER_OFFLINE 0xFF         // estado de un amigo desconectado
#define FRIEND_PHOTO_CHARSET_SIZE 11       // CharSet del jugador (Viewport.h)
#define FRIEND_GIFT_NO_ITEM 0xFF           // GiftSection de una carta sin ítem
#define FRIEND_GIFT_MAX_MONEY 2000000000   // MAX_MONEY del GameServer (User.h)

// Resultado de un pedido de amistad (C1 al cliente).
enum FRIEND_REQUEST_RESULT
{
	FRIEND_REQUEST_NOT_FOUND = 0,          // no existe ese personaje
	FRIEND_REQUEST_ADDED = 1,              // ya son amigos (el otro lo había pedido)
	FRIEND_REQUEST_SENT = 2,               // pedido enviado, falta que responda
	FRIEND_REQUEST_FULL = 3,               // lista llena
	FRIEND_REQUEST_ALREADY = 4,            // ya son amigos
	FRIEND_REQUEST_SELF = 5,
	FRIEND_REQUEST_PENDING = 6,            // ya hay un pedido esperando respuesta
	FRIEND_REQUEST_REJECTED = 7,           // el otro lo rechazó
};

// Resultado de mandar una carta (C5 al cliente).
enum FRIEND_MAIL_RESULT
{
	FRIEND_MAIL_FAILED = 0,
	FRIEND_MAIL_SENT = 1,
	FRIEND_MAIL_NOT_FOUND = 2,             // no existe el destinatario
	FRIEND_MAIL_NO_MONEY = 3,
	FRIEND_MAIL_SELF = 4,
};

// Resultado de recibir el regalo de una carta (C9 al cliente).
enum FRIEND_GIFT_RESULT
{
	FRIEND_GIFT_FAILED = 0,                // no hay regalo o ya se recibió
	FRIEND_GIFT_RECEIVED = 1,
	FRIEND_GIFT_NO_SPACE = 2,              // no hay lugar en el inventario
	FRIEND_GIFT_TOO_MUCH_MONEY = 3,        // pasaría el tope de zen
	FRIEND_GIFT_BUSY = 4,                  // con una ventana abierta (trade, baúl...)
};

#pragma pack(push, 1)

// El regalo de una carta.  Sólo lo pone la web del admin (web/lib/admin-mail.js).
struct FRIEND_MAIL_GIFT
{
	DWORD money;
	BYTE section;                          // FRIEND_GIFT_NO_ITEM = sin ítem
	WORD index;
	BYTE level;
	BYTE claimed;                          // 1 = ya se recibió
};

// La "foto" de una carta (5.2 FS_LETTER_TEXT: Class, Equipment, PhotoAction,
// PhotoDir): el remitente como estaba vestido al mandarla, en la pose y el
// ángulo que eligió.  La clase va en charSet[0], como en el viewport.
struct FRIEND_MAIL_PHOTO
{
	BYTE charSet[FRIEND_PHOTO_CHARSET_SIZE];
	BYTE dir;                              // zoom (bits 6-7) y ángulo / 6 (bits 0-5)
	BYTE action;                           // pose (FriendWindow del cliente)
};

// Cabecera común de lo que va a un personaje (DataServer -> GameServer).
struct FRIEND_DB_TARGET
{
	WORD index;                            // gObj del personaje en su GameServer
	char name[CHARACTER_NAME_BUFFER];
};

// GameServer -> DataServer 0x09:00: el personaje pide su lista (al entrar al
// mundo).  El DataServer contesta 0x09:00 + un 0x09:01 por pedido pendiente +
// un 0x09:05 por carta.
struct SDHP_FRIEND_LIST_SEND
{
	PSBMSG_HEAD header;
	FRIEND_DB_TARGET user;
};

struct FRIEND_DB_ENTRY
{
	char name[CHARACTER_NAME_BUFFER];
	BYTE server;                           // código de su GameServer, o FRIEND_SERVER_OFFLINE
};

// DataServer -> GameServer 0x09:00 (C2): la lista; detrás, `count` FRIEND_DB_ENTRY.
struct SDHP_FRIEND_LIST_RECV
{
	PSWMSG_HEAD header;
	FRIEND_DB_TARGET user;
	WORD mailUnread;
	WORD mailTotal;
	BYTE count;
};

// GameServer -> DataServer 0x09:01: pedir amistad a `target`.
struct SDHP_FRIEND_REQUEST_SEND
{
	PSBMSG_HEAD header;
	FRIEND_DB_TARGET user;
	char target[CHARACTER_NAME_BUFFER];
};

// DataServer -> GameServer 0x09:01: le llega un pedido a `user` de parte de `from`.
struct SDHP_FRIEND_INCOMING_RECV
{
	PSBMSG_HEAD header;
	FRIEND_DB_TARGET user;
	char from[CHARACTER_NAME_BUFFER];
};

// GameServer -> DataServer 0x09:02: `user` responde el pedido de `target`.
struct SDHP_FRIEND_ANSWER_SEND
{
	PSBMSG_HEAD header;
	FRIEND_DB_TARGET user;
	char target[CHARACTER_NAME_BUFFER];
	BYTE accept;
};

// DataServer -> GameServer 0x09:02: resultado de un pedido para `user` (el que
// pidió o el que aceptó).  Con FRIEND_REQUEST_ADDED, `server` es el estado del
// amigo nuevo.
struct SDHP_FRIEND_RESULT_RECV
{
	PSBMSG_HEAD header;
	FRIEND_DB_TARGET user;
	char target[CHARACTER_NAME_BUFFER];
	BYTE result;
	BYTE server;
};

// GameServer -> DataServer 0x09:03: borrar a `target`.
struct SDHP_FRIEND_DELETE_SEND
{
	PSBMSG_HEAD header;
	FRIEND_DB_TARGET user;
	char target[CHARACTER_NAME_BUFFER];
};

// DataServer -> GameServer 0x09:03: `target` dejó de estar en la lista de `user`.
struct SDHP_FRIEND_DELETE_RECV
{
	PSBMSG_HEAD header;
	FRIEND_DB_TARGET user;
	char target[CHARACTER_NAME_BUFFER];
	BYTE result;                           // 1 = borrado, 0 = no estaba
};

// DataServer -> GameServer 0x09:04: cambió el estado de `target`, amigo de `user`.
struct SDHP_FRIEND_STATE_RECV
{
	PSBMSG_HEAD header;
	FRIEND_DB_TARGET user;
	char target[CHARACTER_NAME_BUFFER];
	BYTE server;
};

// GameServer -> DataServer 0x09:05 (C2): mandar una carta.  El GameServer ya
// cobró; con un resultado distinto de FRIEND_MAIL_SENT devuelve el zen.
struct SDHP_FRIEND_MAIL_SEND
{
	PSWMSG_HEAD header;
	FRIEND_DB_TARGET user;
	DWORD window;                          // lo elige el cliente, vuelve en el resultado
	DWORD cost;
	char target[CHARACTER_NAME_BUFFER];
	char subject[FRIEND_MAIL_SUBJECT_SIZE];
	FRIEND_MAIL_PHOTO photo;
	WORD size;
	char body[FRIEND_MAIL_BODY_SIZE];
};

// DataServer -> GameServer 0x09:06: resultado de mandar una carta.
struct SDHP_FRIEND_MAIL_RESULT_RECV
{
	PSBMSG_HEAD header;
	FRIEND_DB_TARGET user;
	DWORD window;
	DWORD cost;
	BYTE result;
};

// DataServer -> GameServer 0x09:05: una carta en la lista de `user`.
struct SDHP_FRIEND_MAIL_ENTRY_RECV
{
	PSBMSG_HEAD header;
	FRIEND_DB_TARGET user;
	DWORD id;
	char sender[CHARACTER_NAME_BUFFER];
	char date[FRIEND_MAIL_DATE_SIZE];
	char subject[FRIEND_MAIL_SUBJECT_SIZE];
	BYTE state;                            // 0 = sin leer, 1 = leída, 2 = recién llegada
	BYTE gift;                             // 1 = trae un regalo sin recibir
};

// GameServer -> DataServer 0x09:06: leer la carta `id`.
// GameServer -> DataServer 0x09:07: borrar la carta `id`.
struct SDHP_FRIEND_MAIL_ID_SEND
{
	PSBMSG_HEAD header;
	FRIEND_DB_TARGET user;
	DWORD id;
};

// DataServer -> GameServer 0x09:07 (C2): el texto de una carta.
struct SDHP_FRIEND_MAIL_READ_RECV
{
	PSWMSG_HEAD header;
	FRIEND_DB_TARGET user;
	DWORD id;
	FRIEND_MAIL_PHOTO photo;
	FRIEND_MAIL_GIFT gift;
	WORD size;
	char body[FRIEND_MAIL_BODY_SIZE];
};

// GameServer -> DataServer 0x09:08: recibir el regalo de la carta `id`.  El
// GameServer manda el zen que tiene y si hay lugar para un ítem de 1x1 (los
// regalos de la web son cajas); el DataServer marca el regalo como recibido
// sólo si entra.
struct SDHP_FRIEND_GIFT_SEND
{
	PSBMSG_HEAD header;
	FRIEND_DB_TARGET user;
	DWORD id;
	DWORD money;
	BYTE space;
};

// GameServer -> DataServer 0x09:0A: cómo se ve un personaje de la cuenta (el
// CharSet de la selección de personaje), para la foto de las cartas del admin.
struct SDHP_FRIEND_PHOTO_SEND
{
	PSBMSG_HEAD header;
	char name[CHARACTER_NAME_BUFFER];
	BYTE charSet[FRIEND_PHOTO_CHARSET_SIZE];
};

// DataServer -> GameServer 0x09:09: el regalo, ya marcado como recibido si
// result es FRIEND_GIFT_RECEIVED.
struct SDHP_FRIEND_GIFT_RECV
{
	PSBMSG_HEAD header;
	FRIEND_DB_TARGET user;
	DWORD id;
	BYTE result;
	FRIEND_MAIL_GIFT gift;
};

// DataServer -> GameServer 0x09:08: resultado de borrar una carta.
struct SDHP_FRIEND_MAIL_DELETE_RECV
{
	PSBMSG_HEAD header;
	FRIEND_DB_TARGET user;
	DWORD id;
	BYTE result;
};

#pragma pack(pop)
