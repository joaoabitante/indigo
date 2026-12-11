#!/bin/sh
# Prepara os testes do PC Engine CD em /root/indigo-env/roms/pcecd (ou na pasta dada). Precisa do t7_pce.sh
# antes (usa o pceas do HuC já compilado em roms/pce/src). Nenhum System Card de verdade entra:
#  - disco/teste.cue + .bin: disco sintético (t7_pcecd_disco.py): dados em padrão, ADPCM, faixas de áudio
#  - cards/card1-4.pce: System Cards de teste próprios (t7_pcecd_card.asm + t7_pcecd_t1-4.asm), montados com o pceas
#  - elmer/: scsitest e okitest do John Brandwood (HuC, licença Boost), HuCards que acionam o CD sem BIOS,
#    com os discos deles (o .wav do scsitest vira .bin)
#  - ref/: o gabarito (native/tests/gabarito/pcecd, veja tools/gabarito.sh): o hash de cada quadro e o resumo do
#    som de cada caso. Não compila nem roda outros emuladores.
# Depois: indigo-t7_pcecd /root/indigo-env/roms/pcecd
set -e
DEST=${1:-/root/indigo-env/roms/pcecd}
PCE=$(dirname "$DEST")/pce
HERE=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$DEST/cards" "$DEST/build" "$DEST/ref" "$DEST/elmer"
cd "$DEST"

[ -f disco/teste.bin ] || python3 -I "$HERE/t7_pcecd_disco.py" disco

# ---------------------------------------------------------------- System Cards de teste
for n in 1 2 3 4; do
  printf 'TEST = %d\n\t\tinclude "t7_pcecd_card.asm"\n' $n > build/card$n.asm
  (cd build && "$PCE/src/huc/bin/pceas" --raw -I "$HERE" card$n.asm >/dev/null)
  cp build/card$n.pce cards/
done

# ---------------------------------------------------------------- testes do John Brandwood (sem BIOS)
E=$PCE/src/huc/examples/asm/elmer
if [ ! -f elmer/scsitest.cue ]; then
  cp "$E/cd-core-scsitest/scsitest.pce" "$E/cd-core-scsitest/core-scsitest.iso" elmer/
  cp "$E/rom-core-okitest/okitest.pce" "$E/rom-core-okitest/core-okitest.iso" elmer/
  # .wav (44,1 kHz, 16 bits, estéreo) -> .bin: só as amostras, completando o último setor
  python3 -I - "$E/cd-core-scsitest/test-tone.wav" elmer/test-tone.bin <<'EOF'
import sys
d = open(sys.argv[1], 'rb').read()
i = d.find(b'data')
n = int.from_bytes(d[i + 4:i + 8], 'little')
s = d[i + 8:i + 8 + n]
s += bytes((-len(s)) % 2352)
open(sys.argv[2], 'wb').write(s)
EOF
  printf 'FILE "test-tone.bin" BINARY\n  TRACK 01 AUDIO\n    INDEX 01 00:00:00\nFILE "core-scsitest.iso" BINARY\n  TRACK 02 MODE1/2048\n    INDEX 01 00:00:00\n' > elmer/scsitest.cue
  printf 'FILE "core-okitest.iso" BINARY\n  TRACK 01 MODE1/2048\n    INDEX 01 00:00:00\n' > elmer/okitest.cue
fi
# HuCards de 16/40 KB espelhados até 256 KB (o tamanho do System Card)
python3 -I - elmer/scsitest.pce elmer/scsitest-card.pce elmer/okitest.pce elmer/okitest-card.pce <<'EOF'
import sys
a = sys.argv[1:]
for i in range(0, len(a), 2):
    d = open(a[i], 'rb').read()
    open(a[i + 1], 'wb').write((d * (0x40000 // len(d) + 1))[:0x40000])
EOF

# respostas de referência: o gabarito (native/tests/gabarito/pcecd), em vez de compilar outros emuladores. Os
# casos são os de CASES no t7_pcecd.cpp
. "$HERE/gabarito.sh"
gab_copia pcecd
gab_roms pcecd cards/*.pce elmer/*.pce elmer/*.iso disco/teste.bin
echo "testes do PC Engine CD prontos em $DEST"
