// GC9A01 1.28" 240x240 ekran testi - ESP32-C3 SuperMini
// Kutuphane: "GFX Library for Arduino" (Moon On Our Nation) - Library Manager'dan kur
// Baglanti: SCL->GPIO4, SDA->GPIO6, DC->GPIO7, RST->GPIO5, CS bagli degil, VCC->3V3, GND->GND
#include <Arduino_GFX_Library.h>

#define PIN_SCK  4
#define PIN_MOSI 6
#define PIN_DC   7
#define PIN_RST  5
#define SPI_HIZ  20000000   // 20 MHz. Bozulma suruyorsa 10000000 (10 MHz), 4000000 (4 MHz) dene

Arduino_DataBus *bus = new Arduino_ESP32SPI(PIN_DC, GFX_NOT_DEFINED /*CS yok*/, PIN_SCK, PIN_MOSI, GFX_NOT_DEFINED /*MISO yok*/);
Arduino_GFX *gfx = new Arduino_GC9A01(bus, PIN_RST, 0 /*donme*/, true /*IPS: renkler ters gorunurse false yap*/);

void renk(const char* ad, uint16_t c) {
  gfx->fillScreen(c);
  Serial.println(ad);
  delay(1200);
}

void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.printf("Ekran testi basliyor, SPI %d Hz\n", (int)SPI_HIZ);
  if (!gfx->begin(SPI_HIZ)) {
    Serial.println("gfx->begin(SPI_HIZ) basarisiz");
  }
  gfx->fillScreen(0x0000);

  renk("KIRMIZI", gfx->color565(255, 0, 0));
  renk("YESIL",   gfx->color565(0, 255, 0));
  renk("MAVI",    gfx->color565(0, 0, 255));
  renk("BEYAZ",   gfx->color565(255, 255, 255));
  renk("SIYAH",   gfx->color565(0, 0, 0));

  // Cember ve capraz cizgiler: ekran tam mi, kayma var mi
  uint16_t w = gfx->color565(255, 255, 255);
  gfx->drawCircle(120, 120, 119, w);
  gfx->drawCircle(120, 120, 100, gfx->color565(59, 178, 115));
  gfx->drawFastHLine(0, 120, 240, w);
  gfx->drawFastVLine(120, 0, 240, w);

  gfx->setTextColor(w);
  gfx->setTextSize(4);
  gfx->setCursor(62, 100);
  gfx->print("TEST");
  gfx->setTextSize(2);
  gfx->setCursor(70, 140);
  gfx->print("92  105  14.2");
  Serial.println("Test bitti");
}

void loop() {}
