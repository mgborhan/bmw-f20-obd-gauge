#pragma once
// GC9A01 1.28" 240x240 yuvarlak ekran gostergesi (kenar yumusatmali / anti-aliased) - TEMALI SURUM.
// Gereken: sadece "GFX Library for Arduino". Rakamlar ve harfler ekran_font.h icinde hazir bitmap olarak gelir (Inter SemiBold).
// Baglanti: SCL->GPIO4, SDA->GPIO6, DC->GPIO7, RST->GPIO5, CS bagli degil, VCC->3V3, GND->GND
// BUTON: bir ucu GPIO3, diger ucu GND (dahili pull-up; istege bagli 100 nF kondansatör GPIO3-GND arasi)
//   kisa bas-birak : sonraki tema (D -> B -> C -> E -> F su -> F yag -> G su -> G yag -> D ...)
//   uzun bas-birak (>=700 ms): vurgu rengi yesil <-> turuncu
#include <Arduino_GFX_Library.h>
#include <math.h>
#include <string.h>
#include <stdio.h>
#include "ekran_font.h"

#define DSP_SCK  4
#define DSP_MOSI 6
#define DSP_DC   7
#define DSP_RST  5
#ifndef DSP_SPI_HZ
#define DSP_SPI_HZ 20000000     // bozulma olursa 10000000 dene
#endif
#define DSP_ROT  0              // 0..3 (ekran yonu)
#define DSP_BTN  3              // buton: GPIO3 <-> GND
#define DSP_LONG_MS 700         // uzun basis esigi

static Arduino_DataBus *dspBus = new Arduino_ESP32SPI(DSP_DC, GFX_NOT_DEFINED, DSP_SCK, DSP_MOSI, GFX_NOT_DEFINED);
static Arduino_GFX *dspGfx = new Arduino_GC9A01(dspBus, DSP_RST, DSP_ROT, true);

// ---------- renkler (tek tema: siyah zemin) ----------
struct DspCol { uint8_t r, g, b; };
static const DspCol K_BG = {0, 0, 0}, K_WHITE = {242, 242, 242}, K_GREY = {107, 112, 120}, K_RED = {229, 72, 77}, K_BLUE = {74, 144, 226},
                    K_TRACK = {35, 39, 46}, K_LINE = {58, 63, 71}, K_RING = {42, 45, 51}, K_SEGOFF = {30, 34, 40},
                    K_GREEN = {59, 178, 115}, K_ORANGE = {255, 120, 0};          // K_ORANGE: turuncu
static bool dspOrange = true;                                                       // uzun basis: yesil <-> turuncu
static inline const DspCol &dspAcc() { return dspOrange ? K_ORANGE : K_GREEN; }
static DspCol dspBlitBg = K_BG;                                                     // yazi zemini (hap icinde farkli)

enum { TH_D, TH_T, TH_E, TH_C, TH_B, TH_FSU, TH_GSU, TH_GYAG, TH_S, TH_H, TH_N };            // tema sirasi (kisa basis)
static int dspTheme = TH_D;                                                         // acilis: D
static bool dspRepaintFlag = true;
static bool dspSweepOn = false;                                                     // acilis taramasi: alarm/soguk rengi yok
static bool dspAlarm = false;                                                       // herhangi bir kanal limitte: ekrandaki her sey kirmizi

static inline uint16_t dsp565(int r, int g, int b) { return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)); }
static inline uint16_t dspC565(const DspCol &c) { return dsp565(c.r, c.g, c.b); }
static inline int dspMix(int bg, int fg, int a) { return bg + (fg - bg) * a / 255; }     // a: 0..255, bg uzerine fg
static inline DspCol dspMixC(const DspCol &bg, const DspCol &fg, int a) { DspCol c = {(uint8_t)dspMix(bg.r, fg.r, a), (uint8_t)dspMix(bg.g, fg.g, a), (uint8_t)dspMix(bg.b, fg.b, a)}; return c; }
static inline DspCol dspDimC(const DspCol &c) { return dspMixC(K_BG, c, 30); }          // yanip sonme: ~%12 parlaklik
static inline uint32_t dspKey(const DspCol &c) { return ((uint32_t)c.r << 16) | ((uint32_t)c.g << 8) | c.b; }
static inline void dspFill(int x, int y, int w, int h, const DspCol &c) { dspGfx->fillRect(x, y, w, h, dspC565(c)); }

// ---------- yazi (bitmap font, alfa karisimi) ----------
static uint16_t dspGbuf[2400];
static const DspGlyph *dspFind(const DspGlyph *g, int n, char ch) { for (int i = 0; i < n; i++) if (g[i].ch == ch) return &g[i]; return NULL; }
static bool (*dspBgFn)(int, int, DspCol &) = NULL;                                   // yazi zemini piksel bazli (sivi/hap temalari)
static void dspBlit(const DspGlyph *g, const uint8_t *data, int x, int baseline, const DspCol &c) {
  if (!g || g->w == 0) return;
  int n = g->w * g->h, gx = x + g->xo, gy = baseline + g->yo;
  for (int i = 0; i < n; i++) {
    int a = pgm_read_byte(&data[g->off + i]);
    DspCol b = dspBlitBg;
    if (dspBgFn && !dspBgFn(gx + i % g->w, gy + i / g->w, b)) b = K_BG;
    dspGbuf[i] = dsp565(dspMix(b.r, c.r, a), dspMix(b.g, c.g, a), dspMix(b.b, c.b, a));
  }
  dspGfx->draw16bitRGBBitmap(x + g->xo, baseline + g->yo, dspGbuf, g->w, g->h);
}
static int dspWidth(const DspGlyph *gl, int n, const char *s) { int w = 0; for (int i = 0; s[i]; i++) { const DspGlyph *g = dspFind(gl, n, s[i]); if (g) w += g->adv; } return w; }
static int dspText(const DspGlyph *gl, const uint8_t *data, int n, const char *s, int cx, int baseline, const DspCol &c) {
  int total = dspWidth(gl, n, s), x = cx - total / 2;
  for (int i = 0; s[i]; i++) { const DspGlyph *g = dspFind(gl, n, s[i]); if (!g) continue; dspBlit(g, data, x, baseline, c); x += g->adv; }
  return total;
}
#define DSP_MED(s, cx, bl, c)  dspText(DSPF_MED, DSPF_MED_DATA, DSPF_MED_N, s, cx, bl, c)
#define DSP_LBL(s, cx, bl, c)  dspText(DSPF_LBL, DSPF_LBL_DATA, DSPF_LBL_N, s, cx, bl, c)
#define DSP_SM(s, cx, bl, c)   dspText(DSPF_N11, DSPF_N11_DATA, DSPF_N11_N, s, cx, bl, c)

// buyuk sayi: rakamlar cx'e ortali, derece halkasi sagda (ortalamaya dahil degil). szPx = font boyutu
struct DspNumFont { const DspGlyph *g; const uint8_t *d; int n; int sz; };
static const DspNumFont NF64 = {DSPF_N64, DSPF_N64_DATA, DSPF_N64_N, 64}, NF56 = {DSPF_N56, DSPF_N56_DATA, DSPF_N56_N, 56},
                        NF50 = {DSPF_N50, DSPF_N50_DATA, DSPF_N50_N, 50}, NF36 = {DSPF_N36, DSPF_N36_DATA, DSPF_N36_N, 36},
                        NF30 = {DSPF_N30, DSPF_N30_DATA, DSPF_N30_N, 30};
static void dspNum(const DspNumFont &f, const char *s, int cx, int base, const DspCol &c, bool deg) {
  int w = dspText(f.g, f.d, f.n, s, cx, base, c);
  if (!deg) return;
  const DspGlyph *g = dspFind(f.g, f.n, '^');
  if (!g) return;
  int xc = cx + w / 2 + (int)(f.sz * 0.14f + 0.5f), yc = base - (int)(f.sz * 0.68f + 0.5f);
  dspBlit(g, f.d, xc - g->w / 2 - g->xo, yc - g->h / 2 - g->yo, c);
}

// ---------- geometri yardimcilari ----------
#define CX 120
#define CY 120
static uint16_t dspRow[240];
static float dspAtan2Deg(float y, float x) {                       // 0..360 derece (ekran: saat yonunde, y asagi)
  float ax = fabsf(x), ay = fabsf(y), mx = ax > ay ? ax : ay, mn = ax > ay ? ay : ax;
  if (mx < 1e-6f) return 0;
  float a = mn / mx, s = a * a;
  float r = ((-0.0464964749f * s + 0.15931422f) * s - 0.327622764f) * s * a + a;
  if (ay > ax) r = 1.5707963f - r;
  if (x < 0) r = 3.14159265f - r;
  if (y < 0) r = -r;
  float deg = r * 57.29578f;
  return deg < 0 ? deg + 360.f : deg;
}
static inline float dspDist(float x, float y, float px, float py) { float a = x - px, b = y - py; return sqrtf(a * a + b * b); }
static inline int dspCov(float sd, float hw) { float c = 0.5f - (sd - hw); if (c <= 0) return 0; if (c >= 1) return 255; return (int)(c * 255); }

// satir icinde yalniz kaplama>0 olan pikselleri yazan "kosu" yazici (zemini/komsulari bozmaz)
struct DspRun { int y, x0, n; };
static inline void dspRunPush(DspRun &r, int x, int y, uint16_t col) {
  if (r.n == 0) { r.x0 = x; r.y = y; }
  dspRow[r.n++] = col;
}
static inline void dspRunFlush(DspRun &r) { if (r.n) { dspGfx->draw16bitRGBBitmap(r.x0, r.y, dspRow, r.n, 1); r.n = 0; } }

// Yuvarlak uclu yay: merkez (cx,cy), yaricap R, yari kalinlik hw, baslangic a0 (derece), suprme sweep.
// Dolgu: fillFromEnd=false -> a0'dan, true -> a0+sweep'ten geriye. valid=false: sadece iz.
static float dspWinLo = -1e9f, dspWinHi = 1e9f;                     // yay guncellemede sadece bu aci araligi (a0'a gore, derece) yeniden cizilir
static void dspArcRound(float cx, float cy, float R, float hw, float a0, float sweep, float fill, bool fromEnd, bool valid, const DspCol &fc) {
  const float D2R = 0.017453293f;
  const bool win = dspWinLo > -1e8f;
  float fs = fromEnd ? sweep - fill : 0.f, fe = fromEnd ? sweep : fill;
  float p0x = R * cosf(a0 * D2R), p0y = R * sinf(a0 * D2R), p1x = R * cosf((a0 + sweep) * D2R), p1y = R * sinf((a0 + sweep) * D2R);
  float f0x = R * cosf((a0 + fs) * D2R), f0y = R * sinf((a0 + fs) * D2R), f1x = R * cosf((a0 + fe) * D2R), f1y = R * sinf((a0 + fe) * D2R);
  // sinir kutusu
  const float aS = win ? a0 + dspWinLo : a0, sw = win ? dspWinHi - dspWinLo : sweep;      // sinir kutusu icin aci araligi
  float b0x = R * cosf(aS * D2R), b0y = R * sinf(aS * D2R), b1x = R * cosf((aS + sw) * D2R), b1y = R * sinf((aS + sw) * D2R);
  float ymn = fminf(b0y, b1y), ymx = fmaxf(b0y, b1y), xmn = fminf(b0x, b1x), xmx = fmaxf(b0x, b1x);
  for (int q = 0; q < 4; q++) {
    float rel = q * 90.f - aS; while (rel < 0) rel += 360.f; while (rel >= 360.f) rel -= 360.f;
    if (rel <= sw) { float ex = R * cosf(q * 90.f * D2R), ey = R * sinf(q * 90.f * D2R); ymn = fminf(ymn, ey); ymx = fmaxf(ymx, ey); xmn = fminf(xmn, ex); xmx = fmaxf(xmx, ex); }
  }
  const float Ro = R + hw + 1.5f, Ri = R - hw - 1.5f;
  int ya = (int)floorf(cy + ymn - hw - 2), yb = (int)ceilf(cy + ymx + hw + 2);
  int xl = (int)floorf(cx + xmn - hw - 2), xr = (int)ceilf(cx + xmx + hw + 2);
  if (ya < 0) ya = 0; if (yb > 239) yb = 239; if (xl < 0) xl = 0; if (xr > 239) xr = 239;
  DspRun run = {0, 0, 0};
  for (int y = ya; y <= yb; y++) {
    float dy = y + 0.5f - cy, ady = fabsf(dy);
    if (ady >= Ro) continue;
    float ho = sqrtf(Ro * Ro - dy * dy), hi = (ady < Ri) ? sqrtf(Ri * Ri - dy * dy) : 0;
    for (int side = 0; side < 2; side++) {
      float xa, xb;
      if (hi == 0) { if (side) break; xa = cx - ho; xb = cx + ho; }
      else if (side == 0) { xa = cx - ho; xb = cx - hi; } else { xa = cx + hi; xb = cx + ho; }
      int x0 = (int)floorf(xa), x1 = (int)ceilf(xb); if (x0 < xl) x0 = xl; if (x1 > xr) x1 = xr;
      for (int x = x0; x <= x1; x++) {
        float dx = x + 0.5f - cx;
        float rel = dspAtan2Deg(dy, dx) - a0; if (rel < 0) rel += 360.f;
        if (win) {
          float rs = (rel > sweep + (360.f - sweep) * 0.5f) ? rel - 360.f : rel;            // yay disindaki uc kapaklari: kucuk negatif/pozitif aci
          if (rs < dspWinLo || rs > dspWinHi) { dspRunFlush(run); continue; }
        }
        float d = sqrtf(dx * dx + dy * dy);
        float sd = (rel <= sweep) ? fabsf(d - R) : fminf(dspDist(dx, dy, p0x, p0y), dspDist(dx, dy, p1x, p1y));
        int ct = dspCov(sd, hw);
        if (!ct) { dspRunFlush(run); continue; }
        DspCol c = dspMixC(K_BG, K_TRACK, ct);
        if (valid) {
          float sf = (rel >= fs && rel <= fe) ? fabsf(d - R) : fminf(dspDist(dx, dy, f0x, f0y), dspDist(dx, dy, f1x, f1y));
          int cf = dspCov(sf, hw);
          if (cf) { c.r += (fc.r - c.r) * cf / 255; c.g += (fc.g - c.g) * cf / 255; c.b += (fc.b - c.b) * cf / 255; }
        }
        dspRunPush(run, x, y, dspC565(c));
      }
      dspRunFlush(run);
    }
  }
}

// Parcali yay dilimi (kesik uclu): aci araligi [aA,aB] (kucuk), kenarlar yumusak
static void dspSeg(float R, float hw, float aA, float aB, const DspCol &col) {
  const float D2R = 0.017453293f;
  float ux0 = cosf(aA * D2R), uy0 = sinf(aA * D2R), ux1 = cosf(aB * D2R), uy1 = sinf(aB * D2R);
  float pts_x[4] = {(R - hw) * ux0, (R + hw) * ux0, (R - hw) * ux1, (R + hw) * ux1}, pts_y[4] = {(R - hw) * uy0, (R + hw) * uy0, (R - hw) * uy1, (R + hw) * uy1};
  float xmn = pts_x[0], xmx = pts_x[0], ymn = pts_y[0], ymx = pts_y[0];
  for (int i = 1; i < 4; i++) { xmn = fminf(xmn, pts_x[i]); xmx = fmaxf(xmx, pts_x[i]); ymn = fminf(ymn, pts_y[i]); ymx = fmaxf(ymx, pts_y[i]); }
  for (int q = 0; q < 4; q++) {                              // eksenleri gecen dilimler icin ekstrem noktalar
    float a = q * 90.f; float rel = a - aA; while (rel < 0) rel += 360.f; while (rel >= 360.f) rel -= 360.f;
    if (rel <= (aB - aA)) { float ex = (R + hw) * cosf(a * D2R), ey = (R + hw) * sinf(a * D2R); xmn = fminf(xmn, ex); xmx = fmaxf(xmx, ex); ymn = fminf(ymn, ey); ymx = fmaxf(ymx, ey); }
  }
  int ya = (int)floorf(CY + ymn - 2), yb = (int)ceilf(CY + ymx + 2), xl = (int)floorf(CX + xmn - 2), xr = (int)ceilf(CX + xmx + 2);
  if (ya < 0) ya = 0; if (yb > 239) yb = 239; if (xl < 0) xl = 0; if (xr > 239) xr = 239;
  DspRun run = {0, 0, 0};
  for (int y = ya; y <= yb; y++) {
    float dy = y + 0.5f - CY;
    for (int x = xl; x <= xr; x++) {
      float dx = x + 0.5f - CX, d = sqrtf(dx * dx + dy * dy);
      int cr = dspCov(fabsf(d - R), hw);
      if (!cr) { dspRunFlush(run); continue; }
      float c0 = ux0 * dy - uy0 * dx, c1 = dx * uy1 - dy * ux1;           // isinlara isaretli uzaklik
      float k0 = 0.5f + c0, k1 = 0.5f + c1;
      if (k0 <= 0 || k1 <= 0) { dspRunFlush(run); continue; }
      if (k0 > 1) k0 = 1; if (k1 > 1) k1 = 1;
      int a = (int)(cr * k0 * k1);
      if (!a) { dspRunFlush(run); continue; }
      dspRunPush(run, x, y, dspC565(dspMixC(K_BG, col, a)));
    }
    dspRunFlush(run);
  }
}

// Yatay kapsul (cubuk/hap): x0..x1, merkez y, yukseklik h. fill>=0: izin ustune dolgu (0..1)
static void dspCapsule(int x0, int x1, int yc, int h, const DspCol &track, float fill, const DspCol &fc) {
  float r = h * 0.5f, ax = x0 + r, bx = x1 - r, fx = x0 + (x1 - x0) * fill;
  float fax = x0 + r, fbx = fx - r; if (fbx < fax) fbx = fax;
  DspRun run = {0, 0, 0};
  for (int y = (int)floorf(yc - r - 1); y <= (int)ceilf(yc + r + 1); y++) {
    float dy = y + 0.5f - yc;
    for (int x = x0 - 1; x <= x1 + 1; x++) {
      float px = x + 0.5f, cx = px < ax ? ax : (px > bx ? bx : px);
      int ct = dspCov(dspDist(px, dy + yc, cx, (float)yc), r);
      if (!ct) { dspRunFlush(run); continue; }
      DspCol c = dspMixC(K_BG, track, ct);
      if (fill >= 0) {
        float cx2 = px < fax ? fax : (px > fbx ? fbx : px);
        int cf = dspCov(dspDist(px, dy + yc, cx2, (float)yc), r);
        if (cf) { c.r += (fc.r - c.r) * cf / 255; c.g += (fc.g - c.g) * cf / 255; c.b += (fc.b - c.b) * cf / 255; }
      }
      dspRunPush(run, x, y, dspC565(c));
    }
    dspRunFlush(run);
  }
}

static void dspRingDraw() {        // dis halka (r 112..120), kenarlari yumusak
  for (int y = 0; y < 240; y++) {
    float dy = y + 0.5f - CY, ady = fabsf(dy);
    float ho = sqrtf(fmaxf(0.f, 121.5f * 121.5f - dy * dy)), hi = (ady < 110.5f) ? sqrtf(110.5f * 110.5f - dy * dy) : 0;
    for (int side = 0; side < 2; side++) {
      float xa, xb;
      if (hi == 0) { if (side) break; xa = CX - ho; xb = CX + ho; }
      else if (side == 0) { xa = CX - ho; xb = CX - hi; } else { xa = CX + hi; xb = CX + ho; }
      int x0 = (int)floorf(xa), x1 = (int)ceilf(xb); if (x0 < 0) x0 = 0; if (x1 > 239) x1 = 239;
      if (x1 < x0) continue;
      int x = x0;
      while (x <= x1) {
        int n = x1 - x + 1; if (n > 240) n = 240;
        for (int i = 0; i < n; i++) {
          float dx = x + i + 0.5f - CX, d = sqrtf(dx * dx + dy * dy);
          float c = fminf(0.5f - (fabsf(d - 116.f) - 4.f), 1.f); if (c < 0) c = 0;
          dspRow[i] = dspC565(dspMixC(K_BG, K_RING, (int)(c * 255)));
        }
        dspGfx->draw16bitRGBBitmap(x, y, dspRow, n, 1);
        x += n;
      }
    }
  }
}

// ---------- kanal durumu ----------
struct DspCh {
  bool over, cold, init, arcInit, arcValid, lblInit, segInit; float end; DspCol col; uint32_t numKey, lblKey; char txt[8];
  int lit; uint32_t segKey; int barPx; char sTxt[8]; uint32_t sKey, sLblKey;
};
static DspCh dch[2];
static char dspVoltTxt[10] = "";
static uint32_t dspVoltKey = 0;
static unsigned long dspLast = 0;

struct DspView { bool fresh; int v; DspCol col, ucol, numc, lblc; char txt[8]; float f; };
static void dspMakeView(int k, bool fresh, int v, DspView &w) {
  DspCh &s = dch[k];
  const int LIM = (k == 0) ? 118 : 120, COLD = 60, H = 2;
  w.fresh = fresh; w.v = v;
  if (!fresh) {
    s.over = false; s.init = false;
    w.col = w.ucol = w.numc = w.lblc = K_GREY; strcpy(w.txt, "--"); w.f = 0;
    return;
  }
  if (!s.init) { s.cold = v < COLD; s.init = true; }
  if (dspSweepOn) { s.over = false; s.cold = false; }
  else {
    if (v >= LIM) s.over = true; else if (v < LIM - H) s.over = false;
    if (v < COLD - H) s.cold = true; else if (v >= COLD) s.cold = false;
  }
  w.col = s.over ? K_RED : (s.cold ? K_BLUE : dspAcc());
  w.numc = s.over ? K_RED : K_WHITE;
  w.ucol = w.col;                                                   // yanip sonmeyen renk
  if (s.over && ((millis() / 200) & 1)) { w.col = dspDimC(w.col); w.numc = dspDimC(w.numc); }   // limitte hizli yanip sonme
  w.lblc = w.col;
  float f = (v - 40) / 90.0f; if (f < 0.001f) f = 0.001f; if (f > 1) f = 1;
  w.f = s.over ? 1.f : f;
  snprintf(w.txt, sizeof(w.txt), "%d", v);
}

// ---------- tema yerlesimleri ----------
static void dspLabelAt(const char *s, int cx, int base, int ex, int ey, int ew, int eh, const DspCol &c, const DspCol &bg) {
  dspFill(ex, ey, ew, eh, bg); dspBlitBg = bg; DSP_LBL(s, cx, base, c); dspBlitBg = K_BG;
}
static const char *dspLblName(int k) { return k == 0 ? "SU" : "YA@"; }

// yay/dilim/cubuk guncelle (sadece degisince)
static bool dspArcChanged(DspCh &s, const DspView &w, float end) {
  if (!s.arcInit || dspKey(w.col) != dspKey(s.col) || w.fresh != s.arcValid || fabsf(end - s.end) > 0.9f) {
    s.col = w.col; s.end = end; s.arcValid = w.fresh; s.arcInit = true; return true;
  }
  return false;
}
static bool dspNumChanged(DspCh &s, const DspView &w) {
  uint32_t nk = dspKey(w.numc);
  if (strcmp(w.txt, s.txt) != 0 || nk != s.numKey) { strcpy(s.txt, w.txt); s.numKey = nk; return true; }
  return false;
}
static bool dspLblChanged(DspCh &s, const DspView &w) {
  uint32_t lk = dspKey(w.lblc);
  if (!s.lblInit || lk != s.lblKey) { s.lblKey = lk; s.lblInit = true; return true; }
  return false;
}

// parcali yaylar: n dilim; dir=+1: aci artarak (a0 -> a0+span), -1: a0'dan azalarak. lit: yanan dilim sayisi
static void dspSegRing(DspCh &s, const DspView &w, float R, float hw, float a0, float span, int n, float gap, int dir) {
  int lit = w.fresh ? (int)floorf(w.f * n + 0.5f) : 0; if (lit > n) lit = n;
  uint32_t ck = dspKey(w.col);
  float step = span / n;
  for (int i = 0; i < n; i++) {
    bool onNow = i < lit, onOld = s.segInit && i < s.lit;
    if (s.segInit && onNow == onOld && (!onNow || ck == s.segKey)) continue;
    float aA, aB;
    if (dir > 0) { aA = a0 + i * step + gap * 0.5f; aB = a0 + (i + 1) * step - gap * 0.5f; }
    else         { aB = a0 - i * step - gap * 0.5f; aA = a0 - (i + 1) * step + gap * 0.5f; }
    dspSeg(R, hw, aA, aB, onNow ? w.col : K_SEGOFF);
  }
  s.lit = lit; s.segKey = ck; s.segInit = true;
}

// ---------- yeni temalar: T (termometre), S (sivi), H (hap) ----------
static const DspCol K_SBASE = {14, 16, 19};
static void dspPaintRect(int x0, int y0, int x1, int y1, bool (*fn)(int, int, DspCol &)) {   // x1,y1 dahil degil
  for (int y = y0; y < y1; y++) {
    DspRun run = {0, 0, 0};
    for (int x = x0; x < x1; x++) {
      DspCol c;
      if (!fn(x, y, c)) { dspRunFlush(run); continue; }
      dspRunPush(run, x, y, dspC565(c));
    }
    dspRunFlush(run);
  }
}
// dikey kapsul (termometre): alttan dolar. fill<0: sadece iz
static void dspVCapsule(int cx, int y0, int y1, int w, const DspCol &track, float fill, const DspCol &fc) {
  float r = w * 0.5f, ay = y0 + r, by = y1 - r, fh = (y1 - y0) * fill; if (fh < w) fh = (float)w;
  float fay = (y1 - fh) + r; if (fay > by) fay = by;
  DspRun run = {0, 0, 0};
  for (int y = y0 - 1; y <= y1; y++) {
    float py = y + 0.5f, cy = py < ay ? ay : (py > by ? by : py), cy2 = py < fay ? fay : (py > by ? by : py);
    for (int x = cx - (int)r - 1; x <= cx + (int)r; x++) {
      float px = x + 0.5f;
      int ct = dspCov(dspDist(px, py, (float)cx, cy), r);
      if (!ct) { dspRunFlush(run); continue; }
      DspCol c = dspMixC(K_BG, track, ct);
      if (fill >= 0) { int cf = dspCov(dspDist(px, py, (float)cx, cy2), r); if (cf) c = dspMixC(c, fc, cf); }
      dspRunPush(run, x, y, dspC565(c));
    }
    dspRunFlush(run);
  }
}
static void dspTicksT() {                           // T: 60/80/100/120 cizgileri
  static const int ty[4] = {159, 128, 97, 66};
  for (int i = 0; i < 4; i++) { dspFill(59, ty[i], 6, 1, K_GREY); dspFill(176, ty[i], 6, 1, K_GREY); }
}

// S: sivi diski (sabit dalga). Tum disk tek gecisle cizilir; yazilar piksel bazli zemin ile ustune basilir
static float sYs = 226.f, sWave[240];
static DspCol sLiq = K_SBASE, sLine = K_SBASE;
static void dspSInit() { for (int x = 0; x < 240; x++) sWave[x] = 3.f * sinf(x / 14.f); }
static bool dspSPix(int x, int y, DspCol &o) {
  float px = x + 0.5f, py = y + 0.5f, dx = px - CX, dy = py - CY, d2 = dx * dx + dy * dy;
  if (d2 > 107.5f * 107.5f) return false;
  float dv = py - (sYs + sWave[x]);
  int al = (int)((dv + 0.5f) * 255.f); if (al < 0) al = 0; if (al > 255) al = 255;
  DspCol c = dspMixC(K_SBASE, sLiq, al);
  bool nearE = d2 > 102.5f * 102.5f; float d = nearE ? sqrtf(d2) : 0.f;
  float lc = 1.5f - fabsf(dv); if (lc > 1.f) lc = 1.f;
  if (lc > 0 && (!nearE || d < 104.f)) c = dspMixC(c, sLine, (int)(lc * 255.f));
  if (nearE) {
    float rc = 0.5f - (fabsf(d - 104.5f) - 1.5f); if (rc > 1.f) rc = 1.f;
    if (rc > 0) c = dspMixC(c, K_RING, (int)(rc * 255.f));
    float cd = 0.5f - (d - 106.f); if (cd < 1.f) { if (cd < 0) cd = 0; c = dspMixC(K_BG, c, (int)(cd * 255.f)); }
  }
  if (y >= 158 && y <= 194 && x >= 60 && x <= 180) {          // YAG hapi: siyah kapsul (62..178, 160..192)
    float pcx = px < 78.f ? 78.f : (px > 162.f ? 162.f : px), pc = 0.5f - (dspDist(px, py, pcx, 176.f) - 16.f);
    if (pc > 1.f) pc = 1.f;
    if (pc > 0) c = dspMixC(c, K_BG, (int)(pc * 255.f));
  }
  o = c; return true;
}

// H: iki dolgulu hap (35..205, y0..y0+54)
static int hFill[2] = {0, 0}; static bool hFresh[2] = {false, false}; static DspCol hFc[2] = {K_BG, K_BG};
static bool dspHPix(int x, int y, DspCol &o) {
  int k = (y >= 49 && y <= 105) ? 0 : ((y >= 115 && y <= 171) ? 1 : -1);
  if (k < 0) return false;
  float yc = (k == 0 ? 50 : 116) + 27.f, px = x + 0.5f, py = y + 0.5f;
  float cx = px < 62.f ? 62.f : (px > 178.f ? 178.f : px);
  float dist = (cx == px) ? fabsf(py - yc) : dspDist(px, py, cx, yc);
  float c = 0.5f - (dist - 27.f); if (c <= 0) return false; if (c > 1.f) c = 1.f;
  DspCol col = dspMixC(K_BG, K_TRACK, (int)(c * 255.f));
  if (hFresh[k] && hFill[k] > 0) {
    float fa = 35.f + hFill[k] - px + 0.5f; if (fa > 1.f) fa = 1.f;
    int a = (int)(c * fa * 255.f); if (a > 0) col = dspMixC(col, hFc[k], a);
  }
  o = col; return true;
}

// ---------- renk temasi isareti: ucu asagi bakan kucuk ucgen (hep tema rengi: yesil/turuncu; soguk/limit renginden etkilenmez) ----------
static uint32_t dspTriKey = 0;
static DspCol dspTriCol() {                                           // tema rengi; alarmda kirmizi (diger ogelerle birlikte yanip soner)
  if (!dspAlarm) return dspAcc();
  return ((millis() / 200) & 1) ? dspDimC(K_RED) : K_RED;
}
static void dspTriDraw(bool (*fn)(int, int, DspCol &)) {
  const DspCol ac = dspTriCol(); dspTriKey = dspKey(ac);
  for (int y = 27; y <= 45; y++) {
    DspRun run = {0, 0, 0};
    for (int x = 110; x <= 130; x++) {
      float px = x + 0.5f, py = y + 0.5f;
      float s1 = 29.f - py, s2 = (px - 112.f) * -0.866f + (py - 29.f) * 0.5f, s3 = (px - 128.f) * 0.866f + (py - 29.f) * 0.5f;
      float sd = fmaxf(s1, fmaxf(s2, s3)), c = 0.5f - sd;
      if (c <= 0) { dspRunFlush(run); continue; }
      if (c > 1.f) c = 1.f;
      DspCol bg = K_BG; if (fn && !fn(x, y, bg)) bg = K_BG;
      dspRunPush(run, x, y, dspC565(dspMixC(bg, ac, (int)(c * 255.f))));
    }
    dspRunFlush(run);
  }
}

static void dspThemeStatic() {
  switch (dspTheme) {
    case TH_D: dspFill(22, CY, 48, 1, K_LINE); dspFill(170, CY, 48, 1, K_LINE); break;
    case TH_T: dspRingDraw(); dspTicksT(); break;
    case TH_B: dspRingDraw(); break;
    case TH_C: dspRingDraw(); break;
    case TH_FSU: dspCapsule(62, 178, 165, 38, K_TRACK, -1.f, K_TRACK); break;
    case TH_GSU: case TH_GYAG: {
      dspRingDraw();
      break;
    }
    default: break;
  }
  if (dspTheme != TH_S) dspTriDraw(NULL);               // S: disk cizilince ucgen ustune basilir
}
static void dspTicksG(int k) {                      // G: 60/80/100/120 isaretleri
  static const int tv[4] = {60, 80, 100, 120};
  for (int i = 0; i < 4; i++) {
    float a = (150.f + 240.f * (tv[i] - 40) / 90.f) * 0.017453293f;
    char t[6]; snprintf(t, sizeof(t), "%d", tv[i]);
    DSP_SM(t, CX + (int)(74 * cosf(a) + 0.5f), CY + (int)(74 * sinf(a) + 0.5f) + 4, K_GREY);
  }
  (void)k;
}

static void dspDrawChannel(int k, const DspView &w, const DspView &o) {     // o: diger kanal (F hap icin)
  DspCh &s = dch[k];
  switch (dspTheme) {
    case TH_D: {
      const int base = (k == 0) ? 102 : 184;
      {
        const float endNew = 150.f * w.f, endOld = s.end;
        const bool inc = s.arcInit && w.fresh && s.arcValid && dspKey(w.col) == dspKey(s.col);       // sadece dolgu ucu oynadi: yalniz o dilimi ciz
        if (dspArcChanged(s, w, endNew)) {
          if (inc) { float b0 = (k == 0) ? endOld : 150.f - endOld, b1 = (k == 0) ? endNew : 150.f - endNew; dspWinLo = fminf(b0, b1) - 6.f; dspWinHi = fmaxf(b0, b1) + 6.f; }
          dspArcRound(CX, CY, 103, 7, k == 0 ? 195.f : 15.f, 150.f, w.fresh ? 150.f * w.f : 0.f, k == 1, w.fresh, w.col);
          dspWinLo = -1e9f; dspWinHi = 1e9f;
        }
      }
      if (dspNumChanged(s, w)) { dspFill(56, base - 44, 128, 48, K_BG); dspNum(NF56, w.txt, CX, base, w.numc, w.fresh); }
      if (dspLblChanged(s, w)) { if (k == 0) dspLabelAt("SU", 46, 113, 24, 97, 44, 21, w.lblc, K_BG); else dspLabelAt("YA@", 48, 139, 26, 122, 44, 21, w.lblc, K_BG); }
    } break;
    case TH_T: {
      const int bx = (k == 0) ? 48 : 192, base = (k == 0) ? 112 : 180;
      int px = w.fresh ? (int)(140 * w.f) : 0;
      if (!s.arcInit || dspKey(w.col) != dspKey(s.col) || w.fresh != s.arcValid || px != s.barPx) {
        dspVCapsule(bx, 50, 190, 16, K_TRACK, w.fresh ? w.f : -1.f, w.col); s.col = w.col; s.arcValid = w.fresh; s.barPx = px; s.arcInit = true;
      }
      if (dspNumChanged(s, w)) { dspFill(62, base - 43, 121, 48, K_BG); dspNum(NF56, w.txt, CX, base, w.numc, w.fresh); dspTicksT(); }
      if (dspLblChanged(s, w)) { if (k == 0) dspLabelAt("SU", CX, 66, 90, 49, 60, 21, w.lblc, K_BG); else dspLabelAt("YA@", CX, 134, 90, 117, 60, 21, w.lblc, K_BG); }
    } break;
    case TH_S: {
      if (k == 0) {
        float ys = 226.f - 212.f * w.f;
        if (!s.arcInit || dspKey(w.ucol) != dspKey(s.col) || w.fresh != s.arcValid || fabsf(ys - s.end) > 0.9f) {
          s.col = w.ucol; s.end = ys; s.arcValid = w.fresh; s.arcInit = true;
          sYs = ys; sLiq = dspMixC(K_SBASE, w.ucol, 77); sLine = w.ucol;
          dspPaintRect(14, 14, 227, 227, dspSPix); dspTriDraw(dspSPix);
          s.txt[0] = 0; s.lblInit = false; dch[1].txt[0] = 0; dch[1].lblInit = false; dspVoltTxt[0] = 0;       // her sey ustten tekrar
        }
        dspBgFn = dspSPix;
        if (dspNumChanged(s, w)) { dspPaintRect(56, 86, 190, 142, dspSPix); dspNum(NF64, w.txt, CX, 138, w.numc, w.fresh); }
        if (dspLblChanged(s, w)) { dspPaintRect(90, 46, 150, 70, dspSPix); DSP_LBL("SU", CX, 62, w.fresh ? (dspAlarm ? w.lblc : K_WHITE) : K_GREY); }
        dspBgFn = NULL;
      } else {                                                       // YAG: siyah hap icinde etiket + sayi
        bool nc = dspNumChanged(s, w), lc = dspLblChanged(s, w);
        if (nc || lc) {
          const char *ln = dspLblName(k);
          const DspGlyph *dg = dspFind(NF30.g, NF30.n, '^');
          int lw = dspWidth(DSPF_LBL, DSPF_LBL_N, ln), nw = dspWidth(NF30.g, NF30.n, w.txt);
          int degX = (w.fresh && dg) ? (int)(NF30.sz * 0.14f + 0.5f) + dg->w / 2 : 0, gap = 8;
          int W = lw + gap + nw + degX, x0 = CX - W / 2;
          dspPaintRect(62, 161, 178, 191, dspSPix);
          dspBgFn = dspSPix;
          DSP_LBL(ln, x0 + lw / 2, 182, w.lblc);
          const DspGlyph *z0 = dspFind(NF30.g, NF30.n, '0');
          int nb = z0 ? 176 - z0->yo - z0->h / 2 : 183;
          dspNum(NF30, w.txt, x0 + lw + gap + nw / 2, nb, w.numc, w.fresh);
          dspBgFn = NULL;
        }
      }
    } break;
    case TH_H: {
      const int y0 = (k == 0) ? 50 : 116;
      int fpx = w.fresh ? (int)(170 * w.f) : 0;
      if (!s.arcInit || dspKey(w.col) != dspKey(s.col) || w.fresh != s.arcValid || fpx != s.barPx) {
        s.col = w.col; s.arcValid = w.fresh; s.barPx = fpx; s.arcInit = true;
        hFill[k] = fpx; hFresh[k] = w.fresh; hFc[k] = dspMixC(K_BG, w.col, 224);
        dspPaintRect(34, y0 - 1, 207, y0 + 55, dspHPix);
        s.txt[0] = 0; s.lblInit = false;
      }
      dspBgFn = dspHPix;
      if (dspNumChanged(s, w)) { dspPaintRect(84, y0 + 10, 166, y0 + 46, dspHPix); dspNum(NF36, w.txt, CX, y0 + 41, w.fresh ? K_WHITE : K_GREY, w.fresh); }
      if (dspLblChanged(s, w)) { dspPaintRect(44, y0 + 16, 86, y0 + 38, dspHPix); DSP_LBL(dspLblName(k), 64, y0 + 32, w.fresh ? K_WHITE : K_GREY); }
      dspBgFn = NULL;
    } break;
    case TH_B: {
      const int base = (k == 0) ? 112 : 180;                          // yazi boyutu/konumu termometre (T) temasiyla ayni
      if (dspArcChanged(s, w, 160 * w.f)) dspArcRound(CX, CY, 100, 6, k == 0 ? 100.f : 280.f, 160.f, w.fresh ? 160.f * w.f : 0.f, k == 1, w.fresh, w.col);
      if (dspNumChanged(s, w)) { dspFill(62, base - 43, 121, 48, K_BG); dspNum(NF56, w.txt, CX, base, w.numc, w.fresh); }
      if (dspLblChanged(s, w)) { if (k == 0) dspLabelAt("SU", CX, 66, 90, 49, 60, 21, w.lblc, K_BG); else dspLabelAt("YA@", CX, 134, 90, 117, 60, 21, w.lblc, K_BG); }
    } break;
    case TH_C: {
      const int base = (k == 0) ? 110 : 184, by = (k == 0) ? 122 : 196;
      int px = w.fresh ? (int)(128 * w.f) : 0;
      if (!s.arcInit || dspKey(w.col) != dspKey(s.col) || w.fresh != s.arcValid || px != s.barPx) {
        dspCapsule(56, 184, by, 6, K_TRACK, w.fresh ? w.f : -1.f, w.col); s.col = w.col; s.arcValid = w.fresh; s.barPx = px; s.arcInit = true;
      }
      if (dspNumChanged(s, w)) { dspFill(64, base - 46, 128, 50, K_BG); dspNum(NF56, w.txt, CX, base, w.numc, w.fresh); }
      if (dspLblChanged(s, w)) { if (k == 0) dspLabelAt("SU", 44, 92, 28, 75, 34, 21, w.lblc, K_BG); else dspLabelAt("YA@", 46, 168, 26, 151, 38, 21, w.lblc, K_BG); }
    } break;
    case TH_E: {
      const int base = (k == 0) ? 102 : 184;                           // rakam boyutu/konumu D (klasik) ile ayni
      dspSegRing(s, w, 102, 5, k == 0 ? 195.f : 165.f, 150.f, 15, 2.2f, k == 0 ? 1 : -1);
      if (dspNumChanged(s, w)) { dspFill(56, base - 44, 128, 48, K_BG); dspNum(NF56, w.txt, CX, base, w.numc, w.fresh); }
      if (dspLblChanged(s, w)) { if (k == 0) dspLabelAt("SU", 46, 113, 24, 97, 44, 21, w.lblc, K_BG); else dspLabelAt("YA@", 48, 139, 26, 122, 44, 21, w.lblc, K_BG); }
    } break;
    case TH_FSU: {
      const int main = 0;
      if (k == main) {
        if (dspArcChanged(s, w, 270 * w.f)) dspArcRound(CX, CY, 102, 7, 135.f, 270.f, w.fresh ? 270.f * w.f : 0.f, false, w.fresh, w.col);
        if (dspNumChanged(s, w)) { dspFill(52, 72, 140, 60, K_BG); dspNum(NF64, w.txt, CX, 126, w.numc, w.fresh); }
        if (dspLblChanged(s, w)) dspLabelAt(dspLblName(k), CX, 64, 90, 46, 60, 21, w.lblc, K_BG);
      } else {                                                   // ikincil: hap icinde etiket + kucuk sayi
        bool nc = dspNumChanged(s, w), lc = dspLblChanged(s, w);        // etiket + sayi grubu hapin icinde yatay ortalanir
        if (nc || lc) {
          const char *ln = dspLblName(k);
          const DspGlyph *dg = dspFind(NF30.g, NF30.n, '^');
          int lw = dspWidth(DSPF_LBL, DSPF_LBL_N, ln), nw = dspWidth(NF30.g, NF30.n, w.txt);
          int degX = (w.fresh && dg) ? (int)(NF30.sz * 0.14f + 0.5f) + dg->w / 2 : 0, gap = 8;
          int W = lw + gap + nw + degX, x0 = CX - W / 2;
          dspFill(68, 152, 104, 25, K_TRACK);
          dspBlitBg = K_TRACK;
          DSP_LBL(ln, x0 + lw / 2, 171, w.lblc);
          const DspGlyph *z0 = dspFind(NF30.g, NF30.n, '0');
          int nb = z0 ? 165 - z0->yo - z0->h / 2 : 172;                    // rakamlar hapin dikey ortasinda (hap: 146..184, orta 165)
          dspNum(NF30, w.txt, x0 + lw + gap + nw / 2, nb, w.numc, w.fresh);
          dspBlitBg = K_BG;
        }
      }
      (void)o;
    } break;
    case TH_GSU: case TH_GYAG: {
      const int main = (dspTheme == TH_GSU) ? 0 : 1;
      if (k != main) break;
      dspSegRing(s, w, 98, 6, 150.f, 240.f, 36, 2.6f, 1);
      if (dspNumChanged(s, w)) { dspFill(52, 92, 142, 60, K_BG); dspNum(NF64, w.txt, CX, 146, w.numc, w.fresh); dspTicksG(k); }
      if (dspLblChanged(s, w)) dspLabelAt(dspLblName(k), CX, 84, 90, 66, 60, 21, w.lblc, K_BG);
    } break;
  }
}

static void dspVolt(bool fresh, float v) {
  char txt[10]; DspCol c = dspAlarm ? K_RED : K_WHITE;
  if (fresh) snprintf(txt, sizeof(txt), "%.1f V", v); else { strcpy(txt, "--"); c = K_GREY; }
  uint32_t key = dspKey(c);
  if (strcmp(txt, dspVoltTxt) != 0 || key != dspVoltKey) {
    int base = 126, ey = 108;
    switch (dspTheme) {
      case TH_T: case TH_S: base = 212; ey = 196; break;
      case TH_H: base = 208; ey = 192; break;
      case TH_B: base = 209; ey = 193; break;
      case TH_C: base = 59; ey = 43; break;                                  // ustte renk ucgeni icin asagi kaydirildi
      case TH_FSU: base = 214; ey = 198; break;
      case TH_GSU: case TH_GYAG: base = 203; ey = 187; break;
      default: break;                                                       // D, E: merkez
    }
    if (dspTheme == TH_S) { dspPaintRect(84, ey, 156, ey + 22, dspSPix); dspBgFn = dspSPix; } else if (dspTheme == TH_B) dspFill(94, ey, 52, 17, K_BG);               // B: yay uclarina dokunmasin
    else dspFill(84, ey, 72, 22, K_BG);
    DSP_MED(txt, CX, base, c); dspBgFn = NULL;
    strcpy(dspVoltTxt, txt); dspVoltKey = key;
  }
}

// ---------- buton (kesme ile: OBD/WiFi islemi dongu'yu bloklasa bile basis kacmaz) ----------
static volatile uint32_t dspBtnEdgeT = 0, dspBtnPressT = 0;
static volatile bool dspBtnDown = false;
static volatile int32_t dspBtnDur = -1;           // biten basisin suresi (ms), -1 = yok
static void IRAM_ATTR dspBtnIsr() {
  uint32_t now = millis();
  if (now - dspBtnEdgeT < 20) return;             // yazilim debounce: 20 ms icindeki kenarlar yoksayilir
  dspBtnEdgeT = now;
  if (digitalRead(DSP_BTN) == LOW) { dspBtnDown = true; dspBtnPressT = now; }
  else if (dspBtnDown) { dspBtnDown = false; dspBtnDur = (int32_t)(now - dspBtnPressT); }
}
static void dspButtonPoll() {
  noInterrupts();
  uint32_t now = millis();
  if (dspBtnDown && digitalRead(DSP_BTN) == HIGH && now - dspBtnEdgeT > 50) {   // birakma kenari kacirildiysa
    dspBtnDown = false; dspBtnDur = (int32_t)(now - dspBtnPressT);
  }
  int32_t d = dspBtnDur; dspBtnDur = -1;
  interrupts();
  if (d < 25) return;                              // cok kisa: parazit
  if (d >= DSP_LONG_MS) dspOrange = !dspOrange;    // uzun: yesil <-> turuncu
  else dspTheme = (dspTheme + 1) % TH_N;           // kisa: sonraki tema
  dspRepaintFlag = true;
}

static void dspRepaint() {                         // tema/renk degisti: her sey bastan
  dspGfx->fillScreen(dspC565(K_BG));
  memset(dch, 0, sizeof(dch));
  dspVoltTxt[0] = 0; dspVoltKey = 0;
  dspThemeStatic();
}

static void dspInit() {
  dspSInit();
  dspGfx->begin(DSP_SPI_HZ);
  pinMode(DSP_BTN, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(DSP_BTN), dspBtnIsr, CHANGE);
  dspRepaint();
  dspRepaintFlag = false;
}

// loop() icinden cagir: bayat/eksik veri icin fresh=false ver
static void displayTick(bool wF, int waterC, bool oF, int oilC, bool vF, float battV) {
  dspButtonPoll();
  unsigned long now = millis();
  if (now - dspLast < 100) return;      // en fazla 10 Hz; WiFi/OBD islerini bogmaz
  dspLast = now;
  if (dspRepaintFlag) { dspRepaintFlag = false; dspRepaint(); }
  DspView w0, w1;
  dspMakeView(0, wF, waterC, w0); dspMakeView(1, oF, oilC, w1);
  dspAlarm = dch[0].over || dch[1].over;
  if (dspAlarm) {                                                    // alarm: taze kanallarin her ogesi kirmizi (birlikte yanip soner)
    bool dim = (millis() / 200) & 1; DspCol rc = dim ? dspDimC(K_RED) : K_RED;
    DspView *vs[2] = {&w0, &w1};
    for (int i = 0; i < 2; i++) if (vs[i]->fresh) { vs[i]->ucol = K_RED; vs[i]->col = vs[i]->numc = vs[i]->lblc = rc; }
  }
  dspDrawChannel(0, w0, w1); dspDrawChannel(1, w1, w0);
  if (dspTheme == TH_GSU || dspTheme == TH_GYAG) { /* G: ikincil kanal cizilmez */ }
  dspVolt(vF, battV);
  if (dspKey(dspTriCol()) != dspTriKey) dspTriDraw(dspTheme == TH_S ? dspSPix : NULL);   // ucgen rengi degisti
}
