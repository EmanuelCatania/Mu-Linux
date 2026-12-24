#!/usr/bin/env bash
# Genera la base de `mu-data upgrade` para una línea ya publicada: el manifiesto
# de los datos de fábrica de esa línea (server/Source/MuServer/Common/DataUpgrade.h).
#
#   server/tools/gen-data-baseline.sh <ref de git> <línea> [mu-data]
#   server/tools/gen-data-baseline.sh release/0.98.00 0.98 build/bin/mu-data
#
# Deja server/MuServer/Baseline/<línea>-Data.txt y <línea>-GameServer.txt.  La
# imagen de la línea siguiente los usa para los volúmenes que todavía no
# pasaron por `mu-data upgrade`.  Hay que volver a correrlo si la línea
# anterior cambia sus datos después de generada la base.
set -euo pipefail

ref=${1:?falta el ref de git}
line=${2:?falta la línea (0.98)}
mu_data=${3:-mu-data}

root=$(git rev-parse --show-toplevel)
out="$root/server/MuServer/Baseline"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT

git -C "$root" archive "$ref" server/MuServer/Data server/MuServer/GameServer/DATA | tar -x -C "$tmp"
mkdir -p "$out"
"$mu_data" manifest "$tmp/server/MuServer/Data" "$out/$line-Data.txt"
"$mu_data" manifest "$tmp/server/MuServer/GameServer/DATA" "$out/$line-GameServer.txt"
commit=$(git -C "$root" rev-parse --short "$ref")
echo "base $line generada de $ref ($commit): $(grep -c '^F' "$out/$line-Data.txt") archivos de Data, $(grep -c '^F' "$out/$line-GameServer.txt") de GameServer"
