// Teste do RetroAchievements (src/core/conquistas) com um servidor falso na memória: nada sai para a internet.
//   indigo-t_conquistas [pasta das ROMs do repositório]   (padrão: tests/roms, rodando de native/)
// - mapa de memória do Master System (RAM do console e do cartucho) conferido pelo barramento do Z80
// - onda 1 (Game Boy/Color, GBA, NES, SNES, Mega Drive, PC Engine, SG-1000): ROMs mínimas montadas aqui; cada
//   valor é escrito pelo barramento do console (no PC Engine, pela CPU) e lido no endereço do RetroAchievements
// - hash pelas regras do rhash: NES sem o cabeçalho iNES, SNES e PC Engine sem o cabeçalho de copiadora
// - login com senha e com token, identificação pelo hash (MD5 da ROM inteira), jogo desconhecido
// - o caminho do app (proximoPedido/entregar, respostas fora de ordem e em outros quadros)
// - duas conquistas escritas aqui para a ROM de teste do Índigo (indigotest.sms): disparam no quadro que o próprio
//   teste calcula olhando a RAM pelo barramento, e o desbloqueio sai no pedido certo (casual: h=0)
// - progresso das conquistas guardado junto do save state e zerado quando o estado não traz progresso
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <vector>

#include "core/conquistas.h"
#include "gb/gb.h"
#include "gba/gba.h"
#include "md/md.h"
#include "nes/nes.h"
#include "pce/pce.h"
#include "rc_consoles.h"
#include "rc_hash.h"
#include "sms/sms.h"
#include "snes/snes.h"
#include "tms/sg1000.h"

using namespace indigo;
using namespace indigo::conquistas;

static int fails = 0, checks = 0;
#define CHECK(cond, ...)                    \
  do {                                      \
    checks++;                               \
    if (!(cond)) {                          \
      fails++;                              \
      std::printf("  FALHA: " __VA_ARGS__); \
      std::printf("\n");                    \
    }                                       \
  } while (0)

static std::vector<uint8_t> lerArquivo(const std::string& p) {
  std::ifstream f(p, std::ios::binary);
  return std::vector<uint8_t>((std::istreambuf_iterator<char>(f)), {});
}

// ------------------------------------------------------------------ servidor falso
static const char* HASH_TESTE = "577a0e1e1bcac9eaa94141d2eaec5dc4";  // MD5 de tests/roms/smsroms/indigotest.sms
static const char* TOKEN = "tokenDeTeste123";

struct Servidor {
  std::vector<std::map<std::string, std::string>> pedidos;  // parâmetros de cada pedido recebido
  std::vector<std::string> agentes;
  bool fora = false;  // simula queda da conexão

  static std::string decodifica(const std::string& s) {
    std::string o;
    for (size_t i = 0; i < s.size(); i++) {
      if (s[i] == '+') o += ' ';
      else if (s[i] == '%' && i + 2 < s.size()) { o += char(std::strtol(s.substr(i + 1, 2).c_str(), nullptr, 16)); i += 2; }
      else o += s[i];
    }
    return o;
  }
  static void parametros(const std::string& q, std::map<std::string, std::string>& m) {
    size_t p = 0;
    while (p < q.size()) {
      size_t e = q.find('&', p);
      if (e == std::string::npos) e = q.size();
      const std::string kv = q.substr(p, e - p);
      const size_t eq = kv.find('=');
      if (eq != std::string::npos) m[decodifica(kv.substr(0, eq))] = decodifica(kv.substr(eq + 1));
      p = e + 1;
    }
  }

  Resposta responde(const Pedido& pd) {
    if (fora) return {};
    std::map<std::string, std::string> m;
    const size_t q = pd.url.find('?');
    if (q != std::string::npos) parametros(pd.url.substr(q + 1), m);
    parametros(pd.corpo, m);
    m["_url"] = pd.url.substr(0, q);
    pedidos.push_back(m);
    agentes.push_back(pd.agente);
    const std::string r = m["r"];
    if (r == "login2") {
      const bool ok = (m["u"] == "Jogador" && m["p"] == "senha certa") || (m["u"] == "Jogador" && m["t"] == TOKEN);
      if (!ok) return {401, R"({"Success":false,"Error":"Invalid User/Password combination. Please try again","Code":"invalid_credentials","Status":401})"};
      return {200, std::string(R"({"Success":true,"User":"Jogador","Token":")") + TOKEN +
                       R"(","Score":10,"SoftcoreScore":5,"Messages":0,"Permissions":1,"AccountType":"Registered"})"};
    }
    if (r == "achievementsets") {
      if (m["m"] != HASH_TESTE) return {404, R"({"Success":false,"Error":"Unknown game","Code":"not_found","Status":404})"};
      // 1001: contador de quadros da ROM ($0000) chega a 200. 1002: contador > 0 em 300 quadros, com progresso.
      return {200, R"({"Success":true,"GameId":9001,"Title":"Teste do Indigo","ConsoleId":11,)"
                   R"("ImageIconUrl":"http://servidor/Images/000001.png","RichPresenceGameId":9001,"RichPresencePatch":"",)"
                   R"("Sets":[{"AchievementSetId":901,"GameId":9001,"Title":null,"Type":"core",)"
                   R"("ImageIconUrl":"http://servidor/Images/000001.png","Achievements":[)"
                   R"({"ID":1001,"Title":"Duzentos","Description":"Contador em 200","Flags":3,"Points":5,)"
                   R"("MemAddr":"0xH0000=200","Author":"Indigo","BadgeName":"00001","Type":"","Rarity":50.0,)"
                   R"("RarityHardcore":50.0,"Created":1700000000,"Modified":1700000000},)"
                   R"({"ID":1002,"Title":"Trezentos","Description":"300 quadros com o contador ligado","Flags":3,"Points":10,)"
                   R"("MemAddr":"M:0xH0000>0.300.","Author":"Indigo","BadgeName":"00002","Type":"","Rarity":50.0,)"
                   R"("RarityHardcore":50.0,"Created":1700000000,"Modified":1700000000}],"Leaderboards":[]}]})"};
    }
    if (r == "startsession") return {200, R"({"Success":true,"Unlocks":[],"HardcoreUnlocks":[],"ServerNow":1700000000})"};
    if (r == "awardachievement")
      return {200, R"({"Success":true,"Score":15,"SoftcoreScore":10,"AchievementID":)" + m["a"] + R"(,"AchievementsRemaining":1})"};
    if (r == "ping") return {200, R"({"Success":true})"};
    return {200, R"({"Success":false,"Error":"pedido desconhecido no servidor falso"})"};
  }

  int conta(const std::string& r) const {
    int n = 0;
    for (const auto& m : pedidos) if (m.count("r") && m.at("r") == r) n++;
    return n;
  }
  const std::map<std::string, std::string>* ultimo(const std::string& r) const {
    for (auto it = pedidos.rbegin(); it != pedidos.rend(); ++it) if (it->count("r") && it->at("r") == r) return &*it;
    return nullptr;
  }
};

// ------------------------------------------------------------------ oráculo: quadros calculados pela RAM do Z80
struct Oraculo {
  int q1001 = -1, q1002 = -1;
};
static Oraculo calculaOraculo(const std::vector<uint8_t>& rom, int quadros) {
  sms::SMSCore core(rom, false, nullptr);
  Oraculo o;
  int hits = 0;
  for (int fr = 1; fr <= quadros; fr++) {
    core.runFrame();
    const int v = core.sms().read(0xC000);  // RAM do console no barramento do Z80 (independente do raRead)
    if (o.q1001 < 0 && v == 200) o.q1001 = fr;
    if (v > 0) hits++;
    if (o.q1002 < 0 && hits >= 300) o.q1002 = fr;
  }
  return o;
}

// ------------------------------------------------------------------ testes
static void testMemoriaSms(const std::vector<uint8_t>& rom) {
  std::printf("== mapa de memória do Master System\n");
  sms::SMSCore core(rom, false, nullptr);
  CHECK(core.raConsole() == 11, "console do Master System: %d", core.raConsole());
  sms::SMSCore gg(rom, true, nullptr);
  CHECK(gg.raConsole() == 15, "console do Game Gear: %d", gg.raConsole());
  sms::SMS& m = core.sms();
  m.write(0xC123, 0x5A);
  m.write(0xDFFF, 0xA5);
  uint8_t b[4] = {};
  CHECK(core.raRead(0x0123, b, 1) == 1 && b[0] == 0x5A, "RAM do console em 0x0123: %02X", b[0]);
  CHECK(core.raRead(0x1FFF, b, 1) == 1 && b[0] == 0xA5, "último byte da RAM do console: %02X", b[0]);
  m.write(0xE124, 0x77);  // espelho da RAM em 0xE000
  CHECK(core.raRead(0x0124, b, 1) == 1 && b[0] == 0x77, "espelho 0xE000 da RAM: %02X", b[0]);
  // RAM do cartucho: liga pelo registro de controle (0xFFFC, bit 3) e escreve em 0x8000 (banco 0) e com o bit 2
  // (banco 1, que fica 16 KB adiante no mapa contínuo do RetroAchievements)
  m.write(0xFFFC, 0x08);
  m.write(0x8010, 0x11);
  m.write(0xFFFC, 0x0C);
  m.write(0x8010, 0x22);
  m.write(0xFFFC, 0x00);
  CHECK(core.raRead(0x2010, b, 1) == 1 && b[0] == 0x11, "RAM do cartucho, banco 0: %02X", b[0]);
  CHECK(core.raRead(0x2000 + 0x4010, b, 1) == 1 && b[0] == 0x22, "RAM do cartucho, banco 1: %02X", b[0]);
  CHECK(core.raRead(0x9FFF, b, 2) == 1, "leitura passando do fim do mapa devolve só o que existe");
  CHECK(core.raRead(0xA000, b, 1) == 0, "endereço fora do mapa devolve 0 bytes");
}

// ------------------------------------------------------------------ onda 1: mapas de memória
// ROMs mínimas montadas aqui (o repositório só tem ROMs livres do Master System). Cada valor é escrito pelo
// barramento do próprio console (ou pela CPU, no PC Engine) e lido pelo endereço do RetroAchievements.
static int raByte(Core& c, uint32_t a) {
  uint8_t b = 0;
  return c.raRead(a, &b, 1) == 1 ? b : -1;
}

static void testMemoriaGb() {
  std::printf("== mapa de memória do Game Boy / Color\n");
  std::vector<uint8_t> rom(0x8000, 0);
  rom[0x143] = 0x80;  // Color
  rom[0x147] = 0x1B;  // MBC5 + RAM + bateria
  rom[0x149] = 0x03;  // 32 KB de RAM (4 bancos)
  rom[0x150] = 0x99;
  gb::GBCore core(rom, nullptr);
  CHECK(core.raConsole() == RC_CONSOLE_GAMEBOY_COLOR, "console do Color: %d", core.raConsole());
  gb::GB& g = core.gb();
  g.write(0x0000, 0x0A);  // liga a RAM do cartucho
  g.write(0x4000, 0);
  g.write(0xA010, 0x31);
  g.write(0x4000, 2);
  g.write(0xA010, 0x32);
  g.write(0xC010, 0x41);
  g.write(0xD010, 0x42);  // banco 1
  g.write(0xFF70, 3);
  g.write(0xD010, 0x43);  // banco 3
  g.write(0xFF90, 0x44);
  CHECK(raByte(core, 0x0150) == 0x99, "ROM em 0x0150: %d", raByte(core, 0x0150));
  CHECK(raByte(core, 0xA010) == 0x31, "RAM do cartucho, banco 0: %d", raByte(core, 0xA010));
  CHECK(raByte(core, 0x16000 + 0x2000 + 0x10) == 0x32, "RAM do cartucho, banco 2: %d", raByte(core, 0x18010));
  CHECK(raByte(core, 0xC010) == 0x41, "WRAM banco 0: %d", raByte(core, 0xC010));
  CHECK(raByte(core, 0xD010) == 0x42, "WRAM banco 1 fica fixo em 0xD000 mesmo com o banco 3 ligado: %d",
        raByte(core, 0xD010));
  CHECK(raByte(core, 0x10000 + 0x1000 + 0x10) == 0x43, "WRAM banco 3 em 0x11010: %d", raByte(core, 0x11010));
  CHECK(raByte(core, 0xE010) == 0x41, "espelho 0xE000: %d", raByte(core, 0xE010));
  CHECK(raByte(core, 0xFF90) == 0x44, "HRAM: %d", raByte(core, 0xFF90));
  CHECK(raByte(core, 0xFF44) == 0, "registrador de E/S não é lido: %d", raByte(core, 0xFF44));
  CHECK(raByte(core, 0x34000) == -1, "fim do mapa");

  rom[0x143] = 0;
  gb::GBCore dmg(rom, nullptr);
  CHECK(dmg.raConsole() == RC_CONSOLE_GAMEBOY, "console do Game Boy: %d", dmg.raConsole());
  CHECK(raByte(dmg, 0x10010) == 0, "Game Boy sem os bancos do Color: %d", raByte(dmg, 0x10010));
}

static void testMemoriaGba() {
  std::printf("== mapa de memória do Game Boy Advance\n");
  std::vector<uint8_t> rom(0x1000, 0);
  const char* tag = "SRAM_V113";
  std::copy(tag, tag + 9, rom.begin() + 0x200);
  gba::GBACore core(rom, nullptr);
  CHECK(core.raConsole() == RC_CONSOLE_GAMEBOY_ADVANCE, "console: %d", core.raConsole());
  gba::Bus& bus = core.gba().bus;
  bus.write8(0x03000010, 0x51);
  bus.write8(0x02000020, 0x52);
  bus.write8(0x0203FFFF, 0x54);
  bus.write8(0x0E000005, 0x53);
  CHECK(raByte(core, 0x0010) == 0x51, "IWRAM: %d", raByte(core, 0x0010));
  CHECK(raByte(core, 0x8020) == 0x52, "EWRAM: %d", raByte(core, 0x8020));
  CHECK(raByte(core, 0x47FFF) == 0x54, "último byte da EWRAM: %d", raByte(core, 0x47FFF));
  CHECK(raByte(core, 0x48005) == 0x53, "SRAM do cartucho: %d", raByte(core, 0x48005));
  CHECK(raByte(core, 0x58000) == -1, "fim do mapa");
}

static std::vector<uint8_t> romNes() {
  std::vector<uint8_t> rom(16 + 0x8000 + 0x2000, 0);
  rom[0] = 'N'; rom[1] = 'E'; rom[2] = 'S'; rom[3] = 0x1A;
  rom[4] = 2;     // 32 KB de PRG
  rom[5] = 1;     // 8 KB de CHR
  rom[6] = 0x02;  // bateria
  rom[16] = 0xEA;
  rom[16 + 0x7FFC] = 0x00; rom[16 + 0x7FFD] = 0x80;
  return rom;
}

static void testMemoriaNes() {
  std::printf("== mapa de memória do NES\n");
  nes::NESCore core(romNes(), nullptr);
  CHECK(core.raConsole() == RC_CONSOLE_NINTENDO, "console: %d", core.raConsole());
  nes::NES& n = core.nes();
  n.write(0x0010, 0x61);
  n.write(0x6005, 0x62);
  CHECK(raByte(core, 0x0010) == 0x61, "RAM: %d", raByte(core, 0x0010));
  CHECK(raByte(core, 0x0810) == 0x61, "espelho da RAM: %d", raByte(core, 0x0810));
  CHECK(raByte(core, 0x6005) == 0x62, "RAM do cartucho: %d", raByte(core, 0x6005));
  CHECK(raByte(core, 0x8000) == 0xEA, "ROM: %d", raByte(core, 0x8000));
  CHECK(raByte(core, 0x2002) == 0, "PPU não é lido (ler $2002 apaga o vblank): %d", raByte(core, 0x2002));
  CHECK(raByte(core, 0x10000) == -1, "fim do mapa");
}

static std::vector<uint8_t> romSnes() {
  std::vector<uint8_t> rom(0x8000, 0);
  const char* t = "INDIGO TESTE RA      ";
  std::copy(t, t + 21, rom.begin() + 0x7FC0);
  rom[0x7FD5] = 0x20;  // LoROM
  rom[0x7FD6] = 0x02;  // ROM + RAM + bateria
  rom[0x7FD7] = 0x08;
  rom[0x7FD8] = 0x01;  // 2 KB de RAM
  rom[0x7FDC] = 0xFF; rom[0x7FDD] = 0xFF;  // complemento + soma = $FFFF
  rom[0x7FFC] = 0x00; rom[0x7FFD] = 0x80;
  rom[0] = 0x78;  // SEI
  return rom;
}

static void testMemoriaSnes() {
  std::printf("== mapa de memória do SNES\n");
  snes::SNESCore core(romSnes(), nullptr);
  CHECK(core.raConsole() == RC_CONSOLE_SUPER_NINTENDO, "console: %d", core.raConsole());
  snes::SNES& s = core.snes();
  s.write(0x7E0010, 0x71);
  s.write(0x7F0020, 0x72);
  s.write(0x700005, 0x73);
  CHECK(raByte(core, 0x00010) == 0x71, "WRAM $7E: %d", raByte(core, 0x00010));
  CHECK(raByte(core, 0x10020) == 0x72, "WRAM $7F: %d", raByte(core, 0x10020));
  CHECK(raByte(core, 0x20005) == 0x73, "RAM do cartucho: %d", raByte(core, 0x20005));
  CHECK(raByte(core, 0xA0000) == 0, "I-RAM do SA-1 sem o chip: %d", raByte(core, 0xA0000));
  CHECK(raByte(core, 0xA0800) == -1, "fim do mapa");
}

static std::vector<uint8_t> romMd() {
  std::vector<uint8_t> rom(0x10000, 0);
  const char* t = "SEGA MEGA DRIVE ";
  std::copy(t, t + 16, rom.begin() + 0x100);
  const uint8_t sram[12] = {'R', 'A', 0xF8, 0x20, 0x00, 0x20, 0x00, 0x01, 0x00, 0x20, 0x3F, 0xFF};
  std::copy(sram, sram + 12, rom.begin() + 0x1B0);
  rom[4] = 0; rom[5] = 0; rom[6] = 0x02; rom[7] = 0x00;  // reset em $200
  return rom;
}

static void testMemoriaMd() {
  std::printf("== mapa de memória do Mega Drive\n");
  md::MDCore core(romMd(), nullptr);
  CHECK(core.raConsole() == RC_CONSOLE_MEGA_DRIVE, "console: %d", core.raConsole());
  md::MD& m = core.md();
  m.write8(0xFF0010, 0x81);
  m.write8(0xFF0011, 0x82);
  m.write8(0x200001, 0x83);
  CHECK(raByte(core, 0x0011) == 0x81, "RAM com bytes trocados ($FF0010 -> 0x0011): %d", raByte(core, 0x0011));
  CHECK(raByte(core, 0x0010) == 0x82, "RAM com bytes trocados ($FF0011 -> 0x0010): %d", raByte(core, 0x0010));
  CHECK(raByte(core, 0x10001) == 0x83, "SRAM do cartucho: %d", raByte(core, 0x10001));
  CHECK(raByte(core, 0x20000) == -1, "fim do mapa");
}

static std::vector<uint8_t> romPce() {
  // HuCard de 8 KB: LDA #$F8; TAM #$02 (RAM em $2000); LDA #$5A; STA $2010; BRA *
  std::vector<uint8_t> rom(0x2000, 0);
  const uint8_t prog[] = {0xA9, 0xF8, 0x53, 0x02, 0xA9, 0x5A, 0x8D, 0x10, 0x20, 0x80, 0xFE};
  std::copy(prog, prog + sizeof prog, rom.begin());
  rom[0x1FFE] = 0x00; rom[0x1FFF] = 0xE0;  // reset em $E000 (banco 0)
  return rom;
}

static void testMemoriaPce() {
  std::printf("== mapa de memória do PC Engine\n");
  pce::PceCore core(romPce(), nullptr);
  CHECK(core.raConsole() == RC_CONSOLE_PC_ENGINE, "console: %d", core.raConsole());
  core.runFrame();
  core.runFrame();
  CHECK(raByte(core, 0x0010) == 0x5A, "RAM escrita pela CPU: %d", raByte(core, 0x0010));
  CHECK(raByte(core, 0x2000) == -1, "fim do mapa");
}

static void testMemoriaSg1000() {
  std::printf("== mapa de memória do SG-1000\n");
  std::vector<uint8_t> rom(0x8000, 0);
  tms::SG1000Core core(rom, nullptr);
  CHECK(core.raConsole() == RC_CONSOLE_SG1000, "console: %d", core.raConsole());
  tms::SG1000& m = core.machine();
  m.write(0xC010, 0x91);
  m.write(0x8005, 0x92);
  CHECK(raByte(core, 0x0010) == 0x91, "RAM: %d", raByte(core, 0x0010));
  CHECK(raByte(core, 0x4005) == 0x92, "RAM extra do cartucho: %d", raByte(core, 0x4005));
  CHECK(raByte(core, 0x0410) == 0, "expansão B (não existe aqui): %d", raByte(core, 0x0410));
  CHECK(raByte(core, 0x6000) == -1, "fim do mapa");
}

// hash (identificação do jogo) pelas regras do rhash: o MD5 "do arquivo inteiro" do Mega Drive serve de referência
static std::string hashDe(uint32_t console, const std::vector<uint8_t>& d) {
  char h[33] = {};
  return rc_hash_generate_from_buffer(h, console, d.data(), d.size()) ? std::string(h) : std::string();
}

static void testHashes() {
  std::printf("== hash da onda 1\n");
  const std::vector<uint8_t> nesRom = romNes();
  const std::vector<uint8_t> nesSem(nesRom.begin() + 16, nesRom.end());
  const std::string ref = hashDe(RC_CONSOLE_MEGA_DRIVE, nesSem);
  CHECK(ref.size() == 32, "MD5 de referência");
  CHECK(hashDe(RC_CONSOLE_NINTENDO, nesRom) == ref, "NES: hash sem o cabeçalho iNES");
  const std::vector<uint8_t> snesRom = romSnes();
  std::vector<uint8_t> snesCop(0x200, 0);
  snesCop.insert(snesCop.end(), snesRom.begin(), snesRom.end());
  CHECK(hashDe(RC_CONSOLE_SUPER_NINTENDO, snesCop) == hashDe(RC_CONSOLE_MEGA_DRIVE, snesRom),
        "SNES: hash sem o cabeçalho de copiadora");
  CHECK(hashDe(RC_CONSOLE_SUPER_NINTENDO, snesRom) == hashDe(RC_CONSOLE_MEGA_DRIVE, snesRom), "SNES sem cabeçalho");
  const std::vector<uint8_t> pceRom = romPce();
  std::vector<uint8_t> pceCop(0x200, 0);
  pceCop.insert(pceCop.end(), pceRom.begin(), pceRom.end());
  CHECK(hashDe(RC_CONSOLE_PC_ENGINE, pceCop) == hashDe(RC_CONSOLE_MEGA_DRIVE, pceRom),
        "PC Engine: hash sem o cabeçalho de 512 bytes");
  const std::vector<uint8_t> mdRom = romMd();
  for (uint32_t c : {RC_CONSOLE_GAMEBOY, RC_CONSOLE_GAMEBOY_COLOR, RC_CONSOLE_GAMEBOY_ADVANCE, RC_CONSOLE_SG1000,
                     RC_CONSOLE_MASTER_SYSTEM, RC_CONSOLE_GAME_GEAR})
    CHECK(hashDe(c, mdRom) == hashDe(RC_CONSOLE_MEGA_DRIVE, mdRom), "console %u: hash do arquivo inteiro", c);
}

static void testAgente() {
  std::printf("== User-Agent\n");
  CHECK(agente("2.9.0", "Windows", "sms") == "IndigoNexus/2.9.0 (Windows) sms/2.9.0", "agente: %s",
        agente("2.9.0", "Windows", "sms").c_str());
  CHECK(agente("2.9.0", "", "") == "IndigoNexus/2.9.0", "agente sem sistema: %s", agente("2.9.0", "", "").c_str());
}

static void testLogin() {
  std::printf("== login\n");
  Servidor srv;
  Cliente c([&](const Pedido& p) { return srv.responde(p); }, "2.9.0", "Linux");
  c.entrar("Jogador", "senha errada");
  c.processar();
  CHECK(!c.logado() && !c.erro().empty(), "senha errada entrou (erro: '%s')", c.erro().c_str());
  c.entrar("Jogador", "senha certa");
  c.processar();
  CHECK(c.logado() && c.usuario() == "Jogador" && c.token() == TOKEN, "login com senha: logado %d, token '%s'",
        c.logado(), c.token().c_str());
  const auto* p = srv.ultimo("login2");
  CHECK(p && p->at("_url") == "https://retroachievements.org/dorequest.php", "endereço do login: %s",
        p ? p->at("_url").c_str() : "-");
  CHECK(!srv.agentes.empty() && srv.agentes.back().rfind("IndigoNexus/2.9.0 (Linux)", 0) == 0 &&
            srv.agentes.back().find("rcheevos/") != std::string::npos,
        "User-Agent do login: %s", srv.agentes.empty() ? "-" : srv.agentes.back().c_str());
  c.sair();
  CHECK(!c.logado(), "sair não deslogou");
  Cliente c2([&](const Pedido& p) { return srv.responde(p); }, "2.9.0", "Linux");
  c2.entrarComToken("Jogador", TOKEN);
  c2.processar();
  p = srv.ultimo("login2");
  CHECK(c2.logado() && p && p->count("t") && !p->count("p"), "login com token (a senha não pode ir junto)");
}

// o caminho do app: proximoPedido/entregar (a rede numa thread). A resposta chega depois, em outro quadro.
static void testAssincrono(const std::vector<uint8_t>& rom) {
  std::printf("== rede numa thread (proximoPedido / entregar)\n");
  Servidor srv;
  Cliente c(nullptr, "2.9.0", "Windows");
  uint64_t id = 0;
  Pedido pd;
  CHECK(!c.proximoPedido(id, pd) && !c.ocupado(), "fila vazia no começo");
  c.entrar("Jogador", "senha errada");
  CHECK(c.proximoPedido(id, pd) && c.ocupado(), "login não entrou na fila");
  CHECK(pd.tipo.find("x-www-form-urlencoded") != std::string::npos, "tipo do POST: %s", pd.tipo.c_str());
  CHECK(pd.agente.rfind("IndigoNexus/2.9.0 (Windows)", 0) == 0, "agente: %s", pd.agente.c_str());
  c.entregar(id + 99, srv.responde(pd));  // número que não existe: ignorado
  CHECK(c.eventos().empty() && c.ocupado(), "resposta com número errado foi aceita");
  c.entregar(id, srv.responde(pd));
  bool viu = false;
  for (const Evento& e : c.eventos()) if (e.tipo == Evento::Entrou) viu = !e.texto.empty();
  CHECK(viu && !c.logado() && !c.ocupado(), "senha errada: aviso de erro no fim do login");

  c.entrar("Jogador", "senha certa");
  c.proximoPedido(id, pd);
  c.entregar(id, srv.responde(pd));
  viu = false;
  for (const Evento& e : c.eventos()) if (e.tipo == Evento::Entrou) viu = e.texto.empty();
  CHECK(viu && c.logado(), "login certo: aviso sem erro");

  sms::SMSCore core(rom, false, nullptr);
  c.abrirJogo(&core, rom, "indigotest.sms");
  // dois pedidos podem estar no ar ao mesmo tempo; responde do último para o primeiro
  std::vector<std::pair<uint64_t, Pedido>> noAr;
  for (int volta = 0; volta < 10 && c.ocupado(); volta++) {
    while (c.proximoPedido(id, pd)) noAr.push_back({id, pd});
    while (!noAr.empty()) {
      core.runFrame();
      c.quadro();
      c.entregar(noAr.back().first, srv.responde(noAr.back().second));
      noAr.pop_back();
    }
  }
  viu = false;
  for (const Evento& e : c.eventos()) if (e.tipo == Evento::JogoAberto) viu = e.texto.empty();
  CHECK(viu && c.jogoCarregado() && c.jogoId() == 9001, "jogo aberto pela rede em thread (%s)", c.erro().c_str());
  c.fecharJogo();
}

static void testJogo(const std::vector<uint8_t>& rom, const std::vector<uint8_t>& outra, const Oraculo& o) {
  std::printf("== jogo, conquistas e desbloqueio (quadros esperados: %d e %d)\n", o.q1001, o.q1002);
  CHECK(o.q1001 > 0 && o.q1002 > o.q1001, "oráculo não achou os quadros (%d, %d)", o.q1001, o.q1002);
  Servidor srv;
  Cliente c([&](const Pedido& p) { return srv.responde(p); }, "2.9.0", "Linux");
  c.entrarComToken("Jogador", TOKEN);
  c.processar();

  // jogo sem conquistas no servidor
  sms::SMSCore desconhecido(outra, false, nullptr);
  c.abrirJogo(&desconhecido, outra, "hello.sms");
  c.processar();
  CHECK(!c.jogoCarregado() && !c.erro().empty(), "jogo desconhecido carregou (erro '%s')", c.erro().c_str());
  c.fecharJogo();

  sms::SMSCore core(rom, false, nullptr);
  c.abrirJogo(&core, rom, "indigotest.sms");
  c.processar();
  CHECK(c.jogoCarregado() && c.jogoId() == 9001 && c.jogoTitulo() == "Teste do Indigo", "jogo não carregou: %d '%s' (%s)",
        c.jogoId(), c.jogoTitulo().c_str(), c.erro().c_str());
  CHECK(c.jogoHash() == HASH_TESTE, "hash: %s", c.jogoHash().c_str());
  const auto* p = srv.ultimo("achievementsets");
  CHECK(p && p->at("m") == HASH_TESTE, "hash enviado ao servidor: %s", p ? p->at("m").c_str() : "-");
  CHECK(srv.conta("startsession") == 1, "sessão aberta %d vezes", srv.conta("startsession"));
  CHECK(!srv.agentes.empty() && srv.agentes.back().find(" sms/2.9.0 ") != std::string::npos,
        "User-Agent com o console: %s", srv.agentes.empty() ? "-" : srv.agentes.back().c_str());
  CHECK(!c.hardcore(), "começou em hardcore (tem de começar casual)");
  const auto l = c.lista();
  CHECK(l.size() == 2 && !l[0].ganha && !l[1].ganha, "lista: %zu conquistas", l.size());

  int q1001 = -1, q1002 = -1, outras = 0;
  for (int fr = 1; fr <= 400; fr++) {
    core.runFrame();
    c.quadro();
    c.processar();
    for (const Evento& e : c.eventos()) {
      if (e.tipo != Evento::Conquista) continue;
      if (e.id == 1001 && q1001 < 0) q1001 = fr;
      else if (e.id == 1002 && q1002 < 0) q1002 = fr;
      else outras++;
    }
  }
  CHECK(q1001 == o.q1001, "conquista 1001 no quadro %d, esperado %d", q1001, o.q1001);
  CHECK(q1002 == o.q1002, "conquista 1002 no quadro %d, esperado %d", q1002, o.q1002);
  CHECK(outras == 0, "%d conquistas repetidas ou desconhecidas", outras);
  CHECK(srv.conta("awardachievement") == 2, "%d pedidos de desbloqueio", srv.conta("awardachievement"));
  int casual = 0;
  for (const auto& m : srv.pedidos)
    if (m.count("r") && m.at("r") == "awardachievement" && m.count("h") && m.at("h") == "0") casual++;
  CHECK(casual == 2, "desbloqueios em casual (h=0): %d", casual);
  const auto l2 = c.lista();
  int ganhas = 0;
  for (const auto& a : l2) ganhas += a.ganha;
  CHECK(ganhas == 2, "lista depois: %d ganhas", ganhas);
}

static std::string progressoDe(Cliente& c, uint32_t id) {
  for (const auto& a : c.lista()) if (a.id == id) return a.progresso;
  return "?";
}

static void testProgresso(const std::vector<uint8_t>& rom) {
  std::printf("== progresso junto do save state\n");
  Servidor srv;
  Cliente c([&](const Pedido& p) { return srv.responde(p); }, "2.9.0", "Linux");
  c.entrarComToken("Jogador", TOKEN);
  sms::SMSCore core(rom, false, nullptr);
  c.processar();
  c.abrirJogo(&core, rom, "indigotest.sms");
  c.processar();
  auto anda = [&](int n) { for (int i = 0; i < n; i++) { core.runFrame(); c.quadro(); c.processar(); c.eventos(); } };
  anda(150);
  const std::vector<uint8_t> estado = core.saveState();
  const std::vector<uint8_t> prog = c.progresso();
  const std::string em150 = progressoDe(c, 1002);
  CHECK(!prog.empty(), "progresso vazio");
  anda(50);
  const std::string em200 = progressoDe(c, 1002);
  CHECK(em150 != em200, "progresso não andou (%s -> %s)", em150.c_str(), em200.c_str());
  core.loadState(estado);
  CHECK(c.carregarProgresso(prog), "carregarProgresso falhou");
  anda(1);
  const std::string volta = progressoDe(c, 1002);
  core.loadState(estado);
  CHECK(c.carregarProgresso({}), "carregarProgresso(vazio) falhou");
  anda(1);
  const std::string zerado = progressoDe(c, 1002);
  // 150 quadros com o contador ligado desde o quadro 67 = 84 acertos; um quadro depois, 85
  CHECK(em150 == "84/300", "progresso no quadro 150: %s", em150.c_str());
  CHECK(volta == "85/300", "depois de carregar o estado com o progresso: %s (antes de carregar: %s)", volta.c_str(), em200.c_str());
  CHECK(zerado == "1/300", "estado sem progresso não zerou: %s", zerado.c_str());
}

static void testSemConexao(const std::vector<uint8_t>& rom, const Oraculo& o) {
  std::printf("== desbloqueio sem conexão\n");
  Servidor srv;
  Cliente c([&](const Pedido& p) { return srv.responde(p); }, "2.9.0", "Linux");
  uint64_t quadros = 0;
  c.relogio([&] { return quadros * 1000 / 60; });  // tempo emulado
  c.entrarComToken("Jogador", TOKEN);
  sms::SMSCore core(rom, false, nullptr);
  c.processar();
  c.abrirJogo(&core, rom, "indigotest.sms");
  c.processar();
  bool ganhou = false, caiu = false;
  for (int fr = 1; fr <= o.q1001; fr++) {
    if (fr == o.q1001) srv.fora = true;  // a conexão cai no quadro da conquista
    core.runFrame();
    quadros++;
    c.quadro();
    c.processar();
    for (const Evento& e : c.eventos()) {
      if (e.tipo == Evento::Conquista && e.id == 1001) ganhou = true;
      if (e.tipo == Evento::SemConexao) caiu = true;
    }
  }
  CHECK(ganhou, "a conquista não apareceu na tela sem conexão");
  const int antes = srv.conta("awardachievement");
  srv.fora = false;
  // o rcheevos tenta de novo sozinho; cada tentativa sai em processar() depois de um tempo
  for (int i = 0; i < 60 * 40 && srv.conta("awardachievement") == antes; i++) {
    core.runFrame();
    quadros++;
    c.quadro();
    c.processar();
  }
  bool voltou = false;
  for (const Evento& e : c.eventos()) if (e.tipo == Evento::Reconectou) voltou = true;
  CHECK(srv.conta("awardachievement") > antes, "desbloqueio não foi reenviado quando a conexão voltou");
  std::printf("  (aviso de queda: %s; aviso de volta: %s)\n", caiu ? "sim" : "não", voltou ? "sim" : "não");
}

int main(int argc, char** argv) {
  const std::string dir = argc > 1 ? argv[1] : "tests/roms";
  const std::vector<uint8_t> rom = lerArquivo(dir + "/smsroms/indigotest.sms");
  const std::vector<uint8_t> outra = lerArquivo(dir + "/smsroms/hello.sms");
  if (rom.size() != 131072 || outra.empty()) {
    std::printf("ROMs de teste não encontradas em %s\n", dir.c_str());
    return 2;
  }
  const Oraculo o = calculaOraculo(rom, 400);
  testMemoriaSms(rom);
  testMemoriaGb();
  testMemoriaGba();
  testMemoriaNes();
  testMemoriaSnes();
  testMemoriaMd();
  testMemoriaPce();
  testMemoriaSg1000();
  testHashes();
  testAgente();
  testLogin();
  testAssincrono(rom);
  testJogo(rom, outra, o);
  testProgresso(rom);
  testSemConexao(rom, o);
  std::printf("RESULTADO conquistas: %d verificações, %d falhas\n", checks, fails);
  return fails ? 1 : 0;
}
