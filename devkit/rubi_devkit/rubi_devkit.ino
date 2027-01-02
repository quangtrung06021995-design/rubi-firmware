// Rubi - firmware cho ESP32 DevKit 30 chan (dieu khien 2 motor qua TB6612 + do pin).
// Nap bang Arduino IDE:  Board = "ESP32 Dev Module",  Upload Speed 115200,  Serial Monitor 115200 baud, "Newline".
//
// KHI THU LAN DAU: NHAC BANH XE KHOI MAT BAN (hoac lat nguoc robot) de banh quay tu do.
//
// Chan DevKit (DUNG THEO SO DO DIEN CHINH THUC 23/11/2026, trang 4 va 9):
//   Motor A (banh phai): PWMA=D25  AIN1=D26  AIN2=D27
//   Motor B (banh trai): PWMB=D14  BIN1=D32  BIN2=D33
//   STBY=D13 (muc cao = driver chay)
//   Encoder: CHUA NOI (CO_ENCODER = false): khong dem xung, khong chong ket bang encoder.
//   Do pin: module chia ap 5:1, S -> GPIO36 (VP), "B<mV>" gui bo man hinh moi giay.
//   UART2 sang bo man hinh: RX2=D16 (<- TX IO43, day vang), TX2=D17 (-> RX IO44, day xanh)
//   UART1 sang C3 Zero: RX1=D18 (<- GPIO21), TX1=D19 (-> GPIO20)   (den LED + xin Wi-Fi cap nhat)
//   ToF truoc TOF200C-VL53L0X: SDA=D21, SCL=D22 (VIN va GND; INT, SHUT de trong)
//   3 mat IR truoc VS1838B: OUT trai=D4, OUT phai=D5, OUT giua=D15 (them 10 kOhm len 3V3; bat CO_MAT_GIUA khi da noi)
//   Bo cam bien sieu am cu: DA BO (chuyen sang C3 Zero).
//   Di theo: dong ho cua be phat ma hong ngoai 38 kHz (ma 0x3C); mat IR nao nhan duoc ma thi robot re ve phia do,
//   ToF truoc do khoang cach: <10 cm dung, 10-30 cm cham, xa hon chay binh thuong.
//
// Lenh go trong Serial Monitor (gui bang Enter):
//   t        thu tu dong: tung motor chay tien/lui 2 giay, in ket qua encoder va chan doan
//   a50      motor A chay 50% (am = lui, vi du a-50)     b50   motor B
//   d40      ca hai motor cung chay 40%                  s     dung
//   r        dat lai bo dem encoder                       e     in bo dem + toc do
//   ?        hien huong dan
// Moi lenh a/b/d chi chay toi da 5 giay roi tu dung (de khong bao gio chay mai).
//
// Wi-Fi + CAP NHAT QUA MANG (OTA):
//   wTenWifi|MatKhau   them Wi-Fi 2.4 GHz: robot thu noi, NOI DUOC MOI LUU (nho toi da 10 mang, bo mang it dung nhat khi day).
//                      Bo man hinh gui cung lenh nay (hoac dong W<ten>\t<mk>\t<cs> nhu gui cho camera) qua UART2; DevKit bao lai "I<ip>" moi 5 giay, "F" neu mang moi khong noi duoc.
//   p4826 = dat ma PIN dieu khien web (4-8 so); p- = xoa PIN; chua dat thi ai cung lai xe duoc. /api/stop luon mo.
//   l = xem cac mang da nho   q2 = quen mang so 2   w- = quen het.  Bat nguon: quet va noi mang manh nhat trong so da nho.
//   w                  xem trang thai Wi-Fi          w-   xoa Wi-Fi          i   xem IP/trang thai
//   u                  TU TAI BAN MOI TU GITHUB (nhanh ota-devkit) roi tu nap, khoi dong lai. u! = ep nap lai dung ca khi cung phien ban.
//   v                  xem phien ban dang chay.  Bo man hinh cung co the gui dong "u" qua UART2 de kich hoat.
//   Web dieu khien: http://rubi.local (hoac http://<IP>) - giao dien tai tu Vercel, mat Internet thi hien trang co ban.
//   Tools -> Partition Scheme: "Minimal SPIFFS (1.9MB APP with OTA)". Lan dau nap bang cap USB,
//   tu lan sau: Tools -> Port -> "rubi-devkit at <IP>" (mat khau OTA: xem OTA_MAT_KHAU ben duoi).

#include <Arduino.h>
#include <driver/gpio.h>
#include <WiFi.h>
#include <ArduinoOTA.h>
#include <Preferences.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <Update.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <esp_random.h>
#include <NimBLEDevice.h>   // Bluetooth cho dong ho cua be (thu vien NimBLE-Arduino 1.4.3)
#include <time.h>
#include <Wire.h>
#include <VL53L0X.h>   // thu vien Pololu "VL53L0X" (Arduino Library Manager)

// Arduino-ESP32 3.3+ gia phong bo nho Bluetooth ngay luc khoi dong, tru khi co thu vien bao "toi dung BLE".
// NimBLE-Arduino 1.4.3 ra truoc quy tac nay nen khong bao: neu thieu dong nay, NimBLEDevice::init() dung
// (esp_bt_controller_init -> 0x103 ESP_ERR_INVALID_STATE) va DevKit khoi dong lai mai, khong len duoc trang web.
extern "C" bool bleInUse(void) { return true; }

// ---------------- Chan ----------------
const int PIN_PWMA = 25, PIN_AIN1 = 26, PIN_AIN2 = 27;
// DAY THAT (khong doi tu 28/10, motor chay tot): PWMB=D33, BIN1=D13, BIN2=D14, STBY=D23.
// Ban 27/11 da doi sang D14/D32/D33/D13 theo so do nen STBY khong co tin hieu -> motor khong quay. Tra ve dung day that.
const int PIN_PWMB = 33, PIN_BIN1 = 13, PIN_BIN2 = 14;
const int PIN_STBY = 23;
const int PIN_E1A = 34, PIN_E1B = 35;     // encoder chua noi (CO_ENCODER = false)
const int PIN_E2A = 39, PIN_E2B = 32;     // (khong dung vi CO_ENCODER = false)
const int PIN_VBAT = 36;
const int PIN_I2C_SDA = 21, PIN_I2C_SCL = 22;   // ToF truoc
const int PIN_IR_TRAI = 4, PIN_IR_PHAI = 5, PIN_IR_GIUA = 15;
const bool CO_ENCODER = false;            // dat true khi da noi encoder (luc do phai doi lai chan cho dung)
const bool CO_MAT_GIUA = false;           // dat true khi da noi mat IR giua (D15) va dien tro 10 kOhm

// ---------------- Cau hinh (sua o day neu can) ----------------
// Dao chieu neu "tien" ma banh quay lui:
// 23/12: day D27 -> AIN2 (banh PHAI, nhin tu sau) dang ho: banh phai chi LUI duoc (D26), khong TIEN duoc. Phan mem khong bu duoc,
// can noi lai day D27 -> AIN2 cua TB6612. (Da thu dao chieu A: lam banh phai quay lui khi tien -> robot xoay tron, nen giu true.)
const bool DAO_CHIEU_A = true;
const bool DAO_CHIEU_B = true;
// Dao dau encoder neu tien ma bo dem giam:
const bool DAO_ENC_A = false;
const bool DAO_ENC_B = true;

const int PWM_FREQ = 10000;      // 10 kHz, em tai, khong ru
const int PWM_BITS = 10;         // 0..1023
const int PWM_MAX = (1 << PWM_BITS) - 1;
const int GIOI_HAN_TOC_DO = 85;  // % toi da, de chua du pin va giam dong dien

// Encoder: 13 xung/vong truc motor, giam toc 1:20, doc 4 canh => dem moi vong banh
const float COUNTS_PER_REV = 13.0f * 4.0f * 20.0f;   // 1040
const float WHEEL_DIAMETER_MM = 48.0f;

// Tang toc mem: moi 10 ms tang toi da bay nhieu (%): 2 = tu 0 len 100 mat 0.5 giay
const int SLEW_STEP = 2;

// Tu ngat khi motor ket: PWM >= STALL_MIN_PCT ma encoder dung yen STALL_MS
const int STALL_MIN_PCT = 20;
const uint32_t STALL_MS = 800;
const int STALL_MIN_COUNTS = 6;

// Do pin: chi bat (true) khi da noi module do ap (S -> GPIO36, - -> GND). Chua noi thi de false,
// neu khong chan GPIO36 de ho se doc ra so ngau nhien va chuong trinh tuong pin yeu.
const bool CO_MODULE_DO_PIN = true;      // DAT true KHI DA NOI module do pin (S -> D36). Chua noi ma de true: chan D36 de ho doc ra so ngau nhien, roi vao 4,0-6,2 V thi robot khoa motor ("Pin yeu") va khong nhay/khong lai duoc
const float TI_LE_CHIA = 5.0f;           // module 30k/7.5k
const float HE_SO_HIEU_CHINH = 1.000f;   // do pin bang dong ho van nang roi sua so nay
const int PIN_THAP_MV = 6200;            // duoi muc nay (2S, 3.1 V/cell) -> khong cho motor chay
const int PIN_YEU_PCT = 30;              // pin duoi muc nay -> chay cham lai (do sut ap khi motor khoi dong)
const int PIN_YEU_THOAT_PCT = 40;        // chi tro lai toc do thuong khi pin (luc motor dung) len tren muc nay
const int GIOI_HAN_PIN_YEU = 60;         // % toc do toi da khi pin yeu
const int SLEW_NHAC = 6;                 // tang/giam toc khi nhay theo nhac (0 -> 55% mat ~90 ms)
const int SLEW_PIN_YEU = 1;              // tang toc cham hon khi pin yeu (SLEW_STEP binh thuong)
const uint32_t LENH_TOI_DA_MS = 5000;

// ---------------- PWM tuong thich Arduino-ESP32 2.x va 3.x ----------------
#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
  #define PWM_SETUP() do { ledcAttach(PIN_PWMA, PWM_FREQ, PWM_BITS); ledcAttach(PIN_PWMB, PWM_FREQ, PWM_BITS); } while (0)
  #define PWM_WRITE(ch, duty) ledcWrite((ch) == 0 ? PIN_PWMA : PIN_PWMB, (duty))
#else
  #define PWM_SETUP() do { ledcSetup(0, PWM_FREQ, PWM_BITS); ledcAttachPin(PIN_PWMA, 0); \
                            ledcSetup(1, PWM_FREQ, PWM_BITS); ledcAttachPin(PIN_PWMB, 1); } while (0)
  #define PWM_WRITE(ch, duty) ledcWrite((ch), (duty))
#endif

// ---------------- Encoder (4 lan moi xung) ----------------
static const int8_t QEM[16] = {0, -1, 1, 0, 1, 0, 0, -1, -1, 0, 0, 1, 0, 1, -1, 0};
volatile int32_t g_cnt[2] = {0, 0};
volatile uint8_t g_st[2] = {0, 0};

static inline void IRAM_ATTR encStep(int ch, int a, int b) {
    uint8_t s = (uint8_t)(((g_st[ch] << 2) | (gpio_get_level((gpio_num_t)a) << 1) | gpio_get_level((gpio_num_t)b)) & 0x0F);
    g_cnt[ch] += QEM[s];
    g_st[ch] = s & 3;
}
void IRAM_ATTR isrA() { encStep(0, PIN_E1A, PIN_E1B); }
void IRAM_ATTR isrB() { encStep(1, PIN_E2A, PIN_E2B); }

int32_t doDem(int ch) {
    noInterrupts();
    int32_t v = g_cnt[ch];
    interrupts();
    bool dao = (ch == 0) ? DAO_ENC_A : DAO_ENC_B;
    return dao ? -v : v;
}

// ---------------- Motor ----------------
int g_target[2] = {0, 0};    // % yeu cau (-100..100)
int g_cmd[2] = {0, 0};       // % dang xuat ra sau tang toc mem
bool g_fault[2] = {false, false};
uint32_t g_stall_since[2] = {0, 0};
int32_t g_stall_cnt[2] = {0, 0};
uint32_t g_cmd_deadline = 0; // het gio thi tu dung (0 = khong dung gio)
extern String g_pin;   // dinh nghia o duoi (PIN dieu khien)
bool g_nhay = false;   // dang nhay (lenh "D" tu man hinh); lenh lai xe bat ky se huy
bool g_nhay_nhac = false;   // g_nhay dang chay kieu "mot cu nhun theo mot nhip nhac" (khong phai vong nhay co san)
bool g_pin_thap = false;
bool g_pin_yeu = false;      // pin duoi PIN_YEU_PCT: chay cham

void xuatMotor(int ch, int pct) {
    int in1 = (ch == 0) ? PIN_AIN1 : PIN_BIN1;
    int in2 = (ch == 0) ? PIN_AIN2 : PIN_BIN2;
    bool dao = (ch == 0) ? DAO_CHIEU_A : DAO_CHIEU_B;
    bool tien = pct > 0;
    if (dao) tien = !tien;
    if (pct == 0) {                 // tha troi (coast)
        digitalWrite(in1, LOW);
        digitalWrite(in2, LOW);
        PWM_WRITE(ch, 0);
        return;
    }
    digitalWrite(in1, tien ? HIGH : LOW);
    digitalWrite(in2, tien ? LOW : HIGH);
    int a = abs(pct);
    if (a > GIOI_HAN_TOC_DO) a = GIOI_HAN_TOC_DO;
    if (g_pin_yeu && a > GIOI_HAN_PIN_YEU) a = GIOI_HAN_PIN_YEU;
    PWM_WRITE(ch, (a * PWM_MAX) / 100);
}

void datToc(int ch, int pct) {
    if (pct > 100) pct = 100;
    if (pct < -100) pct = -100;
    if (pct != 0 && g_pin_thap) {
        Serial.println("! Pin yeu, khong chay motor");
        pct = 0;
    }
    if (pct != 0 && g_fault[ch]) pct = 0;   // dang bi khoa vi ket, can lenh dung (s) de mo
    g_target[ch] = pct;
}

void dungHet() {
    g_nhay = false;
    for (int ch = 0; ch < 2; ch++) {
        g_target[ch] = 0;
        g_cmd[ch] = 0;
        g_fault[ch] = false;
        g_stall_since[ch] = 0;
        xuatMotor(ch, 0);
    }
    g_cmd_deadline = 0;
}

// ---------------- ToF truoc (VL53L0X) ----------------
// Khoang cach vat phia truoc, mm. 8000 tro len = khong thay gi trong tam (xa hon ~1,2 m).
const int TOF_DUNG_MM = 50;           // < 5 cm: khong cho tien (truoc day 10 cm, qua nhay khi lai trong nha)
const int TOF_CHAM_MM = 120;          // 5-12 cm: chi cho chay cham (truoc day 10-30 cm)
const int TOF_CHAM_PCT = 45;          // % toi da trong vung cham
const int TOF_KHONG_HOP_LE = 8000;    // >= so nay (hoac qua han) = khong co vat
static inline uint32_t dauGio() { uint32_t m = millis(); return m ? m : 1; }   // millis() khac 0 (0 = chua co), khong lech len truoc millis()
VL53L0X g_tof;
bool g_tof_ok = false;                // da khoi tao duoc cam bien
int g_tof_mm = 9999;                  // so do moi nhat (9999 = chua co / khong thay)
uint32_t g_tof_at = 0;                // luc co so do hop le gan nhat
uint8_t g_tof_gan_dem = 0;            // so lan lien tiep thay vat < TOF_DUNG_MM (loc nhieu)
uint32_t g_tof_thu_lai = 0;

void tofKhoiTao() {
    Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
    Wire.setClock(400000);
    g_tof.setTimeout(500);
    if (g_tof.init()) {
        g_tof.setMeasurementTimingBudget(33000);
        g_tof.startContinuous();
        g_tof_ok = true;
        Serial.println("ToF truoc: OK");
    } else {
        g_tof_ok = false;
        Serial.println("! ToF truoc khong thay (kiem tra day D21 SDA, D22 SCL, VIN, GND). Robot van chay nhung khong co chan vat can.");
    }
}

void tofTick() {   // goi moi vong loop, khong chan
    uint32_t now = millis();
    if (!g_tof_ok) {   // thu lai moi 15 giay, chi luc motor dung (init co the mat toi 0,5 giay)
        if (now - g_tof_thu_lai >= 15000 && g_cmd[0] == 0 && g_cmd[1] == 0) { g_tof_thu_lai = now; tofKhoiTao(); }
        return;
    }
    if ((g_tof.readReg(VL53L0X::RESULT_INTERRUPT_STATUS) & 0x07) == 0) return;   // chua co so do moi
    uint16_t mm = g_tof.readRangeContinuousMillimeters();
    if (g_tof.timeoutOccurred() || mm >= TOF_KHONG_HOP_LE) { g_tof_mm = 9999; }
    else { g_tof_mm = mm; }
    g_tof_at = dauGio();
    if (g_tof_mm < TOF_DUNG_MM) { if (g_tof_gan_dem < 255) g_tof_gan_dem++; } else g_tof_gan_dem = 0;
}

bool tofConSong() { return g_tof_ok && g_tof_at != 0 && (millis() - g_tof_at) < 600; }
bool tofGan()  { return tofConSong() && g_tof_gan_dem >= 2; }                       // < TOF_DUNG_MM (2 lan lien tiep)
bool tofCham() { return tofConSong() && g_tof_mm >= TOF_DUNG_MM && g_tof_mm < TOF_CHAM_MM; }

// ---------------- 3 mat IR truoc (VS1838B) nhan ma cua dong ho ----------------
// Khung dong ho: mark 3000us, space 1500us, 8 bit ID (0x3C), 8 bit ID dao, mark 600us.
// Bit: mark 600us + space 600us (0) hoac 1200us (1). VS1838B: OUT xuong THAP khi co song mang.
const uint8_t IR_ID_DONG_HO = 0x3C;
const uint32_t IR_GIU_MS = 400;       // thay ma trong 0,4 giay gan day = be dang o phia do
struct IrMat {
    uint8_t chan;
    volatile uint8_t st;              // 0 nghi, 1 cho space dau, 2 dang doc bit, 3 cho space bit
    volatile uint8_t nbit;
    volatile uint16_t bits;
    volatile uint32_t t_canh;         // micros canh truoc
    volatile uint32_t thay_luc;       // millis luc nhan duoc khung hop le (0 = chua)
    volatile uint32_t canh_dem;       // dem moi canh nhan duoc (kiem tra mat co thay song hong ngoai khong)
    volatile uint32_t khung_dem;      // dem khung dung ma dong ho
};
IrMat g_ir[3] = {{(uint8_t)PIN_IR_TRAI, 0, 0, 0, 0, 0}, {(uint8_t)PIN_IR_PHAI, 0, 0, 0, 0, 0}, {(uint8_t)PIN_IR_GIUA, 0, 0, 0, 0, 0}};

static inline void IRAM_ATTR irCanh(IrMat& m) {
    uint32_t t = micros();
    uint32_t dt = t - m.t_canh;
    m.t_canh = t;
    m.canh_dem++;
    bool thap = gpio_get_level((gpio_num_t)m.chan) == 0;
    if (thap) {                                   // canh xuong: bat dau mark, dt = do dai space truoc do
        if (m.st == 1) { m.st = (dt > 1000 && dt < 2100) ? 2 : 0; m.nbit = 0; m.bits = 0; }
        else if (m.st == 3) {
            if (dt > 350 && dt < 1700) { m.bits = (uint16_t)((m.bits << 1) | (dt > 900 ? 1 : 0)); m.nbit++; m.st = 2; }
            else m.st = 0;
        }
    } else {                                      // canh len: het mark, dt = do dai mark
        if (m.st == 0) { if (dt > 2400 && dt < 3700) m.st = 1; }
        else if (m.st == 2) {
            if (dt > 350 && dt < 950) {
                if (m.nbit == 16) {
                    uint8_t a = (uint8_t)(m.bits >> 8), b = (uint8_t)(m.bits & 0xFF);
                    if (a == IR_ID_DONG_HO && (uint8_t)(a ^ b) == 0xFF) { m.thay_luc = dauGio(); m.khung_dem++; }
                    m.st = 0;
                } else m.st = 3;
            } else m.st = 0;
        }
    }
}
void IRAM_ATTR irIsr0() { irCanh(g_ir[0]); }
void IRAM_ATTR irIsr1() { irCanh(g_ir[1]); }
void IRAM_ATTR irIsr2() { irCanh(g_ir[2]); }

void irNap() {
    pinMode(PIN_IR_TRAI, INPUT);
    pinMode(PIN_IR_PHAI, INPUT);
    attachInterrupt(digitalPinToInterrupt(PIN_IR_TRAI), irIsr0, CHANGE);
    attachInterrupt(digitalPinToInterrupt(PIN_IR_PHAI), irIsr1, CHANGE);
    if (CO_MAT_GIUA) { pinMode(PIN_IR_GIUA, INPUT); attachInterrupt(digitalPinToInterrupt(PIN_IR_GIUA), irIsr2, CHANGE); }
}
bool irThay(int i) {
    uint32_t t = g_ir[i].thay_luc;
    return t != 0 && (millis() - t) < IR_GIU_MS;
}

// Chan tien khi co vat sat phia truoc, cham lai khi vat gan (ap dung cho MOI kieu lai: tay, web, man hinh, di theo, nhay)
void tofGioiHanMuc(int* t) {
    if (!tofConSong()) return;
    bool y = (t[0] + t[1]) > 0;      // dang muon tien
    if (!y) return;
    if (tofGan()) { for (int i = 0; i < 2; i++) if (t[i] > 0) t[i] = 0; }
    else if (tofCham()) { for (int i = 0; i < 2; i++) if (t[i] > TOF_CHAM_PCT) t[i] = TOF_CHAM_PCT; }
}

// Goi moi 10 ms
void capNhatMotor() {
    uint32_t now = millis();
    int tg[2] = {g_target[0], g_target[1]};
    tofGioiHanMuc(tg);
    for (int ch = 0; ch < 2; ch++) {
        int t = g_fault[ch] ? 0 : tg[ch];
        int buoc = g_pin_yeu ? SLEW_PIN_YEU : SLEW_STEP;
        if (g_nhay && g_nhay_nhac && !g_pin_yeu) buoc = SLEW_NHAC;   // cu nhun theo nhip phai gon va nhanh
        if (g_cmd[ch] < t) g_cmd[ch] = min(g_cmd[ch] + buoc, t);
        else if (g_cmd[ch] > t) g_cmd[ch] = max(g_cmd[ch] - buoc, t);
        xuatMotor(ch, g_cmd[ch]);

        // chong ket
        if (CO_ENCODER && abs(g_cmd[ch]) >= STALL_MIN_PCT) {
            int32_t c = doDem(ch);
            if (g_stall_since[ch] == 0) {
                g_stall_since[ch] = now;
                g_stall_cnt[ch] = c;
            } else if (abs(c - g_stall_cnt[ch]) >= STALL_MIN_COUNTS) {
                g_stall_since[ch] = now;
                g_stall_cnt[ch] = c;
            } else if (now - g_stall_since[ch] >= STALL_MS) {
                g_fault[ch] = true;
                g_target[ch] = 0;
                g_cmd[ch] = 0;
                xuatMotor(ch, 0);
                Serial.printf("! Motor %c bi ket (khong quay %u ms): da ngat. Go 's' de mo lai\n", ch == 0 ? 'A' : 'B', (unsigned)STALL_MS);
            }
        } else {
            g_stall_since[ch] = 0;
        }
    }
    if (g_cmd_deadline != 0 && (int32_t)(now - g_cmd_deadline) >= 0) {
        g_target[0] = g_target[1] = 0;
        g_cmd_deadline = 0;
        Serial.println("(het gio lenh, tu dung)");
    }
}

bool g_huy = false;   // nguoi dung go 's' trong luc thu tu dong

void doPin();

void giuNhip(uint32_t ms) {   // cho ms ma van cap nhat motor + do pin, va nghe lenh 's'
    uint32_t t0 = millis(), last = t0;
    while (millis() - t0 < ms && !g_huy) {
        if (millis() - last >= 10) {
            last += 10;
            capNhatMotor();
        }
        doPin();
        while (Serial.available()) {
            if (Serial.read() == 's') { g_huy = true; dungHet(); Serial.println("Da dung (huy thu)"); }
        }
        delay(1);
    }
}

// ---------------- Nhan biet dang sac (chi dua vao dien ap pin) ----------------
// Rubi khong co day bao sac, nen doan tu dien ap: luc dung yen (motor nghi >= 6 s) ma dien ap vot len >= SAC_NHAY_MV so voi muc nghi
// trung binh thi coi nhu vua cam sac; dien ap tut >= SAC_RUT_MV so voi dinh luc sac thi coi nhu da rut; robot di chuyen = da roi dock.
// Dien ap >= SAC_CHAC_MV (cao hon moi muc pin nghi cua 2S) luon la dang sac. Chinh 3 so nay neu nhan sai.
const int SAC_NHAY_MV = 180;       // vot len bay nhieu so voi muc nghi -> dang sac
const int SAC_RUT_MV  = 130;       // tut bay nhieu so voi dinh luc sac -> da rut sac
const int SAC_CHAC_MV = 8450;      // tren muc nay (4,225 V/cell) chac chan dang sac
const int SAC_DAY_MV  = 8350;      // luc sac ma dat muc nay thi coi nhu day (vach pin xanh het)
const int SAC_BU_MV   = 100;       // luc sac dien ap bi day len ~0,1 V: tru bot khi tinh % de vach pin khong bao day som
bool g_sac = false;
float g_bat_ref = 0;               // dien ap nghi trung binh (chi cap nhat luc khong sac, motor nghi)
float g_bat_dinh = 0;              // dien ap cao nhat tu luc bat dau sac
int g_sac_len = 0, g_sac_xuong = 0;
uint32_t g_chay_luc = 0;           // lan cuoi motor chay / robot nhay
void sacDat(bool on);

// ---------------- Do pin ----------------
uint32_t g_bat_sum = 0;
int g_bat_n = 0;
uint32_t g_bat_last_sample = 0, g_bat_last_send = 0;
float g_bat_mv = 0;

// pack mV (2S) -> % (cung duong cong voi man hinh)
int pinPhanTram(float pack_mv) {
    static const float v[] = {3300, 3400, 3500, 3600, 3700, 3800, 3900, 4000, 4100, 4200};
    static const float p[] = {0, 5, 10, 20, 35, 50, 65, 80, 90, 100};
    float c = pack_mv / 2.0f;
    if (c <= v[0]) return 0;
    if (c >= v[9]) return 100;
    for (int i = 1; i < 10; i++)
        if (c <= v[i]) return (int)(p[i - 1] + (p[i] - p[i - 1]) * (c - v[i - 1]) / (v[i] - v[i - 1]) + 0.5f);
    return 100;
}

void sacDat(bool on) {
    if (g_sac == on) return;
    g_sac = on;
    g_sac_len = g_sac_xuong = 0;
    if (on) g_bat_dinh = g_bat_mv;
    else Serial1.print("K-\n");     // bo den: den nguc tro lai binh thuong
    Serial.printf("Sac: %s (%.2f V)\n", on ? "dang sac" : "het sac", g_bat_mv / 1000.0f);
}

// moi giay mot lan (sau khi do duoc dien ap)
uint32_t g_sac_test_den = 0;     // nut "Thu den bao sac" tren web: ep den nguc hien vach pin ~12 s (khong can do duoc dien ap)
void sacCapNhat(uint32_t now) {
    if ((int32_t)(g_sac_test_den - now) > 0) { Serial1.print("K2,0,1\n"); return; }
    if (g_bat_mv <= 4000) { sacDat(false); return; }   // chua noi module do pin
    bool chay = g_cmd[0] != 0 || g_cmd[1] != 0 || g_target[0] != 0 || g_target[1] != 0 || g_nhay || g_nhay_nhac;
    if (chay) { g_chay_luc = now; sacDat(false); g_sac_len = 0; return; }   // dang di chuyen = khong con o dock
    bool nghi = (now - g_chay_luc) > 6000;
    if (!g_sac) {
        if (g_bat_mv >= SAC_CHAC_MV) { sacDat(true); }
        else if (nghi) {
            if (g_bat_ref < 4000) g_bat_ref = g_bat_mv;
            if (g_bat_mv - g_bat_ref >= SAC_NHAY_MV) { if (++g_sac_len >= 3) sacDat(true); }
            else { g_sac_len = 0; g_bat_ref += (g_bat_mv - g_bat_ref) * 0.03f; }
        }
    } else {
        if (g_bat_mv > g_bat_dinh) g_bat_dinh = g_bat_mv;
        if (g_bat_mv < g_bat_dinh - SAC_RUT_MV && g_bat_mv < SAC_CHAC_MV) { if (++g_sac_xuong >= 3) { sacDat(false); g_bat_ref = g_bat_mv; } }
        else g_sac_xuong = 0;
    }
    if (g_sac) {
        // vach pin tren 3 den nguc: so den sang theo %, mau xanh/vang/do, den ke tiep nhap nhay (dang sac); day thi 3 den xanh dung yen
        bool day = g_bat_mv >= SAC_DAY_MV;
        int pc = pinPhanTram(g_bat_mv - SAC_BU_MV);
        int n = day ? 3 : constrain(pc * 3 / 100, 0, 2);
        int mau = (day || pc >= 60) ? 0 : (pc >= 30 ? 1 : 2);   // 0 xanh la, 1 vang, 2 do
        Serial1.printf("K%d,%d,%d\n", n, mau, day ? 0 : 1);
    }
}

void doPin() {
    if (!CO_MODULE_DO_PIN) return;
    uint32_t now = millis();
    if (now - g_bat_last_sample >= 15) {
        g_bat_last_sample = now;
        g_bat_sum += analogReadMilliVolts(PIN_VBAT);
        g_bat_n++;
    }
    if (now - g_bat_last_send >= 1000 && g_bat_n > 0) {
        g_bat_last_send = now;
        g_bat_mv = (g_bat_sum / (float)g_bat_n) * TI_LE_CHIA * HE_SO_HIEU_CHINH;
        g_bat_sum = 0;
        g_bat_n = 0;
        Serial2.printf("B%d\n", (int)g_bat_mv);
        // chi khoa motor khi co so do hop ly (module chua noi thi doc ~0, bo qua)
        g_pin_thap = (g_bat_mv > 4000 && g_bat_mv < PIN_THAP_MV);
        if (g_bat_mv > 4000) {
            int pc = pinPhanTram(g_bat_mv);
            bool dung = (g_cmd[0] == 0 && g_cmd[1] == 0);   // chi do "luc nghi" moi tin de thoat che do cham
            if (pc < PIN_YEU_PCT) g_pin_yeu = true;
            else if (pc >= PIN_YEU_THOAT_PCT && dung) g_pin_yeu = false;
        }
        sacCapNhat(now);
        if (g_pin_thap) {
            g_target[0] = g_target[1] = 0;
            static uint32_t lastMsg = 0;
            if (millis() - lastMsg > 5000) { lastMsg = millis(); Serial.printf("! Pin yeu: %.2f V\n", g_bat_mv / 1000.0f); }
        }
    }
}

// ---------------- In thong tin ----------------
void inDem() {
    static int32_t last[2] = {0, 0};
    static uint32_t lastT = 0;
    uint32_t now = millis();
    float dt = (lastT == 0) ? 1.0f : (now - lastT) / 1000.0f;
    int32_t c0 = doDem(0), c1 = doDem(1);
    float rpm0 = (c0 - last[0]) / COUNTS_PER_REV * 60.0f / dt;
    float rpm1 = (c1 - last[1]) / COUNTS_PER_REV * 60.0f / dt;
    float mm = 3.14159265f * WHEEL_DIAMETER_MM / COUNTS_PER_REV;
    Serial.printf("A: dem=%ld (%.0f vong/phut, %.1f mm)   B: dem=%ld (%.0f vong/phut, %.1f mm)   pin=%.2f V\n",
                  (long)c0, rpm0, c0 * mm, (long)c1, rpm1, c1 * mm, g_bat_mv / 1000.0f);
    last[0] = c0; last[1] = c1; lastT = now;
}

void inHuongDan() {
    Serial.println("Lenh: t=thu tu dong | a50 / b-50 = motor A / B | d40 = ca hai | s=dung | r=reset dem | e=in dem | ?=huong dan");
    Serial.println("Wi-Fi/OTA: wTenWifi|MatKhau = them mang (chi luu neu noi duoc) | l = cac mang da nho | q2 = quen mang so 2 | w- = quen het | w = trang thai | i = IP | u = tai ban moi | v = phien ban | p4826 = dat PIN | p- = xoa PIN");
}

// ---------------- Thu tu dong ----------------
void chanDoan(char name, int32_t tien, int32_t lui) {
    Serial.printf("  Motor %c: tien %ld, lui %ld\n", name, (long)tien, (long)lui);
    if (abs(tien) < 20 && abs(lui) < 20) {
        Serial.printf("  -> Motor %c KHONG dem duoc. Kiem tra day encoder (E%cA/E%cB), cap 3V3, hoac motor khong quay.\n", name, name == 'A' ? '1' : '2', name == 'A' ? '1' : '2');
    } else if (tien < 0 && lui > 0) {
        Serial.printf("  -> Encoder %c dem nguoc: dat DAO_ENC_%c = true.  (Neu banh cung quay lui khi 'tien' thi dat DAO_CHIEU_%c = true)\n", name, name, name);
    } else if (tien > 0 && lui < 0) {
        Serial.printf("  -> Motor %c OK: tien dem duong, lui dem am. Nhin banh: neu 'tien' ma banh quay lui thi dat DAO_CHIEU_%c = true va DAO_ENC_%c = true.\n", name, name, name);
    } else {
        Serial.printf("  -> Motor %c: ket qua la. Ghi lai 2 so tren va gui cho minh.\n", name);
    }
}

void thuTuDong() {
    Serial.println("== THU TU DONG: tung motor tien 2 giay, nghi 1 giay, lui 2 giay ==");
    Serial.println("Banh xe phai nhac khoi mat ban. Nhan 's' de dung bat cu luc nao.");
    dungHet();
    g_huy = false;
    giuNhip(1500);
    for (int ch = 0; ch < 2 && !g_huy; ch++) {
        char name = ch == 0 ? 'A' : 'B';
        int32_t c0 = doDem(ch);
        datToc(ch, 35);
        giuNhip(2000);
        datToc(ch, 0);
        giuNhip(1000);
        int32_t c1 = doDem(ch);
        datToc(ch, -35);
        giuNhip(2000);
        datToc(ch, 0);
        giuNhip(1000);
        int32_t c2 = doDem(ch);
        if (g_huy) break;
        chanDoan(name, c1 - c0, c2 - c1);
        if (g_fault[ch]) { Serial.printf("  Motor %c bi khoa vi ket trong luc thu\n", name); dungHet(); }
    }
    if (!g_huy) Serial.println("== Xong ==");
}

// ---------------- Wi-Fi + cap nhat OTA ----------------
const char* OTA_TEN_MAY = "rubi-devkit";
const char* OTA_MAT_KHAU = "rubi1234";   // Arduino IDE hoi mat khau nay khi nap qua Wi-Fi
Preferences g_pref;
String g_ssid, g_pass;            // mang dang noi / dang thu
bool g_ota_started = false;
uint32_t g_upd_ds_den = 0;   // bo man hinh bao dang cap nhat ("U1"), het han sau 60 s neu khong nhac lai
bool g_upd_ds = false;
uint32_t g_loopMax = 0, g_loopMaxPrev = 0, g_loopWinAt = 0;   // do tre vong lap (xem loop())
int g_us_mm[3] = {9999, 9999, 9999}; uint32_t g_us_at = 0;   // 3 sieu am HC-SR04P (trai, giua, phai) do bo C3 Zero bao qua UART1: "S<t>,<g>,<p>"
String g_c3_v; uint32_t g_c3_at = 0;   // phien ban bo C3 Zero (den LED) bao qua UART1
String g_ds_v;                  // phien ban dang chay cua bo man hinh ("V3.0.86" qua UART)
uint32_t g_ds_at = 0;
bool g_rkoff = false;            // true = nguoi dung tat ket noi tu xa cua Rubi (bo man hinh khong noi ra may chu trung gian)
String g_rkey;                  // khoa phong xem/noi chuyen tu xa (relay Cloudflare); bo man hinh Rubi nhan khoa nay qua UART
String g_cam_v;                 // phien ban camera (camera tu bao qua /api/cam)
bool g_cam_u = false;
uint32_t g_cam_at = 0;
// Danh sach truyen tren the nho (bo man hinh gui: "TC<n>" roi "T<thu muc>\t<ten>")
#define MAX_TRUYEN 16
String g_ty_id[MAX_TRUYEN], g_ty_ten[MAX_TRUYEN];
int g_ty_n = 0, g_ty_dang = 0;
bool g_ty_co = false;
// Danh sach bai hat tren the nho (bo man hinh gui: "YC<n>" roi "Y<so thu tu>\t<ten>")
#define MAX_NHAC 30
String g_nh_ten[MAX_NHAC];
int g_nh_n = 0, g_nh_dang = 0;
bool g_nh_co = false;
uint32_t g_nh_yc = 0, g_nh_yc_at = 0;   // chan doan: so lan nhan "YC" (danh sach bai hat) va luc nhan cuoi
uint32_t g_l2_dem = 0, g_l2_at = 0;     // chan doan: so dong nhan duoc tu bo man hinh (UART2) va luc nhan cuoi
// Dung luong the nho (bo man hinh gui: "S<tong_kb>\t<con_trong_kb>\t<nhac_kb>\t<nhac_n>\t<truyen_kb>\t<truyen_n>\t<hoc_kb>\t<hoc_n>")
uint32_t g_sd[8];
uint32_t g_sd_at = 0;
bool g_wifi_was = false;
uint32_t g_auto_at = 0;      // thoi diem tu kiem tra GitHub (0 = chua dat / da xong)
bool g_auto_done = false;
uint32_t g_wifi_try = 0;

// Danh sach toi da WIFI_MAX mang DA NOI THANH CONG (mang sai mat khau khong duoc luu). g_nq lon = dung gan day nhat.
const int WIFI_MAX = 10;
String g_ns[WIFI_MAX], g_np[WIFI_MAX];
uint32_t g_nq[WIFI_MAX];
int g_nn = 0;
uint32_t g_seq = 0;
bool g_cho = false;                    // dang thu mot mang moi (chua luu)
String g_cho_ssid, g_cho_pass;
bool g_loi_co = false;                 // mang moi vua that bai: bo qua lenh lap lai trong 60 giay
String g_loi_ssid, g_loi_pass;
uint32_t g_loi_at = 0;
uint32_t g_ip_send = 0;

void wifiLuuDS() {
    g_pref.begin("rubiwf", false);
    g_pref.clear();
    g_pref.putUInt("n", (uint32_t)g_nn);
    g_pref.putUInt("seq", g_seq);
    for (int i = 0; i < g_nn; i++) {
        String k = String(i);
        g_pref.putString(("s" + k).c_str(), g_ns[i]);
        g_pref.putString(("p" + k).c_str(), g_np[i]);
        g_pref.putUInt(("q" + k).c_str(), g_nq[i]);
    }
    g_pref.end();
}

int wifiTim(const String& s) {
    for (int i = 0; i < g_nn; i++) if (g_ns[i] == s) return i;
    return -1;
}

void wifiThem(const String& s, const String& p) {
    int i = wifiTim(s);
    if (i < 0) {
        if (g_nn < WIFI_MAX) i = g_nn++;
        else { i = 0; for (int k = 1; k < g_nn; k++) if (g_nq[k] < g_nq[i]) i = k; }   // day: bo mang it dung nhat
        g_ns[i] = s;
    }
    g_np[i] = p;
    g_nq[i] = ++g_seq;
    wifiLuuDS();
}

void wifiQuenMuc(int i) {
    if (i < 0 || i >= g_nn) return;
    for (int k = i; k < g_nn - 1; k++) { g_ns[k] = g_ns[k + 1]; g_np[k] = g_np[k + 1]; g_nq[k] = g_nq[k + 1]; }
    g_nn--;
    wifiLuuDS();
}

void wifiQuenHet() {
    g_nn = 0; g_cho = false; g_loi_co = false;
    g_ssid = ""; g_pass = "";
    wifiLuuDS();
    WiFi.disconnect();
}

void wifiNapDS() {
    g_pref.begin("rubiwf", true);
    g_nn = (int)g_pref.getUInt("n", 0);
    if (g_nn < 0 || g_nn > WIFI_MAX) g_nn = 0;
    g_seq = g_pref.getUInt("seq", 0);
    for (int i = 0; i < g_nn; i++) {
        String k = String(i);
        g_ns[i] = g_pref.getString(("s" + k).c_str(), "");
        g_np[i] = g_pref.getString(("p" + k).c_str(), "");
        g_nq[i] = g_pref.getUInt(("q" + k).c_str(), 0);
    }
    g_pref.end();
    if (g_nn == 0) {   // chuyen mang duy nhat cua ban 1.0/1.1 sang danh sach
        g_pref.begin("rubi", true);
        String s = g_pref.getString("ssid", ""), p = g_pref.getString("pass", "");
        g_pref.end();
        if (s.length() > 0) wifiThem(s, p);
    }
}

void wifiBegin(const String& s, const String& p) {
    g_ssid = s; g_pass = p;
    WiFi.disconnect();
    WiFi.begin(s.c_str(), p.c_str());
    g_wifi_try = millis();
}

// Chon mang da nho co song manh nhat; khong thay mang nao thi thu mang dung gan day nhat (co the la mang an).
void wifiKetNoi() {
    if (g_nn == 0) return;
    int best = -1, bestRssi = -1000;
    WiFi.disconnect();
    int n = WiFi.scanNetworks(false, true);      // chan 2-4 giay; chi goi khi motor dang dung
    for (int j = 0; j < n; j++) {
        int i = wifiTim(WiFi.SSID(j));
        if (i >= 0 && WiFi.RSSI(j) > bestRssi) { bestRssi = WiFi.RSSI(j); best = i; }
    }
    WiFi.scanDelete();
    if (best < 0) {
        best = 0;
        for (int k = 1; k < g_nn; k++) if (g_nq[k] > g_nq[best]) best = k;
        Serial.println("Wi-Fi: khong thay mang nao da nho, thu mang dung gan nhat");
    }
    Serial.printf("Wi-Fi: dang noi \"%s\"...\n", g_ns[best].c_str());
    wifiBegin(g_ns[best], g_np[best]);
}

// Mang MOI (tu man hinh hoac go tay): thu noi, chi luu khi noi duoc. tuUART = lenh lap lai tu bo man hinh.
void wifiMangMoi(const String& s, const String& p, bool tuUART) {
    if (s.length() == 0 || s.length() > 32 || p.length() > 63) { Serial.println("Ten Wi-Fi 1-32 ky tu, mat khau toi da 63"); return; }
    int i = wifiTim(s);
    if (i >= 0 && g_np[i] == p) {                 // da biet roi
        if (!tuUART) wifiKetNoi();                // go tay: noi ngay
        return;                                   // tu man hinh (gui lap moi 5 giay): im lang, wifiTick lo
    }
    if (g_cho && g_cho_ssid == s && g_cho_pass == p) return;     // dang thu dung mang nay
    if (tuUART && g_loi_co && g_loi_ssid == s && g_loi_pass == p && millis() - g_loi_at < 60000) return;
    g_cho = true; g_cho_ssid = s; g_cho_pass = p; g_loi_co = false;
    Serial.printf("Mang moi \"%s\": dang thu noi (chi luu neu noi duoc)...\n", s.c_str());
    wifiBegin(s, p);
}

// Dong tu bo man hinh: W<ten>\t<mat khau>\t<2 chu so hex tong byte>  (cung dinh dang gui cho camera)
bool phanTichW(const String& line, String& ssid, String& pass) {
    if (line.length() < 5 || line[0] != 'W') return false;
    int t1 = line.indexOf('\t'), t2 = line.lastIndexOf('\t');
    if (t1 < 2 || t2 <= t1 || (int)line.length() - t2 != 3) return false;
    unsigned sum = 0;
    for (int k = 1; k < t2; k++) sum += (uint8_t)line[k];
    if ((sum & 0xFF) != (unsigned)strtoul(line.substring(t2 + 1).c_str(), nullptr, 16)) return false;
    ssid = line.substring(1, t1);
    pass = line.substring(t1 + 1, t2);
    return ssid.length() > 0;
}

void wifiTrangThai() {
    if (g_nn == 0 && !g_cho) { Serial.println("Wi-Fi: chua co mang nao. Go: wTenWifi|MatKhau (hoac cai tren man hinh Rubi)"); return; }
    if (WiFi.status() == WL_CONNECTED)
        Serial.printf("Wi-Fi: dang noi \"%s\", IP %s, da nho %d mang, OTA: %s (mat khau %s)\n", WiFi.SSID().c_str(), WiFi.localIP().toString().c_str(), g_nn, OTA_TEN_MAY, OTA_MAT_KHAU);
    else
        Serial.printf("Wi-Fi: chua noi duoc (da nho %d mang; can Wi-Fi 2.4 GHz, kiem tra ten/mat khau)\n", g_nn);
}

void wifiLiet() {
    if (g_nn == 0) { Serial.println("Chua nho mang nao"); return; }
    for (int i = 0; i < g_nn; i++)
        Serial.printf("  %d. %s%s\n", i + 1, g_ns[i].c_str(), (WiFi.status() == WL_CONNECTED && WiFi.SSID() == g_ns[i]) ? "   <- dang noi" : "");
}

void otaBatDau() {
    ArduinoOTA.setHostname(OTA_TEN_MAY);
    ArduinoOTA.setPassword(OTA_MAT_KHAU);
    ArduinoOTA.onStart([]() {
        dungHet();
        digitalWrite(PIN_STBY, LOW);   // tat driver trong luc nap
        Serial.println("OTA: bat dau nap, da tat motor");
    });
    ArduinoOTA.onEnd([]() { Serial.println("OTA: xong, khoi dong lai"); });
    ArduinoOTA.onError([](ota_error_t e) {
        Serial.printf("OTA loi %u\n", (unsigned)e);
        digitalWrite(PIN_STBY, HIGH);
    });
    ArduinoOTA.begin();
    g_ota_started = true;
}

extern WebServer g_web;
extern bool g_web_started;
void webBatDau();
void mdnsBatDau();

void wifiTick() {
    if (g_nn == 0 && !g_cho) return;
    // dang thu mang moi thi chi tinh la "noi duoc" khi dung ten mang do (tranh doc nham mang cu truoc luc ngat)
    bool ok = (WiFi.status() == WL_CONNECTED) && (!g_cho || WiFi.SSID() == g_cho_ssid);
    uint32_t now = millis();
    if (ok) {
        bool moi = !g_wifi_was;                        // vua noi (hoac vua doi sang mang khac)
        if (g_cho) {
            wifiThem(g_cho_ssid, g_cho_pass);
            g_cho = false; moi = true;
            Serial.printf("Da luu mang moi \"%s\" (nho %d mang)\n", g_cho_ssid.c_str(), g_nn);
        } else if (moi) {
            int i = wifiTim(WiFi.SSID());
            if (i >= 0 && g_nq[i] != g_seq) { g_nq[i] = ++g_seq; wifiLuuDS(); }   // danh dau vua dung
        }
        if (moi) {
            wifiTrangThai(); mdnsBatDau();
            if (!g_auto_done && g_auto_at == 0) g_auto_at = millis() + 8000;
            g_ip_send = now - 5000;                    // bao IP ngay
        }
        if (!g_ota_started) otaBatDau();
        if (!g_web_started) webBatDau();
        g_web.handleClient();
        ArduinoOTA.handle();
        if (now - g_ip_send >= 5000) {            // bao dia chi cho bo man hinh (dong ngan "I<ip>")
            g_ip_send = now;
            Serial2.printf("I%s\n", WiFi.localIP().toString().c_str());
            Serial2.printf("K%d\n", g_pin.length() ? 1 : 0);   // co dat PIN chua
        }
    } else {
        if (g_wifi_was) Serial.println("Wi-Fi mat ket noi");
        bool dung = (g_cmd[0] == 0 && g_cmd[1] == 0);   // chi thu noi lai khi motor dang nghi
        if (g_cho && now - g_wifi_try > 15000) {
            Serial.printf("Mang moi \"%s\" KHONG noi duoc (sai mat khau, hoac la Wi-Fi 5 GHz). Khong luu.\n", g_cho_ssid.c_str());
            Serial2.println("F");
            g_loi_co = true; g_loi_ssid = g_cho_ssid; g_loi_pass = g_cho_pass; g_loi_at = now;
            g_cho = false;
            if (dung) wifiKetNoi();                    // quay lai mang da nho
        } else if (!g_cho && dung && now - g_wifi_try > 20000) {
            wifiKetNoi();
        }
    }
    g_wifi_was = ok;
}


// ---------------- Web dieu khien (rubi.local) ----------------
// DevKit phuc vu 1 trang rat nho o http://rubi.local. Trang do tai giao dien day du tu Vercel (neu co Internet)
// va chay NGAY TREN dia chi rubi.local, nen lenh di thang toi robot qua Wi-Fi nha. Mat Internet thi hien nut co ban.
extern const char* FW_VERSION;
WebServer g_web(80);
const char* MDNS_TEN = "rubi";                       // -> http://rubi.local
const uint32_t WEB_DEADMAN_MS = 500;                 // het 0.5 giay khong co lenh moi thi robot tu dung
const bool A_LA_BANH_TRAI = false;                   // dat false neu motor A la banh PHAI (nhin tu phia sau robot)

// ---------------- Nhay mua ----------------
// Chi XOAY TAI CHO (hai banh nguoc chieu) nen robot khong tien/lui, khong roi khoi ban. Moi vong ~9 giay, 3 vong roi tu dung.
struct BuocNhay { int8_t l, r; uint16_t ms; };
const BuocNhay NHAY[] = {
    {45, -45, 700}, {-45, 45, 700}, {0, 0, 150},
    {50, -50, 220}, {-50, 50, 220}, {50, -50, 220}, {-50, 50, 220}, {0, 0, 150},
    {55, -55, 1300}, {0, 0, 250}, {-55, 55, 1300}, {0, 0, 400},
};
const int NHAY_SO_BUOC = sizeof(NHAY) / sizeof(NHAY[0]);
const int NHAY_SO_VONG = 65;   // moi vong ~9 giay: nhay den khi bam Dung, toi da ~10 phut cho an toan
int g_nhay_buoc = 0, g_nhay_vong = 0;
uint32_t g_nhay_den = 0;

void nhayDatBuoc(int i) {
    int l = NHAY[i].l, r = NHAY[i].r;
    datToc(0, A_LA_BANH_TRAI ? l : r);
    datToc(1, A_LA_BANH_TRAI ? r : l);
    g_nhay_den = millis() + NHAY[i].ms;
    g_cmd_deadline = millis() + NHAY[i].ms + 1500;   // neu vong lap ket thi motor van tu dung
}
void nhayBat() {
    if (g_pin_thap) { Serial.println("! Pin yeu, khong nhay"); return; }
    for (int ch = 0; ch < 2; ch++) g_fault[ch] = false;
    g_nhay = true; g_nhay_nhac = false; g_nhay_buoc = 0; g_nhay_vong = 0;
    nhayDatBuoc(0);
    Serial.println("Bat dau nhay");
}
void nhayTick() {   // goi moi 10 ms
    if (!g_nhay) return;
    if (g_fault[0] || g_fault[1]) { dungHet(); Serial.println("Nhay dung: motor ket"); return; }
    if (g_pin_thap) { dungHet(); Serial.println("Nhay dung: pin yeu"); return; }
    if (g_nhay_nhac) {   // mot cu nhun theo nhip: het gio thi dung, cho nhip sau
        if ((int32_t)(millis() - g_nhay_den) >= 0) { g_target[0] = g_target[1] = 0; g_cmd_deadline = 0; g_nhay = false; g_nhay_nhac = false; }
        return;
    }
    if ((int32_t)(millis() - g_nhay_den) < 0) return;
    if (++g_nhay_buoc >= NHAY_SO_BUOC) {
        g_nhay_buoc = 0;
        if (++g_nhay_vong >= NHAY_SO_VONG) { dungHet(); Serial.println("Nhay xong"); return; }
    }
    nhayDatBuoc(g_nhay_buoc);
}

// ---------------- Nhay theo nhac ----------------
// Bo man hinh do nhip cua bai nhac trong the nho va gui "B" moi nhip. Neu da bat "Nhay theo nhac" (nut tren trang dieu khien),
// moi nhip Rubi xoay tai cho mot cu ngan (4 nhip lac trai-phai, roi 2 nhip xoay trai, 2 nhip xoay phai). Chi XOAY TAI CHO nen
// khong roi khoi ban. Het nhac / het nhip thi tu dung yen; lenh lai xe, nut Dung, pin yeu deu huy ngay.
bool g_nhacNhay = false;           // bat/tat "Nhay theo nhac": KHONG nho qua lan khoi dong lai; bo man hinh tu tat khi nhac het/dung (gui M0)
uint32_t g_nhac_cuoi = 0;          // luc nhan nhip cuoi (dung de biet nhac dang phat va tinh khoang nhip)
int g_nhac_dem = 0;
const int NHAC_TOC_DO = 55;        // % luc xoay (motor can >= ~22% moi quay)

void nhacNhayNap() {
    g_nhacNhay = false;   // mo nhac binh thuong thi KHONG nhay; chi nhay khi nguoi dung bat cong tac
    g_pref.begin("rubimus", false);
    g_pref.remove("nn");   // bo gia tri cu da luu o ban truoc
    g_pref.end();
}
void nhacNhayDat(bool on) {
    g_nhacNhay = on;
    Serial2.printf("J%d\n", on ? 1 : 0);   // bo man hinh hien trang thai tren man hinh phat nhac
    if (!on && g_nhay && g_nhay_nhac) dungHet();
}
bool nhacDangPhat() { return g_nhac_cuoi != 0 && millis() - g_nhac_cuoi < 3000; }

void nhacNhip() {   // nhan "B" tu bo man hinh
    uint32_t now = millis();
    uint32_t gap = g_nhac_cuoi ? now - g_nhac_cuoi : 0;
    g_nhac_cuoi = now | 1;
    if (!g_nhacNhay || g_pin_thap || g_upd_ds) return;
    bool dangNhacNhay = g_nhay && g_nhay_nhac;
    if (g_nhay && !g_nhay_nhac) return;                    // dang chay vong nhay "Nhay mua"
    if (g_cmd_deadline != 0 && !dangNhacNhay) return;      // co nguoi dang lai: khong gianh quyen
    if (g_fault[0] || g_fault[1]) return;
    if (gap == 0 || gap > 2500) g_nhac_dem = 0;            // bai moi / vua im lang: bat dau lai dieu nhay
    int n = g_nhac_dem++ % 8;
    uint32_t dur = gap ? constrain((int)(gap * 55 / 100), 120, 260) : 200;   // cu nhun dai ~55% khoang nhip
    int dir = (n < 4) ? ((n & 1) ? -1 : 1) : (n < 6 ? 1 : -1);
    g_nhay = true; g_nhay_nhac = true;
    int l = dir * NHAC_TOC_DO, r = -dir * NHAC_TOC_DO;
    datToc(0, A_LA_BANH_TRAI ? l : r);
    datToc(1, A_LA_BANH_TRAI ? r : l);
    g_nhay_den = now + dur;
    g_cmd_deadline = now + dur + 600;                      // neu vong lap ket thi motor van tu dung
}

// ---------------- Di theo be (mat IR + ToF truoc) ----------------
// Dong ho cua be phat ma IR khi bam "Di theo" tren dong ho. Mat nao nhan duoc ma thi be o phia do.
const int DI_THEO_PCT = 40;           // toc do co ban (motor can >= ~22% moi quay)
const int DI_THEO_DUNG_MM = 300;      // cach be khoang 30 cm thi dung lai
const int DI_THEO_GAN_MM = 500;       // 30-50 cm: di cham hon
bool g_theo_dang = false;             // chinh chuong trinh di theo dang giu motor
bool g_theo_bao = false;
int g_theo_ly = 0;                    // ly do hien tai (hien tren web): 0 khong thay dong ho, 1 co lenh khac dang lai, 2 ToF khong chay, 3 be < 30 cm nen dung, 4 dang di theo, 5 mat dong ho nen dang xoay tim

// Do huong be: dem khung dung ma dong ho moi mat (trung binh truot ~0,5 s); mat nao nhan nhieu khung hon thi be lech ve phia do.
// b = (phai - trai) / (phai + trai) trong [-1, 1]: gan 0 = be o chinh dien, +1 = be hoan toan ben phai, -1 = ben trai.
float g_theo_diem[2] = {0, 0};
uint32_t g_theo_khung_truoc[2] = {0, 0};
int g_theo_huong = 0;                 // -1 trai, +1 phai: phia be bien mat gan nhat (de xoay di tim)
uint32_t g_theo_thay_luc = 0;         // luc cuoi thay dong ho
const int DI_THEO_XOAY_PCT = 32;      // toc do xoay tai cho khi be lech nhieu / khi di tim
const uint32_t DI_THEO_TIM_MS = 3500; // mat dong ho thi xoay tim ve phia cu toi da bay nhieu ms
const float DI_THEO_LECH_NHO = 0.25f; // |b| < ngay -> di thang
const float DI_THEO_LECH_LON = 0.60f; // |b| >= ngay -> xoay tai cho, khong tien

void followTick() {   // goi moi 10 ms
    for (int i = 0; i < 2; i++) {   // diem huong: +1 moi khung nhan duoc, giam dan
        uint32_t k = g_ir[i].khung_dem;
        g_theo_diem[i] = g_theo_diem[i] * 0.98f + (float)(k - g_theo_khung_truoc[i]);
        g_theo_khung_truoc[i] = k;
    }
    bool tr = irThay(0), ph = irThay(1), gi = CO_MAT_GIUA && irThay(2);
    bool thay = tr || ph || gi;
    bool nhuong = (g_cmd_deadline != 0) || g_nhay || g_upd_ds || g_pin_thap;   // co lenh khac dang lai
    if (nhuong) { g_theo_dang = false; g_theo_ly = thay ? 1 : 0; return; }
    uint32_t now = millis();
    if (!thay) {
        // vua mat dong ho (be quay di / ra ngoai tam mat): xoay tai cho ve phia cu thay be lan cuoi, toi da vai giay
        if (g_theo_thay_luc != 0 && g_theo_huong != 0 && (now - g_theo_thay_luc) < DI_THEO_TIM_MS) {
            int p = g_theo_huong * DI_THEO_XOAY_PCT;
            g_theo_ly = 5; g_theo_dang = true;
            datToc(0, A_LA_BANH_TRAI ? p : -p);
            datToc(1, A_LA_BANH_TRAI ? -p : p);
            return;
        }
        g_theo_ly = 0;
        if (g_theo_dang) { g_target[0] = g_target[1] = 0; g_theo_dang = false; }
        return;
    }
    g_theo_thay_luc = now;
    if (!tofConSong()) {   // khong co ToF thi khong di theo (de khong dam vao be)
        g_theo_ly = 2;
        if (!g_theo_bao) { g_theo_bao = true; Serial.println("! Di theo: ToF truoc khong chay, robot dung yen"); }
        if (g_theo_dang) { g_target[0] = g_target[1] = 0; g_theo_dang = false; }
        return;
    }
    g_theo_bao = false;
    int base = DI_THEO_PCT;
    int d = g_tof_mm;                 // 9999 = khong thay gi trong tam ToF
    // ToF truoc co luc doc co dinh ~10-12 cm trong khi sieu am giua thay vat o xa hon (vo robot phan xa): lay so xa hon cua hai cam bien
    // de khong dung nham; viec chan <5 cm va cham o 5-12 cm van do ToF phu trach rieng
    if (g_us_at != 0 && millis() - g_us_at < 1000 && g_us_mm[1] < 9999 && g_us_mm[1] > d) d = g_us_mm[1];
    // huong be
    float tong = g_theo_diem[0] + g_theo_diem[1];
    float b = 0;
    if (tong >= 0.3f) b = (g_theo_diem[1] - g_theo_diem[0]) / tong;
    else if (tr && !ph) b = -1; else if (ph && !tr) b = 1;
    float ab = fabsf(b);
    if (ab >= DI_THEO_LECH_NHO) g_theo_huong = b > 0 ? 1 : -1;
    if (d <= DI_THEO_DUNG_MM) {   // be da o gan: dung tien, nhung van quay mat ve phia be neu be lech nhieu
        g_theo_dang = true; g_theo_ly = 3;
        if (ab >= DI_THEO_LECH_LON) {
            int p = (b > 0 ? 1 : -1) * DI_THEO_XOAY_PCT;
            datToc(0, A_LA_BANH_TRAI ? p : -p);
            datToc(1, A_LA_BANH_TRAI ? -p : p);
        } else g_target[0] = g_target[1] = 0;
        return;
    }
    if (d <= DI_THEO_GAN_MM) base = (DI_THEO_PCT * 3) / 4;
    g_theo_ly = 4;
    int l = base, r = base;
    if (ab >= DI_THEO_LECH_LON) {   // be lech nhieu: xoay tai cho truoc, chua tien
        int p = (b > 0 ? 1 : -1) * DI_THEO_XOAY_PCT;
        l = p; r = -p;
    } else if (ab >= DI_THEO_LECH_NHO) {   // lech vua: tien va re, banh phia be giam dan den 0
        int trong = (int)(base * (DI_THEO_LECH_LON - ab) / (DI_THEO_LECH_LON - DI_THEO_LECH_NHO));
        if (b > 0) r = trong; else l = trong;
    }
    g_theo_dang = true;
    datToc(0, A_LA_BANH_TRAI ? l : r);
    datToc(1, A_LA_BANH_TRAI ? r : l);
}
bool g_web_started = false;
bool g_mdns_started = false;

const char PAGE_ROOT[] PROGMEM = R"RAW(<!doctype html><html lang="vi"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover">
<meta name="apple-mobile-web-app-capable" content="yes"><meta name="apple-mobile-web-app-title" content="Rubi">
<meta name="theme-color" content="#101820"><title>Rubi</title>
<style>
body{margin:0;background:#101820;color:#eaf1f7;font:16px system-ui,sans-serif;text-align:center;padding:16px}
h1{font-size:20px;margin:8px 0 2px}p{margin:4px 0 14px;color:#9fb0c0}
.g{display:grid;grid-template-columns:repeat(3,84px);gap:10px;justify-content:center;margin:12px 0}
button{height:84px;border:0;border-radius:14px;background:#24384a;color:#fff;font-size:26px;touch-action:none}
button:active{background:#e0553a}.s{background:#a33}
</style></head><body>
<div id="basic"><h1>Rubi</h1><p id="st">Đang tải giao diện đầy đủ...</p>
<div class="g">
<span></span><button data-l="60" data-r="60">▲</button><span></span>
<button data-l="-45" data-r="45">◀</button><button class="s" data-l="0" data-r="0">■</button><button data-l="45" data-r="-45">▶</button>
<span></span><button data-l="-50" data-r="-50">▼</button><span></span></div></div>
<script>
var UI='https://rubi-web-eight.vercel.app/',cur=[0,0],tm=null;
var TK='';try{TK=localStorage.getItem('rubi_t')||''}catch(e){}
function q(){return TK?'&t='+encodeURIComponent(TK):''}
function send(){fetch('/api/drive?l='+cur[0]+'&r='+cur[1]+q(),{cache:'no-store'}).then(function(r){if(r.status==401)ask()}).catch(function(){})}
var asking=false;
function ask(){if(asking)return;asking=true;halt();var p=prompt('Nhập mã PIN');if(!p){asking=false;return}fetch('/api/login?pin='+encodeURIComponent(p),{cache:'no-store'}).then(function(r){return r.json()}).then(function(j){if(j.ok){TK=j.t||'';try{localStorage.setItem('rubi_t',TK)}catch(e){}}else alert(j.wait?'Thử lại sau '+j.wait+' giây':'Sai mã');asking=false}).catch(function(){asking=false})}
function halt(){clearInterval(tm);tm=null;cur=[0,0];fetch('/api/stop',{cache:'no-store'}).catch(function(){})}
document.querySelectorAll('button').forEach(function(b){
 b.addEventListener('pointerdown',function(e){e.preventDefault();var l=+b.dataset.l,r=+b.dataset.r;if(!l&&!r){halt();return}cur=[l,r];send();if(!tm)tm=setInterval(send,150)});
 ['pointerup','pointercancel','pointerleave'].forEach(function(n){b.addEventListener(n,function(){if(+b.dataset.l||+b.dataset.r)halt()})})});
(function(){
 var basic=document.getElementById('basic'),links=[],box=null,done=false;
 function fail(){if(done)return;done=true;links.forEach(function(l){l.remove()});if(box)box.remove();basic.style.display='';document.getElementById('st').textContent='Chế độ cơ bản (chưa tải được giao diện đầy đủ)'}
 var c=new AbortController(),t=setTimeout(function(){c.abort()},6000);
 fetch(UI+'index.html',{signal:c.signal,cache:'no-cache'}).then(function(r){if(!r.ok)throw 0;return r.text()}).then(function(h){
  clearTimeout(t);
  var d=new DOMParser().parseFromString(h,'text/html');
  d.querySelectorAll('link[rel=stylesheet]').forEach(function(l){var n=document.createElement('link');n.rel='stylesheet';n.href=new URL(l.getAttribute('href'),UI).href;document.head.appendChild(n);links.push(n)});
  var sc=[].map.call(d.body.querySelectorAll('script'),function(x){var u=x.getAttribute('src');x.remove();return u}).filter(function(u){return u});
  d.body.querySelectorAll('[src]').forEach(function(e){var u=e.getAttribute('src');if(u&&!/^(https?:|data:|#)/.test(u))e.setAttribute('src',new URL(u,UI).href)});
  box=document.createElement('div');box.id='ui';box.innerHTML=d.body.innerHTML;document.body.appendChild(box);
  basic.style.display='none';
  var s=document.createElement('script');s.src=new URL(sc[0],UI).href;
  s.onload=function(){setTimeout(function(){if(!document.querySelector('#ui .view.on'))fail();else done=true},1500)};
  s.onerror=fail;document.body.appendChild(s);
 }).catch(fail)})();
</script></body></html>)RAW";

static void webJson(const String& j) {
    g_web.sendHeader("Cache-Control", "no-store");
    g_web.send(200, "application/json", j);
}


// ---- Ma PIN dieu khien ----
// Chua dat PIN = ai cung dieu khien duoc (nhu truoc). Dat PIN: lenh p<4-8 chu so> (cap USB hoac tu bo man hinh qua UART2); p- = xoa (chi qua USB).
// Dien thoai goi /api/login?pin=.. nhan lai ma "t"; cac lenh lai xe phai kem &t=<ma>. Doi PIN thi ma "t" doi, moi dien thoai phai nhap lai.
// /api/stop LUON mo (dung khan cap khong can PIN). Sai 5 lan lien tiep thi khoa 30 giay, lan sau gap doi (toi da 4 phut).
String g_pin, g_tok;
int g_pin_bad = 0, g_pin_lock_n = 0;
uint32_t g_pin_lock_until = 0;
bool g_pin_locked = false;

void pinNap() {
    g_pref.begin("rubi", true);
    g_pin = g_pref.getString("pin", "");
    g_tok = g_pref.getString("tok", "");
    g_pref.end();
    if (g_pin.length() > 0 && g_tok.length() == 0) { g_tok = String((uint32_t)esp_random(), HEX) + String((uint32_t)esp_random(), HEX); }
}

bool pinHopLe(const String& p) {
    if (p.length() < 4 || p.length() > 8) return false;
    for (unsigned i = 0; i < p.length(); i++) if (p[i] < '0' || p[i] > '9') return false;
    return true;
}

void pinDat(const String& p) {          // p rong = xoa PIN
    g_pin = p;
    g_tok = p.length() ? (String((uint32_t)esp_random(), HEX) + String((uint32_t)esp_random(), HEX)) : String("");
    g_pref.begin("rubi", false);
    g_pref.putString("pin", g_pin);
    g_pref.putString("tok", g_tok);
    g_pref.end();
    g_pin_bad = 0; g_pin_lock_n = 0; g_pin_locked = false;
}

// ---- Den LED (bo ESP32-C3 Zero tren robot, UART1: TX=GPIO19 -> RX C3 Zero GPIO20, RX=GPIO18 <- TX C3 Zero GPIO21) ----
uint8_t g_ledMask = 0x0F;      // bit0 nguc, bit1 chan bun trai, bit2 chan bun phai, bit3 hai ang-ten
uint8_t g_ledColor = 0;        // 0 xanh duong, 1 hong, 2 vang, 3 luc, 4 cau vong
uint8_t g_ledEff = 0;          // 0 dung yen, 1 nhay cham
uint32_t g_ledSentAt = 0;
void bleGui(const String& msg);

void ledGui() { Serial1.printf("L%d,%d,%d\n", g_ledMask, g_ledColor, g_ledEff); g_ledSentAt = millis(); }

void ledLuu() {
    g_pref.begin("rubi", false);
    g_pref.putUChar("ledm", g_ledMask);
    g_pref.putUChar("ledc", g_ledColor);
    g_pref.end();
}

void ledNap() {
    g_pref.begin("rubi", true);
    g_ledMask = g_pref.getUChar("ledm", 0x0F) & 0x0F;
    g_ledColor = g_pref.getUChar("ledc", 0);
    if (g_ledColor > 4) g_ledColor = 0;
    g_pref.end();
}

void ledDat(int m, int c, int e) {   // am = giu nguyen
    if (m >= 0) g_ledMask = m & 0x0F;
    if (c >= 0 && c <= 4) g_ledColor = c;
    if (e >= 0 && e <= 1) g_ledEff = e;
    ledLuu();
    ledGui();
    bleGui(String("E") + g_ledMask);
    bleGui(String("Y") + g_ledColor + "," + g_ledEff);
}

bool webAuth() { return g_pin.length() == 0 || (g_tok.length() > 0 && g_web.arg("t") == g_tok); }

void webTuChoi() {
    g_web.sendHeader("Cache-Control", "no-store");
    g_web.send(401, "application/json", "{\"ok\":false,\"err\":\"pin\"}");
}

void webLogin() {   // /api/login?pin=1234
    if (g_pin.length() == 0) { webJson("{\"ok\":true,\"t\":\"\"}"); return; }
    uint32_t now = millis();
    if (g_pin_locked && (int32_t)(g_pin_lock_until - now) > 0) {
        webJson(String("{\"ok\":false,\"wait\":") + String((g_pin_lock_until - now + 999) / 1000) + "}");
        return;
    }
    g_pin_locked = false;
    if (g_web.arg("pin") == g_pin) {
        g_pin_bad = 0; g_pin_lock_n = 0;
        webJson(String("{\"ok\":true,\"t\":\"") + g_tok + "\"}");
        return;
    }
    g_pin_bad++;
    if (g_pin_bad >= 5) {
        g_pin_bad = 0;
        uint32_t w = 30000UL << (g_pin_lock_n < 3 ? g_pin_lock_n : 3);
        g_pin_lock_n++;
        g_pin_lock_until = now + w;
        g_pin_locked = true;
        Serial.printf("! Nhap sai PIN nhieu lan: khoa %lu giay\n", (unsigned long)(w / 1000));
        webJson(String("{\"ok\":false,\"wait\":") + String(w / 1000) + "}");
        return;
    }
    webJson(String("{\"ok\":false,\"left\":") + String(5 - g_pin_bad) + "}");
}

void webDrive() {   // /api/drive?l=-100..100&r=-100..100[&t=<ma>]
    if (!webAuth()) { webTuChoi(); return; }
    g_nhay = false;
    int l = constrain(g_web.arg("l").toInt(), -100, 100);
    int r = constrain(g_web.arg("r").toInt(), -100, 100);
    datToc(0, A_LA_BANH_TRAI ? l : r);
    datToc(1, A_LA_BANH_TRAI ? r : l);
    g_cmd_deadline = millis() + WEB_DEADMAN_MS;
    webJson("{\"ok\":true}");
}

// ---- Lai tu xa qua may chu trung gian: man hinh Rubi chuyen dong "G<trai>,<phai>" (-100..100) ----
// An toan: toc do bi gioi han rat thap khi chua co cam bien chan vat can / chong roi hoat dong (g_laiTuXaCamBienOk = false);
// het lenh 0.6 giay thi tu dung. Khi noi xong cam bien sieu am + ToF, dat g_laiTuXaCamBienOk = true va chan chuyen dong tien khi co vat/mep.
const uint32_t REMOTE_DEADMAN_MS = 600;
const int REMOTE_MIN_PCT = 22;             // duoi muc nay motor khong du luc quay
const int REMOTE_CAP_KHONG_CAM_BIEN = 30;  // % toi da khi chua co cam bien
const int REMOTE_CAP_CO_CAM_BIEN = 50;
bool g_laiTuXaCamBienOk = false;
static int remoteMap(int v, int cap) {
    v = constrain(v, -100, 100);
    if (v == 0) return 0;
    int a = abs(v);
    int out = REMOTE_MIN_PCT + (cap - REMOTE_MIN_PCT) * (a - 1) / 99;
    return v < 0 ? -out : out;
}
void lenhLaiTuXa(int l, int r) {
    if (g_upd_ds || (l == 0 && r == 0)) { dungHet(); return; }
    g_laiTuXaCamBienOk = tofConSong();
    int cap = g_laiTuXaCamBienOk ? REMOTE_CAP_CO_CAM_BIEN : REMOTE_CAP_KHONG_CAM_BIEN;
    l = remoteMap(l, cap);
    r = remoteMap(r, cap);
    g_nhay = false;
    datToc(0, A_LA_BANH_TRAI ? l : r);
    datToc(1, A_LA_BANH_TRAI ? r : l);
    g_cmd_deadline = millis() + REMOTE_DEADMAN_MS;
}

void webStop() {
    dungHet();
    webJson("{\"ok\":true}");
}
static String jsonThoat(const String& v) {
    String o;
    for (unsigned i = 0; i < v.length(); i++) {
        char c = v[i];
        if (c == '"' || c == '\\') { o += '\\'; o += c; }
        else if ((uint8_t)c >= 32) o += c;
    }
    return o;
}

void webTruyen() {   // /api/truyen : danh sach truyen tren the nho; /api/truyen?mo=<thu muc> : mo truyen do tren man hinh Rubi
    if (!webAuth()) { webTuChoi(); return; }
    String mo = g_web.arg("mo");
    if (mo.length()) {
        for (int i = 0; i < g_ty_n; i++) {
            if (g_ty_id[i] == mo) {
                dungHet();
                Serial2.printf("O%s\n", mo.c_str());
                webJson("{\"ok\":true}");
                return;
            }
        }
        webJson("{\"ok\":false,\"err\":\"khong thay truyen\"}");
        return;
    }
    String j = String("{\"ok\":true,\"co\":") + (g_ty_co ? "true" : "false") + ",\"list\":[";
    for (int i = 0; i < g_ty_n; i++) {
        if (i) j += ",";
        j += String("{\"id\":\"") + jsonThoat(g_ty_id[i]) + "\",\"t\":\"" + jsonThoat(g_ty_ten[i]) + "\"}";
    }
    j += "]}";
    webJson(j);
}

void webNhac() {   // /api/nhac : danh sach bai hat tren the nho
    if (!webAuth()) { webTuChoi(); return; }
    String j = String("{\"ok\":true,\"co\":") + (g_nh_co ? "true" : "false") + ",\"list\":[";
    for (int i = 0; i < g_nh_n; i++) {
        if (i) j += ",";
        j += String("{\"i\":") + i + ",\"t\":\"" + jsonThoat(g_nh_ten[i]) + "\"}";
    }
    j += "]}";
    webJson(j);
}

void webLenh() {   // /api/lenh?c=<lenh> : chuyen lenh cho bo man hinh (sleep, clock, t5, m1, h2, p3, huy, vup, vdown)
    if (!webAuth()) { webTuChoi(); return; }
    String c = g_web.arg("c");
    bool ok = c.length() >= 1 && c.length() <= 10;
    for (unsigned i = 0; ok && i < c.length(); i++) ok = isalnum((unsigned char)c[i]);
    if (ok) {
        char k = c[0];
        ok = c == "sleep" || c == "clock" || c == "en" || c == "huy" || c == "vup" || c == "vdown" || k == 't' || k == 'm' || k == 'h' || k == 'p';
    }
    if (!ok) { webJson("{\"ok\":false,\"err\":\"lenh\"}"); return; }
    dungHet();
    Serial2.printf("C%s\n", c.c_str());
    webJson("{\"ok\":true}");
}

void webSacTest() {   // /api/sactest : thu bo den, 3 den nguc hien vach pin (2 xanh + 1 nhap nhay) ~12 s
    if (!webAuth()) { webTuChoi(); return; }
    g_sac_test_den = millis() + 12000;
    Serial1.print("K2,0,1\n");
    webJson("{\"ok\":true}");
}

void webLed() {   // /api/led?m=<0-15>&c=<0-4>&e=<0|1> (thieu tham so nao thi giu nguyen); m: 1 nguc, 2 chan bun trai, 4 chan bun phai, 8 ang-ten
    if (!webAuth()) { webTuChoi(); return; }
    int m = g_web.hasArg("m") ? constrain(g_web.arg("m").toInt(), 0, 15) : -1;
    int c = g_web.hasArg("c") ? constrain(g_web.arg("c").toInt(), 0, 4) : -1;
    int e = g_web.hasArg("e") ? constrain(g_web.arg("e").toInt(), 0, 1) : -1;
    if (m >= 0 || c >= 0 || e >= 0) ledDat(m, c, e);
    webJson(String("{\"ok\":true,\"led\":") + g_ledMask + ",\"lc\":" + g_ledColor + ",\"le\":" + g_ledEff + "}");
}

void webDance() {   // /api/dance[?t=<ma>] : spin on the spot for ~28 s, /api/stop or any drive command cancels
    if (!webAuth()) { webTuChoi(); return; }
    if (g_pin_thap) { webJson("{\"ok\":false,\"err\":\"pin\"}"); return; }
    nhayBat();
    webJson("{\"ok\":true}");
}

void webNhacNhay() {   // /api/musicdance?on=1|0 : bat/tat "Nhay theo nhac"
    if (!webAuth()) { webTuChoi(); return; }
    if (g_web.hasArg("on")) {
        bool on = g_web.arg("on") == "1";
        if (on && g_pin_thap) { webJson("{\"ok\":false,\"err\":\"pin\"}"); return; }
        bool truoc = g_nhacNhay;
        nhacNhayDat(on);
        if (on) Serial2.print("Cdm\n");            // bo man hinh: phat mot bai ngau nhien (neu chua co nhac) de Rubi nhay theo
        else if (truoc) Serial2.print("Cdo\n");    // bo man hinh: dung nhac
    }
    webJson(String("{\"ok\":true,\"nn\":") + (g_nhacNhay ? "1" : "0") + "}");
}

String updJson() {
    if (g_upd_ds && (int32_t)(g_upd_ds_den - millis()) <= 0) g_upd_ds = false;
    bool camMoi = g_cam_at != 0 && millis() - g_cam_at < 40000;
    if (g_upd_ds) return String(",\"upd\":\"ds\"");
    if (camMoi && g_cam_u) return String(",\"upd\":\"cam\"");
    return String("");
}

String sdJson() {   // dung luong the nho neu bo man hinh bao trong 3 phut gan day: "sd":[tong_kb,trong_kb,nhac_kb,nhac_n,truyen_kb,truyen_n,hoc_kb,hoc_n]
    if (g_sd_at == 0 || millis() - g_sd_at > 180000) return String("");
    String j = ",\"sd\":[";
    for (int i = 0; i < 8; i++) { if (i) j += ","; j += String((unsigned long)g_sd[i]); }
    return j + "]";
}

String phienBanJson() {   // phien ban dang chay cua bo man hinh va camera (neu gan day co bao)
    String j;
    if (g_ds_at != 0 && millis() - g_ds_at < 120000) j += String(",\"dsv\":\"") + g_ds_v + "\"";
    if (g_cam_at != 0 && millis() - g_cam_at < 120000) j += String(",\"cv\":\"") + g_cam_v + "\"";
    return j;
}

void webCam() {   // /api/cam?v=<ban>&u=<0|1> : camera tu bao phien ban va dang cap nhat hay khong
    String v = g_web.arg("v");
    bool ok = v.length() > 0 && v.length() < 16;
    for (unsigned i = 0; ok && i < v.length(); i++) ok = isalnum((unsigned char)v[i]) || v[i] == '.' || v[i] == '-';
    if (ok) { g_cam_v = v; g_cam_u = g_web.arg("u") == "1"; g_cam_at = millis() | 1; }
    webJson("{\"ok\":true}");
}

String tgJson();   // dinh nghia o phan Telegram phia duoi
void webStatus() {
    bool ok = webAuth();
    if (!ok) {   // chua dang nhap: chi cho biet phien ban va can PIN
        webJson(String("{\"ver\":\"") + FW_VERSION + "\",\"pin\":true,\"auth\":false" + updJson() + "}");
        return;
    }
    String j = String("{\"ver\":\"") + FW_VERSION + "\",\"pin\":" + (g_pin.length() ? "true" : "false") + ",\"auth\":true,\"ip\":\"" + WiFi.localIP().toString() +
               "\",\"ssid\":\"" + g_ssid + "\",\"rssi\":" + String(WiFi.RSSI()) + updJson() + phienBanJson() + sdJson() +
               ",\"bat_mv\":" + String((int)g_bat_mv) + ",\"sac\":" + String(g_sac ? 1 : 0) + ",\"sref\":" + String((int)g_bat_ref) + tgJson() + toanJson() + ",\"rk\":" + (g_rkey.length() ? "true" : "false") + ",\"rd\":" + (g_laiTuXaCamBienOk ? "50" : "30") + ",\"rko\":" + (g_rkoff ? "true" : "false") +
               ",\"led\":" + String(g_ledMask) + ",\"lc\":" + String(g_ledColor) +
               ",\"tof\":" + String(g_tof_ok ? (tofConSong() ? g_tof_mm : 9998) : -1) + ",\"ft\":" + String(g_theo_ly) + ",\"irc\":[" + String(g_ir[0].canh_dem) + "," + String(g_ir[1].canh_dem) + "],\"irk\":[" + String(g_ir[0].khung_dem) + "," + String(g_ir[1].khung_dem) + "],\"irl\":" + String(irThay(0) ? 1 : 0) + ",\"irr\":" + String(irThay(1) ? 1 : 0) + ",\"tgt\":" + String(tofGan() ? 1 : 0) +
               ",\"nn\":" + String(g_nhacNhay ? 1 : 0) + ",\"nb\":" + String(nhacDangPhat() ? 1 : 0) + ",\"lmax\":" + String((unsigned)(g_loopMax > g_loopMaxPrev ? g_loopMax : g_loopMaxPrev)) + ",\"us\":" + String((g_us_at != 0 && millis() - g_us_at < 3000) ? 1 : 0) + ",\"usl\":" + String(g_us_mm[0]) + ",\"usm\":" + String(g_us_mm[1]) + ",\"usr\":" + String(g_us_mm[2]) +
               ((g_c3_at != 0 && millis() - g_c3_at < 120000) ? String(",\"c3v\":\"") + g_c3_v + "\"" : String("")) +
               ",\"l\":" + String(A_LA_BANH_TRAI ? g_cmd[0] : g_cmd[1]) +
               ",\"r\":" + String(A_LA_BANH_TRAI ? g_cmd[1] : g_cmd[0]) +
               ",\"fault\":" + String((g_fault[0] || g_fault[1]) ? "true" : "false") +
               ",\"nyc\":" + String(g_nh_yc) + ",\"nya\":" + String(g_nh_yc_at ? (int)((millis() - g_nh_yc_at) / 1000) : -1) +
               ",\"l2n\":" + String(g_l2_dem) + ",\"l2a\":" + String(g_l2_at ? (int)((millis() - g_l2_at) / 1000) : -1) + "}";
    webJson(j);
}


extern int g_tzMin;

// ---------------- Thong bao cho BO ME qua Telegram ----------------
// Token bot + ma cuoc tro chuyen luu trong bo nho cua DevKit (KHONG nam trong code / GitHub). Cai o trang Cai dat cua web Rubi.
// Tin duoc dua vao hang doi va gui bang mot tac vu rieng nen khong lam dung vong lap lai xe.
String g_tgToken, g_tgChat, g_tgBot;
QueueHandle_t g_tgQ = nullptr;
bool g_tgDaThay = false;      // dong ho da tung ket noi tu luc bat nguon
bool g_tgXa = false;          // da bao "mat ket noi" (be ra xa) va chua bao quay lai
uint32_t g_tgMatLuc = 0, g_tgBaoXaLuc = 0;
const uint32_t TG_XA_SAU_MS = 90000;       // mat ket noi tu 90 giay moi coi la be ra xa
const uint32_t TG_XA_CACH_MS = 300000;     // hai tin "ra xa" cach nhau it nhat 5 phut

bool tgHopLeToken(const String& t) {
    if (t.length() < 20 || t.length() > 70) return false;
    for (unsigned i = 0; i < t.length(); i++) { char c = t[i]; if (!(isalnum((unsigned char)c) || c == ':' || c == '_' || c == '-')) return false; }
    return t.indexOf(':') > 0;
}
bool tgCoCauHinh() { return g_tgToken.length() > 0 && g_tgChat.length() > 0; }
String tgJson() { return String(",\"tg\":") + (tgCoCauHinh() ? "true" : "false") + ",\"tgtok\":" + (g_tgToken.length() ? "true" : "false") + ",\"tgbot\":\"" + g_tgBot + "\""; }
void tgNap() {
    g_pref.begin("rubitg", true);
    g_tgToken = g_pref.getString("tok", "");
    g_tgChat = g_pref.getString("chat", "");
    g_tgBot = g_pref.getString("bot", "");
    g_pref.end();
}
void tgLuu() {
    g_pref.begin("rubitg", false);
    g_pref.putString("tok", g_tgToken);
    g_pref.putString("chat", g_tgChat);
    g_pref.putString("bot", g_tgBot);
    g_pref.end();
}
String tgMaHoa(const String& s) {   // ma hoa % cho form (UTF-8 giu nguyen tung byte)
    String o;
    char b[4];
    for (unsigned i = 0; i < s.length(); i++) {
        uint8_t c = (uint8_t)s[i];
        if (isalnum(c) || c == '-' || c == '_' || c == '.') o += (char)c;
        else { snprintf(b, sizeof(b), "%%%02X", c); o += b; }
    }
    return o;
}
String tgGio() {
    time_t t = time(nullptr);
    if (t < 1700000000) return String("");
    t += (time_t)g_tzMin * 60;
    struct tm tmv;
    gmtime_r(&t, &tmv);
    char b[8];
    snprintf(b, sizeof(b), "%02d:%02d", tmv.tm_hour, tmv.tm_min);
    return String(b);
}
void tgGuiTin(const String& msg) {   // dua vao hang doi; khong chan
    if (!g_tgQ || !tgCoCauHinh()) return;
    char buf[320];
    size_t n = msg.length() < 319 ? msg.length() : 319;
    memcpy(buf, msg.c_str(), n);
    buf[n] = 0;
    xQueueSend(g_tgQ, buf, 0);
}
// ---------------- Hoc toan cung Rubi: ket qua tung luot tu bo man hinh ("K...") ----------------
int g_toanNgay = -1, g_toanLuot = 0, g_toanDung = 0, g_toanCau = 0, g_toanSao = 0, g_toanChuoi = 0;
int toanNgayHom() {   // so ngay dia phuong, -1 khi chua co gio
    time_t t = time(nullptr);
    if (t < 1700000000) return -1;
    return (int)(((long)t + (long)g_tzMin * 60) / 86400);
}
String toanJson() {
    int h = toanNgayHom();
    if (h >= 0 && h != g_toanNgay) { g_toanLuot = g_toanDung = g_toanCau = 0; }
    return String(",\"toan\":{\"l\":") + g_toanLuot + ",\"d\":" + g_toanDung + ",\"c\":" + g_toanCau + ",\"s\":" + g_toanSao + ",\"k\":" + g_toanChuoi + "}";
}
void toanKetQua(const String& line) {   // K<muc>\t<dung>\t<sao luot>\t<tong sao>\t<chuoi ngay>\t<cau sai>
    String f[6];
    int n = 0, a = 1;
    for (int i = 1; i <= (int)line.length() && n < 6; i++) {
        if (i == (int)line.length() || (line[i] == '\t' && n < 5)) { f[n++] = line.substring(a, i); a = i + 1; }
    }
    if (n < 5) return;
    static const char* ten[4] = {"Cộng trừ trong 10", "Cộng trừ trong 20", "Cộng trừ trong 100", "Toán lời văn"};
    int muc = f[0].toInt(), dung = f[1].toInt(), sao = f[2].toInt();
    if (muc < 0 || muc > 3 || dung < 0 || dung > 10) return;
    int h = toanNgayHom();
    if (h >= 0 && h != g_toanNgay) { g_toanNgay = h; g_toanLuot = g_toanDung = g_toanCau = 0; }
    g_toanLuot++; g_toanDung += dung; g_toanCau += 10;
    g_toanSao = f[3].toInt(); g_toanChuoi = f[4].toInt();
    String m = String("📘 Bé vừa học Toán (") + ten[muc] + "): đúng " + dung + "/10 câu, được " + sao + " sao (tổng " + g_toanSao + " sao).";
    if (n >= 6 && f[5].length()) m += String(" Câu cần ôn: ") + f[5] + ".";
    m += String(" Hôm nay: ") + g_toanLuot + " lượt, đúng " + g_toanDung + "/" + g_toanCau + " câu.";
    if (g_toanChuoi >= 2) m += String(" Đã học ") + g_toanChuoi + " ngày liền 🔥";
    tgGuiTin(m);
    Serial.printf("Hoc toan: muc %d, dung %d/10, %d sao\n", muc, dung, sao);
}
static int tgHttp(const String& url, const String* body, String* out) {   // tra ma HTTP (<0 la loi mang)
    WiFiClientSecure cl;
    cl.setInsecure();
    HTTPClient http;
    http.setTimeout(8000);
    http.setConnectTimeout(6000);
    if (!http.begin(cl, url)) return -1;
    int code;
    if (body) { http.addHeader("Content-Type", "application/x-www-form-urlencoded"); code = http.POST(*body); }
    else code = http.GET();
    if (out && code > 0) *out = http.getString();
    http.end();
    return code;
}
void tgTask(void*) {
    char buf[320];
    for (;;) {
        if (xQueueReceive(g_tgQ, buf, pdMS_TO_TICKS(1000)) != pdTRUE) continue;
        bool xong = false;
        for (int lan = 0; lan < 40 && !xong; lan++) {   // chua co Wi-Fi/Internet thi thu lai toi ~3 phut
            if (!tgCoCauHinh()) break;
            if (WiFi.status() == WL_CONNECTED) {
                String body = String("chat_id=") + tgMaHoa(g_tgChat) + "&text=" + tgMaHoa(String(buf));
                int code = tgHttp(String("https://api.telegram.org/bot") + g_tgToken + "/sendMessage", &body, nullptr);
                Serial.printf("Telegram gui tin: HTTP %d\n", code);
                if (code == 200 || code == 400 || code == 401 || code == 403 || code == 404) xong = true;   // sai cau hinh thi bo, khong thu lai
            }
            if (!xong) vTaskDelay(pdMS_TO_TICKS(5000));
        }
    }
}
void tgBatDau() {
    tgNap();
    g_tgQ = xQueueCreate(4, 320);
    xTaskCreate(tgTask, "tg", 12288, nullptr, 1, nullptr);
}
// goi tu bleTick: cn = so thiet bi BLE dang noi, auth = dong ho da dang nhap
void tgSuKien(int cn, bool auth, uint32_t now) {
    if (auth && cn > 0) {
        g_tgDaThay = true;
        g_tgMatLuc = 0;
        if (g_tgXa) {
            g_tgXa = false;
            String g = tgGio();
            tgGuiTin(String("✅ Bé đã quay lại gần Rubi (đồng hồ đã kết nối lại)") + (g.length() ? String(" lúc ") + g : String("")) + ".");
        }
        return;
    }
    if (cn == 0 && g_tgDaThay && !g_tgXa) {
        if (g_tgMatLuc == 0) g_tgMatLuc = now | 1;
        else if (now - g_tgMatLuc >= TG_XA_SAU_MS && (g_tgBaoXaLuc == 0 || now - g_tgBaoXaLuc >= TG_XA_CACH_MS)) {
            g_tgXa = true;
            g_tgBaoXaLuc = now | 1;
            String g = tgGio();
            tgGuiTin(String("⚠️ Đồng hồ của bé đã mất kết nối với Rubi") + (g.length() ? String(" từ ") + g : String("")) + ". Bé có thể đang ở xa Rubi (Bluetooth chỉ xa khoảng 10-20 m) hoặc đồng hồ hết pin/tắt.");
        }
    }
}

String tgTimChat(const String& tok) {   // doc tin nhan moi nhat gui cho bot de lay ma cuoc tro chuyen
    String r;
    int code = tgHttp(String("https://api.telegram.org/bot") + tok + "/getUpdates?limit=1&offset=-1", nullptr, &r);
    if (code != 200) return String("");
    int i = r.indexOf("\"chat\":{\"id\":");
    if (i < 0) return String("");
    i += 13;
    String id;
    while (i < (int)r.length() && (isdigit((unsigned char)r[i]) || (r[i] == '-' && id.length() == 0)) && id.length() < 20) id += r[i++];
    return id;
}
void webTg() {   // /api/tg?token=<token>  luu token, tu tim ma cuoc tro chuyen (be/me phai nhan tin cho bot truoc); /api/tg?off=1 xoa
    if (!webAuth()) { webTuChoi(); return; }
    if (g_web.hasArg("off")) {
        g_tgToken = ""; g_tgChat = ""; g_tgBot = ""; g_tgXa = false; tgLuu();
        webJson("{\"ok\":true,\"tg\":false}");
        return;
    }
    String tok = g_web.arg("token");
    tok.trim();
    if (!tgHopLeToken(tok)) { webJson("{\"ok\":false,\"err\":\"token\"}"); return; }
    if (WiFi.status() != WL_CONNECTED) { webJson("{\"ok\":false,\"err\":\"wifi\"}"); return; }
    dungHet();   // cho nay chan vong lap 1-3 giay: dung robot cho an toan
    String r;
    int code = tgHttp(String("https://api.telegram.org/bot") + tok + "/getMe", nullptr, &r);
    if (code != 200) { webJson(String("{\"ok\":false,\"err\":\"") + (code == 401 || code == 404 ? "token" : "mang") + "\"}"); return; }
    String bot;
    int i = r.indexOf("\"username\":\"");
    if (i >= 0) { i += 12; int j = r.indexOf('"', i); if (j > i && j - i < 40) bot = r.substring(i, j); }
    String chat = tgTimChat(tok);
    g_tgToken = tok; g_tgBot = bot;
    if (chat.length()) g_tgChat = chat;
    tgLuu();
    webJson(String("{\"ok\":true,\"tg\":") + (tgCoCauHinh() ? "true" : "false") + ",\"bot\":\"" + bot + "\",\"chat\":" + (tgCoCauHinh() ? "true" : "false") + "}");
}
void webTgTest() {   // /api/tgtest : gui thu mot tin
    if (!webAuth()) { webTuChoi(); return; }
    if (!tgCoCauHinh()) { webJson("{\"ok\":false,\"err\":\"chua\"}"); return; }
    tgGuiTin(String("🤖 Rubi: tin gửi thử thành công. Từ giờ bố mẹ sẽ nhận thông báo tại đây."));
    webJson("{\"ok\":true}");
}


extern bool g_bleAuth;
// ---------------- Thoi gian bieu cua BE ----------------
// Toi da 10 viec moi ngay (gio HHMM + loai 0-7: danh rang, an com, hoc bai, di tam, di ngu, don do choi, uong nuoc, doc sach).
// Den gio: Rubi noi nhac (lenh "Cn<loai>" sang bo man hinh), dong ho hien "DEN GIO ..." (BLE "R<loai>") va cho be bam XONG ("D").
// Sau 5 phut chua XONG thi nhac them 1 lan, sau 10 phut thi thoi. Can co gio (Wi-Fi/NTP hoac dong ho) moi chay.
const int TB_MAX = 10;
int g_tbGio[TB_MAX];
int g_tbLoai[TB_MAX];
long g_tbNgay[TB_MAX];
int g_tbN = 0;
int g_tbCho = -1;
uint32_t g_tbChoLuc = 0;
int g_tbLan = 0;

String tbDanhSach() {
    String o;
    for (int i = 0; i < g_tbN; i++) {
        char b[12];
        snprintf(b, sizeof(b), "%04d:%d", g_tbGio[i], g_tbLoai[i]);
        if (i) o += ',';
        o += b;
    }
    return o;
}
bool tbDat(const String& spec, bool luu) {   // "2030:0,2100:4"; sai dinh dang thi giu nguyen danh sach cu
    int gio[TB_MAX], loai[TB_MAX], n = 0;
    int i = 0, len = spec.length();
    while (i < len) {
        int j = spec.indexOf(',', i);
        if (j < 0) j = len;
        String tok = spec.substring(i, j);
        tok.trim();
        if (tok.length()) {
            int v = -1, k = -1;
            if (sscanf(tok.c_str(), "%d:%d", &v, &k) != 2) return false;
            if (v < 0 || v > 2359 || v % 100 > 59 || k < 0 || k > 7 || n >= TB_MAX) return false;
            gio[n] = v; loai[n] = k; n++;
        }
        i = j + 1;
    }
    for (int a = 1; a < n; a++) {   // xep theo gio
        int g = gio[a], l = loai[a], b = a - 1;
        while (b >= 0 && gio[b] > g) { gio[b + 1] = gio[b]; loai[b + 1] = loai[b]; b--; }
        gio[b + 1] = g; loai[b + 1] = l;
    }
    for (int a = 0; a < n; a++) { g_tbGio[a] = gio[a]; g_tbLoai[a] = loai[a]; g_tbNgay[a] = -1; }
    g_tbN = n;
    if (luu) { g_pref.begin("rubitb", false); g_pref.putString("ds", tbDanhSach()); g_pref.end(); Serial2.printf("Z%s\n", tbDanhSach().c_str()); }
    return true;
}
void rkeyNap() {
    g_pref.begin("rubirk", true);
    g_rkey = g_pref.getString("k", "");
    g_rkoff = g_pref.getBool("off", false);
    g_pref.end();
}
void webRKey() {   // /api/rkey?set=<10-40 chu/so>[&t=<ma>] : luu khoa phong tu xa va chuyen cho bo man hinh Rubi
    if (!webAuth()) { webTuChoi(); return; }
    if (g_web.hasArg("off")) {   // /api/rkey?off=1 tat ket noi tu xa, off=0 bat lai
        g_rkoff = g_web.arg("off") == "1";
        g_pref.begin("rubirk", false); g_pref.putBool("off", g_rkoff); g_pref.end();
        if (g_rkoff) Serial2.print("Roff\n"); else if (g_rkey.length()) Serial2.printf("R%s\n", g_rkey.c_str());
    }
    if (g_web.hasArg("set")) {
        String k = g_web.arg("set");
        bool ok = k.length() >= 10 && k.length() <= 40;
        for (unsigned i = 0; ok && i < k.length(); i++) ok = isalnum((unsigned char)k[i]);
        if (!ok) { webJson("{\"ok\":false,\"err\":\"dinh dang\"}"); return; }
        g_rkey = k;
        g_pref.begin("rubirk", false); g_pref.putString("k", g_rkey); g_pref.end();
        if (!g_rkoff) Serial2.printf("R%s\n", g_rkey.c_str());
    }
    webJson(String("{\"ok\":true,\"has\":") + (g_rkey.length() ? "true" : "false") + ",\"off\":" + (g_rkoff ? "true" : "false") + "}");
}
void tbNap() {
    rkeyNap();
    g_pref.begin("rubitb", true);
    String s = g_pref.getString("ds", "");
    g_pref.end();
    tbDat(s, false);
}
void tbNhac(int k) {
    g_tbCho = k; g_tbChoLuc = millis() | 1; g_tbLan = 1;
    Serial2.printf("Cn%d\n", k);
    if (g_bleAuth) bleGui(String("R") + k);
    Serial.printf("Thoi gian bieu: nhac viec %d\n", k);
}
void tbKhiNoi() { if (g_tbCho >= 0) bleGui(String("R") + g_tbCho); }   // dong ho vua ket noi ma con viec chua xong
void tbXong() { if (g_tbCho >= 0) { Serial.printf("Be bam XONG viec %d\n", g_tbCho); g_tbCho = -1; } }
void tbTick(uint32_t now) {
    static uint32_t last = 0, guiMan = 0;
    if (now - guiMan >= 30000 || guiMan == 0) { guiMan = now | 1; Serial2.printf("J%d\n", g_nhacNhay ? 1 : 0); Serial2.printf("Z%s\n", tbDanhSach().c_str()); if (g_rkoff) Serial2.print("Roff\n"); else if (g_rkey.length()) Serial2.printf("R%s\n", g_rkey.c_str()); }   // bo man hinh Rubi hien danh sach trong menu + nhan khoa phong tu xa
    if (now - last < 1000) return;
    last = now;
    time_t t = time(nullptr);
    if (t < 1700000000) return;
    long loc = (long)t + (long)g_tzMin * 60;
    long ngay = loc / 86400;
    int sec = (int)(loc % 86400);
    int hhmm = (sec / 3600) * 100 + (sec % 3600) / 60;
    for (int i = 0; i < g_tbN; i++)
        if (g_tbGio[i] == hhmm && g_tbNgay[i] != ngay) { g_tbNgay[i] = ngay; tbNhac(g_tbLoai[i]); }
    if (g_tbCho >= 0) {
        if (g_tbLan < 2 && now - g_tbChoLuc >= 300000UL) {
            g_tbLan = 2;
            Serial2.printf("Cn%d\n", g_tbCho);
            if (g_bleAuth) bleGui(String("R") + g_tbCho);
        } else if (now - g_tbChoLuc >= 600000UL) g_tbCho = -1;
    }
}
void webTb() {   // /api/tb[?set=2030:0,2100:4] : xem hoac dat thoi gian bieu
    if (!webAuth()) { webTuChoi(); return; }
    if (g_web.hasArg("set") && !tbDat(g_web.arg("set"), true)) { webJson("{\"ok\":false,\"err\":\"dinh dang\"}"); return; }
    webJson(String("{\"ok\":true,\"ds\":\"") + tbDanhSach() + "\",\"gio\":" + (time(nullptr) > 1700000000 ? "true" : "false") + "}");
}
void webTbTest() {   // /api/tbtest?k=0..7 : nhac thu ngay
    if (!webAuth()) { webTuChoi(); return; }
    int k = g_web.arg("k").toInt();
    if (k < 0 || k > 7) { webJson("{\"ok\":false}"); return; }
    tbNhac(k);
    webJson("{\"ok\":true}");
}

// ---------------- Bluetooth cho DONG HO CUA BE ----------------
// Dong ho noi vao DevKit (BLE), gui lenh dang chu, cac lenh tuong duong web dieu khien:
//   K<khoa>    dang nhap (khoa = WATCH_KEY, phai trung firmware dong ho); chua dang nhap thi bo qua moi lenh khac
//   L<l>,<r>   lai xe (-100..100), het 0.5 giay khong co lenh moi thi tu dung (nhu web)
//   X          dung               A   nhay mua
//   C<lenh>    lenh cho bo man hinh (sleep, clock, en, huy, vup, vdown, t5, m0-m3, h0-h3, p<n>)
//   T<n>       mo truyen thu n (tinh tu 0)
//   W          xin Wi-Fi dang dung de dong ho tu cap nhat (tra "w<ten>\t<mat khau>")
//   Q          xin tinh trang ngay
// DevKit bao ve dong ho (moi 2 giay): "S<pin%>,<so bai>,<so truyen>,<wifi 0/1>"; "T<epoch>,<phut lech mui gio>" moi 20 giay.
// Mat ket noi thi robot tu dung.
const char* WATCH_KEY = "RB4821WT";
#define BLE_SVC "6e400001-b5a3-f393-e0a9-e50e24dcca9e"
#define BLE_RX  "6e400002-b5a3-f393-e0a9-e50e24dcca9e"
#define BLE_TX  "6e400003-b5a3-f393-e0a9-e50e24dcca9e"
NimBLEServer* g_bleSrv = nullptr;
NimBLECharacteristic* g_bleTx = nullptr;
QueueHandle_t g_bleQ = nullptr;
bool g_bleAuth = false;
int g_bleConnPrev = 0;
uint32_t g_bleStatAt = 0, g_bleTimeAt = 0, g_bleAdvAt = 0;
int g_tzMin = 420;            // phut lech so voi UTC (lay tu Vercel theo vi tri mang; mac dinh Viet Nam)
bool g_timeCfg = false;
uint32_t g_tzNext = 0;

class BleRxCb : public NimBLECharacteristicCallbacks {
    void onWrite(NimBLECharacteristic* c) override {
        std::string v = c->getValue();
        char buf[48];
        size_t n = v.size() < 47 ? v.size() : 47;
        memcpy(buf, v.data(), n);
        buf[n] = 0;
        if (g_bleQ) xQueueSend(g_bleQ, buf, 0);
    }
};

void bleGui(const String& msg) {   // gui 1 dong, cat thanh khuc 20 byte, ket thuc bang \n
    if (!g_bleTx || !g_bleSrv || g_bleSrv->getConnectedCount() == 0) return;
    String m = msg + "\n";
    for (unsigned i = 0; i < m.length(); i += 20) {
        String part = m.substring(i, i + 20);
        g_bleTx->setValue((uint8_t*)part.c_str(), part.length());
        g_bleTx->notify();
        delay(4);
    }
}

// Ten bai (UTF-8 co dau) -> ASCII khong dau de hien tren dong ho (font dong ho chi co ky tu ASCII)
struct DauVi { uint16_t cp; char c; };
static const DauVi DAU_VI[] = {{0xC0,'A'},{0xC1,'A'},{0xC2,'A'},{0xC3,'A'},{0xC4,'A'},{0xC5,'A'},{0xC7,'C'},{0xC8,'E'},{0xC9,'E'},{0xCA,'E'},{0xCB,'E'},{0xCC,'I'},{0xCD,'I'},{0xCE,'I'},{0xCF,'I'},{0xD1,'N'},{0xD2,'O'},{0xD3,'O'},{0xD4,'O'},{0xD5,'O'},{0xD6,'O'},{0xD9,'U'},{0xDA,'U'},{0xDB,'U'},{0xDC,'U'},{0xDD,'Y'},{0xE0,'a'},{0xE1,'a'},{0xE2,'a'},{0xE3,'a'},{0xE4,'a'},{0xE5,'a'},{0xE7,'c'},{0xE8,'e'},{0xE9,'e'},{0xEA,'e'},{0xEB,'e'},{0xEC,'i'},{0xED,'i'},{0xEE,'i'},{0xEF,'i'},{0xF1,'n'},{0xF2,'o'},{0xF3,'o'},{0xF4,'o'},{0xF5,'o'},{0xF6,'o'},{0xF9,'u'},{0xFA,'u'},{0xFB,'u'},{0xFC,'u'},{0xFD,'y'},{0xFF,'y'},{0x100,'A'},{0x101,'a'},{0x102,'A'},{0x103,'a'},{0x104,'A'},{0x105,'a'},{0x106,'C'},{0x107,'c'},{0x108,'C'},{0x109,'c'},{0x10A,'C'},{0x10B,'c'},{0x10C,'C'},{0x10D,'c'},{0x10E,'D'},{0x10F,'d'},{0x110,'D'},{0x111,'d'},{0x112,'E'},{0x113,'e'},{0x114,'E'},{0x115,'e'},{0x116,'E'},{0x117,'e'},{0x118,'E'},{0x119,'e'},{0x11A,'E'},{0x11B,'e'},{0x11C,'G'},{0x11D,'g'},{0x11E,'G'},{0x11F,'g'},{0x120,'G'},{0x121,'g'},{0x122,'G'},{0x123,'g'},{0x124,'H'},{0x125,'h'},{0x128,'I'},{0x129,'i'},{0x12A,'I'},{0x12B,'i'},{0x12C,'I'},{0x12D,'i'},{0x12E,'I'},{0x12F,'i'},{0x130,'I'},{0x134,'J'},{0x135,'j'},{0x136,'K'},{0x137,'k'},{0x139,'L'},{0x13A,'l'},{0x13B,'L'},{0x13C,'l'},{0x13D,'L'},{0x13E,'l'},{0x143,'N'},{0x144,'n'},{0x145,'N'},{0x146,'n'},{0x147,'N'},{0x148,'n'},{0x14C,'O'},{0x14D,'o'},{0x14E,'O'},{0x14F,'o'},{0x150,'O'},{0x151,'o'},{0x154,'R'},{0x155,'r'},{0x156,'R'},{0x157,'r'},{0x158,'R'},{0x159,'r'},{0x15A,'S'},{0x15B,'s'},{0x15C,'S'},{0x15D,'s'},{0x15E,'S'},{0x15F,'s'},{0x160,'S'},{0x161,'s'},{0x162,'T'},{0x163,'t'},{0x164,'T'},{0x165,'t'},{0x168,'U'},{0x169,'u'},{0x16A,'U'},{0x16B,'u'},{0x16C,'U'},{0x16D,'u'},{0x16E,'U'},{0x16F,'u'},{0x170,'U'},{0x171,'u'},{0x172,'U'},{0x173,'u'},{0x174,'W'},{0x175,'w'},{0x176,'Y'},{0x177,'y'},{0x178,'Y'},{0x179,'Z'},{0x17A,'z'},{0x17B,'Z'},{0x17C,'z'},{0x17D,'Z'},{0x17E,'z'},{0x1A0,'O'},{0x1A1,'o'},{0x1AF,'U'},{0x1B0,'u'},{0x1CD,'A'},{0x1CE,'a'},{0x1CF,'I'},{0x1D0,'i'},{0x1D1,'O'},{0x1D2,'o'},{0x1D3,'U'},{0x1D4,'u'},{0x1D5,'U'},{0x1D6,'u'},{0x1D7,'U'},{0x1D8,'u'},{0x1D9,'U'},{0x1DA,'u'},{0x1DB,'U'},{0x1DC,'u'},{0x1DE,'A'},{0x1DF,'a'},{0x1E0,'A'},{0x1E1,'a'},{0x1E6,'G'},{0x1E7,'g'},{0x1E8,'K'},{0x1E9,'k'},{0x1EA,'O'},{0x1EB,'o'},{0x1EC,'O'},{0x1ED,'o'},{0x1F0,'j'},{0x1F4,'G'},{0x1F5,'g'},{0x1F8,'N'},{0x1F9,'n'},{0x1FA,'A'},{0x1FB,'a'},{0x200,'A'},{0x201,'a'},{0x202,'A'},{0x203,'a'},{0x204,'E'},{0x205,'e'},{0x206,'E'},{0x207,'e'},{0x208,'I'},{0x209,'i'},{0x20A,'I'},{0x20B,'i'},{0x20C,'O'},{0x20D,'o'},{0x20E,'O'},{0x20F,'o'},{0x210,'R'},{0x211,'r'},{0x212,'R'},{0x213,'r'},{0x214,'U'},{0x215,'u'},{0x216,'U'},{0x217,'u'},{0x218,'S'},{0x219,'s'},{0x21A,'T'},{0x21B,'t'},{0x21E,'H'},{0x21F,'h'},{0x226,'A'},{0x227,'a'},{0x228,'E'},{0x229,'e'},{0x22A,'O'},{0x22B,'o'},{0x22C,'O'},{0x22D,'o'},{0x22E,'O'},{0x22F,'o'},{0x230,'O'},{0x231,'o'},{0x232,'Y'},{0x233,'y'},{0x1E00,'A'},{0x1E01,'a'},{0x1E02,'B'},{0x1E03,'b'},{0x1E04,'B'},{0x1E05,'b'},{0x1E06,'B'},{0x1E07,'b'},{0x1E08,'C'},{0x1E09,'c'},{0x1E0A,'D'},{0x1E0B,'d'},{0x1E0C,'D'},{0x1E0D,'d'},{0x1E0E,'D'},{0x1E0F,'d'},{0x1E10,'D'},{0x1E11,'d'},{0x1E12,'D'},{0x1E13,'d'},{0x1E14,'E'},{0x1E15,'e'},{0x1E16,'E'},{0x1E17,'e'},{0x1E18,'E'},{0x1E19,'e'},{0x1E1A,'E'},{0x1E1B,'e'},{0x1E1C,'E'},{0x1E1D,'e'},{0x1E1E,'F'},{0x1E1F,'f'},{0x1E20,'G'},{0x1E21,'g'},{0x1E22,'H'},{0x1E23,'h'},{0x1E24,'H'},{0x1E25,'h'},{0x1E26,'H'},{0x1E27,'h'},{0x1E28,'H'},{0x1E29,'h'},{0x1E2A,'H'},{0x1E2B,'h'},{0x1E2C,'I'},{0x1E2D,'i'},{0x1E2E,'I'},{0x1E2F,'i'},{0x1E30,'K'},{0x1E31,'k'},{0x1E32,'K'},{0x1E33,'k'},{0x1E34,'K'},{0x1E35,'k'},{0x1E36,'L'},{0x1E37,'l'},{0x1E38,'L'},{0x1E39,'l'},{0x1E3A,'L'},{0x1E3B,'l'},{0x1E3C,'L'},{0x1E3D,'l'},{0x1E3E,'M'},{0x1E3F,'m'},{0x1E40,'M'},{0x1E41,'m'},{0x1E42,'M'},{0x1E43,'m'},{0x1E44,'N'},{0x1E45,'n'},{0x1E46,'N'},{0x1E47,'n'},{0x1E48,'N'},{0x1E49,'n'},{0x1E4A,'N'},{0x1E4B,'n'},{0x1E4C,'O'},{0x1E4D,'o'},{0x1E4E,'O'},{0x1E4F,'o'},{0x1E50,'O'},{0x1E51,'o'},{0x1E52,'O'},{0x1E53,'o'},{0x1E54,'P'},{0x1E55,'p'},{0x1E56,'P'},{0x1E57,'p'},{0x1E58,'R'},{0x1E59,'r'},{0x1E5A,'R'},{0x1E5B,'r'},{0x1E5C,'R'},{0x1E5D,'r'},{0x1E5E,'R'},{0x1E5F,'r'},{0x1E60,'S'},{0x1E61,'s'},{0x1E62,'S'},{0x1E63,'s'},{0x1E64,'S'},{0x1E65,'s'},{0x1E66,'S'},{0x1E67,'s'},{0x1E68,'S'},{0x1E69,'s'},{0x1E6A,'T'},{0x1E6B,'t'},{0x1E6C,'T'},{0x1E6D,'t'},{0x1E6E,'T'},{0x1E6F,'t'},{0x1E70,'T'},{0x1E71,'t'},{0x1E72,'U'},{0x1E73,'u'},{0x1E74,'U'},{0x1E75,'u'},{0x1E76,'U'},{0x1E77,'u'},{0x1E78,'U'},{0x1E79,'u'},{0x1E7A,'U'},{0x1E7B,'u'},{0x1E7C,'V'},{0x1E7D,'v'},{0x1E7E,'V'},{0x1E7F,'v'},{0x1E80,'W'},{0x1E81,'w'},{0x1E82,'W'},{0x1E83,'w'},{0x1E84,'W'},{0x1E85,'w'},{0x1E86,'W'},{0x1E87,'w'},{0x1E88,'W'},{0x1E89,'w'},{0x1E8A,'X'},{0x1E8B,'x'},{0x1E8C,'X'},{0x1E8D,'x'},{0x1E8E,'Y'},{0x1E8F,'y'},{0x1E90,'Z'},{0x1E91,'z'},{0x1E92,'Z'},{0x1E93,'z'},{0x1E94,'Z'},{0x1E95,'z'},{0x1E96,'h'},{0x1E97,'t'},{0x1E98,'w'},{0x1E99,'y'},{0x1EA0,'A'},{0x1EA1,'a'},{0x1EA2,'A'},{0x1EA3,'a'},{0x1EA4,'A'},{0x1EA5,'a'},{0x1EA6,'A'},{0x1EA7,'a'},{0x1EA8,'A'},{0x1EA9,'a'},{0x1EAA,'A'},{0x1EAB,'a'},{0x1EAC,'A'},{0x1EAD,'a'},{0x1EAE,'A'},{0x1EAF,'a'},{0x1EB0,'A'},{0x1EB1,'a'},{0x1EB2,'A'},{0x1EB3,'a'},{0x1EB4,'A'},{0x1EB5,'a'},{0x1EB6,'A'},{0x1EB7,'a'},{0x1EB8,'E'},{0x1EB9,'e'},{0x1EBA,'E'},{0x1EBB,'e'},{0x1EBC,'E'},{0x1EBD,'e'},{0x1EBE,'E'},{0x1EBF,'e'},{0x1EC0,'E'},{0x1EC1,'e'},{0x1EC2,'E'},{0x1EC3,'e'},{0x1EC4,'E'},{0x1EC5,'e'},{0x1EC6,'E'},{0x1EC7,'e'},{0x1EC8,'I'},{0x1EC9,'i'},{0x1ECA,'I'},{0x1ECB,'i'},{0x1ECC,'O'},{0x1ECD,'o'},{0x1ECE,'O'},{0x1ECF,'o'},{0x1ED0,'O'},{0x1ED1,'o'},{0x1ED2,'O'},{0x1ED3,'o'},{0x1ED4,'O'},{0x1ED5,'o'},{0x1ED6,'O'},{0x1ED7,'o'},{0x1ED8,'O'},{0x1ED9,'o'},{0x1EDA,'O'},{0x1EDB,'o'},{0x1EDC,'O'},{0x1EDD,'o'},{0x1EDE,'O'},{0x1EDF,'o'},{0x1EE0,'O'},{0x1EE1,'o'},{0x1EE2,'O'},{0x1EE3,'o'},{0x1EE4,'U'},{0x1EE5,'u'},{0x1EE6,'U'},{0x1EE7,'u'},{0x1EE8,'U'},{0x1EE9,'u'},{0x1EEA,'U'},{0x1EEB,'u'},{0x1EEC,'U'},{0x1EED,'u'},{0x1EEE,'U'},{0x1EEF,'u'},{0x1EF0,'U'},{0x1EF1,'u'},{0x1EF2,'Y'},{0x1EF3,'y'},{0x1EF4,'Y'},{0x1EF5,'y'},{0x1EF6,'Y'},{0x1EF7,'y'},{0x1EF8,'Y'},{0x1EF9,'y'}};
String boDau(const String& s, unsigned toiDa) {
    String r;
    for (unsigned i = 0; i < s.length() && r.length() < toiDa; ) {
        uint8_t b = (uint8_t)s[i];
        uint32_t cp; int n;
        if (b < 0x80) { cp = b; n = 1; }
        else if ((b & 0xE0) == 0xC0 && i + 1 < s.length()) { cp = ((b & 0x1F) << 6) | ((uint8_t)s[i + 1] & 0x3F); n = 2; }
        else if ((b & 0xF0) == 0xE0 && i + 2 < s.length()) { cp = ((b & 0x0F) << 12) | (((uint8_t)s[i + 1] & 0x3F) << 6) | ((uint8_t)s[i + 2] & 0x3F); n = 3; }
        else { i++; continue; }
        i += n;
        if (cp < 0x80) { if (cp >= 32 && cp < 127 && cp != '|') r += (char)cp; continue; }
        for (unsigned k = 0; k < sizeof(DAU_VI) / sizeof(DAU_VI[0]); k++) if (DAU_VI[k].cp == cp) { r += DAU_VI[k].c; break; }
    }
    return r;
}

void bleGuiNhac() {   // danh sach ten bai (khong dau) cho trang nghe nhac tren dong ho: "NC" xoa, roi "N<i>|<ten>"
    bleGui("NC");
    for (int i = 0; i < g_nh_n && i < MAX_NHAC; i++) bleGui(String("N") + i + "|" + boDau(g_nh_ten[i], 24));
}

void bleTrangThai() {
    int pc = -1;
    if (CO_MODULE_DO_PIN && g_bat_mv > 4000) pc = pinPhanTram(g_bat_mv);
    bleGui(String("S") + pc + "," + g_nh_n + "," + g_ty_n + "," + (WiFi.status() == WL_CONNECTED ? 1 : 0));
}

void bleGioGui() {
    time_t t = time(nullptr);
    if (t > 1700000000) bleGui(String("T") + (long)t + "," + g_tzMin);
}

void bleLenh(const char* m) {
    String s(m);
    s.trim();
    if (s.length() == 0) return;
    char k = s[0];
    if (k == 'K') {
        g_bleAuth = (s.substring(1) == WATCH_KEY);
        bleGui(g_bleAuth ? "A1" : "A0");
        if (g_bleAuth) { bleTrangThai(); bleGioGui(); bleGui(String("E") + g_ledMask); bleGui(String("Y") + g_ledColor + "," + g_ledEff); tbKhiNoi(); }
        return;
    }
    if (!g_bleAuth) return;
    if (k == 'L') {
        int c = s.indexOf(',');
        if (c > 1) {
            int l = constrain(s.substring(1, c).toInt(), -100, 100);
            int r = constrain(s.substring(c + 1).toInt(), -100, 100);
            g_nhay = false;
            datToc(0, A_LA_BANH_TRAI ? l : r);
            datToc(1, A_LA_BANH_TRAI ? r : l);
            g_cmd_deadline = millis() + WEB_DEADMAN_MS;
        }
    } else if (k == 'X') {
        dungHet();
    } else if (k == 'D') {
        tbXong();
    } else if (k == 'A') {
        if (!g_pin_thap) nhayBat();
    } else if (k == 'N') {   // dong ho: N1 = nhay theo nhac (phat bai ngau nhien neu chua co nhac), N0 = tat va dung nhac (giong nut tren web)
        bool on = s.length() > 1 && s[1] == '1';
        if (on && g_pin_thap) return;
        bool truoc = g_nhacNhay;
        nhacNhayDat(on);
        if (on) Serial2.print("Cdm\n");
        else if (truoc) Serial2.print("Cdo\n");
    } else if (k == 'C') {
        String c = s.substring(1);
        bool ok = c.length() >= 1 && c.length() <= 10;
        for (unsigned i = 0; ok && i < c.length(); i++) ok = isalnum((unsigned char)c[i]);
        if (ok) {
            char k2 = c[0];
            ok = c == "sleep" || c == "clock" || c == "en" || c == "huy" || c == "vup" || c == "vdown" || k2 == 't' || k2 == 'm' || k2 == 'h' || k2 == 'p';
        }
        if (ok) { dungHet(); Serial2.printf("C%s\n", c.c_str()); }
    } else if (k == 'T') {
        int i = s.substring(1).toInt();
        if (i >= 0 && i < g_ty_n) { dungHet(); Serial2.printf("O%s\n", g_ty_id[i].c_str()); }
    } else if (k == 'E') {
        int m = s.substring(1).toInt();
        if (m >= 0 && m <= 15) ledDat(m, -1, -1);
    } else if (k == 'Y') {
        int c = -1, e = -1;
        if (sscanf(s.c_str() + 1, "%d,%d", &c, &e) == 2) ledDat(-1, c, e);
    } else if (k == 'Z') {
        bleGuiNhac();
    } else if (k == 'M') {   // dong ho: M1 / M0 = bat / tat "Nhay theo nhac" khi nhac dang phat (giong cong tac tren man hinh Rubi, khong dung nhac)
        bool on = s.length() > 1 && s[1] == '1';
        if (on && g_pin_thap) return;
        nhacNhayDat(on);
    } else if (k == 'W') {
        if (g_ssid.length()) bleGui(String("w") + g_ssid + "\t" + g_pass);
    } else if (k == 'Q') {
        bleTrangThai();
        bleGioGui();
    }
}

void bleBatDau() {
    g_bleQ = xQueueCreate(8, 48);
    NimBLEDevice::init("Rubi");
    g_bleSrv = NimBLEDevice::createServer();
    NimBLEService* svc = g_bleSrv->createService(BLE_SVC);
    g_bleTx = svc->createCharacteristic(BLE_TX, NIMBLE_PROPERTY::NOTIFY);
    NimBLECharacteristic* rx = svc->createCharacteristic(BLE_RX, NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::WRITE_NR);
    rx->setCallbacks(new BleRxCb());
    svc->start();
    NimBLEAdvertising* adv = NimBLEDevice::getAdvertising();
    adv->addServiceUUID(BLE_SVC);
    adv->setScanResponse(true);
    adv->start();
    Serial.println("Bluetooth san sang (dong ho ket noi: ten 'Rubi')");
}

static volatile bool g_tzBusy = false;
static void tzTask(void*) {
    bool ok = false;
    {
        WiFiClientSecure cl;
        cl.setInsecure();
        HTTPClient http;
        http.setTimeout(4000);
        http.setConnectTimeout(4000);
        if (http.begin(cl, "https://rubi-web-eight.vercel.app/api/time")) {
            int code = http.GET();
            if (code == 200) {
                String b = http.getString();
                int i = b.indexOf("\"tz\":");
                if (i >= 0) { g_tzMin = b.substring(i + 5).toInt(); ok = true; }
            }
            http.end();
        }
    }
    g_tzNext = millis() + (ok ? 3600000UL : 120000UL);
    g_tzBusy = false;
    vTaskDelete(nullptr);
}

void bleGioTick(uint32_t now) {   // dong bo gio qua Internet khi co Wi-Fi: NTP + mui gio theo vi tri mang
    if (WiFi.status() != WL_CONNECTED) return;
    if (!g_timeCfg) { configTime(0, 0, "pool.ntp.org", "time.google.com"); g_timeCfg = true; }
    if ((int32_t)(now - g_tzNext) < 0) return;
    if (g_target[0] != 0 || g_target[1] != 0 || g_nhay) { g_tzNext = now + 5000; return; }   // dang chay thi de sau
    if (g_tzBusy) return;
    g_tzBusy = true;
    g_tzNext = now + 120000UL;     // tam thoi; task se dat lai theo ket qua
    // Chay trong task rieng: truoc day goi thang trong loop(), khi mang cham no chan ca vong lap toi 8 giay -> lenh lai bi tre.
    if (xTaskCreate(tzTask, "tzsync", 8192, nullptr, 1, nullptr) != pdPASS) g_tzBusy = false;
}

void bleTick() {
    if (!g_bleSrv) return;
    uint32_t now = millis();
    char buf[48];
    while (xQueueReceive(g_bleQ, buf, 0) == pdTRUE) bleLenh(buf);
    int cn = g_bleSrv->getConnectedCount();
    if (cn == 0 && g_bleConnPrev > 0) { g_bleAuth = false; dungHet(); Serial.println("Dong ho mat ket noi: dung robot"); }
    g_bleConnPrev = cn;
    tgSuKien(cn, g_bleAuth, now);
    if (cn == 0 && now - g_bleAdvAt > 2000) {
        g_bleAdvAt = now;
        NimBLEAdvertising* a = NimBLEDevice::getAdvertising();
        if (!a->isAdvertising()) a->start();
    }
    if (cn > 0 && g_bleAuth) {
        if (now - g_bleStatAt > 2000) { g_bleStatAt = now; bleTrangThai(); }
        if (now - g_bleTimeAt > 20000) { g_bleTimeAt = now; bleGioGui(); }
    }
    bleGioTick(now);
}

void webBatDau() {
    g_web.on("/", HTTP_GET, []() { g_web.sendHeader("Cache-Control", "no-store"); g_web.send_P(200, "text/html; charset=utf-8", PAGE_ROOT); });
    g_web.on("/api/drive", HTTP_GET, webDrive);
    g_web.on("/api/stop", HTTP_GET, webStop);
    g_web.on("/api/dance", HTTP_GET, webDance);
    g_web.on("/api/musicdance", HTTP_GET, webNhacNhay);
    g_web.on("/api/truyen", HTTP_GET, webTruyen);
    g_web.on("/api/nhac", HTTP_GET, webNhac);
    g_web.on("/api/cam", HTTP_GET, webCam);
    g_web.on("/api/lenh", HTTP_GET, webLenh);
    g_web.on("/api/led", HTTP_GET, webLed);
    g_web.on("/api/sactest", HTTP_GET, webSacTest);
    g_web.on("/api/login", HTTP_GET, webLogin);
    g_web.on("/api/status", HTTP_GET, webStatus);
    g_web.on("/api/tb", HTTP_GET, webTb);
    g_web.on("/api/rkey", HTTP_GET, webRKey);
    g_web.on("/api/tbtest", HTTP_GET, webTbTest);
    g_web.on("/api/tg", HTTP_GET, webTg);
    g_web.on("/api/tgtest", HTTP_GET, webTgTest);
    g_web.onNotFound([]() { g_web.send(404, "text/plain", "Khong co trang nay"); });
    g_web.begin();
    g_web_started = true;
}

void mdnsBatDau() {
    MDNS.end();
    if (MDNS.begin(MDNS_TEN)) {
        MDNS.addService("http", "tcp", 80);
        g_mdns_started = true;
        Serial.printf("Web dieu khien: http://%s.local  (hoac http://%s)\n", MDNS_TEN, WiFi.localIP().toString().c_str());
    } else {
        Serial.println("Khong bat duoc rubi.local (dung dia chi IP)");
    }
}

// ---------------- Cap nhat tu GitHub (nhanh ota-devkit) ----------------
const bool TU_CAP_NHAT_KHI_BAT = true;   // true = moi lan bat nguon, noi duoc Wi-Fi thi tu kiem tra GitHub va tu nap ban moi
const char* FW_VERSION = "dev";   // GitHub Actions doi thanh 1.0.<so lan build>
const char* OTA_MANIFEST_URL = "https://raw.githubusercontent.com/quangtrung06021995-design/rubi-firmware/ota-devkit/manifest.json";

static String jsonGet(const String& s, const char* key) {
    String k = String("\"") + key + "\"";
    int i = s.indexOf(k);
    if (i < 0) return "";
    i = s.indexOf(':', i + k.length());
    if (i < 0) return "";
    i++;
    while (i < (int)s.length() && (s[i] == ' ' || s[i] == '"')) i++;
    int j = i;
    while (j < (int)s.length() && s[j] != '"' && s[j] != ',' && s[j] != '}' && s[j] != '\n' && s[j] != '\r') j++;
    String v = s.substring(i, j);
    v.trim();
    return v;
}

void githubCapNhat(bool ep) {
    if (WiFi.status() != WL_CONNECTED) { Serial.println("Chua co Wi-Fi. Go: wTenWifi|MatKhau"); return; }
    dungHet();                               // tat motor trong luc cap nhat
    Serial.printf("Phien ban dang chay: %s. Dang hoi GitHub...\n", FW_VERSION);

    String body;
    {
        WiFiClientSecure cl;
        cl.setInsecure();                    // khong kiem tra chung chi (xem ghi chu bao mat khi gui file)
        HTTPClient http;
        http.setFollowRedirects(HTTPC_FORCE_FOLLOW_REDIRECTS);
        http.setTimeout(15000);
        if (!http.begin(cl, OTA_MANIFEST_URL)) { Serial.println("Loi: khong mo duoc dia chi manifest"); return; }
        int code = http.GET();
        if (code != 200) { Serial.printf("Loi: GitHub tra ve ma %d (chua co ban nao hoac mat mang)\n", code); http.end(); return; }
        body = http.getString();
        http.end();
    }
    String ver = jsonGet(body, "version"), url = jsonGet(body, "url"), md5 = jsonGet(body, "md5");
    if (ver.length() == 0 || url.length() == 0) { Serial.println("Loi: manifest khong doc duoc"); return; }
    Serial.printf("Ban tren GitHub: %s\n", ver.c_str());
    if (!ep && ver == FW_VERSION) { Serial.println("Da la ban moi nhat. (Go u! de ep nap lai)"); return; }

    Serial2.print("Ndk\n");                  // bao bo man hinh: DevKit dang cap nhat (man hinh hien thong bao, khoa cam ung)
    WiFiClientSecure cl2;
    cl2.setInsecure();
    HTTPClient h2;
    h2.setFollowRedirects(HTTPC_FORCE_FOLLOW_REDIRECTS);
    h2.setTimeout(15000);
    if (!h2.begin(cl2, url)) { Serial.println("Loi: khong mo duoc dia chi file"); Serial2.print("N0\n"); return; }
    int code2 = h2.GET();
    int len = h2.getSize();
    if (code2 != 200 || len <= 0) { Serial.printf("Loi tai file: ma %d, dung luong %d\n", code2, len); h2.end(); Serial2.print("N0\n"); return; }
    if (!Update.begin(len)) { Serial.printf("Loi: khong du cho nap (%s)\n", Update.errorString()); h2.end(); Serial2.print("N0\n"); return; }
    if (md5.length() == 32) Update.setMD5(md5.c_str());

    Serial.printf("Dang tai %d byte...\n", len);
    WiFiClient* st = h2.getStreamPtr();
    uint8_t buf[1024];
    int got = 0, lastPct = -1;
    uint32_t lastData = millis();
    bool loi = false;
    while (got < len) {
        size_t avail = st->available();
        if (avail) {
            size_t n = (avail > sizeof(buf)) ? sizeof(buf) : avail;
            int r = st->readBytes(buf, n);
            if (r <= 0) continue;
            if (Update.write(buf, r) != (size_t)r) { Serial.printf("Loi ghi: %s\n", Update.errorString()); loi = true; break; }
            got += r;
            lastData = millis();
            static uint32_t nTin = 0;
            if (millis() - nTin >= 1500) { nTin = millis(); Serial2.print("Ndk\n"); }
            int pct = (int)((int64_t)got * 100 / len);
            if (pct / 10 != lastPct / 10) { lastPct = pct; Serial.printf("  %d%%\n", pct); }
        } else {
            if (!h2.connected()) break;
            if (millis() - lastData > 20000) { Serial.println("Loi: het gio cho du lieu"); loi = true; break; }
            delay(2);
        }
    }
    h2.end();
    if (loi || got != len) {
        Update.abort();
        Serial2.print("N0\n");
        Serial.printf("Cap nhat that bai (nhan %d/%d byte). Ban cu van chay binh thuong.\n", got, len);
        return;
    }
    if (!Update.end(true)) {
        Serial.printf("Cap nhat that bai: %s. Ban cu van chay binh thuong.\n", Update.errorString());
        return;
    }
    Serial.printf("Cap nhat xong, len ban %s. Khoi dong lai...\n", ver.c_str());
    delay(500);
    ESP.restart();
}

// ---------------- Lenh tu may tinh ----------------
void xuLyLenh(String s) {
    s.trim();
    if (s.length() == 0) return;
    char c = s[0];
    int v = s.substring(1).toInt();
    switch (c) {
        case 'D': nhayBat(); break;
        case 't': thuTuDong(); break;
        case 'a': g_nhay = false; datToc(0, v); g_cmd_deadline = millis() + LENH_TOI_DA_MS; break;
        case 'b': g_nhay = false; datToc(1, v); g_cmd_deadline = millis() + LENH_TOI_DA_MS; break;
        case 'd': g_nhay = false; datToc(0, v); datToc(1, v); g_cmd_deadline = millis() + LENH_TOI_DA_MS; break;
        case 's': dungHet(); Serial.println("Da dung"); break;
        case 'r': noInterrupts(); g_cnt[0] = g_cnt[1] = 0; interrupts(); Serial.println("Da dat lai dem"); break;
        case 'e': inDem(); break;
        case 'f': Serial.printf("ToF: ok=%d  %d mm (song=%d)  IR trai=%d phai=%d giua=%d  pin=%.2f V\n", g_tof_ok, g_tof_mm, tofConSong(), irThay(0), irThay(1), irThay(2), g_bat_mv / 1000.0f); break;
        case 'i': wifiTrangThai(); break;
        case 'v': Serial.printf("Phien ban: %s\n", FW_VERSION); break;
        case 'u': githubCapNhat(s.length() > 1 && s[1] == '!'); break;
        case 'l': wifiLiet(); break;
        case 'p': {
            String r = s.substring(1);
            r.trim();
            if (r == "-") { pinDat(""); Serial.println("Da xoa PIN: ai cung dieu khien duoc"); break; }
            if (r.length() == 0) { Serial.println(g_pin.length() ? "Dang co ma PIN (go p<4-8 so> de doi, p- de xoa)" : "Chua dat PIN (go p<4-8 so>, vi du p4826)"); break; }
            if (!pinHopLe(r)) { Serial.println("PIN la 4-8 chu so, vi du p4826"); break; }
            pinDat(r);
            Serial.println("Da dat ma PIN. Cac dien thoai phai nhap lai ma.");
            break;
        }
        case 'q': {
            int n = s.substring(1).toInt();
            if (n < 1 || n > g_nn) { Serial.println("Cu phap: q<so>  (xem so bang lenh l)"); break; }
            Serial.printf("Da quen \"%s\"\n", g_ns[n - 1].c_str());
            wifiQuenMuc(n - 1);
            break;
        }
        case 'w': {
            String r = s.substring(1);
            r.trim();
            if (r.length() == 0) { wifiTrangThai(); break; }
            if (r == "-") { wifiQuenHet(); Serial.println("Da xoa het Wi-Fi da nho"); break; }
            int k = r.indexOf('|');
            if (k <= 0) { Serial.println("Cu phap: wTenWifi|MatKhau  (dung dau | giua ten va mat khau)"); break; }
            wifiMangMoi(r.substring(0, k), r.substring(k + 1), false);
            break;
        }
        default: inHuongDan(); break;
    }
}

// ---------------- setup / loop ----------------
void setup() {
    // STBY thap truoc het: driver tat trong luc khoi dong
    pinMode(PIN_STBY, OUTPUT);
    digitalWrite(PIN_STBY, LOW);
    pinMode(PIN_AIN1, OUTPUT); pinMode(PIN_AIN2, OUTPUT);
    pinMode(PIN_BIN1, OUTPUT); pinMode(PIN_BIN2, OUTPUT);
    digitalWrite(PIN_AIN1, LOW); digitalWrite(PIN_AIN2, LOW);
    digitalWrite(PIN_BIN1, LOW); digitalWrite(PIN_BIN2, LOW);
    PWM_SETUP();
    PWM_WRITE(0, 0);
    PWM_WRITE(1, 0);

    Serial.begin(115200);
    Serial2.begin(115200, SERIAL_8N1, 16, 17);   // RX=16, TX=17
    Serial1.begin(115200, SERIAL_8N1, 18, 19);   // sang bo C3 Zero: RX=18, TX=19
    ledNap();
    analogSetPinAttenuation(PIN_VBAT, ADC_11db);

    if (CO_ENCODER) {
        pinMode(PIN_E1A, INPUT); pinMode(PIN_E1B, INPUT);
        pinMode(PIN_E2A, INPUT); pinMode(PIN_E2B, INPUT);
        g_st[0] = (uint8_t)((digitalRead(PIN_E1A) << 1) | digitalRead(PIN_E1B));
        g_st[1] = (uint8_t)((digitalRead(PIN_E2A) << 1) | digitalRead(PIN_E2B));
        attachInterrupt(digitalPinToInterrupt(PIN_E1A), isrA, CHANGE);
        attachInterrupt(digitalPinToInterrupt(PIN_E1B), isrA, CHANGE);
        attachInterrupt(digitalPinToInterrupt(PIN_E2A), isrB, CHANGE);
        attachInterrupt(digitalPinToInterrupt(PIN_E2B), isrB, CHANGE);
    }
    irNap();
    tofKhoiTao();

    delay(300);
    digitalWrite(PIN_STBY, HIGH);   // bat driver (motor van dung vi PWM = 0)
    WiFi.mode(WIFI_STA);
    WiFi.setSleep(false);           // OTA on dinh hon khi khong ngu Wi-Fi
    WiFi.setAutoReconnect(true);
    pinNap();
    nhacNhayNap();
    wifiNapDS();
    wifiKetNoi();
    bleBatDau();
    tgBatDau();
    tbNap();
    Serial.println();
    Serial.printf("Rubi DevKit san sang. Phien ban %s. Motor dang dung.\n", FW_VERSION);
    inHuongDan();
}

void loop() {
    static uint32_t last10 = 0;
    static String line, line2;
    uint32_t now = millis();
    {   // do do tre lon nhat cua vong lap (ms) trong ~30-60 giay qua: > 300 ms nghia la co viec nao do chan bo, lenh lai se bi tre
        static uint32_t prev = 0;
        if (prev) { uint32_t d = now - prev; if (d > g_loopMax) g_loopMax = d; }
        prev = now;
        if (now - g_loopWinAt > 30000) { g_loopWinAt = now; g_loopMaxPrev = g_loopMax; g_loopMax = 0; }
    }
    if (now - last10 >= 10) {
        last10 += 10;
        if (now - last10 > 100) last10 = now;
        followTick();
        capNhatMotor();
        nhayTick();
    }
    doPin();
    {   // camera dang cap nhat (no tu bao qua /api/cam): bao bo man hinh de hien thong bao
        static uint32_t nCam = 0;
        if (millis() - nCam >= 2000) {
            nCam = millis();
            if (g_cam_at != 0 && millis() - g_cam_at < 40000 && g_cam_u) Serial2.print("Ncam\n");
        }
    }
    tofTick();
    wifiTick();
    bleTick();
    tbTick(millis());
    if (millis() - g_ledSentAt > 2000) ledGui();   // gui lai trang thai den moi 2 giay (C3 Zero moi bat nguon cung nhan duoc)
    if (TU_CAP_NHAT_KHI_BAT && !g_auto_done && g_auto_at != 0 && (int32_t)(millis() - g_auto_at) >= 0) {
        g_auto_done = true;   // chi thu mot lan moi lan bat nguon
        Serial.println("Tu kiem tra ban moi tren GitHub...");
        githubCapNhat(false);
    }
    while (Serial.available()) {
        char ch = (char)Serial.read();
        if (ch == '\n' || ch == '\r') { xuLyLenh(line); line = ""; }
        else if (line.length() < 100) line += ch;
    }
    while (Serial1.available()) {   // bo C3 Zero: "V<ban>" (phien ban) va "Q" (xin Wi-Fi de tu cap nhat)
        static String l1;
        char ch = (char)Serial1.read();
        if (ch == '\n' || ch == '\r') {
            if (l1.length() > 4 && l1[0] == 'S' && l1.length() < 30) {
                int a, b, c;
                if (sscanf(l1.c_str() + 1, "%d,%d,%d", &a, &b, &c) == 3) { g_us_mm[0] = a; g_us_mm[1] = b; g_us_mm[2] = c; g_us_at = millis() | 1; }
            }
            else if (l1.length() > 1 && l1[0] == 'V' && l1.length() < 20) { g_c3_v = l1.substring(1); g_c3_at = millis() | 1; }
            else if (l1 == "Q" && g_ssid.length() && WiFi.status() == WL_CONNECTED) Serial1.printf("W%s\t%s\n", g_ssid.c_str(), g_pass.c_str());
            l1 = "";
        } else if (l1.length() < 40) l1 += ch;
    }
    while (Serial2.available()) {   // lenh tu bo man hinh
        char ch = (char)Serial2.read();
        if (ch == '\n' || ch == '\r') {
            // chi nhan Wi-Fi ("w..." hoac "W<ten>\t<mk>\t<cs>") va cap nhat (u): chan RX2 de ho co the nhan nhieu rac, khong cho rac dieu khien motor
            String ws, wp;
            if (line2.length() > 4 && line2[0] == 'W') { if (phanTichW(line2, ws, wp)) wifiMangMoi(ws, wp, true); }
            else if (line2.length() > 2 && line2[0] == 'P') {   // P<PIN cu>|<PIN moi> tu man hinh: da co PIN thi phai dung PIN cu; tra "P1" (xong) hoac "P0" (sai)
                static uint8_t sai = 0; static uint32_t khoa_den = 0;
                int k = line2.indexOf('|');
                String cu = k > 1 ? line2.substring(1, k) : String(""), moi = k > 0 ? line2.substring(k + 1) : String("");
                if (k > 0 && (int32_t)(khoa_den - millis()) > 0) { Serial2.println("P0"); }
                else if (k > 0 && pinHopLe(moi) && (g_pin.length() == 0 || cu == g_pin)) { pinDat(moi); sai = 0; Serial.println("PIN doi tu man hinh"); Serial2.println("P1"); }
                else { if (++sai >= 5) { sai = 0; khoa_den = millis() + 30000; } Serial2.println("P0"); }
            }
            else if (line2.length() >= 3 && line2[0] == 'T' && line2[1] == 'C') { g_ty_dang = 0; g_ty_n = 0; g_ty_co = true; }   // bat dau danh sach moi
            else if (line2.length() >= 3 && line2[0] == 'Y' && line2[1] == 'C') { g_nh_dang = 0; g_nh_n = 0; g_nh_co = true; g_nh_yc++; g_nh_yc_at = millis() | 1; }
            else if (line2.length() > 3 && line2[0] == 'Y') {
                int k = line2.indexOf('\t');
                if (k > 1 && g_nh_dang < MAX_NHAC) { g_nh_ten[g_nh_dang] = line2.substring(k + 1); g_nh_dang++; g_nh_n = g_nh_dang; }
            }
            else if (line2.length() > 3 && line2[0] == 'T') {
                int k = line2.indexOf('\t');
                if (k > 1 && g_ty_dang < MAX_TRUYEN) { g_ty_id[g_ty_dang] = line2.substring(1, k); g_ty_ten[g_ty_dang] = line2.substring(k + 1); g_ty_dang++; g_ty_n = g_ty_dang; }
            }
            else if (line2.length() > 8 && line2[0] == 'S') {   // dung luong the nho
                unsigned long a[8] = {0};
                int n = sscanf(line2.c_str() + 1, "%lu\t%lu\t%lu\t%lu\t%lu\t%lu\t%lu\t%lu", &a[0], &a[1], &a[2], &a[3], &a[4], &a[5], &a[6], &a[7]);
                if (n == 8) { for (int i = 0; i < 8; i++) g_sd[i] = a[i]; g_sd_at = millis() | 1; }
            }
            else if (line2.length() > 2 && line2.length() < 20 && line2[0] == 'V') { g_ds_v = line2.substring(1); g_ds_at = millis() | 1; }
            else if (line2 == "U1") { g_upd_ds = true; g_upd_ds_den = millis() + 60000; dungHet(); }   // man hinh dang nap ban moi
            else if (line2 == "U0") { g_upd_ds = false; }
            else if (line2.length() >= 4 && line2.length() < 14 && line2[0] == 'G') {   // G<trai>,<phai>: lai tu xa
                int gl = 0, gr = 0;
                if (sscanf(line2.c_str() + 1, "%d,%d", &gl, &gr) == 2) lenhLaiTuXa(gl, gr);
            }
            else if (line2.length() > 6 && line2[0] == 'K' && line2[1] >= '0' && line2[1] <= '3' && line2[2] == '\t') toanKetQua(line2);   // ket qua mot luot hoc toan
            else if (line2 == "M1") { if (!g_pin_thap) nhacNhayDat(true); else Serial2.print("J0\n"); }   // giong noi: bat nhay theo nhac
            else if (line2 == "M0") nhacNhayDat(false);                        // giong noi: tat nhay theo nhac
            else if (line2 == "B") { Serial1.print("N\n"); nhacNhip(); }   // mot nhip cua bai nhac dang phat (bo man hinh do): den LED nhay theo, con nhay nguoi chi khi bat "Nhay theo nhac"
            else if (line2 == "D") nhayBat();       // nhay mua (chi xoay tai cho)
            else if (line2 == "X") dungHet();       // dung (huy nhay)
            else if ((line2.length() > 1 && line2[0] == 'w') || line2 == "u") {
                if (line2[0] == 'w') {   // dang w<ten>|<mk> tu man hinh: xu ly nhu mang moi (lap lai thi im lang)
                    String r = line2.substring(1); r.trim();
                    int k = r.indexOf('|');
                    if (k > 0) wifiMangMoi(r.substring(0, k), r.substring(k + 1), true);
                } else xuLyLenh(line2);
            }
            if (line2.length()) { g_l2_dem++; g_l2_at = millis() | 1; }
            line2 = "";
        }
        else if (line2.length() < 120) line2 += ch;
    }
    delay(1);
}
