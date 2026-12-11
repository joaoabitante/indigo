// Gabarito dos testes: as respostas que antes vinham de outros emuladores ("réguas") ficam em
// native/tests/gabarito/<suíte>/ e os scripts t7_*.sh/t9_*.sh as copiam para ref/ (veja tools/gabarito.sh).
// Para gravar de novo (só numa versão já conferida): INDIGO_GRAVAR_GABARITO=<pasta> indigo-t7_<suíte> ...
// grava em <pasta>/<suíte>/ o que o Índigo produz, no mesmo formato do arquivo de ref/.
#pragma once
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <cstdio>
#include <string>
#include <vector>
#include <sys/stat.h>
#ifdef _WIN32
#include <direct.h>
#endif

namespace gabarito {
inline void criaPasta(const std::string& p) {
#ifdef _WIN32
  ::_mkdir(p.c_str());
#else
  ::mkdir(p.c_str(), 0755);
#endif
}
inline const char* pasta() {
  const char* p = std::getenv("INDIGO_GRAVAR_GABARITO");
  return p && *p ? p : nullptr;
}
inline bool gravando() { return pasta() != nullptr; }
// grava `conteudo` com o nome do arquivo de `refPath` (o que vem depois da última "/") na suíte
inline void grava(const std::string& suite, const std::string& refPath, const std::string& conteudo) {
  if (!gravando()) return;
  const std::string d = std::string(pasta()) + "/" + suite;
  for (size_t i = 1; i <= d.size(); i++)  // cria as pastas do caminho (a suíte pode ter subpasta, ex. "ps1cd/cd")
    if (i == d.size() || d[i] == '/') criaPasta(d.substr(0, i));
  const size_t s = refPath.find_last_of('/');
  std::ofstream f(d + "/" + (s == std::string::npos ? refPath : refPath.substr(s + 1)), std::ios::binary);
  f << conteudo;
}

// Gabarito em blocos, para testes com milhões de casos (o arquivo da régua seria grande demais): cada bloco vira uma
// linha "bloco hash" com o FNV-1a dos valores somados com soma(). Ao gravar, grava(); senão, compara.
struct Blocos {
  std::vector<std::string> esperado;
  std::string gravado;
  uint32_t h = 2166136261u;
  size_t n = 0;
  long ruins = 0, primeiro = -1;
  bool carrega(const std::string& path) {
    std::ifstream f(path);
    for (std::string l; std::getline(f, l);) if (!l.empty()) esperado.push_back(l);
    return !esperado.empty();
  }
  void soma(uint32_t v) { for (int b = 0; b < 4; b++) { h ^= (v >> (8 * b)) & 255; h *= 16777619u; } }
  void fecha() {
    char l[32];
    std::snprintf(l, sizeof l, "%zu %08x", n, h);
    if (gravando()) gravado += std::string(l) + "\n";
    else if (n >= esperado.size() || esperado[n] != l) { ruins++; if (primeiro < 0) primeiro = long(n); }
    n++;
    h = 2166136261u;
  }
  bool ok() const { return ruins == 0 && n == esperado.size(); }
};
}  // namespace gabarito
