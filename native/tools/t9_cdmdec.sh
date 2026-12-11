#!/usr/bin/env bash
# Prepara os testes do controlador de CD-ROM e do MDEC do PS1 em /root/indigo-env/roms/ps1cd (ou na pasta dada):
#  - disco/: discos sintéticos (t9_cdmdec_disco.py): dados Mode 2 com licença, setores XA-ADPCM em quatro
#    formatos, faixas de áudio com pregap; discos europeu, japonês e de música
#  - roteiros/: os roteiros de comandos (t9_cdmdec_roteiros/*.txt)
#  - ref/: o gabarito (native/tests/gabarito/ps1cd, veja tools/gabarito.sh): o hash da saída de cada fluxo aleatório
#    do MDEC (mdec.hash) e ref/cd/<roteiro>.log (+ .a<n> do som, .x<n> do XA): as respostas do Beetle PSX,
#    gravadas pelo Índigo na 2.8.2. Não compila nem roda outros emuladores
#  - ps1-tests/: os testes do MDEC e do CD-ROM do ps1-tests (JaCzekanski) numa versão fixa, com os resultados
#    tirados de um console de verdade (psx.log e vram-*.png, estes convertidos para 15 bits em *.raw)
# Depois: indigo-t9_cdmdec /root/indigo-env/roms/ps1cd
set -euo pipefail
DEST=${1:-/root/indigo-env/roms/ps1cd}
HERE=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$DEST/ref/bin" "$DEST/ref/cd" "$DEST/roteiros"
cd "$DEST"

[ -f disco/teste.bin ] || python3 -I "$HERE/t9_cdmdec_disco.py" disco
cp "$HERE"/t9_cdmdec_roteiros/*.txt roteiros/

T=ps1-tests
if [ ! -f "$T/mdec/frame/sunset.mdec" ]; then
  rm -rf "$T"
  git init -q "$T"
  git -C "$T" remote add origin https://github.com/JaCzekanski/ps1-tests
  git -C "$T" config core.sparseCheckout true
  printf '/mdec/4bit/\n/mdec/8bit/\n/mdec/frame/\n/mdec/step-by-step-log/\n/common/mdec/\n/cdrom/\n' > "$T/.git/info/sparse-checkout"
  git -C "$T" fetch -q --depth 1 --filter=blob:none origin f727802fead11f1daa7549285548392ef87749cb || git -C "$T" fetch -q --depth 1 --filter=blob:none origin HEAD
  git -C "$T" -c advice.detachedHead=false checkout -q FETCH_HEAD
fi
for v in 15bit 24bit; do
  [ -f "$T/mdec/frame/vram-$v.raw" ] || python3 -I - "$T/mdec/frame/vram-$v.png" "$T/mdec/frame/vram-$v.raw" <<'PY'
import struct, sys, zlib
d = open(sys.argv[1], 'rb').read()
w, h, bd, ct = struct.unpack('>IIBB', d[16:26])
assert bd == 8 and ct == 2, 'só PNG RGB de 8 bits'
p, idat = 8, b''
while p < len(d):
    n, t = struct.unpack('>I4s', d[p:p + 8])
    if t == b'IDAT':
        idat += d[p + 8:p + 8 + n]
    p += 12 + n
raw = zlib.decompress(idat)
st, prev, out = w * 3, bytearray(w * 3), bytearray()
for y in range(h):
    f = raw[y * (st + 1)]
    line = bytearray(raw[y * (st + 1) + 1:(y + 1) * (st + 1)])
    for i in range(st):
        a = line[i - 3] if i >= 3 else 0
        b = prev[i]
        c = prev[i - 3] if i >= 3 else 0
        if f == 1: line[i] = (line[i] + a) & 255
        elif f == 2: line[i] = (line[i] + b) & 255
        elif f == 3: line[i] = (line[i] + (a + b) // 2) & 255
        elif f == 4:
            pa, pb, pc = abs(b - c), abs(a - c), abs(a + b - 2 * c)
            line[i] = (line[i] + (a if pa <= pb and pa <= pc else (b if pb <= pc else c))) & 255
    for x in range(w):
        r, g, bl = line[x * 3:x * 3 + 3]
        out += struct.pack('<H', (r >> 3) | (g >> 3) << 5 | (bl >> 3) << 10)
    prev = line
open(sys.argv[2], 'wb').write(out)
PY
done

# respostas de referência: o gabarito (native/tests/gabarito/ps1cd: hash dos fluxos do MDEC e os registros e o som
# dos roteiros de CD), em vez de compilar outros emuladores
. "$HERE/gabarito.sh"
gab_copia ps1cd
echo "testes do CD-ROM e do MDEC do PS1 prontos em $DEST"
