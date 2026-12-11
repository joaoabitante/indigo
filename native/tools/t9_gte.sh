#!/bin/bash
# Prepara o teste do GTE do PlayStation (COP2) em /root/indigo-env/roms/ps1gte (ou na pasta dada):
#  1. o gabarito (native/tests/gabarito/ps1gte, veja tools/gabarito.sh): as respostas do GTE do Mednafen 0.9.37
#     nos casos aleatórios do teste diferencial, gravadas pelo Índigo na 2.8.2. Não compila outros emuladores;
#  2. testes públicos de GTE do ps1-tests (JaCzekanski): são executáveis do console inteiro (.exe),
#     ficam baixados para a integração (9.4 com CPU/barramento/GPU).
# Depois: indigo-t9_gte /root/indigo-env/roms/ps1gte [casos]
# Precisa de git.
set -e
D=${1:-/root/indigo-env/roms/ps1gte}
HERE=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$D"
cd "$D"

# respostas de referência: o gabarito (native/tests/gabarito/ps1gte: os casos aleatórios em blocos e a divisão),
# em vez de compilar o GTE de outro emulador
. "$HERE/gabarito.sh"
gab_copia ps1gte

# testes públicos (precisam do console inteiro; ficam para a integração)
PS1T=f727802fead11f1daa7549285548392ef87749cb
if [ ! -d ps1-tests/.git ] || [ "$(git -C ps1-tests rev-parse HEAD)" != "$PS1T" ]; then
  rm -rf ps1-tests
  git init -q ps1-tests
  git -C ps1-tests remote add origin https://github.com/JaCzekanski/ps1-tests
  git -C ps1-tests sparse-checkout set --no-cone '/gte/' '/common/'
  git -C ps1-tests fetch -q --depth 1 --filter=blob:none origin "$PS1T"
  git -C ps1-tests checkout -q FETCH_HEAD
fi
echo "gabarito do GTE em $D/ref; ps1-tests/gte em $D/ps1-tests/gte"
