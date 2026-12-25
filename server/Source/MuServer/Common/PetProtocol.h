#pragma once

// Mascotas del Dark Lord (0.99, Webzen 0.99.15): Dark Horse (13,4) y Dark Raven
// (13,5).  Mensajes entre el GameServer y el DataServer (cabecera 0x0A).
//
// El nivel y la experiencia de una mascota no entran en los 10 bytes del ítem:
// van por el serial del ítem en la tabla PetItemInfo, que crea el DataServer al
// arrancar (DataServer/PetItem.cpp).  La fila no se borra nunca: si el ítem
// desaparece queda huérfana, y si el contador de seriales diera la vuelta se
// pisa al guardar la mascota nueva.
//
// La vida de la mascota es la durabilidad del ítem (0..255), que sí va en el
// ítem.

#include "ProtocolDefines.h"

#define PET_MAX_LEVEL 50
#define PET_PROTOCOL_HEAD 0x0A
#define PET_PROTOCOL_INFO 0x00             // pedido (GS -> DS) y respuesta (DS -> GS)
#define PET_PROTOCOL_SAVE 0x01             // guardar (GS -> DS), sin respuesta

// Dónde está el ítem por el que se pregunta.  La respuesta lo devuelve tal cual
// y el GameServer verifica que en ese lugar siga estando ese serial.
#define PET_CONTAINER_INVENTORY 0
#define PET_CONTAINER_WAREHOUSE 1
#define PET_CONTAINER_CHAOS_BOX 2

#define PET_INFO_MAX_ENTRIES 20            // por mensaje (C1: 255 bytes)
#define PET_SAVE_MAX_ENTRIES 24

#pragma pack(push, 1)

struct SDHP_PET_INFO_ENTRY
{
	BYTE container;
	BYTE slot;
	DWORD serial;
	BYTE level;                            // sólo en la respuesta
	DWORD exp;                             // sólo en la respuesta
};

// GS -> DS y DS -> GS (C1:0A:00).  `account` identifica al jugador: la
// respuesta es asíncrona y el índice pudo cambiar de dueño.
struct SDHP_PET_INFO
{
	PSBMSG_HEAD header;
	WORD index;
	char account[11];
	BYTE count;
	SDHP_PET_INFO_ENTRY entry[PET_INFO_MAX_ENTRIES];
};

struct SDHP_PET_SAVE_ENTRY
{
	DWORD serial;
	BYTE level;
	DWORD exp;
};

// GS -> DS (C1:0A:01).
struct SDHP_PET_SAVE
{
	PSBMSG_HEAD header;
	BYTE count;
	SDHP_PET_SAVE_ENTRY entry[PET_SAVE_MAX_ENTRIES];
};

#pragma pack(pop)

// Un serial 0 (ítem que no pasó por el DataServer) o 0xFFFFFFFF (el contador
// falló) no identifica a nadie: esa mascota no se guarda.
inline bool PetSerialIsValid(DWORD serial)
{
	return serial != 0 && serial != 0xFFFFFFFF;
}
