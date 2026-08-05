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
# Mesuré sur les assets du dépôt : 135 Mo deviennent 6,8 Mo embarqués plus
# 3,6 Mo de cinématiques servies en HTTP.
#
# Prérequis : ffmpeg.

set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
OUT="${1:-$ROOT/wasm/assets}"
# Servi en HTTP, pas embarqué dans le binaire.
WEB="${2:-$ROOT/wasm/web}"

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

echo "Sortie : $OUT (embarqué) et $WEB (servi)"
rm -rf "$OUT" "$WEB"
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

# Les cinématiques étaient stockées en frames JPEG décodées à la main. Dans
# un navigateur, <video> fait le même travail nativement : on repart donc des
# MP4 d'origine, réencodés petit — ils s'affichent en 324x385 à l'écran.
#
# Un poster accompagne chaque vidéo : le shim le charge dans son sprite, ce
# qui donne au passage les bonnes dimensions de hitbox.
echo "→ cinématiques (MP4 + poster)"
# Les MP4 partent hors du binaire : ils sont lus par une balise <video>,
# donc servis en HTTP. Seuls les posters sont embarqués, le shim s'en
# servant pour dimensionner son sprite — et donc sa hitbox.
mkdir -p "$OUT/video" "$WEB/video"

for parsed in "$ROOT"/asset/video/parsed/*_parsed; do
    [ -d "$parsed" ] || continue
    name="$(basename "$parsed" _parsed)"

    # Les info.yml ne sont pas homogènes : certains donnent un nom nu,
    # d'autres un chemin complet. On ne garde que le nom de fichier.
    source_name="$(sed -n 's/^video_file:[[:space:]]*//p' "$parsed/info.yml" | tr -d '\r')"
    source="$ROOT/asset/video/$(basename "$source_name")"

    if [ -f "$source" ]; then
        ffmpeg -y -loglevel error -i "$source" \
            -vf "scale='min(540,iw)':-2" \
            -c:v libx264 -profile:v high -preset slow -crf 30 -pix_fmt yuv420p \
            -movflags +faststart -c:a aac -b:a 64k -ac 1 \
            "$WEB/video/$name.mp4"
    elif [ -d "$parsed/frames" ]; then
        # Source absente : on remonte la vidéo depuis les frames extraites.
        fps="$(sed -n 's/^fps:[[:space:]]*//p' "$parsed/info.yml" | cut -d. -f1)"
        audio="$(find "$parsed" -maxdepth 1 -name '*.mp3' | head -1)"
        if [ -n "$audio" ]; then
            ffmpeg -y -loglevel error -framerate "${fps:-30}" \
                -i "$parsed/frames/frame_%04d.jpg" -i "$audio" \
                -vf "scale='min(540,iw)':-2" \
                -c:v libx264 -profile:v high -preset slow -crf 30 -pix_fmt yuv420p \
                -movflags +faststart -c:a aac -b:a 64k -ac 1 -shortest \
                "$WEB/video/$name.mp4"
        else
            ffmpeg -y -loglevel error -framerate "${fps:-30}" \
                -i "$parsed/frames/frame_%04d.jpg" \
                -vf "scale='min(540,iw)':-2" \
                -c:v libx264 -preset slow -crf 30 -pix_fmt yuv420p \
                -movflags +faststart -an "$WEB/video/$name.mp4"
        fi
    else
        echo "   ! $name : ni source ni frames, ignoré"
        continue
    fi

    # Le poster est tiré de la source, à sa définition d'origine, et non du
    # MP4 réduit : c'est lui qui dimensionne le sprite du shim, donc la
    # hitbox. La rapetisser désalignerait les zones cliquables de l'écran
    # de sélection de personnage.
    if [ -f "$source" ]; then
        ffmpeg -y -loglevel error -ss 0.5 -i "$source" \
            -frames:v 1 -update 1 -q:v 6 "$OUT/video/$name.jpg"
    else
        # Une frame extraite fait déjà l'affaire, et à la bonne définition.
        ffmpeg -y -loglevel error -i "$parsed/frames/frame_0001.jpg" \
            -update 1 -q:v 6 "$OUT/video/$name.jpg"
    fi

    printf "   %-16s %s\n" "$name" "$(du -h "$WEB/video/$name.mp4" | cut -f1)"
done

echo
printf "embarqué : %s   servi : %s\n" "$(du -sh "$OUT" | cut -f1)" "$(du -sh "$WEB" | cut -f1)"
