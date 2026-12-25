#pragma once

// Actualización automática de los datos del admin al cambiar de versión
// (mu-data upgrade).
//
// Data/ y GameServer/Data son volúmenes: se llenan desde la imagen la primera
// vez y después no se actualizan solos.  Hasta la 0.98 cada versión traía una
// lista de archivos para copiar a mano, que pisaba lo que el admin hubiera
// editado.  Esto trae lo nuevo de la versión sin tocar lo editado.
//
// Se comparan tres cosas, fila por fila:
//   - la fábrica de esta versión (los datos que trae la imagen),
//   - lo que tiene el admin,
//   - la base: cómo era la fábrica la última vez que se actualizó.  Queda
//     guardada en <destino>/.mu-data/manifest.txt; si no está (un volumen de
//     una versión anterior a este paso) se usa el manifiesto de la línea
//     anterior que trae la imagen (--base).
//
// Por cada fila de la fábrica:
//   - no está en el admin y tampoco estaba en la base: es nueva, se agrega;
//   - no está en el admin pero estaba en la base: el admin la borró, no vuelve;
//   - está igual: nada;
//   - cambió en la fábrica y el admin no la tocó: se actualiza;
//   - la tocó el admin y la fábrica no: queda la del admin;
//   - la tocaron los dos: queda la del admin y se avisa, con la fila de
//     fábrica en el registro.
//
// "Fila" depende del formato:
//   - .txt (script del server): una línea, con la primera columna como clave
//     dentro de su sección (el número suelto que abre un bloque hasta `end`);
//   - .toml: una tabla `[clave]` con sus líneas;
//   - .dat / .ini: una clave dentro de su `[sección]`.
// Un archivo donde la clave se repite (o un .toml con `[[listas]]`) no se
// puede mezclar por fila: se trata entero, con la misma regla.  Si lo tocaron
// los dos, la versión de fábrica queda al lado como `<archivo>.nuevo`.
//
// Antes de cambiar un archivo se guarda una copia en
// <destino>/.mu-data/backup/<fecha>/.  Nunca se borra nada del admin.

#include <string>
#include <vector>

struct DataUpgradeOptions
{
	std::string Factory;	// datos de fábrica de esta versión
	std::string Target;		// datos del admin
	std::string Baseline;	// manifiesto de la versión anterior (puede ir vacío)

	// Más manifiestos candidatos (uno por línea anterior: 0.97, 0.98...).  Con
	// más de uno se usa el que más se parece al destino, así un volumen que
	// viene de la 0.97 no se mide contra la fábrica de la 0.98.
	std::vector<std::string> Baselines;
	bool DryRun = false;	// sólo informar
};

struct DataUpgradeReport
{
	int FilesAdded = 0;		// archivos nuevos copiados
	int FilesReplaced = 0;	// archivos sin editar que cambiaron en la fábrica
	int FilesMerged = 0;	// archivos a los que se les agregaron o actualizaron filas
	int FilesPending = 0;	// archivos enteros tocados por los dos: quedó el .nuevo
	int RowsAdded = 0;
	int RowsUpdated = 0;
	int Conflicts = 0;		// filas tocadas por los dos: quedó la del admin
	bool NoBaseline = false;	// no había base: sólo se agregó lo que faltaba

	std::string BaselineUsed;	// el manifiesto elegido entre varios candidatos
	std::vector<std::string> Lines;	// detalle, una línea por cambio o aviso

	// Índices ocupados: filas de las tablas con índice (monstruos, ítems,
	// skills) donde el admin tiene, con la misma clave, algo con OTRO nombre
	// que la fábrica.  Los spawns, bolsas y configuraciones de la versión que
	// nombran ese índice van a apuntar a la fila del admin.  No depende de la
	// base: sale en cada corrida hasta que se resuelve, venga el volumen de la
	// 0.97 o de la 0.98.
	std::vector<std::string> KeyClashes;
};

// Devuelve false si no se pudo leer o escribir algo (error trae el motivo).
bool DataUpgradeRun(const DataUpgradeOptions& options, DataUpgradeReport& report, std::string& error);

// Escribe el manifiesto de una carpeta de datos (para generar la base de una
// línea: `mu-data manifest`).
bool DataUpgradeWriteManifest(const std::string& dataDir, const std::string& outFile, std::string& error);
