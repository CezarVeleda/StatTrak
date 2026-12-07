# StatTrak Arduino — CS2 Kill Counter

Decoração ativa de setup: um Arduino Uno + LCD 1602 mostrando o total de kills
da conta de CS2, atualizado em tempo real durante a partida. Hoje é um
protótipo (trabalho da cadeira de Sistemas Embarcados); a pasta `Comercial/`
está reservada pra quando pensarmos em vender isso pronto.

Pasta do protótipo: `Prototipo/` (`total_kills.py`, `test_total_kills.py`,
`sketch_sep30a/`, `StatTrak_TFT/`, `chave.txt`, `state.json`, `.gitignore`).

## 1. O que já existe

### Hardware novo: TFT 2.4" (desde 29/11/2026 — montado e funcionando)
- O LCD 1602 foi trocado por uma TFT SPI 2.4" 240x320 **GMT024-10 v2.1**
  (7 pinos: 1 GND, 2 VCC, 3 SCK, 4 SDA, 5 RST, 6 DC, 7 CS; sem pino de
  backlight e sem regulador 3.3V no verso). Mesmo Arduino Uno.
- Firmware: `StatTrak_TFT/StatTrak_TFT.ino` (Adafruit GFX + Adafruit ST7789).
  Mantém **o mesmo contrato da serial** (número + `\n`, 9600 baud), então o
  `total_kills.py` não muda.
- Ligação (SPI por hardware): SCK→D13, SDA (MOSI)→D11, RST→D10, DC→D9,
  CS→D8. VCC ligado no **3.3V** do Uno (módulo sem regulador).
- O Uno é 5V e a tela é 3.3V: cada um dos 5 sinais passa por um divisor
  1kΩ (série) / 2kΩ (pro GND). SPI configurado em 2 MHz por confiabilidade
  com os divisores em protoboard.
- ✅ Confirmado no hardware real: controlador **ST7789**, `INVERTER_CORES 0`
  (cores normais sem inversão), compilado e enviado via `arduino-cli`.
- ✅ Testado em partida real (06/12/2026): 6 dígitos em matriz de LEDs 5x7
  com animação de odômetro, gravado em vídeo.
- ⚠️ Tela branca recorrente (06/12/2026): a tela só é inicializada no boot,
  então qualquer mau contato (o GND foi o culpado uma vez) deixa ela branca
  até um reset. Ver seção 2.

### Hardware / firmware antigo (LCD 1602)
- Arduino Uno + LCD 1602 (`LiquidCrystal`), ligado via serial USB, 9600 baud.
- `sketch_sep30a.ino`: le uma linha de texto terminada em `\n`, converte pra
  numero e mostra na linha de baixo do LCD, limpando a linha inteira antes de
  cada escrita. Contrato simples e estável — não precisou ser alterado em
  nenhum momento.

### Software (`total_kills.py`)
Problema original: a API da Steam (`ISteamUserStats/GetUserStatsForGame`,
stat `total_kills`) só reflete o total depois que a partida termina e a Steam
sincroniza — minutos de atraso. Um script que só consulta a Steam a cada 60s
deixava o LCD "parado" durante toda a partida.

Solução: modo híbrido usando o **Game State Integration (GSI)** do próprio
CS2, que manda o estado da partida (incluindo kills ao vivo) via POST HTTP
pra um endereço local configurável.

Arquitetura:
- **Servidor HTTP** (`http.server.ThreadingHTTPServer`) rodando numa thread
  separada, escutando `127.0.0.1:3000`, recebendo os POSTs do GSI.
- **Loop de consulta a Steam** na thread principal, a cada 60s, como no
  script original.
- Um `threading.Lock` protege o estado compartilhado entre as duas threads
  (classe `Contexto`).
- `display = total_steam + pendentes`, onde `pendentes` é quanto o GSI já
  viu de kill que a Steam ainda não confirmou.
  - A cada kill via GSI: `pendentes += delta de kills` (ou reseta se for
    partida nova, kills caiu).
  - Quando a Steam sincroniza: `pendentes -= quanto a Steam subiu` (nunca
    soma por cima — por isso não há dupla contagem; validado com teste
    automatizado e também ao vivo).
  - `MODOS_CONTADOS` (hoje só `"competitive"`) filtra quais modos entram em
    `pendentes`. Cada payload de GSI loga o `map.mode` observado, pra dar
    pra ajustar essa constante quando outros modos (ex. Premier) aparecerem
    com nomes diferentes.
- **Timeout de segurança**: se a partida terminar (`map.mode` passa de
  preenchido pra `None`, segundo o próprio GSI) e a Steam não sincronizar em
  30 minutos, os pendentes são zerados (cobre modos que a Steam nunca conta).
  - Essa lógica já passou por um bug real: a primeira versão usava um
    relógio que começava a contar na inicialização do script, não no fim da
    partida — então qualquer partida real com mais de 45 min disparava o
    timeout **no meio do jogo** e zerava kills de verdade (aconteceu ao
    vivo no primeiro teste: 21 pendentes foram zerados errado às 21:36).
    Corrigido pra usar a transição real de `map.mode` como gatilho.
  - A janela em si também foi calibrada ao vivo: comecei com 10 minutos
    (medindo a partir do fim real da partida, já com a correção acima) e,
    num teste real, a Steam demorou mais que isso pra sincronizar — os
    pendentes zeraram de novo (sem bug, só estimativa curta). Subida pra
    **30 minutos**. Mesmo quando zera "cedo demais", o estrago é cosmético:
    quando a Steam sincronizar, ela manda o total final direto, que
    sobrescreve o zeramento sem depender de `pendentes` — o LCD só fica
    "atrasado" por mais alguns minutos, nunca errado pra sempre.
- **Persistência**: `state.json` grava `total_steam`, `pendentes`,
  `ultimo_kills_partida` e o instante da última kill, de forma atômica
  (escreve num `.tmp` e substitui — não corrompe o arquivo se a luz cair no
  meio da escrita). Salvo a cada evento (kill ou heartbeat de 60s), então o
  máximo que se perde num apagão é o intervalo entre o último evento e o
  corte de energia.
- **Resiliência a rede**: se a consulta à Steam falhar, o script não
  quebra — só loga e tenta de novo no próximo ciclo. O GSI roda 100% local,
  então kills continuam sendo contados em tempo real mesmo sem internet. O
  timeout de 30 min só é avaliado quando uma consulta à Steam *tem sucesso*,
  então uma queda de internet sozinha nunca zera pendentes por engano.
- **Segurança**: chave da API em `chave.txt` (fora do controle de versão via
  `.gitignore`, junto com `state.json`); a URL completa da Steam (que contém
  a chave) nunca é logada, nem em erro.
- **Arduino desconectado (desde 06/12/2026)**: o estado é salvo *antes* de
  escrever na serial. Se o cabo sair, a escrita falha, o script só loga e
  continua contando; uma thread tenta reabrir a porta a cada 5 s e, quando o
  Arduino volta, reenvia o valor atual. Antes disso, tirar o cabo no meio da
  partida fazia a escrita falhar antes do salvamento e todos os kills
  seguintes se perdiam (5 de 19 contados na partida do vídeo).
- **Logs para investigação**: o log também vai pra `stattrak.log`, com uma
  linha por mudança de modo/fase/round/kills do GSI; os payloads crus ficam
  em `gsi_payloads.jsonl` (contém o SteamID, por isso está no `.gitignore`).
- **Modo `--simular`**: dispara POSTs de GSI falsos pro próprio servidor
  (sem precisar abrir o jogo nem ter o Arduino conectado) pra testar a
  lógica de pendentes rapidamente. Atenção: ele grava no `state.json` real.
- **Testes automatizados**: `test_total_kills.py`, 21 testes (`unittest`,
  sem dependência externa) cobrindo soma de kills, partida nova, kills de
  aquecimento, redução ao sincronizar com a Steam (sem dupla contagem), o
  timeout baseado em `map.mode` (incluindo um teste de regressão especifico
  pro bug dos 45 min: simula 50 min de partida ativa e garante que não
  zera), persistência em disco, e o cabo do Arduino sendo tirado no meio da
  partida (regressão: falha no código antigo).

## 2. Testado até agora

- ✅ `--simular`: sequência de kills + partida nova, valores corretos.
- ✅ 21/21 testes automatizados passando.
- ✅ Partida acompanhada evento a evento (06/12/2026, competitive, 18
  rounds, cabo do Arduino fora de propósito): 1 kill no aquecimento + 13 na
  partida; kills de aliados assistidos e as 10 assistências ignorados;
  nenhum kill perdido sem o Arduino; Steam sincronizou ~5 min depois do fim
  (3655 → 3669) e os pendentes zeraram sem dupla contagem.
- ✅ Partida real (competitive): kills contados em tempo real via GSI, LCD
  acompanhando (`pendentes` subindo de 1 até 21 ao longo da partida).
- ✅ `map.mode=competitive` confirmado como valor real reportado pelo GSI
  nesse modo.
- ⚠️ Glitch de LCD já apareceu em três ocasiões num teste real:
  1. Número corrompido numa única escrita (`2927000000000`) — se
     autocorrigiu sozinho no próximo envio.
  2. O mesmo tipo de corrupção, de novo numa escrita isolada.
  3. Mais grave: a linha "KILLS" (escrita só uma vez no boot, nunca mais
     tocada pelo código) também corrompeu — virou quadrados/`?`/`/`
     mudando pela tela, confirmando que não é a serial, é o próprio LCD.
  Em todas as vezes o log confirmou que o Python mandou só escritas limpas
  (nunca duplicada/concatenada) — não é bug de lógica.
  - **Teste decisivo (2x)**: desconectar/reconectar o USB resolveu uma vez;
    numa recorrência posterior, apertar o **botão físico de reset do Uno**
    (sem tocar em nenhum fio) também resolveu, e o script Python nem
    percebeu — a porta serial não cai com o reset, só o firmware reinicia,
    e o próximo heartbeat de 60s já reenviou o valor certo sozinho. Dois
    resets independentes, dois tipos diferentes (power-cycle via USB e
    reset de firmware), nenhum envolvendo mexer em fio, e os dois
    resolveram. Isso é evidência razoavelmente forte de que **não é fio
    solto** — é corrupção de estado no controlador do LCD (ou ruído
    pontual) que qualquer reset limpa, não um defeito físico persistente.
    **Solução prática enquanto estiver em protoboard**: resetar (USB ou
    botão de reset) quando acontecer — o botão é mais rápido.
  - **Padrão de quando acontece (atualizado)**: as 4 ocorrências da primeira
    sessão de teste foram todas durante partida ativa, o que sugeriu
    inicialmente correlação com "PC sob carga". Essa teoria enfraqueceu
    numa segunda partida de teste (mais kills, mais duração, mesmo uso
    ativo do PC) que passou **inteira sem nenhum glitch**. O que não
    enfraqueceu: o restart proposital do script (que reinicia o Arduino via
    DTR) feito no meio dessa segunda partida foi seguido de mais de 1h sem
    nenhuma ocorrência. Conclusão honesta por enquanto: parece ser um
    evento elétrico raro e intermitente, não determinístico nem ligado de
    forma confiável a "tempo parado" ou "jogo ativo" — só sabemos que reset
    sempre resolve quando acontece, e depois de um reset pode ficar limpo
    por bastante tempo. Precisa de mais sessões de dados pra identificar um
    gatilho de verdade (ou aceitar que é só ruído aleatório de protoboard e
    resolver com solda na versão comercial).
  - Pra versão comercial, isso não pode depender do usuário final
    perceber e replugar manualmente — vale considerar: reset por hardware
    automático (watchdog), conexões soldadas em vez de jumper/protoboard
    (elimina a causa mais provável de contato intermitente), e/ou um
    reset periódico preventivo do LCD pelo firmware.
- ✅ Bug do timeout de 45 min encontrado e corrigido ao vivo durante o
  próprio teste (zerou pendentes reais no meio de uma partida); corrigido,
  coberto por teste de regressão, e os 21 pendentes perdidos foram
  restaurados manualmente no `state.json`.
- ⏳ **Em andamento**: aguardando a Steam sincronizar o total real dessa
  partida de teste, pra confirmar ao vivo que `pendentes` zera sozinho sem
  dupla contagem (matemática já validada por teste automatizado, falta
  confirmação ao vivo).

## 3. Testes manuais ainda pendentes

- ✅ Testado: **Premier** reporta `map.mode=competitive` igual ao
  competitive normal — já cai em `MODOS_CONTADOS` sem precisar de ajuste.
- ✅ **Kills de aquecimento: a Steam CONTA** (revisado em 06/12/2026). Em
  30/09 foi criado um filtro por `map.phase == "warmup"` partindo do
  princípio de que a Steam não contava esses kills — suposição errada. Duas
  partidas mostraram o contrário: +20 na Steam com 19 kills + 1 de
  aquecimento, e +14 com 13 + 1. O filtro fazia o display ficar abaixo do
  total certo durante a partida (a Steam corrigia na sincronização).
  Filtro removido; os 621 payloads reais da 2ª partida, reprocessados com a
  lógica nova, dão exatamente o total da Steam (3669). Coberto por
  `test_kill_de_aquecimento_conta` e
  `test_partida_real_de_06_12_aquecimento_mais_partida`. Quando o
  aquecimento acaba o GSI zera o contador, e a regra "kills caiu = partida
  nova" já trata isso sem código extra.
  - **Decisão de produto em aberto**: jogadores consideram kills de
    aquecimento sem valor (dá pra matar AFK na base várias vezes). Mas o
    display é ancorado no `total_kills` da Steam, que inclui esses kills, e
    o histórico de aquecimento de antes da instalação é desconhecido — então
    não dá pra mostrar um total "limpo" exato. Hoje o display espelha o
    número oficial da Steam (sempre consistente, nunca "salta" na
    sincronização).
- Testar se a Steam soma no `total_kills` kills de **Casual, Deathmatch e
  Wingman**. Hoje só `competitive` entra nos pendentes; se a Steam somar
  outros modos, o display fica abaixo nessas partidas e se corrige na
  sincronização. Mesmo método: jogar uma partida e comparar com o
  `stattrak.log`.
- ✅ Testado: reiniciar o script de propósito **no meio de uma partida
  real** (com o jogador morto, aguardando round acabar). Voltou com o
  valor exato de antes (steam + pendentes), sem perder nem duplicar kill.
- Confirmar que o `.cfg` do GSI sobrevive a uma atualização do CS2 (Valve
  às vezes reseta arquivos de usuário em `game/csgo/cfg` em updates
  grandes — se sumir, só recriar o arquivo).

## 4. Buracos de robustez conhecidos (não corrigidos ainda, documentados)

- Se a porta 3000 já estiver em uso (ex. rodar o script duas vezes), o
  servidor GSI quebra com traceback cru em vez de mensagem amigável.
- Se `chave.txt` não existir, mesma coisa: traceback cru em vez de aviso
  claro apontando o caminho esperado.
- Nenhum dos dois corrompe dados — só não é uma experiência "plug and
  play" ainda.

## 5. Próximos passos (retomar depois)

- **Tela branca na TFT**: aconteceu várias vezes em 06/12 depois de mexer
  na protoboard (mau contato; GND confirmado uma vez). Opções: reinicializar
  a tela periodicamente pelo firmware, watchdog, e principalmente soldar.
- **Material da faculdade (06/12/2026)**: vídeo de apresentação editado
  (`Videos/StatTrak - completo.mp4`, 10min27s) e PDF
  `StatTrak - Apresentacao do Projeto.pdf` na raiz do projeto, com bugs,
  testes e a proposta da versão com ESP32-C3 Super Mini.
- **Buracos de robustez** (seção 4): mensagens amigáveis pra porta 3000
  ocupada e `chave.txt` faltando — pequeno, rápido, ainda não feito.
- **Decisão de plataforma pra versão comercial**: Cezar levantou que vender
  "um Uno numa case plástica" é má ideia — parece amador/barato demais pra
  um produto de decoração. Precisa decidir com calma qual vai ser a
  plataforma de verdade antes de avançar no comercial: manter Uno+LCD1602
  só que bem acabado (solda, PCB simples, case decente), migrar pra ESP32
  (já citado no roadmap abaixo — elimina a dependência do PC, mais
  "produto" de verdade), trocar o LCD1602 por um OLED (visual mais premium),
  etc. Essa decisão de hardware/industrial design deveria vir antes de
  detalhar o resto do roadmap comercial, já que muda bastante o que faz
  sentido construir a seguir.

## 6. Roadmap para virar produto comercial

Nada disso é urgente pro trabalho da faculdade — é o que precisaria mudar
pra vender como produto:

- **Chave de API e SteamID por cliente**: hoje são fixos no código (chave
  pessoal do Cezar, SteamID hardcoded). Pra vender, cada cliente precisa da
  própria chave/conta, o que exige ou (a) um assistente de configuração
  pedindo pro cliente gerar a própria chave da Steam, ou (b) um backend
  próprio fazendo a consulta com uma chave da empresa (mais infra, mais
  custo, e atenção aos termos de uso da Steam Web API).
- **Distribuição**: hoje é um script Python que precisa de Python instalado
  e ser rodado manualmente no terminal. Pra um produto, isso vira um
  executável standalone (ex. PyInstaller) ou, melhor ainda, a lógica migra
  pra dentro do próprio microcontrolador (ex. trocar o Uno por um ESP32 com
  WiFi, eliminando a dependência de um PC ligado rodando o script —
  provavelmente o caminho certo pra um produto de decoração de verdade, mas
  é um redesenho de hardware maior).
- **Auto-start**: hoje não inicia sozinho com o Windows; precisa decisão
  (serviço, tarefa agendada, ou eliminar a dependência do PC como no item
  acima).
- **Setup amigável**: detectar a porta COM do Arduino e o caminho de
  instalação do CS2 automaticamente, em vez de assumir valores padrão;
  mensagens de erro amigáveis em vez de tracebacks (ver seção 4).
- **Escala**: se vários clientes passarem a consultar a API da Steam
  regularmente, vale olhar limites de taxa e termos de uso da Valve.
- **Produto físico**: case/gabinete pro Arduino+LCD — fora do escopo do
  software, mas é um workstream paralelo a planejar.
