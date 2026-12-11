// Serviços que dependem do sistema (no Android, chamadas ao Java da IndigoActivity).
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace indigo::platform {

// true no celular/tablet (controles na tela, menu por toque, biblioteca de jogos)
bool isMobile();

// teste no PC: com a variável INDIGO_MOBILE=LxA o app se comporta como no celular, numa janela LxA
bool simulatedPhone(int* w, int* h);

// nome do arquivo para mostrar e para achar o console pela extensão. No Android o seletor devolve
// "content://...", sem nome: ele é perguntado ao sistema.
std::string displayName(const std::string& path);
// põe a data de modificação do arquivo em "agora", sem tocar no conteúdo (no Windows não faz nada)
void touchFile(const std::string& path);

// Android: jogo pedido por um frontend (ES-DE, Daijisho, Beacon, "Abrir com" do gerenciador de arquivos)
// que ainda não foi aberto; vazio = nada. Cada pedido é entregue uma vez. Nas outras plataformas: sempre vazio
// (lá o jogo vem pela linha de comando).
std::string takePendingRom();

// pasta dos dados (saves, estados, BIOS, capas, biblioteca), terminada em '/'. Windows, Android e macOS: a pasta
// de preferências do SDL (%APPDATA%\Indigo\Indigo\ no Windows). Linux: $XDG_DATA_HOME/indigo/ (padrão
// ~/.local/share/indigo/); no modo portátil (arquivo "indigo-portatil" ao lado do executável), <pasta do executável>/dados/.
// Cria a pasta se faltar; vazio = não deu para achar nem criar.
std::string dataDir();

// pasta das configurações (opções, controles, pastas de jogos, PIN da nuvem), terminada em '/'. Linux:
// $XDG_CONFIG_HOME/indigo/ (padrão ~/.config/indigo/), ou a mesma de dataDir() no modo portátil. Nos outros
// sistemas, a mesma de dataDir() (como sempre foi).
std::string configDir();

// vibração curta (botões da tela)
void haptic();

// requisição HTTP(S) simples (Windows: WinHTTP; Android: HttpURLConnection pela IndigoActivity).
// status 0 = sem conexão (a mensagem fica em error). Bloqueia: chamar fora da linha principal quando der.
struct HttpResult {
  int status = 0;
  std::string contentType, error;
  std::vector<uint8_t> body;
};
// cabeçalhos opcionais: vazio = o padrão (agente "Indigo"; corpo como application/octet-stream).
// O RetroAchievements pede um User-Agent próprio e POST de formulário (src/core/conquistas.h).
struct HttpOpcoes {
  std::string agente, tipo;
};
HttpResult http(const std::string& method, const std::string& url, const std::string& pin,
                const std::vector<uint8_t>& body, int timeoutMs, const HttpOpcoes& opcoes = {});

// Windows: "abrir com o Índigo" para as extensões de jogos, só para o usuário (HKCU, sem pedir administrador).
// Entra na lista "Abrir com" de cada extensão; vira o padrão só onde nenhum outro programa é o padrão.
bool canAssociate();
bool filesAssociated();
bool associateFiles(bool on);

}  // namespace indigo::platform
