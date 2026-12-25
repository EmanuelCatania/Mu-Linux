#pragma once

// 0.99: mascotas del Dark Lord (Webzen 0.99.15).
//
//   Dark Horse (13,4)  montura, en el slot 8.  Da el skill Earthshake (62), suma
//                      defensa y absorbe parte del daño que recibe su dueño.
//   Dark Raven (13,5)  cuervo, en la mano izquierda (slot 1).  Ataca solo, según
//                      el modo que le ordene el dueño.
//
// Las dos tienen nivel (1 a 50) y experiencia propios: ganan una parte de la
// experiencia del dueño.  No entran en los bytes del ítem: se guardan por el
// serial del ítem en el DataServer (Common/PetProtocol.h).  Su vida es la
// durabilidad del ítem (255); al llegar a 0 el ítem queda puesto pero deja de
// servir hasta que el entrenador (NPC 226) lo repara.
//
// Las reglas y los números salen del server de Webzen 0.99.60; el código es
// propio.

#include "MuVersion.h"

#if MU_VERSION >= MU_VERSION_099

#include "User.h"
#include "PetProtocol.h"

#define PET_TRAINER_NPC 226

// Índices de ítem de las mascotas (GET_ITEM(13, 4) y GET_ITEM(13, 5)).
#define PET_HORSE_ITEM ((13 * 32) + 4)
#define PET_RAVEN_ITEM ((13 * 32) + 5)

// true si el ítem `index` puesto en el slot `slot` es una mascota en su lugar.
// El CharSet no tiene cómo llevarla: va por ExtItem, como los ítems agregados.
inline bool PetIsExtItem(int slot, int index)
{
	return (slot == 1 && index == PET_RAVEN_ITEM) || (slot == 8 && index == PET_HORSE_ITEM);
}

// CItem::m_PetLoaded.
#define PET_LOAD_NONE 0
#define PET_LOAD_WAIT 1
#define PET_LOAD_DONE 2

// Modos del cuervo (PMSG_PET_COMMAND::command).
enum ePetCommand
{
	PET_COMMAND_DEFAULT = 0,               // no ataca, sigue al dueño
	PET_COMMAND_RANDOM = 1,                // ataca a un monstruo cualquiera cerca del dueño
	PET_COMMAND_OWNER = 2,                 // ataca a lo que ataca el dueño
	PET_COMMAND_TARGET = 3,                // ataca al objetivo que se le indicó
	PET_COMMAND_COUNT
};

// Tipo de mascota en los paquetes 0xA7 a 0xA9.
#define PET_TYPE_RAVEN 0
#define PET_TYPE_HORSE 1

// Lugar del ítem en el pedido de información (PMSG_PET_INFO::container).
enum ePetInfoContainer
{
	PET_INFO_INVENTORY = 0,
	PET_INFO_WAREHOUSE = 1,
	PET_INFO_TRADE = 2,                    // lo que puse yo en el trade
	PET_INFO_TRADE_TARGET = 3,             // lo que puso el otro
	PET_INFO_CHAOS_BOX = 4,
	PET_INFO_PERSONAL_SHOP = 5,            // la tienda personal que estoy mirando
	PET_INFO_LEVEL_DOWN = 0xFD,            // aviso: la mascota del slot `position` bajó de nivel
	PET_INFO_LEVEL_UP = 0xFE,              // aviso: subió
};

// Golpe del cuervo (SubCode1 del mensaje 51 de la cola de ataques).
#define PET_HIT_CRITICAL 1                 // pega el daño máximo
#define PET_HIT_REDUCED 2                  // modos 1 y 2: daño / 1,5

#pragma pack(push, 1)

// C1:A7.  Cliente -> server: orden al cuervo.  Server -> cliente (sólo al
// dueño): el modo en el que quedó.  `target` va con el byte alto primero;
// 0xFFFF = sin objetivo.
struct PMSG_PET_COMMAND
{
	PBMSG_HEAD header;
	BYTE type;                             // PET_TYPE_RAVEN
	BYTE command;
	BYTE target[2];
};

// C1:A8.  Server -> dueño y quienes lo ven: el cuervo ataca.
struct PMSG_PET_ATTACK_SEND
{
	PBMSG_HEAD header;
	BYTE type;                             // PET_TYPE_RAVEN
	BYTE area;                             // 1 = ataque de área, 0 = embestida a un objetivo
	BYTE owner[2];
	BYTE target[2];
};

// C1:A9.  Cliente -> server: pide nivel y experiencia de una mascota.
struct PMSG_PET_INFO_RECV
{
	PBMSG_HEAD header;
	BYTE type;
	BYTE container;
	BYTE position;
};

// C1:A9.  Server -> cliente: la respuesta, o un aviso de cambio de nivel.
struct PMSG_PET_INFO_SEND
{
	PBMSG_HEAD header;
	BYTE type;
	BYTE container;
	BYTE position;
	BYTE level;
	BYTE reserved;
	DWORD exp;
};

#pragma pack(pop)

class CDarkLordPet
{
public:

	bool IsHorse(CItem* lpItem);

	bool IsRaven(CItem* lpItem);

	bool IsPet(CItem* lpItem);

	// La mascota equipada si está en condiciones de trabajar (durabilidad,
	// requisitos); 0 si no.
	CItem* GetHorse(LPOBJ lpObj);

	CItem* GetRaven(LPOBJ lpObj);

	// Experiencia con la que empieza el nivel (1 a 51).
	DWORD GetLevelExperience(int level);

	// --- Estado por jugador ---

	void ClearState(LPOBJ lpObj);

	// Una vez por segundo: pide al DataServer las mascotas que falten cargar.
	void SecondProc(LPOBJ lpObj);

	// Cada 100 ms: el cuervo decide si ataca.
	void MainProc(LPOBJ lpObj);

	// --- Experiencia ---

	// El dueño ganó `experience`: las mascotas equipadas reciben su parte.
	void AddExperience(LPOBJ lpObj, DWORD experience);

	// --- DataServer ---

	void DGInfoRecv(SDHP_PET_INFO* lpMsg, int size);

	// Guarda las mascotas del inventario o del baúl (al guardar el personaje).
	void SaveInventory(LPOBJ lpObj);

	void SaveWarehouse(LPOBJ lpObj);

	void SaveItem(CItem* lpItem);

	// Una mascota recién creada (mezcla): nivel 1, sin nada que pedir.
	void OnCreated(CItem* lpItem);

	// --- Cliente ---

	void CGCommandRecv(PMSG_PET_COMMAND* lpMsg, int aIndex);

	void CGInfoRecv(PMSG_PET_INFO_RECV* lpMsg, int aIndex);

	// --- Cuervo ---

	// El dueño atacó a `lpTarget` (modo PET_COMMAND_OWNER).
	void OnOwnerAttack(LPOBJ lpObj, LPOBJ lpTarget);

	// El golpe anunciado 600 ms antes (cola de ataques, mensaje 51).
	void RavenHit(LPOBJ lpObj, LPOBJ lpTarget, int flags);

	// Daño del golpe del cuervo, ya con la defensa del objetivo.  false = falló.
	bool GetRavenDamage(LPOBJ lpObj, LPOBJ lpTarget, int flags, int defense, int* damage, WORD* effect);

	// El cuervo pegó `damage`: desgaste del ítem.
	void RavenWear(LPOBJ lpObj, int damage);

	// Vuelve al modo 0 (gate, revivir, objetivo muerto) y le avisa al dueño.
	void ResetCommand(LPOBJ lpObj);

	// --- Caballo ---

	// El dueño recibe un golpe: el caballo absorbe una parte.
	void HorseAbsorb(LPOBJ lpObj, int* damage);

	// Desgaste del caballo por el daño que recibió su dueño.  true si el
	// helper es el caballo (lo trata acá y no lo borra al llegar a 0).
	bool HorseWear(LPOBJ lpObj, int damage);

	int GetHorseDefense(LPOBJ lpObj);

	// Lo que el nivel del caballo le suma a Earthshake.
	int GetHorseSkillDamage(LPOBJ lpObj);

	// --- Entrenador ---

	bool IsTrainerOpen(LPOBJ lpObj);

	int GetRepairMoney(CItem* lpItem);

	// Reparación (paquete 0x34): sólo con la ventana del entrenador abierta.
	bool Repair(LPOBJ lpObj, CItem* lpItem, int slot, DWORD* money);

	// --- Drops ---

	// Crest of Monarch y los dos Spirit, por nivel del monstruo.
	bool MonsterDrop(LPOBJ lpMonster, LPOBJ lpTarget);

private:

	void RequestInfo(LPOBJ lpObj);

	void SaveItems(CItem* lpItems, int count);

	void AddItemExperience(LPOBJ lpObj, int slot, DWORD experience);

	// La mascota se quedó sin vida: pierde experiencia y quizás un nivel.
	void LoseExperience(LPOBJ lpObj, int slot);

	void OnLevelChanged(LPOBJ lpObj, int slot, bool up);

	CItem* GetInfoItem(LPOBJ lpObj, int container, int position);

	void GCInfoSend(int aIndex, int container, int position, CItem* lpItem);

	void GCCommandSend(LPOBJ lpObj);

	void GCAttackSend(LPOBJ lpObj, int target, bool area);

	bool CheckRavenTarget(LPOBJ lpObj, int index, int distance);

	void RavenAttack(LPOBJ lpObj, int target, bool area, int flags);
};

extern CDarkLordPet gDarkLordPet;

#endif
