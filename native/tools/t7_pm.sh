#!/bin/bash
# Baixa e prepara os testes do Pokémon Mini em /root/indigo-env/roms/pm (ou na pasta do 1º argumento):
#  - roms/: as ROMs de exemplo públicas do projeto PokeMini (dev-misc/examples: bouncing, framebuffer, mapview,
#    sound_tst, template), com o código-fonte junto;
#  - ref/pm.blocos: o gabarito (native/tests/gabarito/pm, veja tools/gabarito.sh) dos vetores de teste da CPU
#    (estado antes/depois de uma instrução aleatória): as respostas da CPU do PokeMini, gravadas pelo Índigo na
#    2.8.2. Não compila nem roda outros emuladores.
set -e
DEST="${1:-/root/indigo-env/roms/pm}"
HERE=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$DEST/roms" "$DEST/build"
cd "$DEST/build"
if [ ! -d PokeMiniDS ]; then
  git clone -q --depth 1 --filter=blob:none --sparse https://github.com/DS-Homebrew/PokeMini PokeMiniDS
  git -C PokeMiniDS sparse-checkout set dev-misc/examples
fi
for d in bouncing framebuffer mapview sound_tst template; do
  cp PokeMiniDS/dev-misc/examples/$d/*.min PokeMiniDS/dev-misc/examples/$d/*.asm "$DEST/roms/" 2>/dev/null || true
done

# respostas de referência: o gabarito (native/tests/gabarito/pm: os vetores da CPU em blocos), em vez de compilar
# a CPU de outro emulador
cd "$DEST"
. "$HERE/gabarito.sh"
gab_copia pm
gab_roms pm roms/*.min
echo "Testes do Pokémon Mini prontos em $DEST"
