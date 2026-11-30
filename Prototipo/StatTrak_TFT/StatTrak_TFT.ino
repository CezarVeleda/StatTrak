// StatTrak - firmware para TFT SPI 2.4" 240x320 (GMT024-10)
// Mesmo contrato do sketch antigo: recebe pela serial (9600 baud) um numero
// terminado em '\n' e mostra na tela. O total_kills.py NAO precisa mudar.
//
// Ligacao (Arduino Uno, SPI por hardware):
//   TFT 1 GND -> GND
//   TFT 2 VCC -> 3.3V (ou 5V se o modulo tiver regulador, ver tutorial)
//   TFT 3 SCK -> D13  (via divisor 1k/2k)
//   TFT 4 SDA -> D11  (via divisor 1k/2k)
//   TFT 5 RST -> D8   (via divisor 1k/2k)
//   TFT 6 DC  -> D9   (via divisor 1k/2k)
//   TFT 7 CS  -> D10  (via divisor 1k/2k)

#include <SPI.h>
#include <Adafruit_GFX.h>

// Qual chip controla a tela. Telas 2.4" de 7 pinos costumam ser ST7789.
// Se a tela ficar branca/preta e nada aparecer, troque para 0 (ILI9341).
#define USAR_ST7789 1

// Se as cores sairem "negativas" (fundo branco em vez de preto), troque para 0.
#define INVERTER_CORES 1

#if USAR_ST7789
  #include <Adafruit_ST7789.h>
#else
  #include <Adafruit_ILI9341.h>
#endif

#define TFT_CS  10
#define TFT_DC   9
#define TFT_RST  8

#if USAR_ST7789
Adafruit_ST7789 tft(TFT_CS, TFT_DC, TFT_RST);
#else
Adafruit_ILI9341 tft(TFT_CS, TFT_DC, TFT_RST);
#endif

// Cores no formato RGB565
#define PRETO    0x0000
#define BRANCO   0xFFFF
#define LARANJA  0xFD20
#define CINZA    0x7BEF
#define VERMELHO 0xF800
#define VERDE    0x07E0
#define AZUL     0x001F

const int LARGURA = 320;   // em modo paisagem (rotacao 1)
const int ALTURA  = 240;

// Area onde o numero e desenhado (apagada antes de cada escrita)
const int NUM_Y = 100;
const int NUM_H = 70;

void testeDeCores() {
  // Ajuda a conferir a ligacao: deve aparecer VERMELHO, VERDE, AZUL nessa ordem
  tft.fillScreen(VERMELHO); delay(400);
  tft.fillScreen(VERDE);    delay(400);
  tft.fillScreen(AZUL);     delay(400);
}

void desenharFundo() {
  tft.fillScreen(PRETO);

  tft.setTextColor(LARANJA);
  tft.setTextSize(4);                       // cada letra: 24x32 px
  const char *titulo = "KILLS";
  int w = strlen(titulo) * 6 * 4;
  tft.setCursor((LARGURA - w) / 2, 30);
  tft.print(titulo);

  tft.drawFastHLine(30, 78, LARGURA - 60, LARANJA);

  tft.setTextColor(CINZA);
  tft.setTextSize(2);
  const char *rodape = "StatTrak CS2";
  w = strlen(rodape) * 6 * 2;
  tft.setCursor((LARGURA - w) / 2, ALTURA - 30);
  tft.print(rodape);
}

void mostrarKills(long kills) {
  char texto[12];
  ltoa(kills, texto, 10);
  int digitos = strlen(texto);

  // Ate 7 digitos cabe no tamanho 7 (42 px por letra); acima disso, diminui
  int tamanho = (digitos <= 7) ? 7 : 4;
  int w = digitos * 6 * tamanho;
  int h = 8 * tamanho;

  tft.fillRect(0, NUM_Y, LARGURA, NUM_H, PRETO);   // apaga o numero antigo
  tft.setTextColor(BRANCO);
  tft.setTextSize(tamanho);
  tft.setCursor((LARGURA - w) / 2, NUM_Y + (NUM_H - h) / 2);
  tft.print(texto);
}

void setup() {
  Serial.begin(9600);

#if USAR_ST7789
  tft.init(240, 320);
#else
  tft.begin();
#endif
  // 4 MHz: mais lento que o maximo, mas mais confiavel com divisores de
  // tensao e fios de protoboard. Para um contador, a velocidade nao importa.
  tft.setSPISpeed(4000000);
#if USAR_ST7789
  tft.invertDisplay(INVERTER_CORES);   // ILI9341 nao precisa disso
#endif
  tft.setRotation(1);   // paisagem; use 3 se a tela ficar de cabeca para baixo

  testeDeCores();
  desenharFundo();
  mostrarKills(0);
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
