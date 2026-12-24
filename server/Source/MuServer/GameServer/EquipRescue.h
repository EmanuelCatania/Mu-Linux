// EquipRescue.h: equipo puesto que la clase ya no puede usar, y el baúl temporal.
//
// 0.99: Light Plate, Adamantine, Dark Steel y Dark Master pasan a ser del
// Dark Lord.  Un DW o un DK que entra con piezas puestas las pierde del
// equipo: van a la bolsa; si no entran, a los baúles de la cuenta, en orden; y
// si tampoco, a un baúl temporal (el número TEMP_WAREHOUSE_NUMBER de
// ExtWarehouse) que vence a los TempWarehouseDays días y del que sólo se
// puede retirar.  El personaje recibe una carta por cada destino.
//
// No mira una lista de sets: mira cualquier ítem puesto que la clase no pueda
// usar según los datos (CheckItemRequireClass).  Por eso no hace falta una
// marca de "ya migrado": después de moverlas no queda nada que mover.
//
// Mientras un ítem espera su lugar sigue puesto, para que no se pierda si el
// jugador se desconecta en el medio: se vuelve a intentar en el próximo
// ingreso.

#pragma once

#include "ProtocolDefines.h"
#include "User.h"

#include <map>
#include <string>
#include <vector>

#define TEMP_WAREHOUSE_NUMBER 255

//**********************************************//
//********** GameServer -> DataServer **********//
//**********************************************//

// C1:02:05 — ¿la cuenta tiene baúl temporal?  Se pide al entrar al mundo.
struct SDHP_TEMP_WAREHOUSE_INFO_SEND
{
	PSBMSG_HEAD header;
	WORD index;
	char account[11];
};

//**********************************************//
//********** DataServer -> GameServer **********//
//**********************************************//

// C1:02:05 — days: los que le quedan (-1: no tiene).  notice: 1 si hay que
// mandar la carta de "faltan 7 días", 2 la de "faltan 2"; 0 si no toca.
struct SDHP_TEMP_WAREHOUSE_INFO_RECV
{
	PSBMSG_HEAD header;
	WORD index;
	char account[11];
	int days;
	BYTE notice;
};

class CEquipRescue
{
public:
	// Carga del personaje (CharacterInfoSet).
	void Clear(int aIndex);
	void AddMisfit(int aIndex, int slot);
	void OnInventoryLoaded(int aIndex);

	// Con el personaje ya en el mundo: pide el estado del baúl temporal y
	// sigue con los baúles si quedó algo sin lugar.
	void OnEnter(LPOBJ lpObj);

	// Mientras recorre los baúles no se puede abrir ni cambiar de baúl.
	bool IsBusy(int aIndex) const;
	bool IsLoadingWarehouse(LPOBJ lpObj) const;
	void OnWarehouseLoaded(LPOBJ lpObj);

	void DGTempWarehouseInfoRecv(SDHP_TEMP_WAREHOUSE_INFO_RECV* lpMsg);

	// Baúl temporal abierto por el jugador.
	static bool IsTempWarehouse(LPOBJ lpObj);
	void OnWarehouseUnload(LPOBJ lpObj);

private:
	struct STATE
	{
		std::vector<int> Pending;                       // slots de equipo sin lugar todavía
		std::map<int, std::vector<std::string>> Moved;  // destino (-1 bolsa, si no el número de baúl) -> piezas
		int Step = 0;                                   // qué baúl se está probando
		int SavedNumber = 0;
		bool Loading = false;
	};

	static std::string ItemName(const CItem& item);
	bool TryWarehouse(LPOBJ lpObj, STATE& state, int step);
	void Finish(LPOBJ lpObj);
	void SendLetter(LPOBJ lpObj, int destination, const std::vector<std::string>& names);

	std::map<int, STATE> m_State;
};

extern CEquipRescue gEquipRescue;
