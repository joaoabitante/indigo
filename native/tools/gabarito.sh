# Gabarito dos testes (fonte com ".", em sh): as respostas que antes vinham de outros emuladores ("réguas")
# agora ficam em native/tests/gabarito/<suíte>/, gravadas pelo próprio Índigo numa versão validada contra elas
# (a 2.8.2, 1047 comparações iguais). O João decidiu não compilar nem rodar outros emuladores (CONTEXTO.md §2).
#   gab_copia <suíte>            copia o gabarito para ref/ (na pasta atual)
#   gab_roms <suíte> arquivos... confere o SHA-256 das ROMs de teste com o do gabarito (avisa se mudaram:
#                                o gabarito só vale para as mesmas ROMs); ao gravar, guarda a lista
# Gravar um gabarito novo: INDIGO_GRAVAR_GABARITO=<pasta> no teste C++ (veja tools/gabarito.h).
GAB_DIR=$(cd "${HERE:-$(dirname "$0")}/../tests/gabarito" 2>/dev/null && pwd)
gab_copia() {
  mkdir -p ref
  [ -n "$GAB_DIR" ] && [ -d "$GAB_DIR/$1" ] && cp -r "$GAB_DIR/$1/." ref/
  return 0
}
gab_roms() {
  s=$1; shift
  if [ -n "${INDIGO_GRAVAR_GABARITO:-}" ]; then
    mkdir -p "$INDIGO_GRAVAR_GABARITO/$s"
    sha256sum "$@" | sed "s|  $PWD/|  |" > "$INDIGO_GRAVAR_GABARITO/$s/roms.sha256"
    return 0
  fi
  [ -f "$GAB_DIR/$s/roms.sha256" ] || return 0
  if ! sha256sum --quiet -c "$GAB_DIR/$s/roms.sha256" >/dev/null 2>&1; then
    echo "AVISO: as ROMs de teste de $s não são as do gabarito (veja native/tests/gabarito/$s/roms.sha256)"
  fi
  return 0
}
