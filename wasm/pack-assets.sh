#!/usr/bin/env bash
#
# pack-assets — prépare une arborescence d'assets pour le navigateur.
#
#   ./wasm/pack-assets.sh [dossier_de_sortie]      (défaut : wasm/assets)
#
# Les originaux ne sont pas touchés : le jeu natif garde sa qualité, seule
# la version web est allégée. Le dossier produit est ensuite embarqué dans
# le binaire WASM avec --preload-file.
#
# Mesuré sur les assets du dépôt : 75 Mo de son deviennent 4,6 Mo.
#
# Prérequis : ffmpeg.

set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
OUT="${1:-$ROOT/wasm/assets}"

if ! command -v ffmpeg >/dev/null 2>&1; then
    echo "ffmpeg introuvable — brew install ffmpeg" >&2
    exit 1
fi

# Les musiques sortent d'un export GarageBand déjà passé par un effet de
# micro cassé : la compression agressive ne s'entend pas. Mono 22 kHz suffit.
MUSIC_BITRATE="40k"
# Les bruitages sont courts et joués fort : un peu plus de débit.
EFFECT_BITRATE="64k"
SAMPLE_RATE="22050"

echo "Sortie : $OUT"
rm -rf "$OUT"
mkdir -p "$OUT/sound/effect" "$OUT/sprite" "$OUT/font"

encode() {
    local src="$1" dst="$2" bitrate="$3"
    ffmpeg -y -loglevel error -i "$src" \
        -c:a libmp3lame -b:a "$bitrate" -ac 1 -ar "$SAMPLE_RATE" "$dst"
}

echo "→ musiques (mono $SAMPLE_RATE Hz, $MUSIC_BITRATE)"
for f in "$ROOT"/asset/sound/*.wav; do
    [ -f "$f" ] || continue
    encode "$f" "$OUT/sound/$(basename "${f%.wav}").mp3" "$MUSIC_BITRATE"
done

echo "→ bruitages (mono $SAMPLE_RATE Hz, $EFFECT_BITRATE)"
for f in "$ROOT"/asset/sound/effect/*.wav; do
    [ -f "$f" ] || continue
    encode "$f" "$OUT/sound/effect/$(basename "${f%.wav}").mp3" "$EFFECT_BITRATE"
done

# Les sprites ne pèsent que 1,6 Mo au total : ils partent tels quels, la
# netteté du pixel art ne survivrait pas à une recompression.
echo "→ sprites (copiés tels quels)"
cp -R "$ROOT/asset/sprite/." "$OUT/sprite/" 2>/dev/null || true

echo "→ polices"
cp -R "$ROOT/asset/font/." "$OUT/font/" 2>/dev/null || true

# Les cinématiques sont stockées en frames JPEG décodées à la main. Dans un
# navigateur, une balise <video> fait le même travail pour dix fois moins
# lourd : elles restent donc hors du binaire.
echo "→ vidéos ignorées (56 Mo) — à servir en <video> hors du bundle"

echo
printf "total : %s\n" "$(du -sh "$OUT" | cut -f1)"
