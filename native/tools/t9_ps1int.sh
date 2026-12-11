#!/bin/sh
# Prepara os testes do PlayStation inteiro em /root/indigo-env/roms/ps1int (ou na pasta dada). Nada disto entra
# no repositório. Precisa do que o t9_ps1.sh montou em ../ps1 (bibliotecas do PSn00bSDK e ps1-tests).
#  - build/: variantes dos testes do MDEC (frame 15/24 bits com e sem DMA, movie) e o programa do disco de teste
#    (t9_ps1int_build.py);
#  - disco/: o disco de teste (t9_ps1int_disco.py): teste.cue/.bin e sem_licenca.cue/.bin;
#  - ref/beetle-parado.hash: o gabarito (native/tests/gabarito/ps1int) do quadro do disco de teste com a BIOS do
#    João (cubos parados enquanto a faixa de CD-DA toca). Não compila nem roda outros emuladores.
# Depois: indigo-t9_ps1int /root/indigo-env/roms/ps1int
set -e
DEST=${1:-/root/indigo-env/roms/ps1int}
HERE=$(cd "$(dirname "$0")" && pwd)
PS1=$(cd "$DEST/.." && pwd)/ps1
BIOS=${PS1_BIOS:-/root/indigo-env/bios-joao/scph1001.bin}
[ -d "$PS1/build/lib" ] || sh "$HERE/t9_ps1.sh" "$PS1"
mkdir -p "$DEST/build" "$DEST/disco" "$DEST/ref"
cd "$DEST"
python3 -I "$HERE/t9_ps1int_build.py" "$PS1" "$DEST/build"
python3 -I "$HERE/t9_ps1int_disco.py" "$DEST/build/jogo.exe" "$DEST/disco"
# respostas de referência: o gabarito (native/tests/gabarito/ps1int: o hash do quadro parado, gravado pelo Índigo
# com a BIOS do João), em vez de compilar outros emuladores
. "$HERE/gabarito.sh"
gab_copia ps1int
[ -f "$BIOS" ] || echo "sem a BIOS em $BIOS: os testes com a BIOS do console ficam de fora"
echo "testes do PlayStation inteiro prontos em $DEST"
