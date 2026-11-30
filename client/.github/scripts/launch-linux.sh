#!/bin/sh
set -eu
package_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
asset_root=${MU_ASSET_ROOT:-$package_dir}
asset_root=$(CDPATH= cd -- "$asset_root" && pwd)
if [ ! -d "$asset_root/System/Font" ]; then
    echo "Falta System/Font en MU_ASSET_ROOT=$asset_root" >&2
    exit 1
fi
export MU_ASSET_ROOT="$asset_root"
export MU_CLIENT_ROOT="${MU_CLIENT_ROOT:-${XDG_DATA_HOME:-$HOME/.local/share}/mu97k}"
mkdir -p "$MU_CLIENT_ROOT"
MU_CLIENT_ROOT=$(CDPATH= cd -- "$MU_CLIENT_ROOT" && pwd)
export MU_CLIENT_ROOT
# System/ y Content/ son del paquete: enlaces desde la carpeta del usuario.
for dir in System Content; do
    if [ -L "$MU_CLIENT_ROOT/$dir" ]; then
        if [ "$(readlink "$MU_CLIENT_ROOT/$dir")" != "$asset_root/$dir" ]; then
            ln -sfn "$asset_root/$dir" "$MU_CLIENT_ROOT/$dir"
        fi
    elif [ ! -e "$MU_CLIENT_ROOT/$dir" ]; then
        ln -s "$asset_root/$dir" "$MU_CLIENT_ROOT/$dir"
    elif [ "$(readlink -f "$MU_CLIENT_ROOT/$dir")" != "$asset_root/$dir" ]; then
        echo "MU_CLIENT_ROOT/$dir ya existe y no corresponde a MU_ASSET_ROOT; elegí otro MU_CLIENT_ROOT." >&2
        exit 1
    fi
done
# El enlace a Data/ de los paquetes anteriores ya no se usa: si quedó y apunta
# al paquete, se saca (un Data/ real del usuario no se toca).
if [ -L "$MU_CLIENT_ROOT/Data" ]; then
    rm -f "$MU_CLIENT_ROOT/Data"
fi
# Steam Deck (Jupiter = LCD, Galileo = OLED).  Steam exporta SteamDeck=1 sólo a
# los juegos que lanza; desde el modo escritorio se marca acá, así el cliente
# abre el teclado de Steam en los campos de texto.
deck=0
product=$(cat /sys/devices/virtual/dmi/id/product_name 2>/dev/null || true)
case "$product" in Jupiter|Galileo) deck=1 ;; esac
[ "${SteamDeck:-0}" = 1 ] && deck=1
if [ "$deck" = 1 ]; then
    export SteamDeck=1
fi
# Crear preferencias sólo en el primer arranque; nunca copiar las del build.
# En la Deck: pantalla completa a 1280x800 (índice 9 de kResolutions).
if [ ! -e "$MU_CLIENT_ROOT/Config.ini" ] && [ ! -e "$MU_CLIENT_ROOT/config.ini" ]; then
    if [ "$deck" = 1 ]; then
        printf '[Window]\nWindowMode=0\nBorderless=0\nResolution=9\n' > "$MU_CLIENT_ROOT/Config.ini"
    else
        printf '[Window]\nWindowMode=1\nBorderless=0\nResolution=2\n' > "$MU_CLIENT_ROOT/Config.ini"
    fi
elif [ "$deck" = 1 ] && [ ! -e "$MU_CLIENT_ROOT/.deck-pantalla" ] && [ -e "$MU_CLIENT_ROOT/Config.ini" ]; then
    # Paquetes anteriores creaban la ventana de 1024x768 también en la Deck: se
    # pasa una sola vez a pantalla completa; después manda lo que elija el jugador.
    sed -i -e 's/^WindowMode=.*/WindowMode=0/' -e 's/^Resolution=.*/Resolution=9/' "$MU_CLIENT_ROOT/Config.ini"
fi
[ "$deck" = 1 ] && : > "$MU_CLIENT_ROOT/.deck-pantalla"
cd "$MU_CLIENT_ROOT"
exec "$package_dir/main" "$@"
