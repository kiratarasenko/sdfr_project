#!/usr/bin/env bash
# Галерея: красивые сцены из examples/*.cfg и здания на границах допустимых
# параметров. Запуск из корня репозитория: examples/gallery.sh (или make gallery).
# Картинки сохраняются в каталог gallery/.

set -eu
SDFR=${SDFR:-./sdfr}
OUT=gallery
mkdir -p "$OUT"

echo "Сцены из examples/:"
for cfg in examples/*.cfg; do
    name=$(basename "$cfg" .cfg)
    "$SDFR" --config "$cfg" -q --no-color -o "$OUT/$name.png"
done

critical() {
    local name=$1
    shift
    "$SDFR" -s 960x540 --aa 2 -q --no-color -o "$OUT/critical-$name.png" "$@"
}

echo "Крайние допустимые значения:"
critical min-building   --floors 1 --house-width 4 --house-depth 4 --win-front 1 --win-side 1 --columns 2 --roof-height 4
critical max-floors     --floors 40 --house-width 21 --house-depth 21
critical max-everything --floors 40 --floor-height 6 --win-height 5 --house-width 45 --house-depth 45 --win-front 12 --win-side 12 --roof-height 20 --columns 12
critical widest         --floors 1 --house-width 120 --house-depth 120 --win-front 40 --win-side 40 --roof flat
critical windows-tight  --house-width 16 --win-front 10
critical roof-eq-depth  --house-depth 10 --roof-height 10
critical portico-max    --house-width 15 --columns 12
critical fov-min        --fov 20
critical fov-max        --fov 100
critical pitch-min      --pitch -10
critical pitch-max      --pitch 85
