#pragma once

// Mascotas del Dark Lord (0.99).  Ver Common/PetProtocol.h.

#include "PetProtocol.h"

// Al conectar con la base: crea la tabla PetItemInfo si no está.
void PetItemCreateTable();

void GDPetItemInfoRecv(SDHP_PET_INFO* lpMsg, int index, int size);
void GDPetItemSaveRecv(SDHP_PET_SAVE* lpMsg, int size);
