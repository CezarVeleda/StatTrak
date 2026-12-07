# StatTrak Arduino — Contador de Kills do CS2 em Tempo Real

Decoração ativa de setup: um **Arduino Uno** ligado a uma tela **TFT SPI 2.4" (240×320)** exibindo o total de kills da sua conta de Counter-Strike 2, atualizado em tempo real durante a partida.

---

## Como funciona

```text
  CS2 (GSI local HTTP :3000) ──┐
                               ├──► total_kills.py ──► USB Serial (9600 baud) ──► Arduino Uno ──► TFT 2.4"
  Steam Web API (a cada 60s) ──┘
```

1. **Steam Web API (`ISteamUserStats/GetUserStatsForGame`)**: fornece o total histórico oficial (`total_kills`), consultado a cada 60 segundos. Como a Steam demora minutos após o fim da partida para sincronizar, sozinha ela deixaria o display parado durante o jogo.
2. **Game State Integration (GSI) do CS2**: o próprio jogo envia POSTs HTTP locais para `127.0.0.1:3000` com as kills da partida ao vivo. O `total_kills.py` soma essas kills pendentes ao total da Steam (incluindo os do aquecimento, que a Steam também conta, e evitando dupla contagem quando a Steam sincroniza) e salva o estado de forma atômica em `state.json`.
3. **Arduino Uno (`StatTrak_TFT.ino`)**: recebe pela serial um número terminado em `\n` (9600 baud) e desenha o contador na tela TFT.

---

## Hardware utilizado

- **Microcontrolador**: Arduino Uno (lógica 5V)
- **Display**: TFT SPI 2.4" 240×320 **GMT024-10 v2.1** — controlador **ST7789**, 7 pinos, sem pino de backlight separado e sem regulador 3.3V no verso
- **Divisores de tensão** (para baixar os 5 sinais digitais do Uno de 5V para ~3.3V):
  - **5× resistores de 1kΩ** (marrom – preto – vermelho)
  - **5× resistores de 2kΩ** (vermelho – preto – vermelho)
- **Protoboard e jumpers**

### Ligações (Arduino Uno → TFT GMT024-10 v2.1)

| Pino da tela | Nome | Pino do Uno | Divisor 1kΩ / 2kΩ? |
|---|---|---|---|
| **Pino 1** | GND | GND | Não (direto) |
| **Pino 2** | VCC | **3.3V** ⚠️ (nunca 5V) | Não (direto) |
| **Pino 3** | SCK | D13 | Sim |
| **Pino 4** | SDA | D11 | Sim |
| **Pino 5** | RST | D10 | Sim |
| **Pino 6** | DC  | D9  | Sim |
| **Pino 7** | CS  | D8  | Sim |

Cada um dos 5 sinais digitais usa o mesmo divisor de tensão:

```text
                        5V                 3.3V
  Pino Digital do Uno ───────[ 1kΩ ]────┬───────► Pino da Tela
                                        │
                                      [2kΩ]
                                        │
                                       GND
```

```text
  ARDUINO UNO                                     TELA TFT (240x320)
 ┌───────────┐                                   ┌──────────────────┐
 │       GND ├─────────────────────────┬─────────┤ Pino 1  GND      │
 │      3.3V ├─────────────────────────┼─────────┤ Pino 2  VCC ⚠️   │
 │       D13 ├────[ 1kΩ ]────┬─────────┼─────────┤ Pino 3  SCK      │
 │           │             [2kΩ]       │         │                  │
 │       D11 ├────[ 1kΩ ]────┼────┬────┼─────────┤ Pino 4  SDA      │
 │           │               │  [2kΩ]  │         │                  │
 │       D10 ├────[ 1kΩ ]────┼────┼──┬─┼─────────┤ Pino 5  RST      │
 │           │               │    │[2kΩ]         │                  │
 │        D9 ├────[ 1kΩ ]────┼────┼──┼─┼───┬─────┤ Pino 6  DC       │
 │           │               │    │  │ │ [2kΩ]   │                  │
 │        D8 ├────[ 1kΩ ]────┼────┼──┼─┼───┼──┬──┤ Pino 7  CS       │
 └───────────┘               │    │  │ │   │  │  └──────────────────┘
                             │    │  │ │   │[2kΩ]
                             ▼    ▼  ▼ │   ▼  ▼
                            GND  GND GND  GND GND
```

---

## Software e ferramentas

### Firmware (Arduino via `arduino-cli`)

Bibliotecas instaladas:
- `Adafruit GFX Library`
- `Adafruit ST7735 and ST7789 Library` (usada no firmware atual)
- `Adafruit ILI9341` (plano B caso outro módulo use ILI9341)

Compilar e enviar para o Uno (exemplo na `COM3`):

```powershell
arduino-cli compile -b arduino:avr:uno Prototipo\StatTrak_TFT
arduino-cli upload -p COM3 -b arduino:avr:uno Prototipo\StatTrak_TFT
```

Configurações confirmadas em [StatTrak_TFT.ino](Prototipo/StatTrak_TFT/StatTrak_TFT.ino):
- `USAR_ST7789 1`
- `INVERTER_CORES 0`
- SPI por hardware em **2 MHz** (`tft.setSPISpeed(2000000)`)

### Script Python (`Prototipo/total_kills.py`)

Pré-requisitos:
- Python 3 + `pyserial` e `requests`
- Chave da Steam Web API salva em `Prototipo/chave.txt` (ignorado pelo Git)
- Arquivo `.cfg` do Game State Integration configurado no CS2 apontando para `http://127.0.0.1:3000`

Executar normalmente:

```powershell
python Prototipo\total_kills.py
```

Simular kills sem abrir o CS2:

```powershell
python Prototipo\total_kills.py --simular
```

Rodar os testes automatizados (21 testes `unittest`):

```powershell
python -m unittest discover -s Prototipo
```

---

## Estrutura do repositório

- `Prototipo/StatTrak_TFT/` — firmware atual para a tela TFT 2.4" (ST7789)
- `Prototipo/sketch_sep30a/` — firmware antigo do LCD 1602 (legado)
- `Prototipo/total_kills.py` — integrador Steam API + CS2 GSI + envio serial
- `Prototipo/test_total_kills.py` — testes unitários da lógica de contagem e persistência
- `PROJETO.md` — diário técnico, histórico de bugs e roadmap para versão comercial
- `Comercial/` — reservado para a futura versão comercial do produto
