// RetroAchievements no app: a rede numa linha de execução própria (como a nuvem dos saves, cloud.h) e a conta
// guardada no aparelho. O rcheevos fica todo na linha principal (src/core/conquistas.h): ela tira os pedidos com
// Cliente::proximoPedido, manda para cá, e devolve as respostas com Cliente::entregar a cada quadro.
// Plano: native/RETROACHIEVEMENTS.md.
#pragma once
#include <SDL3/SDL.h>

#include <cstdint>
#include <deque>
#include <string>
#include <utility>

#include "core/conquistas.h"

namespace indigo::conquistas_app {

// o app tem rede para o RetroAchievements neste sistema? (Windows e Android; o Linux fica sem, por ora)
bool disponivel();
// nome do sistema para o User-Agent: "Windows", "Android", "Linux"
const char* sistema();

class Rede {
public:
  Rede();
  ~Rede();
  Rede(const Rede&) = delete;
  Rede& operator=(const Rede&) = delete;

  void enviar(uint64_t id, conquistas::Pedido pedido);
  bool receber(uint64_t& id, conquistas::Resposta& resposta);

private:
  static int principal(void* self);
  void rodar();

  SDL_Mutex* mutex_ = nullptr;
  SDL_Condition* cond_ = nullptr;
  SDL_Thread* thread_ = nullptr;
  std::deque<std::pair<uint64_t, conquistas::Pedido>> pedidos_;
  std::deque<std::pair<uint64_t, conquistas::Resposta>> respostas_;
  bool sair_ = false;
};

// conta no arquivo conquistas.txt da pasta de configurações (fora do backup .indigo e do backup do Android):
// linha 1 = usuário, linha 2 = token. A senha nunca é guardada.
bool lerConta(const std::string& arquivo, std::string& usuario, std::string& token);
bool gravarConta(const std::string& arquivo, const std::string& usuario, const std::string& token);

}  // namespace indigo::conquistas_app
