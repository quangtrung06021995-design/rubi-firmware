// Rubi - firmware bo ESP32-C3 Zero tren robot: dieu khien den LED (phan 1).
// Nap bang Arduino IDE: Board = "ESP32C3 Dev Module", USB CDC On Boot = Enabled. Thu vien: Adafruit NeoPixel.
//
// Chan:
//   GPIO8  = DIN den 2 ang-ten APA106 (qua 330 ohm)
//   GPIO10 = DIN day LED WS2812B (nguc 3 + chan bun trai 6 + chan bun phai 6 = 15 den, noi tiep theo thu tu nay) (qua 330 ohm)
//   GPIO4  = TRIG chung 3 sieu am HC-SR04P (cap 3V3);  GPIO3 = ECHO TRAI, GPIO1 = ECHO GIUA, GPIO0 = ECHO PHAI
//   GPIO21 (TX) -> GPIO18 (RX) DevKit,  GPIO20 (RX) <- GPIO19 (TX) DevKit,  UART 115200, muc 3,3 V
//
// Lenh tu DevKit (mot dong, ket thuc bang \n), gui lai moi 2 giay:
//   L<mask>,<mau>,<kieu>
//     mask : bit0 = den nguc, bit1 = chan bun trai, bit2 = chan bun phai, bit3 = 2 den ang-ten (15 = bat het, 0 = tat het)
//     mau  : 0 xanh duong, 1 hong, 2 vang, 3 luc, 4 cau vong
//     kieu : 0 dung yen, 1 nhay cham (dang nghe / di theo)
// Mat lenh tu DevKit qua 10 giay: giu trang thai cuoi, khong tat den.
// Sieu am: bo nay do 3 sieu am ~15 lan/giay va bao DevKit moi 0,25 giay:  S<trai>,<giua>,<phai>  (mm; 9999 = khong thay vat / khong co tin hieu).
// DevKit chi hien thi len trang web de kiem tra (chua dung de chan xe).
//
// CAP NHAT QUA MANG (OTA), giong DevKit: khi bat nguon, bo nay gui "Q" xin Wi-Fi; DevKit tra loi "W<ten>\t<mat khau>";
// bo noi Wi-Fi, doc manifest nhanh ota-c3zero tren GitHub, neu co ban moi thi tu tai, nap, khoi dong lai. Moi lan bat nguon kiem tra mot lan.
// Bo nay bao phien ban cho DevKit moi 5 giay ("V<ban>") de trang web hien thi.
// LAN DAU nap bang cap USB (Partition Scheme mac dinh cua ESP32C3 Dev Module da co cho OTA); tu lan sau tu cap nhat.
#include <Adafruit_NeoPixel.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <Update.h>

const char* FW_VERSION    = "dev";   // GitHub Actions doi thanh 1.0.<so lan build>
#define OTA_MANIFEST_URL "https://raw.githubusercontent.com/quangtrung06021995-design/rubi-firmware/ota-c3zero/manifest.json"

#define PIN_ANT    8
#define PIN_STRIP  10
#define N_ANT      2
#define N_CHEST    3
#define N_FL       6
#define N_FR       6
#define N_STRIP    (N_CHEST + N_FL + N_FR)
// Thu tu that tren day (tu bo den di ra): chan bun PHAI (6) -> chan bun TRAI (6) -> NGUC (3, o cuoi day)
#define FL_FIRST   N_FR                 // chi so den chan bun trai dau tien
#define CH_FIRST   (N_FR + N_FL)        // chi so den nguc dau tien
static inline int segOf(int i) { return i < N_FR ? 2 : (i < CH_FIRST ? 1 : 0); }   // 0 nguc, 1 chan bun trai, 2 chan bun phai

// Neu mau hien sai (vd. do thanh xanh la) doi NEO_GRB thanh NEO_RGB cho day tuong ung
Adafruit_NeoPixel ant(N_ANT, PIN_ANT, NEO_RGB + NEO_KHZ800);   // APA106 nhan mau theo thu tu R-G-B (khac WS2812B la G-R-B), nen dung NEO_RGB
Adafruit_NeoPixel strip(N_STRIP, PIN_STRIP, NEO_GRB + NEO_KHZ800);

// ---------------- Sieu am HC-SR04P x3 (TRIG chung, ECHO rieng) ----------------
#define PIN_US_TRIG 4
const uint8_t PIN_US_ECHO[3] = {3, 1, 0};     // trai, giua, phai
volatile uint32_t g_usRise[3] = {0, 0, 0};
volatile uint32_t g_usWidth[3] = {0, 0, 0};
volatile bool     g_usDone[3] = {false, false, false};
int g_usMm[3] = {9999, 9999, 9999};
uint32_t g_usTrigAt = 0;
bool g_usListening = false;

void IRAM_ATTR usIsr(void* arg) {
    int i = (int)(intptr_t)arg;
    uint32_t t = micros();
    if (digitalRead(PIN_US_ECHO[i])) { g_usRise[i] = t; }
    else if (g_usRise[i] != 0) { g_usWidth[i] = t - g_usRise[i]; g_usRise[i] = 0; g_usDone[i] = true; }
}

void usTrigger() {
    for (int i = 0; i < 3; i++) { g_usDone[i] = false; g_usRise[i] = 0; }
    digitalWrite(PIN_US_TRIG, HIGH);
    delayMicroseconds(12);
    digitalWrite(PIN_US_TRIG, LOW);
    g_usTrigAt = millis();
    g_usListening = true;
}

void usCollect() {   // goi sau khi cho ~32 ms ke tu luc phat
    for (int i = 0; i < 3; i++) {
        if (g_usDone[i]) {
            uint32_t w = g_usWidth[i];                 // micro giay; mm = w * 0,1715
            g_usMm[i] = (w < 150 || w > 25000) ? 9999 : (int)(w * 0.1715f);
        } else g_usMm[i] = 9999;
    }
    g_usListening = false;
}

// Luc dang sac DevKit gui "K<n>,<mau>,<nhap nhay>" moi giay: 3 den nguc thanh vach pin (n den sang, mau 0 xanh la / 1 vang / 2 do,
// den ke tiep nhap nhay neu nhap nhay = 1). Het sac thi gui "K-"; qua 4 s khong nghe K cung tu tro lai binh thuong.
uint32_t g_chgUntil = 0;
int g_chgN = 0, g_chgColor = 0, g_chgBlink = 0;
static const uint8_t CHG_COL[3][3] = { {30, 220, 90}, {255, 190, 20}, {255, 40, 30} };

// Nhac dang phat: DevKit gui "N" moi nhip. Moi nhip den LED doi mau (nhay sang roi dim dan), hai ben bun xe sang luan phien.
// Qua 2,5 s khong co nhip thi tro lai hieu ung binh thuong. Phan nao dang TAT trong cai dat den thi van tat.
uint32_t g_beatAt = 0, g_musicUntil = 0;
uint32_t g_beatN = 0;
const uint8_t BRIGHT_MUSIC_LO = 28, BRIGHT_MUSIC_HI = 120;

uint32_t scaleRgb(uint32_t c, float f) {
    uint8_t r = (c >> 16) & 255, g = (c >> 8) & 255, b = c & 255;
    return ((uint32_t)(r * f) << 16) | ((uint32_t)(g * f) << 8) | (uint32_t)(b * f);
}

uint8_t g_mask = 0x0F;
uint8_t g_color = 0;
uint8_t g_eff = 0;
const uint8_t BRIGHT = 60;

static const uint8_t PALETTE[4][3] = {
    {0, 90, 255},     // xanh duong
    {255, 60, 140},   // hong
    {255, 190, 20},   // vang
    {30, 220, 90},    // luc
};

uint32_t colorAt(Adafruit_NeoPixel& s, uint8_t color, int idx, int n, uint32_t now) {
    if (color == 4) {   // cau vong troi theo thoi gian
        uint16_t hue = (uint16_t)((now * 8) + idx * (65536 / (n > 0 ? n : 1)));
        return s.gamma32(s.ColorHSV(hue));
    }
    const uint8_t* p = PALETTE[color < 4 ? color : 0];
    return s.Color(p[0], p[1], p[2]);
}

void render(uint32_t now) {
    bool music = (int32_t)(g_musicUntil - now) > 0;
    float env = 0;
    uint16_t hue = (uint16_t)(g_beatN * 9000u);   // moi nhip nhay sang mot mau khac
    if (music) {
        uint32_t dt = now - g_beatAt;
        env = dt >= 350 ? 0.0f : 1.0f - dt / 350.0f;
        uint8_t b = BRIGHT_MUSIC_LO + (uint8_t)(env * (BRIGHT_MUSIC_HI - BRIGHT_MUSIC_LO));
        ant.setBrightness(b); strip.setBrightness(b);
    } else {
        ant.setBrightness(BRIGHT); strip.setBrightness(BRIGHT);
    }
    // nhay cham: sang 700 ms, mo 700 ms
    bool lit = (g_eff == 0) || ((now / 700) % 2 == 0);
    for (int i = 0; i < N_ANT; i++) {
        uint32_t c;
        if (!(g_mask & 8)) c = 0;
        else if (music) c = ant.gamma32(ant.ColorHSV((uint16_t)(hue + 32768u + i * 20000u)));
        else c = lit ? colorAt(ant, g_color, i, N_ANT, now) : 0;
        ant.setPixelColor(i, c);
    }
    ant.show();
    bool chg = (int32_t)(g_chgUntil - now) > 0;
    for (int i = 0; i < N_STRIP; i++) {
        if (chg && segOf(i) == 0) {   // den nguc = vach pin
            const uint8_t* q = CHG_COL[g_chgColor];
            int k = i - CH_FIRST;   // 0..2 trong cum nguc
            bool lit2 = k < g_chgN || (k == g_chgN && g_chgBlink && ((now / 600) % 2 == 0));
            strip.setPixelColor(i, lit2 ? strip.Color(q[0], q[1], q[2]) : 0);
            continue;
        }
        bool on = false;
        { int sg = segOf(i); on = (sg == 0) ? (g_mask & 1) : (sg == 1) ? (g_mask & 2) : (g_mask & 4); }
        if (music) {
            uint32_t c = 0;
            if (on) {
                c = strip.gamma32(strip.ColorHSV((uint16_t)(hue + i * 1800u)));
                if (segOf(i) != 0) {   // hai ben bun xe sang luan phien theo nhip, ben kia dim
                    int side = (segOf(i) == 1) ? 0 : 1;
                    if ((int)(g_beatN & 1) != side) c = scaleRgb(c, 0.3f);
                }
            }
            strip.setPixelColor(i, c);
            continue;
        }
        strip.setPixelColor(i, (lit && on) ? colorAt(strip, g_color, i, N_STRIP, now) : 0);
    }
    strip.show();
}

String g_line;
String g_wifiSsid, g_wifiPass;
bool g_gotCreds = false;
bool g_otaDone = false;

String jsonGet(const String& s, const char* key) {
    String k = String("\"") + key + "\"";
    int i = s.indexOf(k);
    if (i < 0) return "";
    i = s.indexOf(':', i + k.length());
    if (i < 0) return "";
    i++;
    while (i < (int)s.length() && (s[i] == ' ' || s[i] == '"')) i++;
    int j = i;
    while (j < (int)s.length() && s[j] != '"' && s[j] != ',' && s[j] != '}') j++;
    return s.substring(i, j);
}

void otaWhite() {
    for (int i = 0; i < N_ANT; i++) ant.setPixelColor(i, ant.Color(255, 255, 255));
    ant.show();
    strip.clear(); strip.show();
}

void otaCheck() {
    Serial.printf("OTA: noi Wi-Fi \"%s\" (mat khau %d ky tu)...\n", g_wifiSsid.c_str(), (int)g_wifiPass.length());
    WiFi.persistent(false);
    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(true);
    WiFi.setSleep(false);
    // Nhieu bo C3 mini co ang-ten/nguon yeu: cong suat phat qua cao lam khong noi duoc Wi-Fi -> ha xuong.
    WiFi.setTxPower(WIFI_POWER_8_5dBm);
    for (int lan = 1; lan <= 3 && WiFi.status() != WL_CONNECTED; lan++) {
        WiFi.disconnect(true);
        delay(300);
        WiFi.begin(g_wifiSsid.c_str(), g_wifiPass.c_str());
        uint32_t t0 = millis();
        while (WiFi.status() != WL_CONNECTED && millis() - t0 < 12000) delay(200);
        Serial.printf("OTA: lan %d, trang thai Wi-Fi = %d\n", lan, (int)WiFi.status());   // 1 khong thay mang, 4 sai mat khau/tu choi, 6 mat ket noi
    }
    if (WiFi.status() != WL_CONNECTED) { Serial.println("OTA: khong noi duoc Wi-Fi"); return; }
    Serial.printf("OTA: da noi Wi-Fi, IP %s\n", WiFi.localIP().toString().c_str());

    String body;
    {
        WiFiClientSecure cl; cl.setInsecure();
        HTTPClient http;
        http.setFollowRedirects(HTTPC_FORCE_FOLLOW_REDIRECTS);
        http.setTimeout(15000);
        if (!http.begin(cl, OTA_MANIFEST_URL)) return;
        int code = http.GET();
        if (code != 200) { Serial.printf("OTA: manifest ma %d\n", code); http.end(); return; }
        body = http.getString();
        http.end();
    }
    String ver = jsonGet(body, "version"), url = jsonGet(body, "url"), md5 = jsonGet(body, "md5");
    if (ver.length() == 0 || url.length() == 0) return;
    Serial.printf("OTA: dang chay %s, tren GitHub %s\n", FW_VERSION, ver.c_str());
    if (ver == FW_VERSION) return;

    otaWhite();   // bao hieu dang cap nhat: 2 den ang-ten trang, tat dai den
    WiFiClientSecure cl2; cl2.setInsecure();
    HTTPClient h2;
    h2.setFollowRedirects(HTTPC_FORCE_FOLLOW_REDIRECTS);
    h2.setTimeout(15000);
    if (!h2.begin(cl2, url)) return;
    int code2 = h2.GET();
    int len = h2.getSize();
    if (code2 != 200 || len <= 0) { h2.end(); return; }
    if (!Update.begin(len)) { h2.end(); return; }
    if (md5.length() == 32) Update.setMD5(md5.c_str());
    WiFiClient* st = h2.getStreamPtr();
    uint8_t buf[1024];
    int got = 0;
    uint32_t lastData = millis();
    bool loi = false;
    while (got < len) {
        size_t avail = st->available();
        if (avail) {
            int r = st->readBytes(buf, avail > sizeof(buf) ? sizeof(buf) : avail);
            if (r <= 0) continue;
            if (Update.write(buf, r) != (size_t)r) { loi = true; break; }
            got += r; lastData = millis();
        } else {
            if (!h2.connected()) break;
            if (millis() - lastData > 20000) { loi = true; break; }
            delay(2);
        }
    }
    h2.end();
    if (loi || got != len) { Update.abort(); Serial.println("OTA: that bai, giu ban cu"); return; }
    if (!Update.end(true)) { Serial.println("OTA: that bai khi ket thuc, giu ban cu"); return; }
    Serial.println("OTA: xong, khoi dong lai");
    delay(300);
    ESP.restart();
}

void handleLine(const String& s) {
    if (s.length() >= 1 && s[0] == 'N') {   // mot nhip nhac
        g_beatAt = millis(); g_musicUntil = g_beatAt + 2500; g_beatN++;
        return;
    }
    if (s.length() >= 3 && s[0] == 'W') {
        int k = s.indexOf('\t');
        if (k > 1) { g_wifiSsid = s.substring(1, k); g_wifiPass = s.substring(k + 1); g_gotCreds = true; }
        return;
    }
    if (s.length() >= 2 && s[0] == 'K') {
        if (s[1] == '-') { g_chgUntil = 0; return; }
        int n = 0, c = 0, b = 0;
        if (sscanf(s.c_str() + 1, "%d,%d,%d", &n, &c, &b) == 3) {
            g_chgN = constrain(n, 0, 3); g_chgColor = constrain(c, 0, 2); g_chgBlink = b ? 1 : 0;
            g_chgUntil = millis() + 4000;
        }
        return;
    }
    if (s.length() < 2 || s[0] != 'L') return;
    int c1 = s.indexOf(',');
    int c2 = s.indexOf(',', c1 + 1);
    if (c1 < 2 || c2 < 0) return;
    g_mask = constrain(s.substring(1, c1).toInt(), 0, 15);
    g_color = constrain(s.substring(c1 + 1, c2).toInt(), 0, 4);
    g_eff = constrain(s.substring(c2 + 1).toInt(), 0, 1);
}

void setup() {
    pinMode(PIN_US_TRIG, OUTPUT); digitalWrite(PIN_US_TRIG, LOW);
    for (int i = 0; i < 3; i++) { pinMode(PIN_US_ECHO[i], INPUT); attachInterruptArg(PIN_US_ECHO[i], usIsr, (void*)(intptr_t)i, CHANGE); }
    Serial.begin(115200);
    Serial1.begin(115200, SERIAL_8N1, 20, 21);   // RX=20, TX=21
    ant.begin();   ant.setBrightness(BRIGHT);
    strip.begin(); strip.setBrightness(BRIGHT);
    render(millis());
}

void loop() {
    while (Serial1.available()) {
        char ch = (char)Serial1.read();
        if (ch == '\n' || ch == '\r') { handleLine(g_line); g_line = ""; }
        else if (g_line.length() < 120) g_line += ch;
    }
    static uint32_t last = 0, verAt = 0, qAt = 0, usSendAt = 0;
    uint32_t now = millis();
    // Do sieu am: phat xung, nghe ~32 ms (trong luc nghe KHONG ve LED de khoi lam lech thoi gian), roi doc ket qua + ve LED + phat xung tiep.
    if (g_usListening) {
        if (now - g_usTrigAt >= 32) {
            usCollect();
            render(now); last = now;
            usTrigger();
        }
    } else {
        usTrigger();
    }
    if (now - usSendAt >= 250) { usSendAt = now; Serial1.printf("S%d,%d,%d\n", g_usMm[0], g_usMm[1], g_usMm[2]); }
    if (now - verAt > 5000) { verAt = now; Serial1.printf("V%s\n", FW_VERSION); }
    if (!g_otaDone && !g_gotCreds && now - qAt > 10000) { qAt = now; Serial1.print("Q\n"); }   // xin Wi-Fi tu DevKit
    if (!g_otaDone && g_gotCreds) {
        g_otaDone = true;     // moi lan bat nguon chi kiem tra mot lan
        otaCheck();
        WiFi.disconnect(true);
        WiFi.mode(WIFI_OFF);
    }
}
