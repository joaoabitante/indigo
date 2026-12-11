#include "conquistas.h"

#include <deque>
#include <map>

#include "core.h"
#include "rc_client.h"

namespace indigo::conquistas {

std::string agente(const std::string& versao, const std::string& sistemaOperacional, const std::string& console) {
  std::string a = "IndigoNexus/" + versao;
  if (!sistemaOperacional.empty()) a += " (" + sistemaOperacional + ")";
  if (!console.empty()) a += " " + console + "/" + versao;
  return a;
}

struct Cliente::Impl {
  struct Chamada {
    Pedido pedido;
    rc_client_server_callback_t retorno;
    void* dados;
  };

  Http http;
  std::function<uint64_t()> relogio;
  std::string versao, so, console, erro, clausula;

  static rc_clock_t RC_CCONV agora(const rc_client_t* c) { return static_cast<rc_clock_t>(de(c)->relogio()); }
  rc_client_t* rc = nullptr;
  Core* core = nullptr;
  std::deque<Chamada> fila;
  std::map<uint64_t, Chamada> andamento;  // pedidos com a thread de rede, esperando entregar()
  uint64_t proximoId = 1;
  std::vector<Evento> eventos;

  // marca de quem pediu, devolvida em resultado()
  static inline char LOGIN = 0, JOGO = 0;

  static Impl* de(const rc_client_t* c) { return static_cast<Impl*>(rc_client_get_userdata(c)); }

  static uint32_t RC_CCONV ler(uint32_t endereco, uint8_t* buffer, uint32_t n, rc_client_t* c) {
    Impl* p = de(c);
    return p && p->core ? p->core->raRead(endereco, buffer, n) : 0;
  }

  static void RC_CCONV chamar(const rc_api_request_t* r, rc_client_server_callback_t retorno, void* dados,
                              rc_client_t* c) {
    Impl* p = de(c);
    Chamada ch{{r->url ? r->url : "", r->post_data ? r->post_data : "", r->content_type ? r->content_type : "",
                agente(p->versao, p->so, p->console) + (p->clausula.empty() ? "" : " " + p->clausula)},
               retorno, dados};
    p->fila.push_back(std::move(ch));
  }

  static void RC_CCONV evento(const rc_client_event_t* e, rc_client_t* c) {
    Impl* p = de(c);
    Evento ev;
    auto daConquista = [&](Evento::Tipo t) {
      ev.tipo = t;
      if (e->achievement) {
        ev.id = e->achievement->id;
        ev.pontos = e->achievement->points;
        ev.titulo = e->achievement->title ? e->achievement->title : "";
        ev.texto = t == Evento::Conquista ? (e->achievement->description ? e->achievement->description : "")
                                          : e->achievement->measured_progress;
      }
    };
    auto doPlacar = [&](Evento::Tipo t) {
      ev.tipo = t;
      if (e->leaderboard) {
        ev.id = e->leaderboard->id;
        ev.titulo = e->leaderboard->title ? e->leaderboard->title : "";
        ev.texto = e->leaderboard->tracker_value ? e->leaderboard->tracker_value : "";
      }
    };
    auto doContador = [&](Evento::Tipo t) {
      ev.tipo = t;
      if (e->leaderboard_tracker) { ev.id = e->leaderboard_tracker->id; ev.texto = e->leaderboard_tracker->display; }
    };
    switch (e->type) {
      case RC_CLIENT_EVENT_ACHIEVEMENT_TRIGGERED: daConquista(Evento::Conquista); break;
      case RC_CLIENT_EVENT_ACHIEVEMENT_PROGRESS_INDICATOR_SHOW:
      case RC_CLIENT_EVENT_ACHIEVEMENT_PROGRESS_INDICATOR_UPDATE: daConquista(Evento::ProgressoMostra); break;
      case RC_CLIENT_EVENT_ACHIEVEMENT_PROGRESS_INDICATOR_HIDE: ev.tipo = Evento::ProgressoEsconde; break;
      case RC_CLIENT_EVENT_ACHIEVEMENT_CHALLENGE_INDICATOR_SHOW: daConquista(Evento::DesafioMostra); break;
      case RC_CLIENT_EVENT_ACHIEVEMENT_CHALLENGE_INDICATOR_HIDE: daConquista(Evento::DesafioEsconde); break;
      case RC_CLIENT_EVENT_LEADERBOARD_STARTED: doPlacar(Evento::PlacarComeca); break;
      case RC_CLIENT_EVENT_LEADERBOARD_FAILED: doPlacar(Evento::PlacarFalha); break;
      case RC_CLIENT_EVENT_LEADERBOARD_SUBMITTED: doPlacar(Evento::PlacarEnvia); break;
      case RC_CLIENT_EVENT_LEADERBOARD_TRACKER_SHOW: doContador(Evento::PlacarMostra); break;
      case RC_CLIENT_EVENT_LEADERBOARD_TRACKER_UPDATE: doContador(Evento::PlacarAtualiza); break;
      case RC_CLIENT_EVENT_LEADERBOARD_TRACKER_HIDE: doContador(Evento::PlacarEsconde); break;
      case RC_CLIENT_EVENT_GAME_COMPLETED: ev.tipo = Evento::JogoCompleto; break;
      case RC_CLIENT_EVENT_RESET: ev.tipo = Evento::Reiniciar; break;
      case RC_CLIENT_EVENT_SERVER_ERROR:
        ev.tipo = Evento::ErroServidor;
        if (e->server_error && e->server_error->error_message) ev.texto = e->server_error->error_message;
        break;
      case RC_CLIENT_EVENT_DISCONNECTED: ev.tipo = Evento::SemConexao; break;
      case RC_CLIENT_EVENT_RECONNECTED: ev.tipo = Evento::Reconectou; break;
      default: return;  // placar no ranking, subconjunto completo: ainda sem tela
    }
    p->eventos.push_back(std::move(ev));
  }

  static void RC_CCONV resultado(int r, const char* msg, rc_client_t* c, void* quem) {
    Impl* p = de(c);
    p->erro = r == RC_OK ? "" : (msg && *msg ? msg : "Erro " + std::to_string(r));
    if (quem == &LOGIN || quem == &JOGO) {
      Evento ev;
      ev.tipo = quem == &LOGIN ? Evento::Entrou : Evento::JogoAberto;
      ev.texto = p->erro;
      p->eventos.push_back(std::move(ev));
    }
  }

  void responder(Chamada& ch, const Resposta& r) {
    rc_api_server_response_t sr{};
    sr.body = r.corpo.c_str();
    sr.body_length = r.corpo.size();
    // sem conexão: o rcheevos tenta de novo mais tarde
    sr.http_status_code = r.status ? r.status : RC_API_SERVER_RESPONSE_RETRYABLE_CLIENT_ERROR;
    ch.retorno(&sr, ch.dados);
  }
};

Cliente::Cliente(Http http, std::string versao, std::string sistemaOperacional) : p_(std::make_unique<Impl>()) {
  p_->http = std::move(http);
  p_->versao = std::move(versao);
  p_->so = std::move(sistemaOperacional);
  p_->rc = rc_client_create(&Impl::ler, &Impl::chamar);
  rc_client_set_userdata(p_->rc, p_.get());
  rc_client_set_event_handler(p_->rc, &Impl::evento);
  rc_client_set_hardcore_enabled(p_->rc, 0);  // casual até a aprovação (RETROACHIEVEMENTS.md, seção 2)
  char buf[64] = {};
  rc_client_get_user_agent_clause(p_->rc, buf, sizeof buf);
  p_->clausula = buf;
}

Cliente::~Cliente() {
  if (p_->rc) rc_client_destroy(p_->rc);
}

void Cliente::entrar(const std::string& usuario, const std::string& senha) {
  p_->erro.clear();
  rc_client_begin_login_with_password(p_->rc, usuario.c_str(), senha.c_str(), &Impl::resultado, &Impl::LOGIN);
}

void Cliente::entrarComToken(const std::string& usuario, const std::string& token) {
  p_->erro.clear();
  rc_client_begin_login_with_token(p_->rc, usuario.c_str(), token.c_str(), &Impl::resultado, &Impl::LOGIN);
}

void Cliente::sair() { rc_client_logout(p_->rc); }

bool Cliente::logado() const { return rc_client_get_user_info(p_->rc) != nullptr; }

std::string Cliente::usuario() const {
  const rc_client_user_t* u = rc_client_get_user_info(p_->rc);
  return u && u->username ? u->username : "";
}

std::string Cliente::token() const {
  const rc_client_user_t* u = rc_client_get_user_info(p_->rc);
  return u && u->token ? u->token : "";
}

void Cliente::abrirJogo(Core* core, const std::vector<uint8_t>& rom, const std::string& nomeArquivo) {
  fecharJogo();
  p_->erro.clear();
  p_->core = core;
  p_->console = core ? core->system() : "";
  const uint32_t consoleId = core ? static_cast<uint32_t>(core->raConsole()) : 0;
  if (!consoleId) { p_->erro = "Este console não tem conquistas."; return; }
  rc_client_begin_identify_and_load_game(p_->rc, consoleId, nomeArquivo.c_str(), rom.data(), rom.size(),
                                         &Impl::resultado, &Impl::JOGO);
}

void Cliente::fecharJogo() {
  rc_client_unload_game(p_->rc);
  p_->core = nullptr;
  p_->console.clear();
}

bool Cliente::jogoCarregado() const { return rc_client_is_game_loaded(p_->rc) != 0; }

uint32_t Cliente::jogoId() const {
  const rc_client_game_t* g = rc_client_get_game_info(p_->rc);
  return g ? g->id : 0;
}

std::string Cliente::jogoTitulo() const {
  const rc_client_game_t* g = rc_client_get_game_info(p_->rc);
  return g && g->title ? g->title : "";
}

std::string Cliente::jogoHash() const {
  const rc_client_game_t* g = rc_client_get_game_info(p_->rc);
  return g && g->hash ? g->hash : "";
}

void Cliente::quadro() { rc_client_do_frame(p_->rc); }
void Cliente::ocioso() { rc_client_idle(p_->rc); }
void Cliente::reiniciou() { rc_client_reset(p_->rc); }

void Cliente::hardcore(bool ligado) { rc_client_set_hardcore_enabled(p_->rc, ligado ? 1 : 0); }
bool Cliente::hardcore() const { return rc_client_get_hardcore_enabled(p_->rc) != 0; }

std::vector<uint8_t> Cliente::progresso() {
  std::vector<uint8_t> d(rc_client_progress_size(p_->rc));
  if (d.empty() || rc_client_serialize_progress(p_->rc, d.data()) != RC_OK) d.clear();
  return d;
}

bool Cliente::carregarProgresso(const std::vector<uint8_t>& dados) {
  return rc_client_deserialize_progress(p_->rc, dados.empty() ? nullptr : dados.data()) == RC_OK;
}

size_t Cliente::processar() {
  size_t feitos = 0;
  // as respostas podem criar pedidos novos (login -> jogo -> sessão); o limite evita laço sem fim
  while (!p_->fila.empty() && feitos < 1000) {
    Impl::Chamada ch = std::move(p_->fila.front());
    p_->fila.pop_front();
    const Resposta r = p_->http ? p_->http(ch.pedido) : Resposta{};
    p_->responder(ch, r);
    feitos++;
  }
  return feitos;
}

bool Cliente::proximoPedido(uint64_t& id, Pedido& pedido) {
  if (p_->fila.empty()) return false;
  id = p_->proximoId++;
  pedido = p_->fila.front().pedido;
  p_->andamento.emplace(id, std::move(p_->fila.front()));
  p_->fila.pop_front();
  return true;
}

void Cliente::entregar(uint64_t id, const Resposta& resposta) {
  auto it = p_->andamento.find(id);
  if (it == p_->andamento.end()) return;
  Impl::Chamada ch = std::move(it->second);
  p_->andamento.erase(it);
  p_->responder(ch, resposta);
}

bool Cliente::ocupado() const { return !p_->fila.empty() || !p_->andamento.empty(); }

void Cliente::relogio(std::function<uint64_t()> ms) {
  p_->relogio = std::move(ms);
  rc_client_set_get_time_millisecs_function(p_->rc, p_->relogio ? &Impl::agora : nullptr);
}

std::vector<Evento> Cliente::eventos() {
  std::vector<Evento> e;
  e.swap(p_->eventos);
  return e;
}

std::vector<Conquista> Cliente::lista() {
  std::vector<Conquista> out;
  rc_client_achievement_list_t* l = rc_client_create_achievement_list(
      p_->rc, RC_CLIENT_ACHIEVEMENT_CATEGORY_CORE, RC_CLIENT_ACHIEVEMENT_LIST_GROUPING_LOCK_STATE);
  if (!l) return out;
  for (uint32_t b = 0; b < l->num_buckets; b++)
    for (uint32_t i = 0; i < l->buckets[b].num_achievements; i++) {
      const rc_client_achievement_t* a = l->buckets[b].achievements[i];
      Conquista c;
      c.id = a->id;
      c.pontos = a->points;
      c.titulo = a->title ? a->title : "";
      c.descricao = a->description ? a->description : "";
      c.progresso = a->measured_progress;
      c.ganha = a->unlocked != RC_CLIENT_ACHIEVEMENT_UNLOCKED_NONE;
      out.push_back(std::move(c));
    }
  rc_client_destroy_achievement_list(l);
  return out;
}

std::string Cliente::erro() const { return p_->erro; }

}  // namespace indigo::conquistas
