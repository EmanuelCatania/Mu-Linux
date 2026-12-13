#pragma once

#include "../Common/AccountSecurityProtocol.h"

// Crea la tabla MEMB_SECURITY si falta y lee [AccountSecurity] del .ini.
void AccountSecuritySetup(const char* path);

// Modo de secundaria de la cuenta (AccountSecurity::Mode); 0 si no tiene fila.
int AccountSecurityGetMode(const char* account);

void GJAccountSecurityRecv(SDHP_ACCOUNT_SECURITY_RECV* lpMsg, int index);
