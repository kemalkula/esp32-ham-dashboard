// =====================================================================
//  cat.cpp — Kenwood TS-480 CAT görevi. Bkz. cat.h
// =====================================================================
#include "cat.h"
#include "app_state.h"
#include "config.h"
#include <Arduino.h>
#include <HardwareSerial.h>
#include <esp_heap_caps.h>

#ifndef CAT_UART_NUM
#define CAT_UART_NUM 1             // eski config.h'ler için (README "CAT kontrolü")
#endif
#ifndef CAT_RX_PIN
#define CAT_RX_PIN 15
#endif
#ifndef CAT_TX_PIN
#define CAT_TX_PIN 16
#endif

#if CAT_UART_NUM == 1
#define CAT_SER Serial1
#elif CAT_UART_NUM == 2
#define CAT_SER Serial2
#else
#error "CAT_UART_NUM 1 ya da 2 olmali (UART0 log/USB icin kullaniliyor)"
#endif

#define PS_CAPS          (MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)
#define POLL_MS          1000UL    // telsiz yanıt veriyorken IF sorgusu aralığı
#define RETRY_MS         3000UL    // yanıt yokken sessiz yeniden deneme aralığı
#define REPLY_TIMEOUT_MS 300UL     // tek sorgu için yanıt bekleme (Hamlib: 500 ms)
#define FAILS_NOREPLY    3         // art arda bu kadar yanıtsız sorgu -> "yanıt vermiyor"
#define ID_EVERY_MS      60000UL   // model kimliğini arada bir yeniden sor

const char *CAT_STATE_TXT[4] = {"Kapalı", "Bağlanıyor", "Bağlı", "Telsiz yanıt vermiyor"};
volatile uint32_t g_catVersion = 0;

static CatView *s_view = nullptr;           // PSRAM, g_dataMutex
static uint32_t s_qsyHz = 0;                // g_dataMutex
static uint8_t  s_qsyMode = 0;
static bool     s_qsyPending = false;

// ---- Paylaşılan görünüm (g_dataMutex) ----
static void viewSetState(uint8_t st) {
    xSemaphoreTake(g_dataMutex, portMAX_DELAY);
    if (s_view->state != st) {
        s_view->state = st;
        if (st == CATS_OFF) { s_view->haveSt = false; s_view->id = 0; }
        g_catVersion = g_catVersion + 1;
    }
    xSemaphoreGive(g_dataMutex);
}

static void viewMsg(const char *m) {
    xSemaphoreTake(g_dataMutex, portMAX_DELAY);
    strlcpy(s_view->msg, m, sizeof(s_view->msg));
    g_catVersion = g_catVersion + 1;
    xSemaphoreGive(g_dataMutex);
}

bool catCopyView(CatView *out) {
    if (!s_view || !out) return false;
    xSemaphoreTake(g_dataMutex, portMAX_DELAY);
    *out = *s_view;
    xSemaphoreGive(g_dataMutex);
    return true;
}

bool catRequestQsy(uint32_t hz, uint8_t mode) {
    if (!s_view || !catRigCanTune(hz)) return false;
    if (mode && !catModeValid(mode)) mode = 0;
    bool on;
    xSemaphoreTake(g_dataMutex, portMAX_DELAY);
    on = g_settings.catOn;
    if (on) {
        s_qsyHz = hz;
        s_qsyMode = mode;
        s_qsyPending = true;
    }
    xSemaphoreGive(g_dataMutex);
    return on;
}

// ---- Seri hat ----
// TEK gönderim noktası: izin listesinde olmayan hiçbir şey UART'a yazılmaz.
static bool catSendCmd(const char *cmd) {
    if (!catCmdAllowed(cmd)) {
        Serial.println("[CAT] REDDEDILDI: komut izin listesinde degil (gonderilmedi)");
        return false;
    }
    CAT_SER.write((const uint8_t *)cmd, strlen(cmd));
    return true;
}

static CatRx s_rx;
static char  s_frame[CAT_FRAME_MAX + 1];

// Bir çerçeveyi işle. Dönen: çerçevenin 2 harfli öneki ("IF", "ID", "?" ...)
static void handleFrame(const char *f, bool &gotIf, bool &gotId, bool &gotErr) {
    CatStatus st;
    uint32_t hz;
    uint8_t md;
    uint16_t id;
    if (catParseIF(f, st)) {
        gotIf = true;
        xSemaphoreTake(g_dataMutex, portMAX_DELAY);
        bool ch = !s_view->haveSt || s_view->st.hz != st.hz || s_view->st.mode != st.mode ||
                  s_view->st.tx != st.tx || s_view->st.split != st.split || s_view->st.vfo != st.vfo;
        s_view->st = st;
        s_view->haveSt = true;
        if (ch) g_catVersion = g_catVersion + 1;
        xSemaphoreGive(g_dataMutex);
    } else if (catParseID(f, id)) {
        gotId = true;
        xSemaphoreTake(g_dataMutex, portMAX_DELAY);
        if (s_view->id != id) g_catVersion = g_catVersion + 1;
        s_view->id = id;
        xSemaphoreGive(g_dataMutex);
    } else if (catParseFA(f, hz)) {           // telsiz AI açıksa kendiliğinden gelebilir
        xSemaphoreTake(g_dataMutex, portMAX_DELAY);
        if (s_view->haveSt && s_view->st.vfo == 0 && s_view->st.hz != hz) {
            s_view->st.hz = hz;
            g_catVersion = g_catVersion + 1;
        }
        xSemaphoreGive(g_dataMutex);
    } else if (catParseMD(f, md)) {
        xSemaphoreTake(g_dataMutex, portMAX_DELAY);
        if (s_view->haveSt && s_view->st.mode != md) {
            s_view->st.mode = md;
            g_catVersion = g_catVersion + 1;
        }
        xSemaphoreGive(g_dataMutex);
    } else if (catIsError(f)) {
        gotErr = true;
    }
    // Diğer çerçeveler (AI açıkken gelen başka bildirimler) yok sayılır.
}

// Gelen baytları işle; want ("IF" / "ID") ya da hata gelince ya da süre
// dolunca döner. want == nullptr: yalnız tampondakileri boşalt.
static bool readUntil(const char *want, uint32_t timeoutMs, bool &gotErr) {
    uint32_t t0 = millis();
    bool gotIf = false, gotId = false;
    gotErr = false;
    for (;;) {
        while (CAT_SER.available() > 0) {
            int c = CAT_SER.read();
            if (c < 0) break;
            CatRxResult r = catRxFeed(s_rx, (char)c, s_frame, sizeof(s_frame));
            if (r == CAT_RX_FRAME) handleFrame(s_frame, gotIf, gotId, gotErr);
            else if (r == CAT_RX_BAD) {
                xSemaphoreTake(g_dataMutex, portMAX_DELAY);
                s_view->errors++;
                xSemaphoreGive(g_dataMutex);
            }
        }
        if (!want) return true;
        if ((want[1] == 'F' && gotIf) || (want[1] == 'D' && gotId)) return true;
        if (gotErr) return false;
        if (millis() - t0 >= timeoutMs) return false;
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

static bool query(CatRead r) {
    char cmd[CAT_CMD_MAX];
    if (!catBuildRead(r, cmd, sizeof(cmd))) return false;
    bool err;
    readUntil(nullptr, 0, err);                // eski baytları işle
    if (!catSendCmd(cmd)) return false;
    xSemaphoreTake(g_dataMutex, portMAX_DELAY);
    s_view->polls++;
    xSemaphoreGive(g_dataMutex);
    bool ok = readUntil(r == CAT_RD_ID ? "ID" : "IF", REPLY_TIMEOUT_MS, err);
    if (ok) {
        xSemaphoreTake(g_dataMutex, portMAX_DELAY);
        s_view->replies++;
        s_view->okAtMs = millis();
        xSemaphoreGive(g_dataMutex);
    }
    return ok;
}

static void doQsy(uint32_t hz, uint8_t mode) {
    char cmd[CAT_CMD_MAX], f[16], m[96];
    catFmtFreq(hz, f, sizeof(f));
    // Güvenlik: telsiz yayındaysa (elle PTT) frekansı değiştirme; süren yayın
    // başka (ör. bant dışı) bir frekansa kaymasın. Durum okunamazsa da gönderme.
    {
        bool okIf = query(CAT_RD_IF);
        CatView pv;
        catCopyView(&pv);
        if (!okIf || !pv.haveSt) { viewMsg("QSY yapılmadı: telsiz durumu okunamadı"); return; }
        if (pv.st.tx) {
            viewMsg("QSY yapılmadı: telsiz yayında");
            Serial.println("[CAT] QSY reddedildi: telsiz yayinda");
            return;
        }
    }
    if (!catBuildSetFreq(hz, cmd, sizeof(cmd)) || !catSendCmd(cmd)) {
        viewMsg("QSY komutu oluşturulamadı");
        return;
    }
    vTaskDelay(pdMS_TO_TICKS(60));
    if (mode && catBuildSetMode(mode, cmd, sizeof(cmd))) {
        catSendCmd(cmd);
        vTaskDelay(pdMS_TO_TICKS(60));
    }
    // Doğrulama: IF ile geri oku (FA/MD ayar komutlarına telsiz yanıt vermez;
    // hata varsa "?;" döner)
    bool okRead = query(CAT_RD_IF);
    CatView v;
    catCopyView(&v);
    if (okRead && v.haveSt && v.st.hz == hz && (!mode || v.st.mode == mode))
        snprintf(m, sizeof(m), "QSY tamam: %s %s", f, catModeName(v.st.mode));
    else if (okRead && v.haveSt) {
        char g[16];
        catFmtFreq(v.st.hz, g, sizeof(g));
        snprintf(m, sizeof(m), "QSY doğrulanamadı: telsiz %s %s", g, catModeName(v.st.mode));
    } else
        snprintf(m, sizeof(m), "QSY gönderildi (%s), telsiz yanıt vermedi", f);
    viewMsg(m);
    Serial.printf("[CAT] QSY %lu Hz mod %u -> %s\n", (unsigned long)hz, (unsigned)mode, okRead ? "okundu" : "yanit yok");
}

static void catTask(void *) {
    bool open = false;
    uint32_t openBaud = 0, lastPoll = 0, lastId = 0;
    int fails = 0;
    bool needId = true;
    for (;;) {
        bool on;
        uint32_t baud;
        xSemaphoreTake(g_dataMutex, portMAX_DELAY);
        on = g_settings.catOn;
        baud = catBaudClamp(g_settings.catBaud);
        xSemaphoreGive(g_dataMutex);

        if (!on) {
            if (open) {
                CAT_SER.end();                 // UART sürücüsü silinir, uçlar bırakılır
                open = false;
                Serial.println("[CAT] Kapatildi (UART kapali)");
            }
            xSemaphoreTake(g_dataMutex, portMAX_DELAY);
            s_qsyPending = false;
            xSemaphoreGive(g_dataMutex);
            viewSetState(CATS_OFF);
            vTaskDelay(pdMS_TO_TICKS(500));
            continue;
        }
        if (!open || baud != openBaud) {
            if (open) CAT_SER.end();
            CAT_SER.setRxBufferSize(256);
            CAT_SER.begin(baud, SERIAL_8N1, CAT_RX_PIN, CAT_TX_PIN);
            open = true;
            openBaud = baud;
            fails = 0;
            needId = true;
            lastPoll = 0;
            catRxInit(s_rx);
            xSemaphoreTake(g_dataMutex, portMAX_DELAY);
            s_view->baud = baud;
            s_view->haveSt = false;
            s_view->id = 0;
            g_catVersion = g_catVersion + 1;
            xSemaphoreGive(g_dataMutex);
            viewSetState(CATS_WAIT);
            Serial.printf("[CAT] UART%d acik: %lu baud 8N1, RX %d TX %d\n", CAT_UART_NUM,
                          (unsigned long)baud, CAT_RX_PIN, CAT_TX_PIN);
        }

        // Onaylanmış QSY isteği
        uint32_t qHz = 0;
        uint8_t qMode = 0;
        xSemaphoreTake(g_dataMutex, portMAX_DELAY);
        if (s_qsyPending) { qHz = s_qsyHz; qMode = s_qsyMode; s_qsyPending = false; }
        xSemaphoreGive(g_dataMutex);
        if (qHz) { doQsy(qHz, qMode); lastPoll = millis(); }

        uint32_t now = millis();
        uint8_t st;
        xSemaphoreTake(g_dataMutex, portMAX_DELAY);
        st = s_view->state;
        xSemaphoreGive(g_dataMutex);
        uint32_t every = st == CATS_NOREPLY ? RETRY_MS : POLL_MS;
        if (lastPoll == 0 || now - lastPoll >= every) {
            lastPoll = now;
            if (lastPoll == 0) lastPoll = 1;
            bool ok;
            if (needId || now - lastId >= ID_EVERY_MS) {
                ok = query(CAT_RD_ID);
                if (ok) { needId = false; lastId = now; }
                if (ok) ok = query(CAT_RD_IF);
            } else {
                ok = query(CAT_RD_IF);
            }
            if (ok) {
                fails = 0;
                if (st != CATS_OK) Serial.println("[CAT] Telsiz yanit veriyor");
                viewSetState(CATS_OK);
            } else if (++fails >= FAILS_NOREPLY) {
                if (st != CATS_NOREPLY) Serial.println("[CAT] Telsiz yanit vermiyor (sessizce yeniden denenecek)");
                viewSetState(CATS_NOREPLY);
                needId = true;
            }
        } else {
            bool err;
            readUntil(nullptr, 0, err);        // AI açıksa kendiliğinden gelenler
        }
        vTaskDelay(pdMS_TO_TICKS(20));
    }
}

void catStart() {
    s_view = (CatView *)heap_caps_calloc(1, sizeof(CatView), PS_CAPS);
    if (!s_view) {
        Serial.println("[CAT] HATA: PSRAM ayrilamadi, CAT kapali");
        return;
    }
    catRxInit(s_rx);
    // Yığın PSRAM'de: bu görev NVS/flash'a YAZMAZ, LVGL/I2C'ye dokunmaz.
    BaseType_t r = xTaskCreatePinnedToCoreWithCaps(catTask, "cat", 4096, nullptr, 2, nullptr, 0, PS_CAPS);
    if (r != pdPASS) Serial.println("[CAT] HATA: gorev baslatilamadi");
}
