#!/usr/bin/env bash
# Исследование задания 1: время построения в зависимости от режима, числа потоков и числа мьютексов.
# Использование: scripts/bench_task1.sh [путь к compositor] [ширина] [высота] [число прямоугольников]
set -euo pipefail
BIN=${1:-build/task1/compositor}
W=${2:-2000}; H=${3:-2000}; N=${4:-4000}
OUT=$(mktemp -d)
run() {  # режим потоки мьютексы
    "$BIN" --mode "$1" --threads "$2" --stripes "$3" --width "$W" --height "$H" --generate "$N" --seed 1 \
           --output "$OUT/o.ppm" --verify | grep -E "Построение|рассогл|Отличий" | tr '\n' ' '
    echo
}
echo "Изображение ${W}x${H}, прямоугольников: $N, ядер: $(nproc)"
echo "--- seq";  run seq 1 0
for t in 1 2 4 8 16; do echo "--- race, потоков $t"; run race $t 0; done
for t in 1 2 4 8 16; do echo "--- sync, потоков $t, мьютексов 1 (глобальная блокировка)"; run sync $t 1; done
for t in 1 2 4 8 16; do echo "--- sync, потоков $t, мьютексов по строкам"; run sync $t 0; done
rm -rf "$OUT"
