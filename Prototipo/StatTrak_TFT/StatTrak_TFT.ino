// StatTrak - firmware para TFT SPI 2.4" 240x320 (GMT024-10 v2.1, ST7789)
// Visual fiel ao modulo StatTrak do CS2: 6 digitos fixos (000000-999999)
// em matriz de LEDs 5x7 com efeito odometro por digito.
// Contrato da serial: numero terminado em '\n' (9600 baud).
//
// Ligacao (Arduino Uno, SPI por hardware):
//   TFT Pino 1 GND -> GND
//   TFT Pino 2 VCC -> 3.3V (modulo sem regulador)
//   TFT Pino 3 SCK -> D13  (via divisor 1k/2k)
//   TFT Pino 4 SDA -> D11  (via divisor 1k/2k)
//   TFT Pino 5 RST -> D10  (via divisor 1k/2k)
//   TFT Pino 6 DC  -> D9   (via divisor 1k/2k)
//   TFT Pino 7 CS  -> D8   (via divisor 1k/2k)

#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>
#include <avr/pgmspace.h>

#define TFT_CS   8
#define TFT_DC   9
#define TFT_RST 10

Adafruit_ST7789 tft(TFT_CS, TFT_DC, TFT_RST);

// Cores RGB565 - paleta StatTrak CS2
#define PRETO            0x0000
#define LARANJA_ST       0xE300   // laranja StatTrak (~RGB 226, 97, 0)
#define LARANJA_LINHA    0x9240   // laranja escuro para moldura
#define LARANJA_FANTASMA 0x1840   // ponto LED apagado da matriz 5x7

const int LARGURA = 320;          // paisagem (rotacao 1)
const int ALTURA  = 240;

// Layout dos 6 digitos em matriz de LEDs 5x7 (cada LED: celula 8x8 px)
const int NUM_DIGITOS = 6;
const int LED_CELULA  = 8;        // 7x7 px de LED + 1 px de grade preta
const int DIG_W       = 5 * LED_CELULA;   // 40 px
const int DIG_H       = 7 * LED_CELULA;   // 56 px
const int DIG_GAP     = 6;                // espaco entre digitos
const int TOTAL_W     = NUM_DIGITOS * DIG_W + (NUM_DIGITOS - 1) * DIG_GAP; // 270 px
const int DIG_X0      = (LARGURA - TOTAL_W) / 2; // 25
const int DIG_Y0      = 104;

// Fonte 5x7 dos digitos 0-9 (5 colunas por digito, bit 0 = topo, bit 6 = base)
// O '0' tem 3 px topo, 3 px base, 5 px laterais e 3 px na diagonal (igual CS2)
const uint8_t FONTE_DIGITOS[10][5] PROGMEM = {
  {0x3E, 0x51, 0x49, 0x45, 0x3E}, // 0
  {0x00, 0x42, 0x7F, 0x40, 0x00}, // 1
  {0x42, 0x61, 0x51, 0x49, 0x46}, // 2
  {0x21, 0x41, 0x45, 0x4B, 0x31}, // 3
  {0x18, 0x14, 0x12, 0x7F, 0x10}, // 4
  {0x27, 0x45, 0x45, 0x45, 0x39}, // 5
  {0x3C, 0x4A, 0x49, 0x49, 0x30}, // 6
  {0x01, 0x71, 0x09, 0x05, 0x03}, // 7
  {0x36, 0x49, 0x49, 0x49, 0x36}, // 8
  {0x06, 0x49, 0x49, 0x29, 0x1E}  // 9
};

// Icone de caveira 16x16 (1-bit, desenhado em escala 2x = 32x32 px)
const uint16_t ICONE_CAVEIRA[16] PROGMEM = {
  0b0000111111110000,
  0b0011111111111100,
  0b0111111111111110,
  0b0111111111111110,
  0b1111111111111111,
  0b1110001111000111,
  0b1110001111000111,
  0b1110001111000111,
  0b1111111001111111,
  0b0111111001111110,
  0b0011111111111100,
  0b0001111111111000,
  0b0001011011011000,
  0b0001011011011000,
  0b0000111111110000,
  0b0000000000000000
};

char ultimoTexto[NUM_DIGITOS + 1] = "";
long ultimoValor = -1;

void desenharCaveira(int x0, int y0, int escala, uint16_t cor) {
  for (int row = 0; row < 16; row++) {
    uint16_t bits = pgm_read_word(&ICONE_CAVEIRA[row]);
    for (int col = 0; col < 16; col++) {
      if (bits & (1U << (15 - col))) {
        tft.fillRect(x0 + col * escala, y0 + row * escala, escala, escala, cor);
      }
    }
  }
}

void desenharMira(int cx, int cy, uint16_t cor) {
  tft.drawCircle(cx, cy, 11, cor);
  tft.drawCircle(cx, cy, 10, cor);
  tft.fillRect(cx - 15, cy - 1, 9, 3, cor);
  tft.fillRect(cx + 7,  cy - 1, 9, 3, cor);
  tft.fillRect(cx - 1, cy - 15, 3, 9, cor);
  tft.fillRect(cx - 1, cy + 7,  3, 9, cor);
  tft.fillRect(cx - 1, cy - 1,  3, 3, cor);
}

inline bool pixelDigito(char c, int col, int row) {
  if (c < '0' || c > '9' || col < 0 || col >= 5 || row < 0 || row >= 7) return false;
  uint8_t colBits = pgm_read_byte(&FONTE_DIGITOS[c - '0'][col]);
  return (colBits >> row) & 0x01;
}

// Desenha um digito na matriz de LEDs 5x7 com rolagem vertical (offset em pixels)
void desenharDigitoMatriz(int x0, int y0, char antigo, char novo, int offset) {
  int passo = DIG_H + LED_CELULA; // 56 + 8 = 64 px entre o digito antigo e o novo
  uint16_t linha[DIG_W];

  tft.startWrite();
  tft.setAddrWindow(x0, y0, DIG_W, DIG_H);

  for (int py = 0; py < DIG_H; py++) {
    bool bordaY = ((py % LED_CELULA) == (LED_CELULA - 1));

    int vyAntigo = py + offset;
    int vyNovo   = (offset >= 0) ? (py + offset - passo) : (py + offset + passo);

    int rowAntigo = (vyAntigo >= 0 && vyAntigo < DIG_H) ? (vyAntigo / LED_CELULA) : -1;
    int rowNovo   = (vyNovo   >= 0 && vyNovo   < DIG_H) ? (vyNovo   / LED_CELULA) : -1;

    for (int col = 0; col < 5; col++) {
      bool aceso = false;
      if (rowAntigo >= 0) aceso = pixelDigito(antigo, col, rowAntigo);
      else if (rowNovo >= 0) aceso = pixelDigito(novo, col, rowNovo);

      uint16_t corLed = bordaY ? PRETO : (aceso ? LARANJA_ST : LARANJA_FANTASMA);
      int base = col * LED_CELULA;
      for (int dx = 0; dx < LED_CELULA - 1; dx++) {
        linha[base + dx] = corLed;
      }
      linha[base + LED_CELULA - 1] = PRETO; // grade fina preta entre colunas de LEDs
    }
    tft.writePixels(linha, DIG_W);
  }

  tft.endWrite();
}

void desenharFundo() {
  tft.fillScreen(PRETO);

  // Titulo "KILLS" centralizado
  tft.setTextColor(LARANJA_ST);
  tft.setTextSize(4);
  const char *titulo = "KILLS";
  int w = strlen(titulo) * 6 * 4;
  int tx = (LARGURA - w) / 2;
  tft.setCursor(tx, 24);
  tft.print(titulo);

  // Icones ao lado do titulo
  desenharCaveira(tx - 46, 24, 2, LARANJA_ST);
  desenharMira(tx + w + 28, 39, LARANJA_ST);

  // Moldura estilo visor StatTrak ao redor dos 6 digitos
  int mx = DIG_X0 - 12;
  int my = DIG_Y0 - 12;
  int mw = TOTAL_W + 24;
  int mh = DIG_H + 24;
  tft.drawRoundRect(mx,     my,     mw,     mh,     8, LARANJA_LINHA);
  tft.drawRoundRect(mx + 1, my + 1, mw - 2, mh - 2, 7, LARANJA_LINHA);

  // Rodape
  tft.setTextColor(LARANJA_ST);
  tft.setTextSize(2);
  const char *rodape = "StatTrak CS2";
  w = strlen(rodape) * 6 * 2;
  tft.setCursor((LARGURA - w) / 2, ALTURA - 30);
  tft.print(rodape);
}

void mostrarKills(long kills) {
  if (kills < 0) kills = 0;
  if (kills > 999999L) kills = 999999L;

  char novoTexto[NUM_DIGITOS + 1];
  snprintf(novoTexto, sizeof(novoTexto), "%06ld", kills);

  if (strcmp(novoTexto, ultimoTexto) == 0) return;

  if (ultimoValor < 0) {
    // Primeira escrita (boot): desenha os 6 digitos direto
    for (int i = 0; i < NUM_DIGITOS; i++) {
      desenharDigitoMatriz(DIG_X0 + i * (DIG_W + DIG_GAP), DIG_Y0, novoTexto[i], novoTexto[i], 0);
    }
  } else {
    // Anima SOMENTE os digitos que mudaram
    int dir = (kills >= ultimoValor) ? 1 : -1;
    int passo = DIG_H + LED_CELULA; // 64 px
    int frames = 8;                 // 8 px por frame
    for (int f = 1; f <= frames; f++) {
      int off = (dir * passo * f) / frames;
      for (int i = 0; i < NUM_DIGITOS; i++) {
        if (novoTexto[i] != ultimoTexto[i]) {
          desenharDigitoMatriz(DIG_X0 + i * (DIG_W + DIG_GAP), DIG_Y0, ultimoTexto[i], novoTexto[i], off);
        }
      }
    }
  }

  strcpy(ultimoTexto, novoTexto);
  ultimoValor = kills;
}

void setup() {
  Serial.begin(9600);

  tft.init(240, 320);
  tft.setSPISpeed(2000000);
  tft.invertDisplay(false);
  tft.setRotation(1);   // paisagem; use 3 se a tela ficar de cabeca para baixo

  tft.enableDisplay(false);
  desenharFundo();
  mostrarKills(0);
  tft.enableDisplay(true);
}

void loop() {
  if (Serial.available() > 0) {
    String linha = Serial.readStringUntil('\n');
    linha.trim();
    if (linha.length() > 0) {
      mostrarKills(linha.toInt());
    }
  }
}
