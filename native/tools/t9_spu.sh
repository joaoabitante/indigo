#!/bin/bash
# Prepara os testes do SPU do PlayStation em /root/indigo-env/roms/ps1spu (ou na pasta dada):
#  1. o gabarito (native/tests/gabarito/ps1spu, veja tools/gabarito.sh): as respostas do SPU do Mednafen (sem a
#     atenuação de 75% da saída) nos cenários aleatórios, gravadas pelo Índigo na 2.8.2. Não compila outros emuladores;
#  2. ps1-tests (JaCzekanski): o registro de escritas no SPU de um jogo (spu/playback/spu-dump.h), tocado nos dois
#     SPUs pelo indigo-t9_spu, e os testes spu/* (que precisam do console inteiro; ficam para a integração).
# Precisa de git.
set -e
D=${1:-/root/indigo-env/roms/ps1spu}
HERE=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$D"
cd "$D"

pega() {  # pega <pasta> <url> <commit> [caminhos do sparse-checkout...]
  local p=$1 u=$2 c=$3
  shift 3
  if [ ! -d "$p/.git" ]; then
    git init -q "$p"
    if [ $# -gt 0 ]; then
      git -C "$p" config core.sparseCheckout true
      printf '%s\n' "$@" > "$p/.git/info/sparse-checkout"
    fi
    git -C "$p" fetch -q --depth 1 --filter=blob:none "$u" "$c"
    git -C "$p" -c advice.detachedHead=false checkout -q FETCH_HEAD
  fi
}
pega ps1-tests https://github.com/JaCzekanski/ps1-tests f727802fead11f1daa7549285548392ef87749cb spu/

# respostas de referência: o gabarito (native/tests/gabarito/ps1spu: amostras, registradores, IRQ, DMA e RAM dos
# cenários aleatórios e do playback em blocos), em vez de compilar o SPU de outro emulador
. "$HERE/gabarito.sh"
gab_copia ps1spu
echo "testes do SPU prontos em $D"
