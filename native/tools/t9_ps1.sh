#!/bin/sh
# Prepara os testes do PlayStation em /root/indigo-env/roms/ps1 (ou na pasta dada). Nada disto entra no repositório.
#  - ps1-tests (JaCzekanski): testes de CPU, DMA, GPU... com psx.log e vram.png tirados do console de verdade;
#    montados pelo t9_ps1_build.py com o PSn00bSDK de 2020 (o mesmo da época dos testes) e o gcc mipsel do sistema
#    (precisa do código do GCC baixado pelo t7_32x.sh, para o ponto flutuante por software)
#  - PeterLemon/PSX: testes de CPU prontos (.exe) que mostram PASS/FAIL na tela, sem BIOS
#  - bios/teste.bin: a BIOS de teste do Índigo (t9_ps1_bios.s), para partir sem a BIOS da Sony
#  - ref/: o gabarito (native/tests/gabarito/ps1, veja tools/gabarito.sh): o hash dos quadros com a BIOS do João
#    (/root/indigo-env/bios-joao/scph1001.bin, nunca no repositório). Não compila nem roda outros emuladores
# Depois: indigo-t9_ps1 /root/indigo-env/roms/ps1
set -e
DEST=${1:-/root/indigo-env/roms/ps1}
HERE=$(cd "$(dirname "$0")" && pwd)
BIOS=${PS1_BIOS:-/root/indigo-env/bios-joao/scph1001.bin}
mkdir -p "$DEST/bios" "$DEST/ref"
cd "$DEST"

command -v mipsel-linux-gnu-g++ >/dev/null || apt-get install -y --no-install-recommends gcc-mipsel-linux-gnu g++-mipsel-linux-gnu binutils-mipsel-linux-gnu >/dev/null

[ -d ps1-tests ] || git clone -q --depth 1 https://github.com/JaCzekanski/ps1-tests ps1-tests
[ -d PeterLemon ] || git clone -q --depth 1 https://github.com/PeterLemon/PSX PeterLemon
if [ ! -d psn00bsdk ]; then
  git clone -q https://github.com/Lameguy64/PSn00bSDK psn00bsdk
  git -C psn00bsdk checkout -q 3d38a12
fi

# ---------------------------------------------------------------- testes do ps1-tests
[ -f build/exe/gpu-triangle.exe ] || python3 -I "$HERE/t9_ps1_build.py" "$DEST" | tail -1

# ---------------------------------------------------------------- BIOS de teste
mipsel-linux-gnu-as -march=r3000 -EL -o bios/bios.o "$HERE/t9_ps1_bios.s"
mipsel-linux-gnu-ld -EL -Ttext=0xBFC00000 -e inicio -o bios/bios.elf bios/bios.o
mipsel-linux-gnu-objcopy -O binary -j .text bios/bios.elf bios/bios.bin
python3 -I -c "import sys; d=open(sys.argv[1],'rb').read(); open(sys.argv[2],'wb').write(d+bytes(512*1024-len(d)))" bios/bios.bin bios/teste.bin

# respostas de referência: o gabarito (native/tests/gabarito/ps1: o hash dos quadros que precisam da BIOS do
# console, gravado pelo Índigo com a BIOS do João), em vez de compilar outros emuladores
. "$HERE/gabarito.sh"
gab_copia ps1
[ -f "$BIOS" ] || echo "sem a BIOS em $BIOS: os testes com a BIOS do console ficam de fora"
echo "testes do PlayStation prontos em $DEST"
