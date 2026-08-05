#!/usr/bin/env bash
#
# Compile le client R-Type en WebAssembly.
#
#   ./wasm/build.sh [dossier_de_sortie]
#
# Prérequis :
#   source ~/emsdk/emsdk_env.sh
#   ./wasm/pack-assets.sh        (produit wasm/assets, 6,8 Mo)

set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
OUT_DIR="${1:-$ROOT/wasm/build}"

if ! command -v em++ >/dev/null 2>&1; then
    echo "em++ introuvable — source ~/emsdk/emsdk_env.sh" >&2
    exit 1
fi

if [ ! -d "$ROOT/wasm/assets" ]; then
    echo "wasm/assets absent — lance d'abord ./wasm/pack-assets.sh" >&2
    exit 1
fi

mkdir -p "$OUT_DIR"

# Quatre ensembles sont écartés : main.cpp cède la place à main_wasm.cpp,
# ServerCom et CRoomClient à leurs shims sans thread ni socket, et tout
# VideoComponent au shim inerte — son décodeur maison repose sur des threads
# et sur 56 Mo de frames.
# mapfile n'existe pas dans le bash 3.2 livré par macOS.
SRC=()
while IFS= read -r file; do
    SRC+=("$file")
done < <(
    find "$ROOT/src/client" "$ROOT/src/ecs/src" "$ROOT/src/Parsing" -name "*.cpp" \
        | grep -vE "src/client/main\.cpp|ServerCom/ServerCom\.cpp|TCP/CRoomClient\.cpp|VideoComponent/" \
        | sort
)
SRC+=(
    "$ROOT/wasm/src/sfml_sdl.cpp"
    "$ROOT/wasm/src/video_wasm.cpp"
    "$ROOT/wasm/main_wasm.cpp"
)

# L'ordre compte : wasm/shims/client passe avant les sources d'origine pour
# que ServerCom.hpp et CRoomClient.hpp se résolvent vers les shims.
INCLUDES=(-I"$ROOT/wasm/shims/client" -I"$ROOT/wasm/shims")
while IFS= read -r dir; do
    INCLUDES+=(-I"$dir")
done < <(find "$ROOT/src/client/src" "$ROOT/src/ecs/include" "$ROOT/src/Parsing" -type d)
INCLUDES+=(-I"$ROOT/src/client")

SDL=(
    -sUSE_SDL=2
    -sUSE_SDL_IMAGE=2
    -sUSE_SDL_TTF=2
    -sUSE_SDL_MIXER=2
    -sSDL2_IMAGE_FORMATS='["png","jpg"]'
    -sSDL2_MIXER_FORMATS='["mp3","ogg"]'
)

echo "Compilation de ${#SRC[@]} fichiers vers $OUT_DIR ..."

em++ \
    -std=c++23 \
    -O2 \
    -fwasm-exceptions \
    "${INCLUDES[@]}" \
    "${SRC[@]}" \
    "${SDL[@]}" \
    --preload-file "$ROOT/wasm/assets@/asset" \
    --preload-file "$ROOT/configuration_files@/configuration_files" \
    -sMODULARIZE=1 \
    -sEXPORT_ES6=1 \
    -sEXPORT_NAME=createRType \
    -sENVIRONMENT=web \
    -sALLOW_MEMORY_GROWTH=1 \
    -sINITIAL_MEMORY=64MB \
    -sEXPORTED_RUNTIME_METHODS='["callMain","FS","ccall"]' \
    -sEXPORTED_FUNCTIONS='["_main","_rtype_set_volume"]' \
    -o "$OUT_DIR/rtype.js"

echo
ls -lh "$OUT_DIR"/rtype.{js,wasm,data} 2>/dev/null || ls -lh "$OUT_DIR"
echo "OK"
