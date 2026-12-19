#!/usr/bin/env bash
# compile.sh — arma los clientes de tu server (Windows, Linux y web) y, si
# querés, el launcher, con la dirección y la clave de tu server, sin editar el
# código.  Ver docs/compilar-clientes.md.
#
#   bash client/tools/compile/compile.sh            pregunta y compila
#   bash client/tools/compile/compile.sh --yes      usa las respuestas guardadas
#   bash client/tools/compile/compile.sh --check    sólo revisa lo que hace falta
#
# Las respuestas quedan en client/tools/compile/compile.conf (no se versiona),
# así la próxima vez alcanza con apretar Enter o con --yes.  Lo compilado queda
# en dist/clientes/<versión>/{windows,linux,web}.
#
# En Windows corre en la consola de Git (Git Bash) o con compile.cmd.

set -euo pipefail

# ── Ubicaciones ──────────────────────────────────────────────────────────────
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
CLIENT_DIR="$(cd "$SCRIPT_DIR/../.." && pwd)"
REPO_DIR="$(cd "$CLIENT_DIR/.." && pwd)"
CONF_FILE="$SCRIPT_DIR/compile.conf"
STARTUP_DAT="$REPO_DIR/server/MuServer/GameServer/DATA/GameServerInfo - StartUp.dat"

ASSUME_YES=0
CHECK_ONLY=0
while [ $# -gt 0 ]; do
	case "$1" in
		-y|--yes) ASSUME_YES=1 ;;
		--check) CHECK_ONLY=1 ;;
		--config) shift; CONF_FILE="$1" ;;
		-h|--help) sed -n '2,15p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'; exit 0 ;;
		*) echo "Opción desconocida: $1 (ver --help)"; exit 2 ;;
	esac
	shift
done

# ── Salida ───────────────────────────────────────────────────────────────────
if [ -t 1 ]; then
	C_OK=$'\e[32m'; C_WARN=$'\e[33m'; C_ERR=$'\e[31m'; C_H=$'\e[1;36m'; C_0=$'\e[0m'
else
	C_OK=; C_WARN=; C_ERR=; C_H=; C_0=
fi
title() { printf '\n%s== %s ==%s\n' "$C_H" "$1" "$C_0"; }
ok()    { printf '  %s✔%s %s\n' "$C_OK" "$C_0" "$1"; }
warn()  { printf '  %s!%s %s\n' "$C_WARN" "$C_0" "$1"; }
err()   { printf '  %s✘%s %s\n' "$C_ERR" "$C_0" "$1"; }
die()   { printf '\n%sError:%s %s\n' "$C_ERR" "$C_0" "$1" >&2; exit 1; }
# Cartel enmarcado: una línea por argumento.
notice() {
	# Git Bash no exporta la locale y entonces ${#l} cuenta bytes.
	local LC_ALL=C.UTF-8 l w=0
	for l in "$@"; do [ ${#l} -gt $w ] && w=${#l}; done
	local bar; bar="$(printf '%*s' $((w + 2)) '' | tr ' ' '-')"
	printf '  %s+%s+\n' "$C_WARN" "$bar"
	# Relleno a mano: printf cuenta bytes y desalinea las letras con tilde.
	for l in "$@"; do printf '  | %s%*s |\n' "$l" $((w - ${#l})) ''; done
	printf '  +%s+%s\n' "$bar" "$C_0"
}
have()  { command -v "$1" >/dev/null 2>&1; }

# ask VAR "Pregunta" "valor por defecto"
ask() {
	local var="$1" prompt="$2" def="${3:-}" answer
	if [ "$ASSUME_YES" = 1 ]; then printf -v "$var" '%s' "$def"; return; fi
	if [ -n "$def" ]; then read -r -p "  $prompt [$def]: " answer || true
	else read -r -p "  $prompt: " answer || true; fi
	answer="${answer#"${answer%%[![:space:]]*}"}"; answer="${answer%"${answer##*[![:space:]]}"}"
	printf -v "$var" '%s' "${answer:-$def}"
}
# yes_no "Pregunta" s|n  -> 0 si es sí
yes_no() {
	local prompt="$1" def="$2" answer
	if [ "$ASSUME_YES" = 1 ]; then [ "$def" = s ]; return; fi
	while true; do
		read -r -p "  $prompt (s/n) [$def]: " answer || true
		answer="${answer:-$def}"
		case "$answer" in s|S|si|sí|y|Y) return 0 ;; n|N|no) return 1 ;; esac
	done
}

# ── Sistema ──────────────────────────────────────────────────────────────────
case "$(uname -s)" in
	Linux*) HOST_OS=linux ;;
	MINGW*|MSYS*|CYGWIN*) HOST_OS=windows ;;
	Darwin*) die "macOS no está soportado: compilá en Windows o en Linux." ;;
	*) die "Sistema desconocido: $(uname -s)" ;;
esac
PKG=""
if [ "$HOST_OS" = linux ]; then
	if have apt-get; then PKG=apt; elif have pacman; then PKG=pacman; elif have dnf; then PKG=dnf; fi
fi
PYTHON=""
for p in python3 python; do
	if have "$p" && "$p" -c 'import sys; sys.exit(0 if sys.version_info >= (3, 8) else 1)' >/dev/null 2>&1; then PYTHON="$p"; break; fi
done
JOBS="$(getconf _NPROCESSORS_ONLN 2>/dev/null || echo 4)"

# ── Respuestas guardadas ─────────────────────────────────────────────────────
SERVER_HOST=""; CS_PORT=44405; GS_PORT=55901; SERVER_KEY=""
CUSTOMER_NAME=""; SERVER_SERIAL=""; CLIENT_VERSION=""
BUILD_WINDOWS=""; BUILD_LINUX=""; BUILD_WEB=""
LAUNCHER_THEME=""; LAUNCHER_TITLE=""
if [ -f "$CONF_FILE" ]; then
	# Sólo claves conocidas, sin ejecutar el archivo.
	while IFS='=' read -r key value; do
		case "$key" in
			SERVER_HOST|CS_PORT|GS_PORT|SERVER_KEY|CUSTOMER_NAME|SERVER_SERIAL|CLIENT_VERSION|\
			BUILD_WINDOWS|BUILD_LINUX|BUILD_WEB|LAUNCHER_THEME|LAUNCHER_TITLE)
				printf -v "$key" '%s' "$value" ;;
		esac
	done < <(grep -E '^[A-Z_]+=' "$CONF_FILE" | tr -d '\r')
fi

# ── Datos del server ─────────────────────────────────────────────────────────
# Con el server en Docker en esta misma carpeta (el VPS), se leen de ahí.
DOCKER_SERVER=0
if have docker && [ -f "$REPO_DIR/docker-compose.yml" ] && \
	(cd "$REPO_DIR" && docker compose ps -q mu-server 2>/dev/null | grep -q .); then
	DOCKER_SERVER=1
fi
compose() { (cd "$REPO_DIR" && docker compose "$@"); }
env_value() { [ -f "$REPO_DIR/.env" ] && grep -E "^$1=" "$REPO_DIR/.env" | tail -n1 | cut -d= -f2- | tr -d '\r"' || true; }
startup_value() {
	local text=""
	if [ "$DOCKER_SERVER" = 1 ]; then
		text="$(compose exec -T mu-server cat "/opt/mu/GameServer/Data/GameServerInfo - StartUp.dat" 2>/dev/null || true)"
	fi
	if [ -z "$text" ] && [ -f "$STARTUP_DAT" ]; then text="$(cat "$STARTUP_DAT")"; fi
	printf '%s\n' "$text" | tr -d '\r' | grep -E "^$1=" | tail -n1 | cut -d= -f2- | sed 's/[[:space:]]*;.*$//; s/[[:space:]]*$//'
}
detect_server_key() {
	[ "$DOCKER_SERVER" = 1 ] || return 0
	compose logs --no-color mu-server 2>/dev/null | grep -o 'Clave publica: [0-9a-fA-F]\{64\}' | tail -n1 | awk '{print $3}'
}

title "Tu server"
[ "$DOCKER_SERVER" = 1 ] && ok "Server de Docker en esta carpeta: tomo sus datos como valores por defecto"
[ -z "$SERVER_HOST" ] && SERVER_HOST="$(env_value PUBLIC_IP)"
ask SERVER_HOST "IP o dominio que usan los jugadores para entrar" "$SERVER_HOST"
[ -n "$SERVER_HOST" ] || die "Falta la IP o el dominio del server."
[[ "$SERVER_HOST" =~ ^[A-Za-z0-9.-]+$ ]] || die "'$SERVER_HOST' no es una IP ni un dominio (sin http:// ni puerto)."
ask CS_PORT "Puerto del ConnectServer" "$CS_PORT"
ask GS_PORT "Puerto del GameServer" "$GS_PORT"
for port in "$CS_PORT" "$GS_PORT"; do
	[[ "$port" =~ ^[0-9]+$ ]] && [ "$port" -le 65535 ] || die "Puerto inválido: $port"
done

if [ -z "$SERVER_KEY" ]; then
	SERVER_KEY="$(detect_server_key || true)"
	[ -n "$SERVER_KEY" ] && ok "Clave pública leída del log del GameServer"
fi
echo "  La clave pública sale del log del GameServer al arrancar:"
echo "  \"[ServerIdentity] Clave publica: ...\" (64 dígitos). Vacía: el cliente"
echo "  confía en el primer server al que se conecta (menos seguro)."
ask SERVER_KEY "Clave pública del server" "$SERVER_KEY"
if [ -n "$SERVER_KEY" ] && ! [[ "$SERVER_KEY" =~ ^[0-9A-Fa-f]{64}$ ]]; then
	die "La clave tiene que ser de 64 dígitos hexadecimales."
fi

[ -z "$CUSTOMER_NAME" ] && CUSTOMER_NAME="$(startup_value CustomerName || true)"
[ -z "$SERVER_SERIAL" ] && SERVER_SERIAL="$(startup_value ServerSerial || true)"
[ -z "$CLIENT_VERSION" ] && CLIENT_VERSION="$(startup_value ServerVersion || true)"
echo "  Estos tres tienen que ser iguales a los de \"GameServerInfo - StartUp.dat\":"
ask CUSTOMER_NAME "CustomerName" "$CUSTOMER_NAME"
ask SERVER_SERIAL "ServerSerial" "$SERVER_SERIAL"
ask CLIENT_VERSION "ServerVersion" "$CLIENT_VERSION"
for v in "$CUSTOMER_NAME" "$SERVER_SERIAL" "$CLIENT_VERSION"; do
	[ -n "$v" ] || die "CustomerName, ServerSerial y ServerVersion no pueden quedar vacíos."
	[[ "$v" =~ [\"\\] ]] && die "'$v' no puede llevar comillas ni barras invertidas."
done

title "Qué clientes"
notice "IMPORTANTE: cada cliente completo se compila en su propio sistema." \
	"" \
	"- Cliente de Windows completo (DirectX + Vulkan) y su launcher:" \
	"  correr este script desde Windows." \
	"- Cliente de Linux y su launcher: correr este script desde Linux" \
	"  (o desde WSL en Windows)." \
	"- El cliente web se puede compilar desde cualquiera de los dos." \
	"" \
	"Desde Linux el main.exe sale con MinGW y sólo con Vulkan, sin launcher."
if [ "$HOST_OS" = windows ]; then
	ask_default_win=s; ask_default_linux=n
	echo "  Estás en Windows: el cliente de Linux no se puede compilar desde acá."
else
	ask_default_win=n; ask_default_linux=s
	echo "  Estás en Linux: el main.exe sale con MinGW (Debian 13 o Ubuntu 25.04 en"
	echo "  adelante), sólo con Vulkan y sin launcher de Windows."
fi
if yes_no "Windows (main.exe)" "${BUILD_WINDOWS:-$ask_default_win}"; then BUILD_WINDOWS=s; else BUILD_WINDOWS=n; fi
if [ "$HOST_OS" = linux ]; then
	if yes_no "Linux (main)" "${BUILD_LINUX:-$ask_default_linux}"; then BUILD_LINUX=s; else BUILD_LINUX=n; fi
else
	BUILD_LINUX=n
fi
if yes_no "Web (/jugar del sitio)" "${BUILD_WEB:-n}"; then BUILD_WEB=s; else BUILD_WEB=n; fi

title "Launcher"
THEMES="$(ls "$CLIENT_DIR/src/launcher/themes")"
echo "  Diseños: $(echo $THEMES) (fotos en docs/launcher.md). \"no\": sin launcher."
ask LAUNCHER_THEME "Diseño del launcher" "${LAUNCHER_THEME:-no}"
case "$LAUNCHER_THEME" in
	no|n|"") LAUNCHER_THEME=no ;;
	*) echo "$THEMES" | grep -qx "$LAUNCHER_THEME" || die "'$LAUNCHER_THEME' no es un diseño. Los que hay: $(echo $THEMES)"
	   ask LAUNCHER_TITLE "Título de la ventana" "${LAUNCHER_TITLE:-$CUSTOMER_NAME}"
	   [[ "$LAUNCHER_TITLE" =~ [\"\\] ]] && die "El título no puede llevar comillas ni barras invertidas."
	   [ -n "$SERVER_KEY" ] || die "El launcher necesita la clave pública del server: verifica con ella los parches." ;;
esac

if [ "$BUILD_WINDOWS$BUILD_LINUX$BUILD_WEB" = nnn ] && [ "$LAUNCHER_THEME" = no ]; then
	die "No elegiste nada para compilar."
fi

cat > "$CONF_FILE" <<EOF
# Respuestas de compile.sh (se reusan la próxima vez).  No se versiona.
SERVER_HOST=$SERVER_HOST
CS_PORT=$CS_PORT
GS_PORT=$GS_PORT
SERVER_KEY=$SERVER_KEY
CUSTOMER_NAME=$CUSTOMER_NAME
SERVER_SERIAL=$SERVER_SERIAL
CLIENT_VERSION=$CLIENT_VERSION
BUILD_WINDOWS=$BUILD_WINDOWS
BUILD_LINUX=$BUILD_LINUX
BUILD_WEB=$BUILD_WEB
LAUNCHER_THEME=$LAUNCHER_THEME
LAUNCHER_TITLE=$LAUNCHER_TITLE
EOF
ok "Respuestas guardadas en ${CONF_FILE#$REPO_DIR/}"

# ── Lo que hace falta instalar ───────────────────────────────────────────────
title "Herramientas"
MISSING=0
LINUX_PKGS=()
need_pkg() { LINUX_PKGS+=("$@"); }

version_ge() { [ "$(printf '%s\n%s\n' "$2" "$1" | sort -V | head -n1)" = "$2" ]; }

VS_PATH=""
if [ "$HOST_OS" = windows ]; then
	VSWHERE="/c/Program Files (x86)/Microsoft Visual Studio/Installer/vswhere.exe"
	if [ -x "$VSWHERE" ]; then
		VS_PATH="$("$VSWHERE" -latest -products '*' -version '[17.0,19.0)' \
			-requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath 2>/dev/null | tr -d '\r' | head -n1)"
	fi
	if [ -n "$VS_PATH" ]; then
		VS_UNIX="$(cygpath -u "$VS_PATH")"
		# CMake de Visual Studio si no hay uno en el PATH.
		if ! have cmake && [ -d "$VS_UNIX/Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin" ]; then
			PATH="$VS_UNIX/Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin:$PATH"
		fi
	fi
fi

if have cmake; then
	CMAKE_VER="$(cmake --version | head -n1 | awk '{print $3}')"
	if version_ge "$CMAKE_VER" 3.25; then ok "CMake $CMAKE_VER"
	else err "CMake $CMAKE_VER: hace falta 3.25 o más nuevo"; MISSING=1; fi
else
	err "Falta CMake (3.25 o más nuevo)"; MISSING=1
	[ "$HOST_OS" = windows ] && echo "      Instalalo con: winget install Kitware.CMake  (y abrí otra consola)"
	[ "$HOST_OS" = linux ] && need_pkg cmake
fi
if have git; then ok "Git"; else err "Falta Git"; MISSING=1; need_pkg git; fi
if [ -n "$PYTHON" ]; then ok "Python ($PYTHON)"; else
	err "Falta Python 3"; MISSING=1
	[ "$HOST_OS" = windows ] && echo "      Instalalo con: winget install Python.Python.3.12"
	need_pkg python3
fi

NEED_VCPKG=0; NEED_LINUX_LIBS=0
[ "$BUILD_WINDOWS" = s ] && NEED_VCPKG=1
[ "$BUILD_LINUX" = s ] && NEED_VCPKG=1 && NEED_LINUX_LIBS=1
[ "$HOST_OS" = linux ] && [ "$LAUNCHER_THEME" != no ] && NEED_LINUX_LIBS=1

if [ "$HOST_OS" = windows ] && { [ "$BUILD_WINDOWS" = s ] || [ "$LAUNCHER_THEME" != no ]; }; then
	if [ -n "$VS_PATH" ]; then ok "Visual Studio con C++ ($VS_PATH)"
	else
		err "Falta Visual Studio 2022 (o más nuevo) con el compilador de C++"
		echo "      Instalalo con (sin interfaz, unos 3 GB):"
		echo "      winget install Microsoft.VisualStudio.2022.BuildTools --override \"--quiet --wait --add Microsoft.VisualStudio.Workload.VCTools --includeRecommended\""
		MISSING=1
	fi
fi

if [ "$HOST_OS" = linux ] && { [ "$NEED_LINUX_LIBS" = 1 ] || [ "$BUILD_WINDOWS" = s ] || [ "$BUILD_WEB" = s ]; }; then
	if have ninja; then ok "Ninja"; else err "Falta Ninja"; MISSING=1; need_pkg ninja; fi
fi
if [ "$NEED_LINUX_LIBS" = 1 ]; then
	have g++ && ok "g++" || { err "Falta g++"; MISSING=1; need_pkg g++; }
	if have pkg-config; then
		ok "pkg-config"
		missing_mods=()
		for mod in x11 xext xrandr xcursor xi xinerama egl gl alsa libpulse wayland-client xkbcommon; do
			pkg-config --exists "$mod" || missing_mods+=("$mod")
		done
		[ "$LAUNCHER_THEME" != no ] && { pkg-config --exists openssl || missing_mods+=(openssl); }
		if [ ${#missing_mods[@]} -eq 0 ]; then ok "Bibliotecas del escritorio"
		else err "Faltan bibliotecas: ${missing_mods[*]}"; MISSING=1; need_pkg desktop-libs; fi
	else
		err "Falta pkg-config"; MISSING=1; need_pkg pkg-config desktop-libs
	fi
fi

if [ "$HOST_OS" = linux ] && [ "$BUILD_WINDOWS" = s ]; then
	MINGW_CXX="x86_64-w64-mingw32-g++-posix"
	if have "$MINGW_CXX"; then
		MINGW_VER="$("$MINGW_CXX" -dumpversion | cut -d. -f1)"
		if [ "$MINGW_VER" -ge 12 ]; then ok "MinGW-w64 $MINGW_VER"
		else err "MinGW-w64 $MINGW_VER: hace falta 12 o más nuevo (Debian 13 o Ubuntu 25.04)"; MISSING=1; fi
	else
		err "Falta MinGW-w64 (para el main.exe desde Linux)"; MISSING=1; need_pkg mingw
	fi
fi

VCPKG_DIR="${VCPKG_ROOT:-}"
if [ "$NEED_VCPKG" = 1 ]; then
	[ -n "$VCPKG_DIR" ] && [ "$HOST_OS" = windows ] && VCPKG_DIR="$(cygpath -u "$VCPKG_DIR")"
	if [ -z "$VCPKG_DIR" ] && [ -n "$VS_PATH" ] && [ -f "$(cygpath -u "$VS_PATH")/VC/vcpkg/vcpkg.exe" ]; then
		VCPKG_DIR="$(cygpath -u "$VS_PATH")/VC/vcpkg"
	fi
	[ -z "$VCPKG_DIR" ] && [ -d "$HOME/vcpkg" ] && VCPKG_DIR="$HOME/vcpkg"
	if [ -n "$VCPKG_DIR" ] && [ -f "$VCPKG_DIR/scripts/buildsystems/vcpkg.cmake" ]; then
		ok "vcpkg ($VCPKG_DIR)"
	else
		VCPKG_DIR=""
		warn "Falta vcpkg (baja Dawn, el renderer WebGPU)"
		if [ "$CHECK_ONLY" = 0 ] && have git && yes_no "¿Lo bajo en $HOME/vcpkg?" s; then
			git clone --depth 1 https://github.com/microsoft/vcpkg "$HOME/vcpkg"
			if [ "$HOST_OS" = windows ]; then (cd "$HOME/vcpkg" && cmd //c bootstrap-vcpkg.bat -disableMetrics)
			else (cd "$HOME/vcpkg" && ./bootstrap-vcpkg.sh -disableMetrics); fi
			VCPKG_DIR="$HOME/vcpkg"; ok "vcpkg en $VCPKG_DIR"
		else
			echo "      git clone https://github.com/microsoft/vcpkg ~/vcpkg  y después  ~/vcpkg/bootstrap-vcpkg.sh"
			MISSING=1
		fi
	fi
	if [ -n "$VCPKG_DIR" ]; then
		if [ "$HOST_OS" = windows ]; then export VCPKG_ROOT="$(cygpath -w "$VCPKG_DIR")"; else export VCPKG_ROOT="$VCPKG_DIR"; fi
	fi
	if [ "$HOST_OS" = linux ]; then
		for tool in curl zip unzip tar; do have "$tool" || { err "Falta $tool (lo usa vcpkg)"; MISSING=1; need_pkg "$tool"; }; done
	fi
fi

if [ "$BUILD_WEB" = s ]; then
	if [ -z "${EMSDK:-}" ] && [ -f "$HOME/emsdk/emsdk_env.sh" ]; then
		# shellcheck disable=SC1091
		source "$HOME/emsdk/emsdk_env.sh" >/dev/null 2>&1 || true
	fi
	if [ -n "${EMSDK:-}" ] && have emcc; then
		ok "Emscripten ($(emcc --version | head -n1 | sed 's/.*) //'))"
	else
		warn "Falta Emscripten (emsdk), para el cliente web"
		if [ "$CHECK_ONLY" = 0 ] && have git && yes_no "¿Lo bajo en $HOME/emsdk?" s; then
			git clone --depth 1 https://github.com/emscripten-core/emsdk "$HOME/emsdk"
			(cd "$HOME/emsdk" && ./emsdk install latest && ./emsdk activate latest)
			# shellcheck disable=SC1091
			source "$HOME/emsdk/emsdk_env.sh" >/dev/null 2>&1
			ok "Emscripten en $HOME/emsdk"
		else
			echo "      git clone https://github.com/emscripten-core/emsdk ~/emsdk && ~/emsdk/emsdk install latest && ~/emsdk/emsdk activate latest"
			MISSING=1
		fi
	fi
	if [ "$HOST_OS" = windows ] && ! have ninja; then
		err "Falta Ninja (para el cliente web): winget install Ninja-build.Ninja"; MISSING=1
	fi
	if [ ! -d "$CLIENT_DIR/bin/Client/Content" ]; then
		err "Falta client/bin/Client/Content: el cliente web lleva los archivos del juego"; MISSING=1
	fi
fi

if [ ${#LINUX_PKGS[@]} -gt 0 ] && [ -n "$PKG" ]; then
	pkgs=()
	for p in "${LINUX_PKGS[@]}"; do
		case "$PKG:$p" in
			apt:desktop-libs) pkgs+=(libx11-dev libx11-xcb-dev libxext-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev libgl1-mesa-dev libegl-dev libasound2-dev libpulse-dev libwayland-dev libxkbcommon-dev libdecor-0-dev wayland-protocols libvulkan-dev libssl-dev) ;;
			pacman:desktop-libs) pkgs+=(libx11 libxext libxrandr libxinerama libxcursor libxi mesa alsa-lib libpulse wayland libxkbcommon libdecor wayland-protocols vulkan-headers openssl) ;;
			dnf:desktop-libs) pkgs+=(libX11-devel libXext-devel libXrandr-devel libXinerama-devel libXcursor-devel libXi-devel mesa-libGL-devel mesa-libEGL-devel alsa-lib-devel pulseaudio-libs-devel wayland-devel libxkbcommon-devel libdecor-devel wayland-protocols-devel vulkan-headers openssl-devel) ;;
			apt:ninja) pkgs+=(ninja-build) ;; dnf:ninja) pkgs+=(ninja-build) ;;
			apt:g++) pkgs+=(build-essential) ;; pacman:g++) pkgs+=(base-devel) ;; dnf:g++) pkgs+=(gcc-c++) ;;
			apt:mingw) pkgs+=(g++-mingw-w64-x86-64-posix) ;; pacman:mingw) pkgs+=(mingw-w64-gcc) ;; dnf:mingw) pkgs+=(mingw64-gcc-c++) ;;
			pacman:python3) pkgs+=(python) ;;
			*) pkgs+=("$p") ;;
		esac
	done
	case "$PKG" in
		apt) cmd="sudo apt-get install -y ${pkgs[*]}" ;;
		pacman) cmd="sudo pacman -S --needed ${pkgs[*]}" ;;
		dnf) cmd="sudo dnf install -y ${pkgs[*]}" ;;
	esac
	echo
	echo "  Para instalar lo que falta:"
	echo "    $cmd"
	if [ "$CHECK_ONLY" = 0 ] && [ "$ASSUME_YES" = 0 ] && yes_no "¿Lo instalo ahora? (pide la contraseña de sudo)" n; then
		[ "$PKG" = apt ] && sudo apt-get update
		$cmd
		echo "  Volvé a correr el script para seguir."
		exit 0
	fi
fi

if [ "$MISSING" = 1 ]; then
	die "Falta instalar lo de arriba. Después volvé a correr el script (con --yes reusa las respuestas)."
fi
if [ "$CHECK_ONLY" = 1 ]; then echo; ok "Está todo lo necesario."; exit 0; fi

# ── Compilar ─────────────────────────────────────────────────────────────────
RELEASE="$(sed -n 's/^#define MU_RELEASE "\(.*\)".*/\1/p' "$CLIENT_DIR/src/app/config/Release.h")"
DIST="$REPO_DIR/dist/clientes/$RELEASE"
BUILD_ROOT="$CLIENT_DIR/build/compile"
mkdir -p "$DIST"
native_path() { if [ "$HOST_OS" = windows ]; then cygpath -m "$1"; else printf '%s' "$1"; fi; }

SERVER_DEFS=(
	"-DMU_CONNECT_SERVER=$SERVER_HOST:$CS_PORT"
	"-DMU_GAME_SERVER=$SERVER_HOST:$GS_PORT"
	"-DMU_SERVER_KEY=${SERVER_KEY:-none}"
	"-DMU_CUSTOMER_NAME=$CUSTOMER_NAME"
	"-DMU_SERVER_SERIAL=$SERVER_SERIAL"
	"-DMU_CLIENT_VERSION=$CLIENT_VERSION"
)
BUILT=()

# build_client <preset> <carpeta de salida>
build_client() {
	local preset="$1" out="$2" dir="$BUILD_ROOT/$1"
	mkdir -p "$out"
	(cd "$CLIENT_DIR" && cmake --preset "$preset" -B "$(native_path "$dir")" "${SERVER_DEFS[@]}" \
		"-DMU_OUTPUT_DIR=$(native_path "$out")")
	(cd "$CLIENT_DIR" && cmake --build "$(native_path "$dir")" --config Release --target mu97k --parallel "$JOBS")
	# El .map (para resolver stacks de crash) y el .pdb no se reparten: quedan en el build.
	for f in main.map main.pdb; do [ -f "$out/$f" ] && mv -f "$out/$f" "$dir/$f"; done
	return 0
}

if [ "$BUILD_WINDOWS" = s ]; then
	title "Cliente de Windows"
	if [ "$HOST_OS" = windows ]; then build_client windows-sdl3-x64-release "$DIST/windows"
	else build_client mingw-x64-webgpu-release "$DIST/windows"; fi
	BUILT+=("windows/main.exe")
fi
if [ "$BUILD_LINUX" = s ]; then
	title "Cliente de Linux"
	build_client linux-x64-release "$DIST/linux"
	BUILT+=("linux/main")
fi
if [ "$BUILD_WEB" = s ]; then
	title "Cliente web"
	WEB_BUILD="$BUILD_ROOT/web-out"
	build_client web-release "$WEB_BUILD"
	build_client web-release-asyncify "$WEB_BUILD"
	"$PYTHON" "$CLIENT_DIR/tools/web/stage-site.py" "$(native_path "$WEB_BUILD")" \
		"$(native_path "$CLIENT_DIR/bin/Client")" "$(native_path "$DIST/web")"
	BUILT+=("web/")
fi

if [ "$LAUNCHER_THEME" != no ]; then
	title "Launcher ($LAUNCHER_THEME)"
	ldir="$BUILD_ROOT/launcher"
	(cd "$REPO_DIR" && cmake -S client/src/launcher -B "$(native_path "$ldir")" -DCMAKE_BUILD_TYPE=Release \
		"-DMU_LAUNCHER_THEME=$LAUNCHER_THEME" "-DMU_LAUNCHER_TITLE=$LAUNCHER_TITLE" \
		"-DMU_CONNECT_SERVER=$SERVER_HOST:$CS_PORT" "-DMU_OVERLAY_KEY=$SERVER_KEY")
	(cd "$REPO_DIR" && cmake --build "$(native_path "$ldir")" --config Release --target launcher --parallel "$JOBS")
	if [ "$HOST_OS" = windows ]; then
		mkdir -p "$DIST/windows/Launcher"
		cp "$ldir/Release/launcher.exe" "$DIST/windows/Launcher/launcher.exe"
		BUILT+=("windows/Launcher/launcher.exe")
	else
		mkdir -p "$DIST/linux/Launcher"
		if yes_no "¿Lo armo como AppImage (corre en cualquier distro; baja linuxdeploy)?" s; then
			bash "$CLIENT_DIR/src/launcher/packaging/appimage.sh" "$ldir/launcher" "$DIST/linux/Launcher/launcher" "$LAUNCHER_TITLE"
		else
			cp "$ldir/launcher" "$DIST/linux/Launcher/launcher"
		fi
		BUILT+=("linux/Launcher/launcher")
		[ "$BUILD_WINDOWS" = s ] && warn "El launcher de Windows se compila en Windows (o con el workflow de GitHub, ver docs/launcher.md)."
	fi
fi

cat > "$DIST/LEEME.txt" <<EOF
Clientes de ${LAUNCHER_TITLE:-$CUSTOMER_NAME} — Mu-Linux $RELEASE
Server: $SERVER_HOST (ConnectServer $CS_PORT, GameServer $GS_PORT)

windows/main.exe         va en la carpeta del juego, junto a Content/ y System/
windows/Launcher/        el launcher: va en Launcher/ dentro de la carpeta del juego
linux/main               lo mismo para Linux
linux/Launcher/launcher
web/                     la carpeta de /jugar (MU_WEB_CLIENT_PATH del .env)

Los jugadores bajan el resto del cliente con el launcher. Para repartir los
ejecutables como parche, ver docs/parches-del-launcher.md.
EOF

title "Listo"
for f in "${BUILT[@]}"; do ok "dist/clientes/$RELEASE/$f"; done

# ── En el VPS: registrar y publicar ──────────────────────────────────────────
if [ "$DOCKER_SERVER" = 1 ] && { [ "$BUILD_WINDOWS$BUILD_LINUX" != nn ] || [ "$LAUNCHER_THEME" != no ] || [ "$BUILD_WEB" = s ]; }; then
	title "Server de esta carpeta"
	STAMP="$(date +%Y%m%d-%H%M)"
	if [ "$BUILD_WINDOWS$BUILD_LINUX" != nn ] && yes_no "¿Registro los ejecutables en MU-Guard?" s; then
		for exe in windows/main.exe linux/main; do
			[ -f "$DIST/$exe" ] || continue
			name="$(basename "$exe")"; base="${name%.exe}"; ext="${name#"$base"}"
			tmp="/tmp/$base-$RELEASE-$STAMP$ext"
			compose cp "$DIST/$exe" "mu-server:$tmp" >/dev/null
			compose exec -T -w /opt/mu mu-server ./mu-guard build "$tmp" "/opt/mu/Data/Guard/Builds/$base-$RELEASE-$STAMP$ext.guardbuild"
			compose exec -T mu-server rm -f "$tmp"
			ok "MU-Guard: $base-$RELEASE-$STAMP$ext.guardbuild"
		done
	fi
	if { [ "$BUILD_WINDOWS$BUILD_LINUX" != nn ] || [ "$LAUNCHER_THEME" != no ]; } && \
		yes_no "¿Los publico como parche para el launcher?" s; then
		[ "$(env_value MU_UPDATE_ENABLED)" = 1 ] || warn "MU_UPDATE_ENABLED no está en 1 en .env: el parche no se publica hasta que lo actives (docs/parches-del-launcher.md)."
		day="$(date +%d%m%Y)"
		n=1
		while compose exec -T mu-server test -e "/opt/mu/Data/Patches/$day-$n"; do n=$((n + 1)); done
		staging="$BUILD_ROOT/patch/$day-$n"
		rm -rf "$staging"; mkdir -p "$staging"
		for f in windows/main.exe windows/Launcher/launcher.exe linux/main linux/Launcher/launcher; do
			[ -f "$DIST/$f" ] || continue
			mkdir -p "$staging/$(dirname "${f#*/}")"
			cp "$DIST/$f" "$staging/${f#*/}"
		done
		compose cp "$staging" "mu-server:/opt/mu/Data/Patches/$day-$n" >/dev/null
		ok "Parche Data/Patches/$day-$n: el server lo publica en unos segundos"
	fi
	if [ "$BUILD_WEB" = s ]; then
		web_path="$(env_value MU_WEB_CLIENT_PATH)"; web_path="${web_path:-./web-client}"
		if yes_no "¿Copio el cliente web a $web_path (lo que sirve /jugar)?" s; then
			"$PYTHON" "$CLIENT_DIR/tools/web/stage-site.py" "$WEB_BUILD" "$CLIENT_DIR/bin/Client" "$(cd "$REPO_DIR" && mkdir -p "$web_path" && cd "$web_path" && pwd)"
			ok "/jugar actualizado (la primera vez: docker compose up -d mu-server mu-web)"
		fi
	fi
fi
echo
