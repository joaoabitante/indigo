// RetroAchievements no Índigo: ponte entre o app e o rcheevos (rc_client). Sem SDL e sem rede própria: quem usa
// entrega a função que faz o HTTP (o app, pelo platform::http; os testes, por um servidor falso na memória).
//
// Os pedidos ao servidor entram numa fila: os testes chamam processar() (tudo na hora, determinístico); o app
// usa proximoPedido/entregar, com o HTTP numa thread própria (src/app/conquistas_app.cpp).
// Plano completo: native/RETROACHIEVEMENTS.md.
#pragma once
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace indigo {
class Core;
}

namespace indigo::conquistas {

// pedido HTTP: corpo vazio = GET; senão POST com o tipo dado (formulário do RetroAchievements)
struct Pedido {
  std::string url, corpo, tipo, agente;  // agente = User-Agent
};
struct Resposta {
  int status = 0;  // 0 = sem conexão
  std::string corpo;
};
using Http = std::function<Resposta(const Pedido&)>;

struct Evento {
  enum Tipo {
    Conquista,          // ganhou (id, titulo, texto = descrição, pontos)
    ProgressoMostra,    // barra de progresso (texto = "15/50")
    ProgressoEsconde,
    DesafioMostra,      // desafio ativo (conquista que pode ser ganha agora)
    DesafioEsconde,
    PlacarComeca, PlacarFalha, PlacarEnvia,  // placares (id, titulo)
    PlacarMostra, PlacarAtualiza, PlacarEsconde,  // contador do placar na tela (texto = valor)
    JogoCompleto,
    Reiniciar,          // o app tem de reiniciar o jogo e chamar reiniciou() (ligar o hardcore pede isso)
    ErroServidor,       // texto = mensagem
    SemConexao, Reconectou,
    Entrou,             // fim do login (texto vazio = deu certo; senão, a mensagem de erro)
    JogoAberto,         // fim de abrir o jogo (texto vazio = conquistas carregadas; senão, o erro)
  };
  Tipo tipo = ErroServidor;
  uint32_t id = 0, pontos = 0;
  std::string titulo, texto;
};

struct Conquista {
  uint32_t id = 0, pontos = 0;
  std::string titulo, descricao, progresso;
  bool ganha = false;
};

// User-Agent no formato que o RetroAchievements pede: "IndigoNexus/2.9.0 (Windows) sms/2.9.0 rcheevos/12.5"
std::string agente(const std::string& versao, const std::string& sistemaOperacional, const std::string& console);

class Cliente {
public:
  // agenteBase: "IndigoNexus/<versão> (<sistema>)"; o console e a versão do rcheevos entram sozinhos
  Cliente(Http http, std::string versao, std::string sistemaOperacional);
  ~Cliente();
  Cliente(const Cliente&) = delete;
  Cliente& operator=(const Cliente&) = delete;

  // conta: a senha só vai no primeiro login; depois, o token (guardado pelo app, nunca a senha)
  void entrar(const std::string& usuario, const std::string& senha);
  void entrarComToken(const std::string& usuario, const std::string& token);
  void sair();
  bool logado() const;
  std::string usuario() const;
  std::string token() const;

  // jogo: identifica pelo hash da ROM e baixa as conquistas. core precisa viver até fecharJogo().
  void abrirJogo(Core* core, const std::vector<uint8_t>& rom, const std::string& nomeArquivo);
  void fecharJogo();
  bool jogoCarregado() const;
  uint32_t jogoId() const;
  std::string jogoTitulo() const;
  std::string jogoHash() const;

  void quadro();      // depois de cada quadro emulado (também os acelerados)
  void ocioso();      // com o jogo pausado, cerca de uma vez por segundo
  void reiniciou();   // o jogo foi reiniciado (Ctrl+R, menu, ou depois do evento Reiniciar)

  // hardcore: começa desligado (casual) enquanto o Índigo não for aprovado pelo RetroAchievements
  void hardcore(bool ligado);
  bool hardcore() const;

  // progresso das conquistas para guardar junto do save state; carregarProgresso(vazio) zera
  std::vector<uint8_t> progresso();
  bool carregarProgresso(const std::vector<uint8_t>& dados);

  // faz os pedidos da fila (e os que as respostas criarem); devolve quantos fez
  size_t processar();
  // rede numa thread (o app): proximoPedido tira um pedido da fila (com um número para a resposta), a thread faz
  // o HTTP e entregar() devolve a resposta na linha principal. Tudo do rcheevos fica na linha principal.
  bool proximoPedido(uint64_t& id, Pedido& pedido);
  void entregar(uint64_t id, const Resposta& resposta);
  bool ocupado() const;  // há pedido na fila ou esperando resposta
  // relógio em milissegundos para as novas tentativas de envio (padrão: o do aparelho). Os testes usam o tempo
  // emulado para não depender do relógio de verdade.
  void relogio(std::function<uint64_t()> ms);
  std::vector<Evento> eventos();  // tira os eventos acumulados
  std::vector<Conquista> lista();
  std::string erro() const;       // último erro de login ou de abrir jogo

  struct Impl;

private:
  std::unique_ptr<Impl> p_;
};

}  // namespace indigo::conquistas
