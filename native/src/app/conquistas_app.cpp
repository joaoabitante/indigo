#include "conquistas_app.h"

#include <vector>

#include "platform.h"

namespace indigo::conquistas_app {

namespace {
constexpr int TIMEOUT_MS = 30000;
}

bool disponivel() {
#if defined(_WIN32) || defined(SDL_PLATFORM_ANDROID)
  return true;
#else
  return false;
#endif
}

const char* sistema() {
#if defined(_WIN32)
  return "Windows";
#elif defined(SDL_PLATFORM_ANDROID)
  return "Android";
#else
  return "Linux";
#endif
}

Rede::Rede() {
  mutex_ = SDL_CreateMutex();
  cond_ = SDL_CreateCondition();
  thread_ = SDL_CreateThread(principal, "conquistas", this);
}

Rede::~Rede() {
  SDL_LockMutex(mutex_);
  sair_ = true;
  pedidos_.clear();
  SDL_SignalCondition(cond_);
  SDL_UnlockMutex(mutex_);
  // o pedido em andamento termina sozinho pelo tempo limite
  if (thread_) SDL_WaitThread(thread_, nullptr);
  SDL_DestroyCondition(cond_);
  SDL_DestroyMutex(mutex_);
}

void Rede::enviar(uint64_t id, conquistas::Pedido pedido) {
  SDL_LockMutex(mutex_);
  pedidos_.emplace_back(id, std::move(pedido));
  SDL_SignalCondition(cond_);
  SDL_UnlockMutex(mutex_);
}

bool Rede::receber(uint64_t& id, conquistas::Resposta& resposta) {
  SDL_LockMutex(mutex_);
  const bool tem = !respostas_.empty();
  if (tem) {
    id = respostas_.front().first;
    resposta = std::move(respostas_.front().second);
    respostas_.pop_front();
  }
  SDL_UnlockMutex(mutex_);
  return tem;
}

int Rede::principal(void* self) { static_cast<Rede*>(self)->rodar(); return 0; }

void Rede::rodar() {
  for (;;) {
    SDL_LockMutex(mutex_);
    while (!sair_ && pedidos_.empty()) SDL_WaitCondition(cond_, mutex_);
    if (sair_) { SDL_UnlockMutex(mutex_); return; }
    auto [id, p] = std::move(pedidos_.front());
    pedidos_.pop_front();
    SDL_UnlockMutex(mutex_);
    // só o endereço do RetroAchievements (o rcheevos monta as URLs; nada vindo de fora muda o destino)
    conquistas::Resposta r;
    if (p.url.rfind("https://retroachievements.org/", 0) == 0) {
      const std::vector<uint8_t> corpo(p.corpo.begin(), p.corpo.end());
      platform::HttpOpcoes op;
      op.agente = p.agente;
      op.tipo = p.tipo;
      const platform::HttpResult h = platform::http(corpo.empty() ? "GET" : "POST", p.url, "", corpo, TIMEOUT_MS, op);
      r.status = h.status;
      r.corpo.assign(h.body.begin(), h.body.end());
    }
    SDL_LockMutex(mutex_);
    respostas_.emplace_back(id, std::move(r));
    SDL_UnlockMutex(mutex_);
  }
}

bool lerConta(const std::string& arquivo, std::string& usuario, std::string& token) {
  usuario.clear();
  token.clear();
  size_t n = 0;
  void* d = SDL_LoadFile(arquivo.c_str(), &n);
  if (!d) return false;
  const std::string t(static_cast<const char*>(d), n);
  SDL_free(d);
  const size_t nl = t.find('\n');
  if (nl == std::string::npos) return false;
  usuario = t.substr(0, nl);
  token = t.substr(nl + 1);
  for (std::string* s : {&usuario, &token})
    while (!s->empty() && (s->back() == '\n' || s->back() == '\r')) s->pop_back();
  return !usuario.empty() && !token.empty();
}

bool gravarConta(const std::string& arquivo, const std::string& usuario, const std::string& token) {
  if (usuario.empty() || token.empty()) return SDL_RemovePath(arquivo.c_str()) || !SDL_GetPathInfo(arquivo.c_str(), nullptr);
  const std::string t = usuario + "\n" + token + "\n";
  return SDL_SaveFile(arquivo.c_str(), t.data(), t.size());
}

}  // namespace indigo::conquistas_app
