# Plano: RetroAchievements no Índigo

Começado em 12/11/2026, a partir da 2.8.2. É um plano, não um compromisso de datas: cada etapa só fecha quando o
critério de aceite foi testado, como no `CRONOGRAMA.md`.

## 1. O que muda para o jogador

- Entrar com a conta do RetroAchievements (usuário e senha uma vez; depois o Índigo guarda só o token).
- Ao abrir um jogo que tem conquistas, aparece um aviso com quantas existem e o modo (casual ou hardcore).
- Durante o jogo: aviso quando uma conquista é ganha, barras de progresso ("15/50 moedas"), desafios ativos e
  placares (leaderboards) com o tempo ou a pontuação na tela.
- Menu "Conquistas" no jogo: lista com as ganhas, as que faltam e o progresso.
- O perfil no site do RetroAchievements mostra o que a pessoa está jogando ("rich presence").

## 2. Regras do RetroAchievements que valem para o Índigo

Fontes: [regras de hardcore](https://docs.retroachievements.org/general/hardcore-compliance-requirements.html) e
[guia do rc_client](https://github.com/RetroAchievements/rcheevos/wiki/rc_client-integration) (lidas em 12/11/2026).

- **Prazo de 6 meses:** o modo hardcore só é aprovado para emuladores públicos há pelo menos 6 meses. O Índigo saiu
  em 21/10/2026 (1.0 no site) e virou código aberto em 01/11/2026: o pedido pode ser feito a partir de
  **21/04/2027** (ou 01/05/2027, se contarem a abertura do código). Até lá o servidor trata conquistas em hardcore
  como casual. O pedido é uma mensagem para a conta RAdmin no site do RetroAchievements.
- **Identificação única (User-Agent):** `IndigoNexus/2.9.0 (Windows 10.0) gba/2.9.0 rcheevos/12.5`. O número da
  versão tem de ser numérico e só subir. Sem isso o servidor rebaixa tudo para casual. Nunca usar o User-Agent
  de outro emulador (motivo de reprovação automática).
- **No hardcore é proibido:** carregar estado (salvar pode), voltar no tempo, câmera lenta, avançar quadro a
  quadro, trapaças, editor de memória e reprodução de jogadas gravadas. Acelerar (Espaço / gatilho) é permitido.
- **Ligar o hardcore no meio do jogo reinicia o jogo.** Desligar pode a qualquer hora.
- **"Continuar de onde parou" cai para casual:** o Índigo abre o estado automático ao reabrir um jogo
  (`main.cpp`, `autoStatePath`); no hardcore isso não pode acontecer, ou a sessão vira casual.
- O hardcore tem de aparecer na tela (aviso ao abrir o jogo). Ligar o hardcore tem de estar a um clique.
- Conquistas ganhas sem internet ficam guardadas com segurança e sobem quando a conexão volta.
- Placares e rich presence não podem ser desligados (o aviso do placar pode).
- **Política de privacidade** publicada e sem contradições (o site hoje diz "nada é enviado" em lugares onde
  isso deixaria de valer). Lista dos códigos de terceiros com licença (já temos o `TERCEIROS.md`).
- O Afterplay foi banido de vez do hardcore por contornar uma suspensão: seguir as regras à risca e ser
  transparente (inclusive que o Índigo é feito com a ajuda do Claude).

## 3. Como vai funcionar por dentro

- **rcheevos** (MIT, compatível com a GPL-3.0), versão **v12.5.0** (14/09/2026), copiada em
  `src/third_party/rcheevos/` com o commit conferido, crédito no `TERCEIROS.md`. Ela já faz: identificar o jogo
  (hash), baixar e interpretar as conquistas, avaliar a cada quadro, enviar desbloqueios, placares e rich
  presence. O Índigo fornece HTTP, a leitura da memória, o relógio e as telas.
- **Módulo novo `src/app/conquistas.{h,cpp}`**: cria o `rc_client`, faz o login (`rc_client_begin_login_with_password`
  na primeira vez, `..._with_token` depois), carrega o jogo (`rc_client_begin_identify_and_load_game`), chama
  `rc_client_do_frame` a cada quadro emulado (também nos quadros acelerados) e `rc_client_idle` com o jogo
  pausado, e trata os eventos (`RC_CLIENT_EVENT_ACHIEVEMENT_TRIGGERED`, placares, indicadores, `..._RESET`).
- **HTTP:** a mesma linha da nuvem (`cloud.cpp` roda numa thread com `platform::http`). O `platform::http` hoje
  manda só o PIN: precisa aceitar User-Agent e `Content-Type` (o RetroAchievements usa POST de formulário em
  `https://retroachievements.org/dorequest.php`). Windows: WinHTTP (já existe). Android: `HttpURLConnection`
  (já existe). **Linux não tem HTTP no app** (a nuvem também não funciona lá): decidir entre a libcurl
  (licença compatível) ou deixar o Linux sem conquistas no começo.
- **Token:** guardado no aparelho junto das opções, fora do backup `.indigo` e, no Android, fora do backup do
  sistema (como o PIN da nuvem desde a 2.3). A senha nunca é guardada.
- **Save state:** o progresso das conquistas (`rc_client_serialize_progress`) vai junto no estado (no fim, como o
  N64 fez, para os estados antigos abrirem). Ao carregar estado em casual, `rc_client_deserialize_progress`.
- **Memória de cada console:** a interface `Core` (`src/core/core.h`) ganha uma função para o RetroAchievements
  ler a memória no endereço que ele usa (cada console tem um mapa próprio, definido em
  `rcheevos/src/rcheevos/consoleinfo.c`). Cada núcleo implementa o seu mapa, com teste.
- **Hash (identificação do jogo):** cartuchos pelo conteúdo da ROM já carregada (o rhash tem regras próprias:
  NES sem o cabeçalho iNES, SNES sem o cabeçalho de copiadora, N64 na ordem de bytes certa, DS, Lynx, 7800, PC
  Engine). Discos pelo leitor de CD do rhash ligado ao nosso `src/cdrom` (cue/bin, chd, gdi). Neo Geo e CPS
  como "Arcade" (o hash do arcade é pelo nome do .zip). Jogos dentro de .zip: hash do arquivo de dentro.

## 4. Consoles

Mapa de memória: quantas áreas o `consoleinfo.c` define (mais áreas = mais trabalho). Onda = ordem sugerida:
primeiro os núcleos mais validados e com mais conquistas no site.

| Console do Índigo | Console no RetroAchievements | Hash | Áreas | Onda |
|---|---|---|---|---|
| Game Boy / Super Game Boy | GAMEBOY (4) | arquivo inteiro | 18 | 1 |
| Game Boy Color | GAMEBOY_COLOR (6) | arquivo inteiro | 18 | 1 |
| Game Boy Advance | GAMEBOY_ADVANCE (5) | arquivo inteiro | 3 | 1 |
| NES | NINTENDO (7) | sem cabeçalho | 11 | 1 |
| SNES | SUPER_NINTENDO (3) | sem cabeçalho de copiadora | 3 | 1 |
| Mega Drive | MEGA_DRIVE (1) | arquivo inteiro | 2 | 1 |
| Master System / Game Gear / SG-1000 | MASTER_SYSTEM (11) / GAME_GEAR (15) / SG1000 (33) | arquivo inteiro | 2 / 2 / 4 | 1 |
| PC Engine / SuperGrafx | PC_ENGINE (8) | regra própria | 1 | 1 |
| Famicom Disk System | FAMICOM_DISK_SYSTEM (81) | regra do NES | 12 | 2 |
| 32X | SEGA_32X (10) | arquivo inteiro | 3 | 2 |
| Neo Geo Pocket / Color | NEOGEO_POCKET (14) | arquivo inteiro | 1 | 2 |
| WonderSwan / Color | WONDERSWAN (53) | arquivo inteiro | 2 | 2 |
| Atari 2600 / 7800 / Lynx / Jaguar | ATARI_2600 (25) / 7800 (51) / LYNX (13) / JAGUAR (17) | regras próprias | 1 / 7 / 7 / 1 | 2 |
| Virtual Boy, Pokémon Mini, MSX, ColecoVision, Vectrex, Supervision, Mega Duck | 28 / 24 / 29 / 44 / 46 / 63 / 69 | arquivo inteiro | 1 a 4 | 2 |
| Nintendo 64 | NINTENDO_64 (2) | regra própria | 3 | 3 |
| Nintendo DS | NINTENDO_DS (18) | regra própria | 3 | 3 |
| PlayStation | PLAYSTATION (12) | disco | 3 | 3 |
| Sega CD / Saturn | SEGA_CD (9) / SATURN (39) | disco | 3 / 2 | 3 |
| PC Engine CD | PC_ENGINE_CD (76) | disco | 4 | 3 |
| 3DO / PC-FX / Neo Geo CD / Dreamcast | 43 / 49 / 56 / 40 | disco | 1 / 3 / 2 / 1 | 3 |
| Neo Geo (MVS/AES), CPS1/CPS2 | ARCADE (27) | nome do .zip | mapa do arcade | 3 |
| Atari 5200, Intellivision, Game & Watch | 50 / 45 / 60 | a conferir | — / 10 / — | 4 |
| Game.com | (não existe no RetroAchievements) | — | — | fora |

Cuidado: as conquistas foram feitas e testadas em outros emuladores. Onde o núcleo do Índigo for impreciso, uma
conquista pode não disparar ou disparar na hora errada. Por isso a onda 1 são os núcleos com mais validação.

## 5. Etapas

**R0 · Base (casual, só com servidor falso)** — feita em 12/11/2026 (branch `retroachievements`), menos o HTTP do
app, que foi para a R1 junto com as telas:
- feito: rcheevos v12.5.0 no build (`indigo_rcheevos`, C ligado no CMake), `Core::raConsole/raRead`, mapa do
  Master System e do Game Gear (`SMS::raRead`), módulo `src/core/conquistas.{h,cpp}` (fila de pedidos, eventos,
  lista, progresso, relógio trocável) e o teste `tools/t_conquistas.cpp` com servidor falso na memória.
- `indigo-t_conquistas tests/roms` (rodar de `native/`): 41 verificações, 0 falhas no Linux, no Windows (MinGW,
  rodado no Windows) e com ASan/UBSan. As conquistas de teste disparam nos quadros 266 e 367, que o próprio teste
  calcula lendo a RAM pelo barramento do Z80.
- falta da R0: compilar no Android (só o CI da `native-pc` compila o APK; o rcheevos é C99 com pthread, sem
  dependência nova) e o `platform::http` com User-Agent e Content-Type (vai junto com a R1).

O que estava previsto:
- rcheevos no build do Windows, Linux e Android (o NDK compila C sem problema; conferir o `-Werror`).
- `platform::http` com cabeçalhos; módulo `conquistas`; login e token.
- **Servidor falso local** (como o `tools/cloudmock.mjs` da nuvem), com um jogo de teste e conquistas escritas
  por nós para uma ROM livre do repositório. Os testes nunca falam com o servidor de verdade.
- Aceite: com o servidor falso, a ROM de teste é identificada, uma conquista dispara no quadro certo, o
  desbloqueio sai no pedido certo, e salvar/carregar estado guarda o progresso.

**R1 · Onda 1 e telas** — código feito em 12/11/2026 (branch `retroachievements`); falta o aceite do João.
- feito, memória: `raConsole/raRead` no Game Boy/Color (e Mega Duck, mesmo mapa), GBA, NES, SNES (com a BW-RAM e a
  I-RAM do SA-1), Mega Drive, PC Engine/SuperGrafx e SG-1000, além do Master System/Game Gear da R0. Ajuda comum
  `raCopy` em `core.h`. Registradores de E/S dentro do mapa devolvem 0 (ler um registrador pode mexer no console,
  ex.: $2002 do NES). Game Boy Color: $D000 é sempre o banco 1 da WRAM e os bancos 2-7 ficam em $10000; a RAM do
  cartucho é linear ($A000 = banco 0, $16000 = bancos 1-15).
- **A conferir no aceite: Mega Drive.** A RAM vai com os bytes trocados de dois em dois (endereço XOR 1), como o
  Genesis Plus GX expõe; não achei a regra escrita pelo RetroAchievements, só indícios. Se as conquistas de Mega
  Drive não dispararem, é a primeira coisa a olhar (`MD::raByte` em `src/md/md.h`).
- feito, hash: o rhash do rcheevos (o mesmo do site). Teste confere NES sem o cabeçalho iNES, SNES e PC Engine sem o
  cabeçalho de copiadora, e os outros pelo arquivo inteiro.
- feito, HTTP: `platform::http` aceita `HttpOpcoes{agente, tipo}` (User-Agent e Content-Type); WinHTTP no Windows,
  `IndigoActivity.httpRequest` com dois parâmetros novos no Android. A nuvem dos saves continua igual.
- feito, rede: `Cliente::proximoPedido/entregar` (o rcheevos fica todo na linha principal) e
  `src/app/conquistas_app.{h,cpp}` com a thread de rede. A thread só fala com `https://retroachievements.org/`.
- feito, app: menu "Conquistas..." (no jogo e nos Ajustes): entrar (usuário e senha digitados no teclado; no
  celular abre o teclado do sistema), conta, lista do jogo com [ok] e progresso, sair. Avisos na tela (um por vez):
  conta, jogo aberto com "N de M conquistas (casual)", conquista ganha com os pontos, progresso, desafio, placares,
  jogo completo, sem conexão / conexão de volta. `quadro()` a cada quadro emulado (também os acelerados),
  `ocioso()` uma vez por segundo com o jogo pausado ou no menu, `reiniciou()` em todo reinício.
- feito, conta: `conquistas.txt` na pasta de configurações (usuário e token; a senha nunca é gravada e sai da
  memória assim que o pedido é feito). Fora do backup `.indigo` e fora do backup do Android (`backup_regras*.xml`).
- feito, progresso: arquivo `<estado>.ra` ao lado de cada estado (espaços 1-9 e o automático), para o formato dos
  estados não mudar. Estado sem `.ra` zera o progresso. No "continuar de onde parou" o progresso espera as conquistas
  do jogo terminarem de carregar.
- Linux: sem conquistas (o menu explica). CDs, N64, DS e os consoles das ondas 2 e 3: o menu diz que o console
  ainda não tem conquistas no Índigo.
- testes: `indigo-t_conquistas tests/roms` com 105 verificações, 0 falhas no Linux, no Windows (rodado no Windows)
  e com ASan/UBSan; bloco 62 "conquistas" no `validate.sh`. App compilado no Windows (MinGW) e no Linux;
  `t_app_uso` 121/0. Telas conferidas no app do Windows em 08/12 (página Conquistas, tela de entrar, digitar,
  apagar e voltar). **Não verificado:** o Android (só o CI da `native-pc` compila o APK) e o servidor de verdade
  (fica para o aceite com a conta do João). Sai na 2.9 (preparada em 08/12 na mesma branch).
- Aceite: o João joga, em casual e com a conta dele, um jogo de cada console da onda 1 e ganha pelo menos uma
  conquista de verdade.

**R2 · Onda 2** (cartuchos restantes). Mesmo aceite por console.

**R3 · Onda 3** (discos, N64, DS e arcade). O leitor de CD do rhash ligado ao `src/cdrom`; troca de disco com
`rc_client_begin_change_media`.

**R4 · Hardcore completo**
- Bloquear carregar estado (F8, Select + L, menu e o "continuar de onde parou"), aviso do modo ao abrir o jogo,
  reinício ao ligar o hardcore, `rc_client_can_pause` para limitar o pausar, desbloqueios guardados sem internet.
- Política de privacidade no site (o que vai para o RetroAchievements, onde fica o token) e os textos "nada é
  enviado" corrigidos.
- Aceite: testes do `t_app_uso` provando cada bloqueio; o João confere a lista de regras da seção 2.
- Depois de 21/04/2027: pedido de aprovação para a conta RAdmin.

**R5 · Versão do navegador (opcional, decisão do João).** Os núcleos da web são outros (JavaScript): exigiria o
rcheevos em WebAssembly, liberar `retroachievements.org` na CSP do site e rever os textos de privacidade.

## 6. Decisões do João

Em 12/11/2026 o João aprovou começar com as sugestões abaixo: `IndigoNexus`, Linux sem conquistas no começo,
onda 1 como está, a conta dele em casual para os testes de aceite, navegador depois, e a R0+R1 na 2.9.

1. Nome no User-Agent: `IndigoNexus` (sugestão, por ser único) ou outro.
2. Linux: libcurl agora, ou Linux sem conquistas no começo.
3. Começar pela onda 1 como está, ou outra ordem (por exemplo, consoles que você mais joga).
4. Conta do RetroAchievements para os testes de aceite: a sua (casual, enquanto o hardcore não for aprovado).
5. Versão do navegador: sim ou não.
6. Em que versão sai a R0+R1 (sugestão: 2.9 ou 3.0).
