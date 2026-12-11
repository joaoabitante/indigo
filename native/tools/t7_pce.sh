#!/bin/sh
# Baixa e prepara os testes do PC Engine em /root/indigo-env/roms/pce (ou na pasta dada):
#  - SingleStepTests do HuC6280 (huc6280/v1, ~180 MB)
#  - HuC/HuCC (pce-devel/huc): compila o compilador, os testes do compilador (huc-tests/, 4 variantes) e os
#    exemplos e ROMs de teste de hardware do John Brandwood (roms/)
#  - o gabarito (native/tests/gabarito/pce, veja tools/gabarito.sh) em ref/: o hash de cada quadro que o
#    indigo-t7_pce compara. Não compila nem roda outros emuladores.
# Precisa de git, make, cc e python3.
# Depois: indigo-t7_pce /root/indigo-env/roms/pce
set -e
DEST=${1:-/root/indigo-env/roms/pce}
HERE=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$DEST"
cd "$DEST"

if [ ! -d huc6280/v1 ]; then
  git clone -q --depth 1 https://github.com/SingleStepTests/HuC6280 huc6280
fi

# ---------------------------------------------------------------- HuC
# versão fixa do HuC: o gabarito vale para as ROMs feitas com ela
HUC_COMMIT=0230c17291c1e68508843949581afdec3d825912
if [ ! -d src/huc ]; then
  mkdir -p src; git init -q src/huc; git -C src/huc remote add origin https://github.com/pce-devel/huc
  git -C src/huc fetch -q --depth 1 origin $HUC_COMMIT && git -C src/huc -c advice.detachedHead=false checkout -q FETCH_HEAD
fi
(cd src/huc && make -s -k >/dev/null 2>&1 || true)
HUC=$DEST/src/huc
export PCE_INCLUDE=$HUC/include/huc PCE_PCEAS=$HUC/bin/pceas
mkdir -p huc-tests build
for d in large small norec noopt; do
  case $d in
    large) opt="-DSTACK_SIZE=1024" ;;
    small) opt="-msmall -DSTACK_SIZE=256 -DSMALL" ;;
    norec) opt="-DSTACK_SIZE=1024 -DNORECURSE -fno-recursive" ;;
    noopt) opt="-DSTACK_SIZE=1024 -O0 -DNOOPT" ;;
  esac
  mkdir -p build/$d
  for i in "$HUC"/test/tests/*.c; do
    n=$(basename "$i" .c)
    [ -f huc-tests/$d-$n.pce ] && continue
    cp "$i" build/$d/
    if (cd build/$d && "$HUC/bin/huc" -DNO_LABEL_VALUES $opt $n.c -lmalloc >/dev/null 2>&1); then
      cp build/$d/$n.pce huc-tests/$d-$n.pce
    fi
  done
done
cp "$HUC"/test/tests/*-huc.bmp huc-tests/

# exemplos e testes de hardware que rodam como HuCARD (os de CD-ROM/ADPCM e de cartuchos especiais ficam de fora)
mkdir -p roms
for f in $(cd "$HUC/examples" && find . -name '*.pce' -o -name '*.sgx'); do
  case $f in *scsitest*|*fastcd*|*sdcard*|*gulliver*|*hwdetect*|*okitest*|*clktest*) continue ;; esac
  cp "$HUC/examples/$f" roms/
done

# respostas de referência: o gabarito (native/tests/gabarito/pce), em vez de compilar outros emuladores
. "$HERE/gabarito.sh"
gab_copia pce
gab_roms pce roms/*.pce roms/*.sgx
echo "testes do PC Engine prontos em $DEST"
