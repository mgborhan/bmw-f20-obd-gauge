// Acilis ekrani: "BMW" yazisi (yumusak belirir, kisa tutulur) + kadran min-max taramasi.
// Logo / grafik kullanilmaz, yalniz GFX kutuphanesinin kendi yazi tipi. Gerekli: ekran_gauge.h ONCE eklenmis olmali.
#pragma once

static bool animPlay() {                              // acilis ekrani, her zaman true doner
  const DspCol &acc = dspAcc();                       // secili vurgu rengi (turuncu/yesil)
  dspGfx->fillScreen(dspC565(K_BG));
  dspGfx->setTextSize(8);                             // yerlesik 5x7 yazi tipi: 8x -> her harf 48 px, "BMW" 144 px genis
  dspGfx->setTextWrap(false);
  const int STEPS = 12;
  for (int i = 1; i <= STEPS; i++) {                  // ~0,6 sn'de belirir
    dspGfx->setTextColor(dspC565(dspMixC(K_BG, acc, i * 255 / STEPS)));
    dspGfx->setCursor(48, 92);
    dspGfx->print("BMW");
    delay(50);
  }
  delay(1400);                                        // tam parlaklikta kisa bekleme
  return true;
}

// ---- kadran taramasi: min -> max -> min (alarm/soguk rengi yok, tema rengi) ----
static void animSweep(uint32_t totalMs = 2400) {
  dspSweepOn = true; dspTheme = TH_D; dspRepaintFlag = true;
  uint32_t t0 = millis();
  for (;;) {
    uint32_t e = millis() - t0; if (e >= totalMs) break;
    float p = (float)e / totalMs, tri = 1.f - fabsf(2.f * p - 1.f);
    tri = tri * tri * (3.f - 2.f * tri);                                      // yumusak giris-cikis
    int v = 40 + (int)(90.f * tri + 0.5f);
    dspLast = 0;                                                              // 100 ms siniri yok: mumkun oldugunca sik ciz (zamana gore deger: takilsa bile atlamadan akar)
    displayTick(true, v, true, v, false, 0);
    delay(1);
  }
  dspSweepOn = false; dspRepaintFlag = true;                                  // gercek degerlere gecis: her sey bastan, alarm durumu sifir
}
