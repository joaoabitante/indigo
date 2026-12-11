#!/bin/bash
# Prepara os testes do núcleo Mega Drive em /root/indigo-env/roms/md (ou na pasta dada):
#  1. SingleStepTests do 68000 (680x0/68000/v1, ~200 MB);
#  2. ROMs de exemplo já compiladas do SGDK (licença MIT): homebrews públicas que usam rolagem por linha,
#     interrupção de linha, sombra/realce, máscara de sprites, DMA, som XGM (Z80 + YM2612 + PSG), mapeador SSF
#     (bad-apple, 9,5 MB) e SRAM;
#  3. o gabarito (native/tests/gabarito/md, veja tools/gabarito.sh): o hash de cada quadro amostrado (níveis de 4
#     bits por componente) e o envelope do som, que o indigo-t7_md compara. Não compila nem roda outros
#     emuladores. A lista de ROMs/quadros/teclas fica em lista.txt (o teste lê a mesma lista).
# Precisa de git.
set -e
D=${1:-/root/indigo-env/roms/md}
HERE=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$D"
cd "$D"

if [ ! -d 680x0/68000/v1 ]; then
  git clone -q --filter=blob:none --no-checkout https://github.com/SingleStepTests/680x0 680x0
  git -C 680x0 sparse-checkout set 68000
  git -C 680x0 checkout -q e0d5ece9670205cc84a0101081837deb446f86a3
fi
if [ ! -f sgdk/sample/game/sonic/out/release/rom.bin ]; then
  git clone -q --filter=blob:none --no-checkout https://github.com/Stephane-D/SGDK sgdk
  git -C sgdk sparse-checkout set --no-cone "rom.bin" "/license.txt"
  git -C sgdk checkout -q 9a78a44143a867cd8c5053b95cd061a21f0b73c2
fi
# nome  rom  quadros  passo  teclas (máscara Key do Índigo, apertada em períodos alternados de 30 quadros)
#   [mínimo de quadros iguais em %: só nas ROMs sensíveis a poucos ciclos de CPU (contadores de quadros
#   por segundo, carga da CPU, contas no tempo livre, interrupção de linha terminando no limite da linha)]
S=sgdk/sample
cat > lista.txt <<FIM_DA_LISTA
hello-world $S/basics/hello-world/out/release/rom.bin 120 20 0
image $S/basics/image/out/release/rom.bin 120 20 0
pools $S/basics/pools/out/release/rom.bin 600 10 0
sprites-sharing-tiles $S/advanced/sprites-sharing-tiles/out/release/rom.bin 600 10 0
tile-animation $S/advanced/tile-animation/out/release/rom.bin 600 10 0
benchmark $S/benchmark/out/release/rom.bin 1200 20 8 50
cube-3d $S/bitmap/cube-3D/out/release/rom.bin 600 10 0
partic $S/bitmap/partic/out/release/rom.bin 600 10 0 50
starfield-donut $S/demo/starfield-donut/out/release/rom.bin 600 10 0
bad-apple $S/demo/bad-apple/out/release/rom.bin 1800 30 0
hint-scaling $S/fx/h-int/scaling/out/release/rom.bin 600 10 0
hint-wobble $S/fx/h-int/wobble/out/release/rom.bin 600 10 0 50
hilight-shadow $S/fx/hilight-shadow/out/release/rom.bin 600 10 16
linescroll $S/fx/scroll/linescroll/out/release/rom.bin 600 10 0
silhouette $S/fx/silhouette/out/release/rom.bin 600 10 16
sprite-masking $S/fx/sprite-masking/out/release/rom.bin 600 10 16
gentris $S/game/gentris/out/release/rom.bin 1200 20 8
platformer $S/game/platformer/out/release/rom.bin 1200 20 17
sonic $S/game/sonic/out/release/rom.bin 1200 20 17 70
joy-test $S/joy-test/out/release/rom.bin 600 10 3087
sound-test $S/snd/sound-test/out/release/rom.bin 900 30 136
xgm-player $S/snd/xgm-player/out/release/rom.bin 900 30 0 50
console $S/sys/console/out/release/rom.bin 600 20 0
multitasking $S/sys/multitasking/out/release/rom.bin 600 20 0 0
tmx-map $S/tiled/tmx-map/out/release/rom.bin 600 10 16
tmx-objects $S/tiled/tmx-objects/out/release/rom.bin 600 10 16
tmx-collisions $S/tiled/tmx-simple-collisions/out/release/rom.bin 600 10 17
FIM_DA_LISTA
# respostas de referência: o gabarito (native/tests/gabarito/md: hash de cada quadro amostrado e envelope do som
# de sonic e platformer), em vez de compilar outros emuladores
. "$HERE/gabarito.sh"
gab_copia md
gab_roms md $(cut -d' ' -f2 lista.txt)
echo "testes do Mega Drive prontos em $D"
