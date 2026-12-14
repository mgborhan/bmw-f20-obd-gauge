/*
  UYARI / WARNING: Hobi projesi, GARANTISIZ, kendi sorumlulugunda kullan. Hobby project, no warranty, use at your own risk.
  Arac tanilama hattina komut gonderir; yanlis komut arac davranisini etkileyebilir. Acik (sifresiz) adaptor agina baglanir.
  Sends commands to the car's diagnostic bus; a wrong command can affect the car. Connects to an open (no password) adapter network.
  Ayrinti / Details: README.md > Disclaimer and limits. Bagimsiz proje; BMW AG ile baglantisi yoktur / unaffiliated with BMW AG.

  BMW F20 - V-Gate WiFi OBD (ELM327) test arayüzü  (sürüm 4 - kararlılık revizyonu)
  - ESP32 kendi WiFi ağını açar (iPhone buraya bağlanır, sayfa: http://192.168.4.1)
  - "adaptöre bağlan" kutusu işaretlenince V-Gate ağına istemci olarak bağlanır (TCP 192.168.0.10:35000)
  - "otomatik oku": su (5 sn) + yağ (10 sn, ECU 18 / DID DA25) okuması ESP32'nin KENDİ döngüsünde çalışır
    (tarayıcı kapansa da sürer). Sayfa sadece önbellekteki değeri gösterir (/api/gauge, anında döner).
  - Eski/başarısız okuma gösterilmez: su 15 sn, yağ 45 sn yenilenmezse "--" görünür.
  - Manuel komut / test başlayınca otomatik okuma kapanır (komutlar birbirinin ayarını bozmasın).
  - Bağımsız çalışma: açılışta kendiliğinden adaptöre bağlanır ve otomatik okumaya başlar (AUTO_START).
    Manuel işlem/test otomatik okumayı durdurur; AUTO_RESUME_MS sonra kendiliğinden geri döner.
  Arduino IDE: ESP32 board paketi, ek kütüphane gerekmez.
*/
#include <WiFi.h>
#include <WebServer.h>

// ---- AYARLAR ----
const char* OBD_SSID = "V-LINK";      // adaptörün WiFi adı (kendi adaptöründekiyle değiştir)
const char* OBD_PASS = "";            // çoğu adaptör şifresiz
IPAddress   OBD_IP(192, 168, 0, 10);
const uint16_t OBD_PORT = 35000;

// WiFi verici gücü: düşük = daha az ısınma. Adaptör komutları rastgele yanıtsız kalırsa
// WIFI_POWER_11dBm, olmazsa WIFI_POWER_15dBm deneyin (kart biraz daha ısınır).
const wifi_power_t WIFI_TX = WIFI_POWER_7dBm;    // 7 dBm: ısı için düşük; bağlantı kopuyorsa 8_5dBm, 11dBm dene

// AP KAPALI: ESP32 kendi WiFi ağını yayınlamaz, sadece adaptöre (V-LINK) bağlanır. Değerler Serial Monitor'e (115200) yazılır.
// Telefondan sayfa görmek için true yapın (AP: http://192.168.4.1).
const bool AP_ENABLED = false;
const char* AP_SSID = "F20-OBD";      // ESP32'nin açacağı ağ
const char* AP_PASS = "BURAYA_KENDI_SIFRENI_YAZ";   // en az 8 karakter. AP_ENABLED=true yaparsan MUTLAKA degistir; arac komutu gonderilebildigi icin guclu sifre kullan

// ---- Okuma zamanlaması ----
const unsigned long WATER_EVERY_MS = 5000;     // su 5 sn'de bir
const unsigned long OIL_EVERY_MS   = 10000;    // yağ 10 sn'de bir
const unsigned long OIL_RETRY_BASE = 30000;    // yağ turu başarısızsa: 30 sn, 60 sn, ... (art arda hata sayısıyla artar)
const unsigned long OIL_RETRY_MAX  = 120000;
const unsigned long WATER_STALE_MS = 15000;    // bu süreden eski su değeri gösterilmez
const unsigned long OIL_STALE_MS   = 45000;    // bu süreden eski yağ değeri gösterilmez
const unsigned long VOLT_EVERY_MS  = 30000;    // akü voltajı otomatik modda 30 sn'de bir
const unsigned long VOLT_STALE_MS  = 90000;    // bu süreden eski voltaj değeri "yok" sayılır
const size_t        CMD_MAX        = 40;       // manuel komut en fazla bu uzunlukta
const bool          AUTO_START     = true;     // açılışta kendiliğinden adaptöre bağlan ve okumaya başla
const unsigned long AUTO_RESUME_MS = 600000;   // manuel işlemden 10 dk sonra otomatik okuma geri döner (0 = kapalı)
const unsigned long NODATA_RESTART_MS = 600000;   // otomatik okuma açıkken 10 dk hiç su verisi gelmezse ESP32 kendini yeniden başlatır (0 = kapalı)
const size_t        RESP_MAX       = 400;      // ELM yanıtı en fazla bu kadar karakter tutulur

#include <esp_system.h>
int bootReason = 0;            // son açılış/reset nedeni (esp_reset_reason)
WebServer server(80);
WiFiClient obd;
bool elmReady = false;
bool staWanted = false;        // varsayılan: sadece kendi ağı (AP). Adaptöre bağlanmayı sayfadan aç.
bool staApplyPending = false;  // WiFi modu değişikliği loop() içinde uygulanır (HTTP yanıtı kesilmesin)
bool autoPoll = false;         // otomatik okuma açık mı
bool manualPaused = false;     // otomatik okuma manuel işlem yüzünden durduruldu (kendiliğinden geri dönebilir)
unsigned long lastManual = 0;  // son manuel işlem zamanı
bool inPoll = false;           // okuma döngüsü şu an adaptörü kullanıyor
bool allowPump = false;        // elmSend beklerken HTTP isteklerine de bakılsın
unsigned long lastCmdEnd = 0;

inline bool due(unsigned long t) { return (long)(millis() - t) >= 0; }   // millis() taşmasına dayanıklı
void pump() {                                                            // bekleme sırasında HTTP sunucusu da çalışsın
  static bool inPump = false;                                            // iç içe girişi engelle (pump -> işleyici -> elmSend -> pump)
  if (!allowPump || inPump) return;
  inPump = true;
  server.handleClient();
  inPump = false;
}

// ---- ELM327 yardımcıları ----
bool obdConnect() {
  if (obd.connected()) return true;
  elmReady = false;                  // TCP koptuysa adaptör ayarları artık varsayılmaz
  if (WiFi.status() != WL_CONNECTED) return false;
  obd.stop();
  if (!obd.connect(OBD_IP, OBD_PORT, 1500)) return false;
  obd.setNoDelay(true);
  return true;
}

String elmSend(const String& cmd, uint32_t timeoutMs = 3000) {
  while (millis() - lastCmdEnd < 40) { pump(); delay(1); }   // komutlar arası bekleme (Car Scanner SendDelay=40)
  while (obd.available()) obd.read();
  String line = cmd + "\r";                    // komut ve CR tek TCP yazmasıyla gider (ayrı paketler bazı adaptörleri takabilir)
  obd.write((const uint8_t*)line.c_str(), line.length());
  String resp;
  resp.reserve(64);
  unsigned long t = millis();
  bool done = false;
  while (!done && millis() - t < timeoutMs) {
    while (obd.available()) {
      char c = obd.read();
      if (c == '>') { done = true; break; }
      if (resp.length() < RESP_MAX) resp += c;
    }
    if (!done) { pump(); delay(1); }
  }
  resp.replace("\r", "\n");
  resp.replace("\n\n", "\n");
  resp.trim();
  lastCmdEnd = millis();
  return resp;
}

String elmSendR(const String& cmd, uint32_t timeoutMs = 2000) {   // hiç yanıt gelmezse bir kez daha gönder (AT komutları tekrarlanabilir)
  String r = elmSend(cmd, timeoutMs);
  if (r.length() == 0) r = elmSend(cmd, timeoutMs);
  return r;
}

bool cmdOk(const String& c) { return elmSendR(c, 2000).indexOf("OK") >= 0; }

bool elmInit() {
  elmReady = false;                     // başarısız olursa eski "hazır" durumu kalmasın
  if (!obdConnect()) return false;
  elmSend("ATZ", 3000);                 // bu adaptör ATZ'ye sürüm yazmayabilir, yanıtına bakmıyoruz
  if (!cmdOk("ATE0")) return false;     // adaptör canlı mı? OK dönmeli
  elmSend("ATL0");                      // bu ikisi okumayı etkilemez (ayrıştırma boşlukları siler), denetlenmez
  elmSend("ATS0");
  if (!cmdOk("ATH1")) return false;     // Car Scanner gibi başlıklar hep açık; yanıt ayrıştırma buna dayanır
  elmSend("ATM0");
  if (!cmdOk("ATSP6") && !cmdOk("ATSP6")) return false;   // F20: CAN 11bit 500k (kritik; bir kez daha dene)
  elmSend("ATAT1");                     // Car Scanner'ın da kullandığı uyarlamalı zamanlama (clone'larda desteklenmeyebilir, denetlenmez)
  elmSend("ATAL");
  elmSend("ATST64");                    // cevap zaman aşımı ~400 ms (Car Scanner ile aynı; ATST20 adaptörü kilitlemişti)
  elmReady = true;
  return true;
}

bool elmAlive() {                       // kısa canlılık testi (akü voltajı sorgusu)
  return elmSend("ATRV", 1500).length() > 0;
}

bool elmRecover() {                     // TCP'yi kapatıp adaptörü yeniden başlatmayı dener
  obd.stop();
  elmReady = false;
  for (int i = 0; i < 3; i++) { pump(); delay(100); }
  return elmInit();
}

bool hexAt(const String& s, int pos, int len, long& out) {   // s[pos..pos+len) tamamen hex ise değerini verir
  if (pos < 0 || pos + len > (int)s.length()) return false;
  long v = 0;
  for (int k = 0; k < len; k++) {
    char ch = s[pos + k];
    int d = (ch >= '0' && ch <= '9') ? ch - '0' : (ch >= 'A' && ch <= 'F') ? ch - 'A' + 10 : -1;
    if (d < 0) return false;
    v = v * 16 + d;
  }
  out = v;
  return true;
}

bool parseVolt(const String& r, float& v) {   // "13.9V" gibi: 1-2 rakam, nokta, rakam; 5-20 V arası
  int i = 0, n = (int)r.length();
  while (i < n && !isDigit(r[i])) i++;
  int j = i;
  while (j < n && isDigit(r[j])) j++;
  if (j == i || j - i > 2 || j + 1 >= n || r[j] != '.' || !isDigit(r[j + 1])) return false;
  float f = r.substring(i).toFloat();
  if (f <= 5.0 || f >= 20.0) return false;
  v = f;
  return true;
}

String clean(String s) {   // JSON için güvenli hale getir
  s.replace("\"", "'");
  s.replace("\\", "/");
  s.replace("\n", " | ");
  return s;
}

// ---- Yağ sıcaklığı (BMW özel, ECU 0x18, DID DA25) ----
const char* OIL_ECU = "18";                    // sorgulanan ECU adresi
const char* OIL_RX  = "618";                   // cevap kimliği = 0x600 + ECU
const char* OIL_REQ = "22DA25";                // istek
const char* OIL_POS = "62DA25";                // olumlu cevabın başlangıcı
const int   OIL_OFFSET = 48;                   // sıcaklık = ham(16 bit) - 48 (2 ölçümle uyumlu, daha fazla doğrulanmalı)
int waterC = -999, oilC = -999;
unsigned long waterT = 0, oilT = 0, oilNext = 0;
unsigned int oilOk = 0, oilFail = 0, oilStreak = 0;   // yağ turu istatistiği (kararlılığı ölçmek için)
String oilDbg;                                 // son yağ hatasının nedeni (hangi adım, adaptör ne cevap verdi)

bool oilPrepare() {                            // standart moddan BMW ELM formatlı moda geç
  // Car Scanner günlüğündeki sıra (başlıklar zaten açık)
  String cmds[7] = {"ATSH6F1", String("ATCRA") + OIL_RX, String("ATCEA") + OIL_ECU, "ATTAF1",
                    "ATFCSH6F1", String("ATFCSD") + OIL_ECU + "300000", "ATFCSM1"};
  for (int k = 0; k < 7; k++) {
    String r = elmSendR(cmds[k], 2000);
    if (r.indexOf("OK") < 0) {
      oilDbg = "hazirlik " + cmds[k] + " -> " + (r.length() ? r : String("yanit yok"));
      return false;
    }
  }
  return true;
}

bool stdRestore() {                            // standart OBD moduna geri dön
  String cmds[4] = {"ATFCSM0", "ATCEA", "ATAR", "ATSH7DF"};
  for (int k = 0; k < 4; k++) {
    String r = elmSendR(cmds[k], 2000);
    if (r.indexOf("OK") < 0) {
      oilDbg = "geri donus " + cmds[k] + " -> " + (r.length() ? r : String("yanit yok"));
      return false;
    }
  }
  return true;
}

int readOil() {                                // başarısızsa -999
  String last;
  for (int k = 0; k < 3; k++) {                // Car Scanner'da ilk denemeler NO DATA dönmüştü, 3 kez dene
    String c = elmSend(String(OIL_REQ) + "1", 1500);   // sondaki 1: "tek cevap bekle" (Car Scanner da böyle yapıyor)
    last = c;
    c.replace(" ", ""); c.replace("\n", ""); c.toUpperCase();
    int i = c.indexOf(OIL_POS);
    String pre = String(OIL_RX) + "F105";      // beklenen başlık: 618 (ECU 18) F1 (test cihazı) 05 (5 bayt veri)
    long u;
    if (i >= (int)pre.length() && c.substring(i - (int)pre.length(), i) == pre && hexAt(c, i + 6, 4, u)) {
      int t = (int)u - OIL_OFFSET;
      if (t > -40 && t < 180) return t;
    }
  }
  oilDbg = "okuma " + String(OIL_REQ) + " -> " + (last.length() ? last : String("yanit yok"));
  return -999;
}

void oilTurn() {
  unsigned long start = millis();
  oilDbg = "";
  bool ok = oilPrepare();
  int t = ok ? readOil() : -999;
  bool back = stdRestore() || elmRecover();    // geri dönüş sorunluysa tam sıfırlama (standart moda döner)
  if (!back) elmReady = false;                 // adaptör hazır değil: döngü bunu görüp bekler
  if (t != -999) {
    oilC = t; oilT = millis(); oilOk++; oilStreak = 0;
    oilNext = start + OIL_EVERY_MS;
    if (due(oilNext)) oilNext = millis() + 1000;
  } else {
    oilFail++;
    if (oilStreak < 10) oilStreak++;
    unsigned long w = OIL_RETRY_BASE * oilStreak;   // art arda hatada bekleme uzar, adaptörü yormayız
    if (w > OIL_RETRY_MAX) w = OIL_RETRY_MAX;
    oilNext = millis() + w;
  }
}

// ---- Otomatik okuma döngüsü (loop() içinden çağrılır) ----
float battV = 0;
unsigned long battT = 0;
String lastMsg;
int wFail = 0;
unsigned int recoverCount = 0;
unsigned long retryAt = 0, nextTcp = 0, nextPoll = 0, voltNext = 0;

void backoff() {                               // başarısız hazırlıktan sonra kademeli bekleme: 3, 6, ... 30 sn
  if (recoverCount < 12) recoverCount++;
  unsigned long w = 3000UL * recoverCount;
  if (w > 30000) w = 30000;
  retryAt = millis() + w;
}

void runCycle() {
  if (!obd.connected()) {
    elmReady = false;
    if (!due(nextTcp)) { lastMsg = "adaptore bagli degil"; return; }
    nextTcp = millis() + 5000;                 // TCP'yi en fazla 5 sn'de bir dene
    if (!obdConnect()) {
      lastMsg = (WiFi.status() == WL_CONNECTED) ? "adaptore TCP baglanilamadi" : "adaptor WiFi'si yok";
      return;
    }
  }
  if (!due(retryAt)) return;
  if (!elmReady) {
    if (!elmInit()) { backoff(); lastMsg = "adaptor hazirlanamadi"; return; }
    wFail = 0;
  }
  if (due(oilNext)) {
    oilTurn();
    if (!elmReady) { backoff(); lastMsg = "adaptor sifirlandi"; return; }
  }
  if (due(voltNext)) {
    voltNext = millis() + VOLT_EVERY_MS;
    String v = elmSend("ATRV", 1500);
    float f;
    if (parseVolt(v, f)) { battV = f; battT = millis(); }       // biçim ve 5-20 V aralığı dışındaki yanıt kabul edilmez
  }
  String r = elmSend("01051", 3000);
  String c = r;
  c.replace(" ", ""); c.replace("\n", ""); c.toUpperCase();
  int i = c.indexOf("4105");
  long raw;
  bool hdrOk = (i == 0) || (i >= 5 && c.substring(i - 5, i) == "7E803");   // başlıksız veya 7E8 03 başlıklı cevap
  if (i >= 0 && hdrOk && hexAt(c, i + 4, 2, raw) && raw - 40 >= -40 && raw - 40 <= 160) {
    waterC = (int)raw - 40;
    waterT = millis();
    wFail = 0;
    recoverCount = 0;
    lastMsg = "";
  } else {
    lastMsg = clean(r.length() ? r : String("yanit yok"));
    if (++wFail >= 3) {                        // 3 başarısız okumadan sonra adaptörü baştan hazırla
      wFail = 0;
      obd.stop();
      elmReady = false;
      backoff();
    }
  }
}

void pollTick() {
  if (!autoPoll || !staWanted || !due(nextPoll)) return;
  unsigned long start = millis();
  inPoll = true;
  allowPump = true;                            // döngü sürerken HTTP istekleri de yanıtlanır
  runCycle();
  allowPump = false;
  inPoll = false;
  nextPoll = start + WATER_EVERY_MS;
  if (due(nextPoll)) nextPoll = millis() + 500;
}

// ---- HTTP uçları ----
void handleStatus() {
  String j = "{\"wifi\":";
  j += (WiFi.status() == WL_CONNECTED) ? "true" : "false";
  j += ",\"tcp\":";
  j += obd.connected() ? "true" : "false";
  j += ",\"ready\":";
  j += elmReady ? "true" : "false";
  j += ",\"sta\":";
  j += staWanted ? "true" : "false";
  j += ",\"auto\":";
  j += autoPoll ? "true" : "false";
  j += ",\"inPoll\":";
  j += inPoll ? "true" : "false";
  j += ",\"up\":";
  j += String(millis() / 1000UL);               // açık kalma süresi (sn)
  j += ",\"rst\":";
  j += String(bootReason);                      // 1=güç, 3=yazılım reset, 4=çökme, 5-8=watchdog, 9=düşük voltaj
  j += "}";
  server.send(200, "application/json", j);
}

void handleSta() {
  bool on = server.arg("on") == "1";
  staWanted = on;
  if (!on) { autoPoll = false; manualPaused = false; }   // bilerek kapatıldı: kendiliğinden geri dönmez
  staApplyPending = true;                      // gerçek WiFi değişikliği loop() içinde yapılır
  server.send(200, "text/plain", on ? "ON" : "OFF");
}

void applySta() {                              // STA'yı aç/kapat; AP_ENABLED=false ise kendi ağı hiç yayınlanmaz
  if (staWanted) {
    WiFi.mode(AP_ENABLED ? WIFI_AP_STA : WIFI_STA);
    if (AP_ENABLED) WiFi.softAP(AP_SSID, AP_PASS);
    WiFi.setTxPower(WIFI_TX); WiFi.setSleep(true);
    WiFi.begin(OBD_SSID, OBD_PASS);
  } else {
    obd.stop();
    elmReady = false;
    WiFi.disconnect(false, false);
    if (AP_ENABLED) { WiFi.mode(WIFI_AP); WiFi.softAP(AP_SSID, AP_PASS); }
    else WiFi.mode(WIFI_STA);
    WiFi.setTxPower(WIFI_TX); WiFi.setSleep(true);
  }
}

void resumeAuto() {                            // temiz başlangıç: adaptör baştan hazırlanır
  autoPoll = true;
  manualPaused = false;
  elmReady = false;
  oilNext = 0; nextPoll = 0; retryAt = 0; nextTcp = 0; voltNext = 0;
  wFail = 0; recoverCount = 0; oilStreak = 0;
}

void handleAuto() {
  bool on = server.arg("on") == "1";
  if (on && !staWanted) { server.send(200, "text/plain", "STA-KAPALI"); return; }
  if (on) resumeAuto();
  else { autoPoll = false; manualPaused = true; lastManual = millis(); }
  server.send(200, "text/plain", on ? "ON" : "OFF");
}

bool refuseIfPolling() {                       // otomatik okuma adaptörü kullanırken manuel komut gönderilmesin
  if (!inPoll) return false;
  server.send(409, "text/plain", "[Otomatik okuma calisiyor - once 'otomatik oku' kutusunu kapatin]");
  return true;
}

void handleInit() {
  if (refuseIfPolling()) return;
  autoPoll = false;                            // manuel işlem otomatik okumayı durdurur
  manualPaused = true; lastManual = millis();
  bool ok = elmInit();
  server.send(ok ? 200 : 503, "text/plain", ok ? "OK" : "Adaptor yanit vermedi veya baglanilamadi");
}

void handleCmd() {
  if (refuseIfPolling()) return;
  autoPoll = false;
  manualPaused = true; lastManual = millis();
  String c = server.arg("c");
  if (c.length() == 0) { server.send(400, "text/plain", "komut yok"); return; }
  if (c.length() > CMD_MAX) { server.send(400, "text/plain", "komut cok uzun"); return; }
  for (unsigned k = 0; k < c.length(); k++) {   // yalnızca harf, rakam ve boşluk (CR/LF veya ek komut taşınamaz)
    char ch = c[k];
    bool okCh = (ch >= '0' && ch <= '9') || (ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') || ch == ' ';
    if (!okCh) { server.send(400, "text/plain", "gecersiz karakter"); return; }
  }
  if (!obdConnect()) { server.send(503, "text/plain", "Adaptore bagli degil"); return; }
  String r = elmSend(c, 4000);
  if (r.length() == 0 && !elmAlive()) {
    bool ok = elmRecover();
    server.send(200, "text/plain", ok
      ? "[ADAPTOR YANITSIZDI - SIFIRLANDI. BMW hazirlik dizisini tekrar gonderin]"
      : "[ADAPTOR YANITSIZ - SIFIRLAMA BASARISIZ. Adaptoru cikarip takin]");
    return;
  }
  server.send(200, "text/plain", r);
}

// Önbellekteki değerleri anında döndürür (adaptöre dokunmaz). Eski değer gösterilmez: süresi dolunca null.
void handleGauge() {
  unsigned long now = millis();
  bool wFresh = (waterC != -999) && (now - waterT <= WATER_STALE_MS);
  bool oFresh = (oilC != -999) && (now - oilT <= OIL_STALE_MS);
  String j = String("{\"ok\":") + (wFresh ? "true" : "false");
  j += String(",\"auto\":") + (autoPoll ? "true" : "false");
  j += wFresh ? ",\"c\":" + String(waterC) : String(",\"c\":null");
  j += oFresh ? ",\"o\":" + String(oilC) : String(",\"o\":null");
  if (battV > 0 && now - battT <= VOLT_STALE_MS) j += ",\"v\":" + String(battV, 1);   // önbellekteki akü voltajı (yeni OBD isteği yok)
  j += ",\"oOk\":" + String(oilOk) + ",\"oFail\":" + String(oilFail);
  if (!wFresh && lastMsg.length()) j += ",\"msg\":\"" + clean(lastMsg) + "\"";
  if (oilStreak > 0 && oilDbg.length()) j += ",\"oMsg\":\"" + clean(oilDbg.substring(0, 120)) + "\"";
  j += "}";
  server.send(200, "application/json", j);
}

void handleVolt() {
  if (autoPoll || inPoll) {                    // otomatik modda önbellekteki değer (90 sn'den eskiyse yok sayılır)
    if (battV > 0 && millis() - battT <= VOLT_STALE_MS) server.send(200, "application/json", "{\"ok\":true,\"v\":" + String(battV, 1) + "}");
    else server.send(200, "application/json", "{\"ok\":false}");
    return;
  }
  if (!obdConnect()) {
    server.send(200, "application/json", "{\"ok\":false}");
    return;
  }
  String r = elmSend("ATRV", 1500);
  float v;
  if (parseVolt(r, v)) server.send(200, "application/json", "{\"ok\":true,\"v\":" + String(v, 1) + "}");
  else server.send(200, "application/json", "{\"ok\":false}");
}

// ---- Web sayfası ----
const char INDEX_HTML[] PROGMEM = R"rawliteral(
<!doctype html><html lang="tr"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<meta name="apple-mobile-web-app-capable" content="yes">
<meta name="apple-mobile-web-app-status-bar-style" content="black">
<title>F20 OBD Test</title>
<style>
body{font-family:-apple-system,sans-serif;background:#111;color:#eee;margin:0;padding:12px;max-width:640px;margin:auto}
h2{font-size:16px;margin:18px 0 6px;color:#8cf}
.card{background:#1c1c1e;border-radius:12px;padding:12px;margin-bottom:10px}
.big{font-size:44px;font-weight:600}
.row{display:flex;gap:8px;flex-wrap:wrap;align-items:center;margin:6px 0}
input,select,button{font-size:16px;padding:9px;border-radius:8px;border:1px solid #444;background:#2c2c2e;color:#eee}
input{width:80px} button{background:#0a84ff;border:0;color:#fff}
button.g{background:#3a3a3c} button.r{background:#ff453a}
pre{background:#000;padding:8px;border-radius:8px;white-space:pre-wrap;word-break:break-all;font-size:13px;max-height:260px;overflow:auto;margin:6px 0}
.dot{display:inline-block;width:10px;height:10px;border-radius:50%;background:#555;margin-right:4px}
.on{background:#30d158}.small{font-size:13px;color:#aaa}
</style></head><body>
<div class="small" style="margin-bottom:8px"><a href="/" style="color:#8cf">&larr; gösterge ekranı</a></div>
<div class="card">
 <span class="dot" id="d1"></span>Adaptör WiFi
 <span class="dot" id="d2" style="margin-left:10px"></span>TCP
 <span class="dot" id="d3" style="margin-left:10px"></span>ELM hazır
 <div class="row"><div>Motor suyu</div><div class="big" id="coolant">--</div><div>°C</div></div>
 <div class="row"><div>Motor yağı</div><div class="big" id="oil">--</div><div>°C</div></div>
 <div class="small">Akü: <span id="volt">--</span> V</div>
 <div class="row"><label><input type="checkbox" id="sta" style="width:auto" onchange="api('/api/sta?on='+(this.checked?1:0))"> adaptöre bağlan (araçta aç)</label></div>
 <div class="row"><label><input type="checkbox" id="poll" style="width:auto" onchange="autoToggle(this)"> otomatik oku</label>
 <button class="g" onclick="restore()">Standart moda dön</button></div>
 <div class="row"><label><input type="checkbox" id="keep" style="width:auto" checked onchange="wakeToggle(this)"> ekran kapanmasın (sayfa açıkken)</label> <span class="small" id="wk"></span></div>
 <div class="row"><label><input type="checkbox" id="sv" style="width:auto" checked onchange="svArm()"> ekran koruyucu (30 sn dokunulmazsa)</label> <button class="g" onclick="svShow(true)">şimdi aç</button></div>
 <div class="small" id="tmsg"></div>
</div>

<h2>Yağ sıcaklığı ID testi</h2>
<div class="card">
 <div class="row">ECU: <input id="ecu" value="18" maxlength="2">
 DID: <input id="did" value="DA25" placeholder="XXXX" maxlength="4"></div>
 <div class="row">Mod: <select id="mode">
  <option value="auto">ELM formatlı (ATCEA) - önerilen</option>
  <option value="raw">Ham CAN (ATCAF0)</option></select></div>
 <div class="row"><button onclick="testOne()">Test et</button></div>
 <pre id="res">Sonuç burada görünür.</pre>
</div>

<h2>DID tarama</h2>
<div class="card">
 <div class="row">Başlangıç: <input id="s0" value="1000" maxlength="4"> Bitiş: <input id="s1" value="10FF" maxlength="4"></div>
 <div class="row"><button onclick="scan()">Taramayı başlat</button><button class="r" onclick="stopScan=true">Durdur</button></div>
 <div class="small" id="prog"></div>
 <pre id="scanres"></pre>
</div>

<h2>Ham terminal</h2>
<div class="card">
 <div class="row"><select id="menu" onchange="menuSend(this)" style="width:100%">
  <option value="">Komut menüsü (seçince hemen gönderilir)…</option>
  <optgroup label="Hazırlık dizileri">
   <option value="SEQ:bmw">BMW hazırlık (ATSP6, ATCAF0, ATH1, ATSH6F1, ATCRA612)</option>
   <option value="SEQ:std">Standart OBD'ye dön (ATD, ATE0, ... ATSP6)</option>
   <option value="SEQ:reset">Adaptörü sıfırla (ATZ, ATE0, ... ATSP6)</option>
   <option value="SEQ:oil">Yağ hazırlık (ECU 18, ELM formatlı)</option>
  </optgroup>
  <optgroup label="Adaptör">
   <option value="ATRV">ATRV - akü voltajı</option>
   <option value="ATDP">ATDP - seçili protokol</option>
   <option value="ATSP6">ATSP6 - CAN 500k protokolü</option>
   <option value="ATAR">ATAR - cevap filtresini kaldır</option>
  </optgroup>
  <optgroup label="BMW özel">
   <option value="ATCAF0">ATCAF0 - ham CAN</option>
   <option value="ATH1">ATH1 - başlıkları göster</option>
   <option value="ATSH6F1">ATSH6F1 - gönderen kimliği</option>
   <option value="ATCRA612">ATCRA612 - DME cevap filtresi</option>
   <option value="12 03 22 43 00">12 03 22 43 00 - 4300 DID sorgusu</option>
   <option value="12 03 22 44 02">12 03 22 44 02 - 4402 DID sorgusu</option>
   <option value="22DA25">22DA25 - yağ sıcaklığı (Yağ hazırlık sonrası)</option>
   <option value="22DA251">22DA251 - yağ sıcaklığı (tek cevap bekle)</option>
  </optgroup>
  <optgroup label="Standart OBD">
   <option value="0100">0100 - desteklenen PID'ler</option>
   <option value="0105">0105 - motor suyu</option>
   <option value="010C">010C - devir</option>
   <option value="010D">010D - hız</option>
   <option value="0142">0142 - kontrol modülü voltajı</option>
  </optgroup>
 </select></div>
 <div class="row"><input id="raw" style="width:200px" placeholder="ATI veya 0105"><button onclick="sendRaw()">Gönder</button><button class="g" onclick="$('term').textContent=''">Temizle</button></div>
 <div class="small">Terminaldeki komutlar araca doğrudan gider. Yalnızca okuma (01xx, 22xx) ve AT komutları gönderin; 2E, 2F, 31, 11, 14, 27 gibi servisleri göndermeyin.</div>
 <pre id="term"></pre>
</div>

<div id="saver" style="display:none;position:fixed;left:0;top:0;right:0;bottom:0;background:#000;z-index:2147483647;touch-action:none">
 <div id="svbox" style="position:absolute;left:0;top:0;transition:transform 8s ease-in-out;color:#8e8e8e;font-weight:600;white-space:nowrap;padding:8px">
  <div style="font-size:15px;color:#555">Motor suyu</div><div style="font-size:54px;line-height:1.1"><span id="svc">--</span> °C</div>
  <div style="font-size:15px;color:#555;margin-top:8px">Motor yağı</div><div style="font-size:54px;line-height:1.1"><span id="svo">--</span> °C</div>
  <div style="font-size:12px;color:#444;margin-top:8px">dokunarak kapat</div>
 </div>
</div>
<script>
const $=id=>document.getElementById(id);
let busy=false, stopScan=false, autoBusy=false;
async function api(p){const r=await fetch(p,{cache:'no-store'});return r.text()}
async function cmd(c){return (await api('/api/cmd?c='+encodeURIComponent(c))).trim()}
const hexOk=s=>/^[0-9A-F]{4}$/.test(s);
const norm=s=>s.replace(/\s|0x/gi,'').toUpperCase();


// ---- Ekran kapanmasın (sayfa açıkken) ----
// Önce Screen Wake Lock API denenir (https ister; bu sayfa http olduğu için iPhone'da genelde yok).
// Yoksa gizli, sessiz, döngülü küçük bir video oynatılır (NoSleep yöntemi). iOS ilk dokunuşu bekler.
const WAKE_SRC='data:video/mp4;base64,AAAAIGZ0eXBpc29tAAACAGlzb21pc28yYXZjMW1wNDEAAAMubW9vdgAAAGxtdmhkAAAAAAAAAAAAAAAAAAAD6AAAB9AAAQAAAQAAAAAAAAAAAAAAAAEAAAAAAAAAAAAAAAAAAAABAAAAAAAAAAAAAAAAAABAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAgAAAlh0cmFrAAAAXHRraGQAAAADAAAAAAAAAAAAAAABAAAAAAAAB9AAAAAAAAAAAAAAAAAAAAAAAAEAAAAAAAAAAAAAAAAAAAABAAAAAAAAAAAAAAAAAABAAAAAAEAAAABAAAAAAAAkZWR0cwAAABxlbHN0AAAAAAAAAAEAAAfQAAAAAAABAAAAAAHQbWRpYQAAACBtZGhkAAAAAAAAAAAAAAAAAABAAAAAgABVxAAAAAAALWhkbHIAAAAAAAAAAHZpZGUAAAAAAAAAAAAAAABWaWRlb0hhbmRsZXIAAAABe21pbmYAAAAUdm1oZAAAAAEAAAAAAAAAAAAAACRkaW5mAAAAHGRyZWYAAAAAAAAAAQAAAAx1cmwgAAAAAQAAATtzdGJsAAAAu3N0c2QAAAAAAAAAAQAAAKthdmMxAAAAAAAAAAEAAAAAAAAAAAAAAAAAAAAAAEAAQABIAAAASAAAAAAAAAABFUxhdmM2MC4zMS4xMDIgbGlieDI2NAAAAAAAAAAAAAAAGP//AAAAMWF2Y0MBQsAe/+EAGGdCwB6mERCbARAAAAMAEAAAAwAg8WLhGAEABmjIQgOSyAAAABBwYXNwAAAAAQAAAAEAAAAUYnRydAAAAAAAAApoAAAKaAAAABhzdHRzAAAAAAAAAAEAAAACAABAAAAAABRzdHNzAAAAAAAAAAEAAAABAAAAHHN0c2MAAAAAAAAAAQAAAAEAAAACAAAAAQAAABxzdHN6AAAAAAAAAAAAAAACAAACkAAAAAoAAAAUc3RjbwAAAAAAAAABAAADXgAAAGJ1ZHRhAAAAWm1ldGEAAAAAAAAAIWhkbHIAAAAAAAAAAG1kaXJhcHBsAAAAAAAAAAAAAAAALWlsc3QAAAAlqXRvbwAAAB1kYXRhAAAAAQAAAABMYXZmNjAuMTYuMTAwAAAACGZyZWUAAAKibWRhdAAAAnIGBf//btxF6b3m2Ui3lizYINkj7u94MjY0IC0gY29yZSAxNjQgcjMxMDggMzFlMTlmOSAtIEguMjY0L01QRUctNCBBVkMgY29kZWMgLSBDb3B5bGVmdCAyMDAzLTIwMjMgLSBodHRwOi8vd3d3LnZpZGVvbGFuLm9yZy94MjY0Lmh0bWwgLSBvcHRpb25zOiBjYWJhYz0wIHJlZj0xNiBkZWJsb2NrPTE6MDowIGFuYWx5c2U9MHgxOjB4MTMxIG1lPXVtaCBzdWJtZT0xMCBwc3k9MSBwc3lfcmQ9MS4wMDowLjAwIG1peGVkX3JlZj0xIG1lX3JhbmdlPTI0IGNocm9tYV9tZT0xIHRyZWxsaXM9MiA4eDhkY3Q9MCBjcW09MCBkZWFkem9uZT0yMSwxMSBmYXN0X3Bza2lwPTEgY2hyb21hX3FwX29mZnNldD0tMiB0aHJlYWRzPTIgbG9va2FoZWFkX3RocmVhZHM9MSBzbGljZWRfdGhyZWFkcz0wIG5yPTAgZGVjaW1hdGU9MSBpbnRlcmxhY2VkPTAgYmx1cmF5X2NvbXBhdD0wIGNvbnN0cmFpbmVkX2ludHJhPTAgYmZyYW1lcz0wIHdlaWdodHA9MCBrZXlpbnQ9MjUwIGtleWludF9taW49MSBzY2VuZWN1dD00MCBpbnRyYV9yZWZyZXNoPTAgcmNfbG9va2FoZWFkPTYwIHJjPWNyZiBtYnRyZWU9MSBjcmY9NDAuMCBxY29tcD0wLjYwIHFwbWluPTAgcXBtYXg9NjkgcXBzdGVwPTQgaXBfcmF0aW89MS40MCBhcT0xOjEuMDAAgAAAABZliIIC3kxQABKrvvvrrrrrrrrrrrrwAAAABkGaHAV8Iw==';
let wl=null, wakeVid=null;
function wakeActive(){return !!wl||(wakeVid&&!wakeVid.paused);}
async function wakeOn(){
  try{
    if('wakeLock' in navigator){
      wl=await navigator.wakeLock.request('screen');
      wl.addEventListener('release',()=>{wl=null;});
      $('wk').textContent='ekran açık kalır';return;
    }
  }catch(e){}
  try{
    if(!wakeVid){
      wakeVid=document.createElement('video');
      wakeVid.setAttribute('playsinline','');wakeVid.setAttribute('muted','');
      wakeVid.muted=true;wakeVid.loop=true;wakeVid.src=WAKE_SRC;
      wakeVid.style.cssText='position:fixed;left:0;top:0;width:2px;height:2px;opacity:0.01;pointer-events:none';
      document.body.appendChild(wakeVid);
    }
    await wakeVid.play();
    $('wk').textContent='ekran açık kalır';
  }catch(e){$('wk').textContent='bir kez ekrana dokunun';}
}
function wakeOff(){
  if(wl){try{wl.release();}catch(e){} wl=null;}
  if(wakeVid){try{wakeVid.pause();}catch(e){}}
  $('wk').textContent='';
}
function wakeToggle(cb){if(cb.checked)wakeOn();else wakeOff();}
['touchend','click'].forEach(ev=>document.addEventListener(ev,()=>{if($('keep').checked&&!wakeActive())wakeOn();},{passive:true}));
document.addEventListener('visibilitychange',()=>{if(document.visibilityState==='visible'&&$('keep').checked)wakeOn();});
wakeOn();

// ---- Ekran koruyucu (OLED yanmasına karşı): sayfa dokunulmazsa siyah, hareketli, soluk bir katman açılır ----
const SAVER_IDLE_MS=30000, WATER_LIMIT=118, OIL_LIMIT=120;
let svTimer=null, svShown=false, svMove=null;
function svPlace(){
  const b=$('svbox'), W=Math.max(innerWidth-b.offsetWidth,0), H=Math.max(innerHeight-b.offsetHeight,0);
  b.style.transform='translate('+Math.round(Math.random()*W)+'px,'+Math.round(Math.random()*H)+'px)';
}
function svShow(force){
  if(svShown)return;
  if(!force&&(!$('sv').checked||busy)){svArm();return;}   // test/tarama sürerken açılmaz
  svShown=true;$('saver').style.display='block';svPlace();
  svMove=setInterval(svPlace,8000);
}
function svHide(){
  if(!svShown)return;
  svShown=false;$('saver').style.display='none';clearInterval(svMove);
}
function svArm(){
  clearTimeout(svTimer);
  if($('sv').checked)svTimer=setTimeout(svShow,SAVER_IDLE_MS);
}
function svSync(){                                   // asıl paneldeki değerleri katmana kopyala
  const c=$('coolant').textContent, o=$('oil').textContent;
  $('svc').textContent=c;$('svo').textContent=o;
  $('svc').style.color=(parseInt(c)>=WATER_LIMIT)?'#ff453a':'';
  $('svo').style.color=(parseInt(o)>=OIL_LIMIT)?'#ff453a':'';
}
['pointerdown','touchstart','keydown'].forEach(ev=>document.addEventListener(ev,()=>{if(!svShown)svArm();},{passive:true,capture:true}));
$('saver').addEventListener('pointerdown',e=>{e.preventDefault();svHide();svArm();});
setInterval(svSync,1000);
svArm();

async function status(){
  try{const s=JSON.parse(await api('/api/status'));
   if(!window.synced){$('sta').checked=s.sta;window.synced=1;}
   if(!autoBusy)$('poll').checked=s.auto;
   $('d1').className='dot '+(s.wifi?'on':'');$('d2').className='dot '+(s.tcp?'on':'');$('d3').className='dot '+(s.ready?'on':'');
  }catch(e){}
}
async function poll(){
  try{const t=JSON.parse(await api('/api/gauge'));
   $('coolant').textContent=t.c===null?'--':t.c;      // eski değer gösterilmez: ESP32 süresi dolunca null döner
   $('oil').textContent=t.o===null?'--':t.o;
   $('tmsg').textContent=(t.auto?'otomatik okuma açık  ':'')+((t.ok||!t.auto)?'':(t.msg||'')+'  ')+'yağ turu: '+t.oOk+' başarılı / '+t.oFail+' hatalı'+(t.oMsg?'  | son yağ hatası: '+t.oMsg:'');
  }catch(e){$('tmsg').textContent='ESP32 yanıt vermedi';}
}
async function autoToggle(cb){
  autoBusy=true;
  try{
    const r=(await api('/api/auto?on='+(cb.checked?1:0))).trim();
    if(r==='STA-KAPALI'){cb.checked=false;$('tmsg').textContent="Önce 'adaptöre bağlan' kutusunu işaretleyin";}
  }catch(e){cb.checked=false;}
  autoBusy=false;
}
async function pauseAuto(){   // manuel işlemden önce otomatik okumayı durdur ve döngünün bitmesini bekle
  autoBusy=true;$('poll').checked=false;
  try{await api('/api/auto?on=0');}catch(e){}
  for(let i=0;i<40;i++){
    try{const s=JSON.parse(await api('/api/status'));if(!s.inPoll)break;}catch(e){}
    await new Promise(r=>setTimeout(r,300));
  }
  autoBusy=false;
}
async function readVolt(){
  try{const j=JSON.parse(await api('/api/volt'));return j.ok?j.v:null}catch(e){return null}
}
async function voltLoop(){
  if(busy||!$('sta').checked)return;
  busy=true;
  const v=await readVolt();
  $('volt').textContent=v===null?'--':v.toFixed(1);
  busy=false;
}
async function voltCheck(){
  const v=await readVolt();
  if(v===null)return true;
  $('volt').textContent=v.toFixed(1);
  if(v<12.0)return confirm('Akü voltajı '+v.toFixed(1)+' V (düşük). Motor çalışmıyorsa akü zorlanır ve sonuçlar güvenilmez olabilir. Devam edilsin mi?');
  return true;
}
setInterval(status,2000);setInterval(poll,2000);setInterval(voltLoop,10000);

async function restore(){busy=true;await pauseAuto();$('tmsg').textContent='Sıfırlanıyor...';await api('/api/init');$('tmsg').textContent='';busy=false;}

async function setup(logFn){
  const ecu=norm($('ecu').value).padStart(2,'0');
  const rx=(0x600+parseInt(ecu,16)).toString(16).toUpperCase();
  const seq=$('mode').value==='raw'
   ?['ATSP6','ATCAF0','ATH1','ATSH6F1','ATCRA'+rx]
   :['ATSP6','ATH1','ATSH6F1','ATCEA'+ecu,'ATCRA'+rx,'ATTAF1'];
  for(let n=1;n<=3;n++){
    await api('/api/init');
    let ok=true;
    for(const c of seq){
      const r=await cmd(c);
      if(logFn)logFn('> '+c+'  '+r);
      if(/SIFIRLANDI|YANITSIZ|bagli degil/i.test(r)||!/OK/.test(r)){
        ok=false;if(logFn)logFn('  (hazirlik bozuldu, '+n+'. deneme, bastan basliyor)');break;
      }
    }
    if(ok)return ecu;
  }
  throw new Error('Adaptor hazirlik dizisini 3 denemede tamamlayamadi. Adaptoru cikarip 10 sn sonra takin.');
}
function frame(ecu,did){
  return $('mode').value==='raw'?`${ecu} 03 22 ${did.slice(0,2)} ${did.slice(2)}`:`22${did}`;
}
function decode(resp,did){
  for(const l of resp.split('\n')){
    const c=l.replace(/\s/g,'').toUpperCase();
    let i=c.indexOf('62'+did);
    if(i>=0){
      let d=c.slice(i+6).match(/.{2}/g)||[];
      const n=parseInt(c.slice(i-2,i),16);
      if(n>=4&&n<=7&&d.length>=n-3)d=d.slice(0,n-3);
      const b=d.map(x=>parseInt(x,16));
      let t='Olumlu yanıt. Veri: '+d.join(' ');
      if(b.length===1)t+=`\n  ham=${b[0]}  ham-40=${b[0]-40}  ham-48=${b[0]-48}  ham-64=${b[0]-64}  (ham-64)*0.78=${((b[0]-64)*0.78).toFixed(1)}  ham/2=${b[0]/2}`;
      if(b.length>=2){const u=b[0]*256+b[1],s=u>32767?u-65536:u;
        t+=`\n  A-64=${b[0]-64}  B-64=${b[1]-64}  A-40=${b[0]-40}  B-40=${b[1]-40}`;
        t+=`\n  (A-64)*0.78=${((b[0]-64)*0.78).toFixed(1)}  (B-64)*0.78=${((b[1]-64)*0.78).toFixed(1)}`;
        t+=`\n  u16-48=${u-48}  u16=${u}  /10=${u/10}  /100=${u/100}  işaretli/10=${s/10}`;}
      return {kind:'ok',text:t};
    }
    i=c.indexOf('7F22');
    if(i>=0){
      const code=c.slice(i+4,i+6);
      const m={'31':'ID desteklenmiyor','11':'servis desteklenmiyor','12':'alt fonksiyon yok','22':'koşullar uygun değil','33':'güvenlik erişimi gerekli','10':'genel ret'};
      return {kind:'neg',code,text:`Negatif yanıt (7F 22 ${code}): ${m[code]||'bilinmeyen'}`};
    }
  }
  if(/NO DATA|UNABLE|ERROR|\?/i.test(resp))return {kind:'none',text:'Yanıt yok: '+resp};
  return {kind:'other',text:'Ham: '+resp};
}

async function testOne(){
  const did=norm($('did').value);
  if(!hexOk(did)){$('res').textContent='DID 4 haneli hex olmalı (ör. 4A1B)';return;}
  busy=true;await pauseAuto();
  if(!(await voltCheck())){$('res').textContent='İptal edildi (düşük voltaj).';busy=false;return;}
  $('res').textContent='Hazırlanıyor...';
  try{
    let log=[];
    const ecu=await setup(x=>{log.push(x);$('res').textContent=log.join('\n')});
    const f=frame(ecu,did);
    const r=await cmd(f);
    const d=decode(r,did);
    $('res').textContent=log.join('\n')+`\n\n> ${f}\n${r}\n\n${d.text}`;
  }catch(e){$('res').textContent='Hata: '+e;}
  await api('/api/init');busy=false;
}

async function scan(){
  const a=parseInt(norm($('s0').value),16),b=parseInt(norm($('s1').value),16);
  if(isNaN(a)||isNaN(b)||b<a||b-a>2048){$('prog').textContent='Aralık geçersiz (en fazla 2048 ID)';return;}
  busy=true;await pauseAuto();stopScan=false;$('scanres').textContent='';
  if(!(await voltCheck())){$('prog').textContent='İptal edildi (düşük voltaj).';busy=false;return;}
  try{
    const ecu=await setup(null);
    for(let v=a;v<=b&&!stopScan;v++){
      const did=v.toString(16).toUpperCase().padStart(4,'0');
      $('prog').textContent=`Deneniyor: ${did}  (${v-a+1}/${b-a+1})`;
      const r=await cmd(frame(ecu,did));
      const d=decode(r,did);
      if(d.kind==='ok'||(d.kind==='neg'&&d.code!=='31'&&d.code!=='11')){
        $('scanres').textContent+=`${did}: ${d.text.replace(/\n\s+/g,' | ')}\n`;
      }
    }
    $('prog').textContent=stopScan?'Durduruldu':'Tarama bitti';
  }catch(e){$('prog').textContent='Hata: '+e;}
  await api('/api/init');busy=false;
}

function tlog(s){const t=$('term');t.textContent+=s+'\n';t.scrollTop=t.scrollHeight}
async function runCmd(c){
  tlog('> '+c);
  try{tlog((await cmd(c))||'(yanıt yok)');}catch(e){tlog('Hata: '+e);}
  tlog('');
}
async function sendRaw(){
  const c=$('raw').value.trim();if(!c)return;
  busy=true;await pauseAuto();await runCmd(c);busy=false;
}
const SEQS={
  bmw:['ATSP6','ATCAF0','ATH1','ATSH6F1','ATCRA612'],
  std:['ATD','ATE0','ATL0','ATS0','ATH0','ATSP6'],
  reset:['ATZ','ATE0','ATL0','ATS0','ATH0','ATSP6'],
  oil:['ATSP6','ATH1','ATSH6F1','ATCRA618','ATCEA18','ATTAF1','ATFCSH6F1','ATFCSD18300000','ATFCSM1']
};
async function menuSend(sel){
  const v=sel.value;sel.selectedIndex=0;if(!v)return;
  busy=true;await pauseAuto();
  if(v.startsWith('SEQ:')){for(const c of SEQS[v.slice(4)])await runCmd(c);}
  else await runCmd(v);
  busy=false;
}
</script></body></html>
)rawliteral";

// ---- Gösterge sayfası (ana sayfa): siyah zemin, üstte su, altta yağ yayı ----
#include "gauge_page.h"
#include "ekran_gauge.h"            // GC9A01 yuvarlak ekran (GFX Library for Arduino gerekir)
#include "ekran_anim.h"             // acilis ekrani ("BMW" yazisi) + kadran taramasi

void setup() {
  setCpuFrequencyMhz(80);                     // 80 MHz (menu ayarindan bagimsiz)
  Serial.begin(115200);
  bootReason = (int)esp_reset_reason();
  dspInit();                                  // ekran: WiFi'dan once baslat
  if (bootReason != ESP_RST_SW) {             // acilis ekrani + kadran taramasi: sadece guc verilince / reset tusunda; otomatik (yazilim) yeniden baslatmada yok
    setCpuFrequencyMhz(160);                  // acilis ekrani icin gecici (sonra 80 MHz'e doner)
    animPlay();
    dspRepaintFlag = true;                    // acilis ekranindan sonra dogrudan veri ekrani (kadran taramasi kaldirildi; animSweep() hazir, istenirse tekrar eklenebilir)
    setCpuFrequencyMhz(80);
  }
  Serial.printf("Reset nedeni: %d\n", bootReason);
  WiFi.mode(AP_ENABLED ? (AUTO_START ? WIFI_AP_STA : WIFI_AP) : WIFI_STA);   // AP_ENABLED=false: kendi ağı yok
  if (AP_ENABLED) WiFi.softAP(AP_SSID, AP_PASS);
  WiFi.setTxPower(WIFI_TX); WiFi.setSleep(true);       // TX gücü ısınmayı belirler. Uyku kapatma (setSleep) bağlantı gecikmesini azaltmak içindir; tüketimi ve ısınmayı artırabilir
  WiFi.setAutoReconnect(true);
  if (AUTO_START) {                         // bağımsız çalışma: adaptöre bağlan ve okumaya başla
    staWanted = true;
    WiFi.begin(OBD_SSID, OBD_PASS);
    resumeAuto();
  }

  server.on("/", []() { server.send_P(200, "text/html", INDEX_GAUGE); });          // gösterge (ana sayfa)
  server.on("/test", []() { server.send_P(200, "text/html", INDEX_HTML); });       // test ve bakım arayüzü
  server.on("/api/sta", handleSta);
  server.on("/api/status", handleStatus);
  server.on("/api/auto", handleAuto);
  server.on("/api/init", handleInit);
  server.on("/api/cmd", handleCmd);
  server.on("/api/gauge", handleGauge);
  server.on("/api/volt", handleVolt);
  server.begin();

  if (AP_ENABLED) { Serial.print("AP IP: "); Serial.println(WiFi.softAPIP()); }   // genelde 192.168.4.1
  else Serial.println("AP kapali: sadece adaptore (V-LINK) baglanilir");
}

void wifiWatchdog() {                        // adaptör WiFi'sini izler; AP'ye dokunmaz
  static unsigned long last = 0, downSince = 0;
  static unsigned int tries = 0;
  if (!staWanted || WiFi.status() == WL_CONNECTED) { downSince = 0; tries = 0; return; }
  if (downSince == 0) downSince = millis();
  unsigned long gap = 10000UL * (tries < 5 ? tries + 1 : 6);   // adaptör yoksa seyrekleşir: 10, 20, ... 60 sn (ısınmayı sınırlar)
  if (millis() - last < gap) return;
  last = millis();
  tries++;
  wl_status_t s = WiFi.status();
  Serial.printf("Adaptor WiFi'si yok (durum %d). 1=SSID bulunamadi, 4=baglanamadi, 5=baglanti kayboldu, 6=kopuk\n", (int)s);
  if (s == WL_NO_SSID_AVAIL || s == WL_CONNECT_FAILED) {
    WiFi.begin(OBD_SSID, OBD_PASS);
  } else if (millis() - downSince > 30000) {   // 30 sn'dir bağlanamıyorsa baştan dene (bağlanma sürerken dokunma)
    WiFi.disconnect(false, false);
    WiFi.begin(OBD_SSID, OBD_PASS);
    downSince = millis();
  }
}

void serialTelemetry() {                     // 5 sn'de bir önbellekteki değerleri Serial Monitor'e yaz (adaptöre yeni istek yok)
  static unsigned long last = 0;
  if (millis() - last < 5000) return;
  last = millis();
  unsigned long now = millis();
  bool wF = (waterC != -999) && (now - waterT <= WATER_STALE_MS);
  bool oF = (oilC != -999) && (now - oilT <= OIL_STALE_MS);
  bool vF = (battV > 0) && (now - battT <= VOLT_STALE_MS);
  Serial.printf("WiFi:%s  Su:%s  Yag:%s  Aku:%s  IP:%s\n",
    WiFi.status() == WL_CONNECTED ? "bagli" : "yok",
    wF ? (String(waterC) + "C").c_str() : "--",
    oF ? (String(oilC) + "C").c_str() : "--",
    vF ? (String(battV, 1) + "V").c_str() : "--",
    WiFi.localIP().toString().c_str());
  // --- TANI: ısınma sebebini ayırt etmek için (WiFi modu, AP, TX gücü, işlemci, RSSI) ---
  const char* modes[] = {"KAPALI", "STA", "AP", "AP+STA"};
  int tx = (int)WiFi.getTxPower();                       // birim: 0.25 dBm
  Serial.printf("  TANI mod=%s  AP_istemci=%d  AP_ssid='%s'  TX=%.1fdBm  CPU=%dMHz  RSSI=%d  uyku=%d  bosHeap=%u  reset=%d\n",
    modes[(int)WiFi.getMode() & 3], WiFi.softAPgetStationNum(), WiFi.softAPSSID().c_str(), tx / 4.0, (int)getCpuFrequencyMhz(),
    (int)WiFi.RSSI(), (int)WiFi.getSleep(), (unsigned)ESP.getFreeHeap(), bootReason);
}

void loop() {
  {
    unsigned long n = millis();
    bool wF = (waterC != -999) && (n - waterT <= WATER_STALE_MS);
    bool oF = (oilC != -999) && (n - oilT <= OIL_STALE_MS);
    bool vF = (battV > 0) && (n - battT <= VOLT_STALE_MS);
    displayTick(wF, waterC, oF, oilC, vF, battV);     // ekran: 10 Hz, sadece degisen kisimlar cizilir
  }
  server.handleClient();
  serialTelemetry();
  if (staApplyPending) { staApplyPending = false; applySta(); }
  pollTick();
  wifiWatchdog();
  if (NODATA_RESTART_MS > 0 && autoPoll && staWanted && millis() - waterT > NODATA_RESTART_MS) {   // uzun süredir su verisi yok: takılma ihtimaline karşı yeniden başlat
    Serial.println("10 dk su verisi yok: yeniden baslatiliyor");
    delay(100);
    ESP.restart();
  }
  if (!autoPoll && manualPaused && staWanted && AUTO_RESUME_MS > 0 && millis() - lastManual > AUTO_RESUME_MS) resumeAuto();
  delay(2);                                  // işlemciyi boşuna yormayalım (ısınma)
}
