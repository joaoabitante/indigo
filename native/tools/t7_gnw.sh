#!/bin/bash
# Prepara os testes do Game & Watch em /root/indigo-env/roms/gnw (ou na pasta do 1º argumento).
#
# Os jogos de Game & Watch e os desenhos de tela do MAME não são livres: o teste (native/tools/t7_gnw.cpp)
# monta os próprios pacotes .zip, com programas para as CPUs SM510, SM5A e SM511 escritos nele mesmo e telas
# .svg geradas (grades de retângulos), e grava nesta pasta os pacotes e a imagem de cada tela.
#
# CPU: o gabarito (native/tests/gabarito/gnw, veja tools/gabarito.sh) tem as respostas do núcleo SM510/SM511/SM5A
# do MAME para programas aleatórios rodados ciclo a ciclo (escritas em S/R, LCD, registros e RAM), gravadas pelo
# Índigo na 2.8.2. Não compila nem roda outros emuladores.
set -e
DEST="${1:-/root/indigo-env/roms/gnw}"
HERE=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$DEST"
cd "$DEST"
. "$HERE/gabarito.sh"
gab_copia gnw
echo "pronto: gabarito do Game & Watch em $DEST/ref"
