#pragma once

// Versión de MU que implementan este cliente y este server.
//
// Es el mismo archivo en client/src/app/config/MuVersion.h y en
// server/Source/MuServer/Common/MuVersion.h; check_shared_sources.py verifica
// que sean idénticos.
//
// Cubre lo que se decide al compilar: el formato de los paquetes, las fórmulas
// y los sistemas que agrega cada versión.  Lo que puede elegir el admin sin
// recompilar (interfaz, contenido, eventos) no se gatea con esto, va como
// perfil en los datos.
//
// Reglas:
//   - Comparar siempre con >=, nunca con ==:
//         #if MU_VERSION >= MU_VERSION_099
//     Así cada versión hereda lo de las anteriores.
//   - La escala es MAYOR*10000 + MENOR*100 + intermedia, con huecos para las
//     versiones de Webzen que se agreguen en el medio (parches KOR).
//   - MU_VERSION es la versión de Webzen que se está reproduciendo, no el tag
//     del proyecto: la línea 0.97.xx entera compila con MU_VERSION_097, la
//     0.98.xx con MU_VERSION_098 y la 0.99.xx con MU_VERSION_099.
//   - Se puede pisar al compilar (-DMU_VERSION=...), pero sólo valen los
//     valores de esta lista.

#define MU_VERSION_097   9700   // 0.97k
#define MU_VERSION_098   9800   // 0.98 ("0.97+99"): Webzen 0.97.12 a 0.99.00
#define MU_VERSION_099   9900   // 0.99: Dark Lord, Kalima y sets ancient (Webzen 0.99.01 a 0.99.37)
#define MU_VERSION_S1   10100   // Season 1
#define MU_VERSION_S2   10200   // Season 2
#define MU_VERSION_S3   10300   // Season 3

#ifndef MU_VERSION
#define MU_VERSION MU_VERSION_099
#endif

#if MU_VERSION != MU_VERSION_097 && MU_VERSION != MU_VERSION_098 && MU_VERSION != MU_VERSION_099
#error "MU_VERSION: por ahora están implementadas la 0.97 (MU_VERSION_097), la 0.98 (MU_VERSION_098) y la 0.99 (MU_VERSION_099)"
#endif

// Texto de la versión, para logs y para la tabla MuServerInfo de la base.
#if MU_VERSION >= MU_VERSION_099
#define MU_VERSION_NAME "0.99"
#elif MU_VERSION >= MU_VERSION_098
#define MU_VERSION_NAME "0.98"
#else
#define MU_VERSION_NAME "0.97"
#endif
