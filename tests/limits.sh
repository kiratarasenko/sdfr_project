#!/usr/bin/env bash
# Проверка границ параметров: допустимые крайние значения должны давать кадр,
# недопустимые — отказ с нужным кодом завершения (2 — параметр, 1 — сочетание).
# Запуск из корня репозитория: tests/limits.sh   (или make test)

set -u
SDFR=${SDFR:-./sdfr}
OUT=build/test-out
mkdir -p "$OUT"
pass=0
fail=0

run() {
    local expect=$1 name=$2
    shift 2
    local file="${OUTPUT:-$OUT/$name.png}" msg code
    rm -f "$file"
    msg=$("$SDFR" "$@" -q --no-color -o "$file" 2>&1 >/dev/null)
    code=$?
    if [ "$code" -eq "$expect" ] && { [ "$expect" -ne 0 ] || [ -s "$file" ]; }; then
        pass=$((pass + 1))
        printf '  ok    %-26s код %d\n' "$name" "$code"
    else
        fail=$((fail + 1))
        printf '  FAIL  %-26s ожидался код %d, получен %d: %s\n' "$name" "$expect" "$code" "${msg%%$'\n'*}"
    fi
}

S="-s 160x90"

echo "Допустимые крайние значения (кадр должен построиться):"
run 0 min-building     $S --floors 1 --house-width 4 --house-depth 4 --win-front 1 --win-side 1 --columns 2 --roof-height 4
run 0 max-floors       $S --floors 40 --house-width 21 --house-depth 21
run 0 max-everything   $S --floors 40 --floor-height 6 --win-height 5 --house-width 45 --house-depth 45 --win-front 12 --win-side 12 --roof-height 20 --columns 12
run 0 widest           $S --floors 1 --house-width 120 --house-depth 120 --win-front 40 --win-side 40 --roof flat
run 0 windows-tight    $S --house-width 16 --win-front 10
run 0 window-full-floor $S --floor-height 3 --win-height 2.1
run 0 roof-eq-depth    $S --house-depth 10 --roof-height 10
run 0 portico-max      $S --house-width 15 --columns 12
run 0 no-windows       $S --win-front 0 --win-side 0 --balconies 0
run 0 fov-min          $S --fov 20
run 0 fov-max          $S --fov 100
run 0 pitch-min        $S --pitch -10
run 0 pitch-max        $S --pitch 85
run 0 steps-min        $S --steps 32
run 0 steps-max        $S --steps 512
run 0 aa-max           $S --aa 4
run 0 size-min         -s 16x16
run 0 size-max         -s 3840x2160 --no-shadows --no-ao
run 0 dist-near        $S --dist 14
run 0 dist-far         $S --dist 130
run 0 scalar-mode      $S --mode scalar
for p in khrushchevka stalinka cottage tower school; do
    run 0 "preset-$p" $S --preset "$p"
done

echo "Значения вне диапазона (код 2):"
run 2 floors-0         --floors 0
run 2 floors-41        --floors 41
run 2 floor-height     --floor-height 6.1
run 2 house-width-3    --house-width 3
run 2 fov-19           --fov 19
run 2 fov-101          --fov 101
run 2 steps-31         --steps 31
run 2 steps-513        --steps 513
run 2 aa-5             --aa 5
run 2 pitch-86         --pitch 86
run 2 size-too-big     -s 3841x2160
run 2 size-too-small   -s 15x15
run 2 roof-unknown     --roof dome
run 2 unknown-option   --colour red

echo "Невозможные сочетания (код 1):"
run 1 too-slender      --floors 40
run 1 windows-merge    --win-front 11
run 1 window-too-tall  --win-height 2.2
run 1 roof-too-steep   --roof-height 10.5
run 1 portico-too-wide --house-width 14 --columns 12
run 1 camera-inside    --dist 10
run 1 camera-too-far   --dist 200
OUTPUT=$OUT/x.jpg run 1 bad-format

echo
echo "Итого: пройдено $pass, ошибок $fail"
[ "$fail" -eq 0 ]
