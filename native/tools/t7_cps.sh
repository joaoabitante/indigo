#!/bin/sh
# Prepara /root/indigo-env/roms/cps para o teste indigo-t7_cps (CPS1/CPS2).
#
# Não existem ROMs de teste públicas prontas para o CPS1/CPS2 (só o SDK CCPS, que precisa compilar o próprio
# driver em Go); os programas de teste do 68000/Z80 ficam dentro do t7_cps.cpp. Aqui só se montam os vetores da
# decifração do CPS2 (chave .key aleatória + bloco cifrado, com semente fixa) e se copia o gabarito
# (native/tests/gabarito/cps: o hash do bloco decifrado pelo MAME, gravado pelo Índigo na 2.8.2). Não compila
# nem roda outros emuladores.
set -e
DEST=${1:-/root/indigo-env/roms/cps}
HERE=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$DEST/crypt"
cd "$DEST/crypt"
# vetores: 8 chaves aleatórias (semente fixa), 256 KB cifrados cada (cobre os 2^16 endereços e a borda da faixa)
python3 - <<'EOF'
import random
r = random.Random(1234)
for i in range(8):
    key = bytes(r.randrange(256) for _ in range(20))
    open('key%d.bin' % i, 'wb').write(key)
    words = 0x20000
    data = bytes(r.randrange(256) for _ in range(words * 2))
    open('enc%d.bin' % i, 'wb').write(data)
print('vetores de cifração do CPS2 gerados')
EOF
# respostas de referência: o gabarito (native/tests/gabarito/cps), em vez de compilar código de outro emulador
cd "$DEST"
. "$HERE/gabarito.sh"
gab_copia cps
