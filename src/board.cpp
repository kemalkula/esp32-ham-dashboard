// =====================================================================
//  board.cpp — CH422G, RGB panel (ESP-IDF esp_lcd, bounce buffer) ve GT911
//              sürücüleri, LVGL ekran/dokunmatik bağlantısı.
//
//  Not: I2C (Wire) yalnızca LVGL döngüsünün çalıştığı görevden kullanılır
//  (dokunmatik okuma + arka ışık). Başka görevden Wire'a dokunmayın.
// =====================================================================
#include "board.h"
#include <Wire.h>
#include <lvgl.h>
#include <esp_heap_caps.h>
#include <esp_lcd_panel_rgb.h>
#include <esp_lcd_panel_ops.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include "config.h"

#ifndef LCD_FLUSH_WAIT_FRAME
#define LCD_FLUSH_WAIT_FRAME 1
#endif

// ---------------------------------------------------------------------
//  CH422G IO genişletici
// ---------------------------------------------------------------------
static uint8_t s_exio = 0;   // IO0-IO7 çıkış gölge kaydı

static bool ch422gWrite(uint8_t addr, uint8_t val) {
    Wire.beginTransmission(addr);
    Wire.write(val);
    return Wire.endTransmission() == 0;
}

// I2C yazımı başarısızsa gölge kayıt eski değerine döner (yonga ile tutarlı
// kalsın); dönen: yazım başarılı mı
static bool exioWrite(uint8_t bit, bool level) {
    uint8_t old = s_exio;
    if (level) s_exio |= (1u << bit);
    else       s_exio &= ~(1u << bit);
    if (ch422gWrite(CH422G_ADDR_WR_IO, s_exio)) return true;
    s_exio = old;
    return false;
}

bool boardSetBacklight(bool on) { return exioWrite(EXIO_LCD_BL, on); }

// ---------------------------------------------------------------------
//  RGB panel — ESP-IDF 5 esp_lcd RGB sürücüsü, bounce buffer ile
//
//  Çerçeve tamponu (800x480x2 = 768 000 B) PSRAM'de. Bounce buffer modunda
//  LCD DMA'sı PSRAM'i doğrudan okumaz: sürücü, dahili RAM'deki iki küçük
//  "bounce" tamponunu kesmede (ISR) PSRAM'den doldurur, DMA bunlardan okur.
//  Böylece LVGL'in PSRAM'e yazması DMA'yı aç bırakmaz (alt kısımda kayma).
//  Değerler Waveshare resmi örneğinden (bkz. README "Ekran sürücüsü").
// ---------------------------------------------------------------------
static const size_t BOUNCE_LINES = 10;       // Waveshare: EXAMPLE_RGB_BOUNCE_LINES 10
static esp_lcd_panel_handle_t s_panel = nullptr;
static SemaphoreHandle_t      s_frameSem = nullptr;   // panel bir kareyi bitirdi

static bool IRAM_ATTR onFrameDone(esp_lcd_panel_handle_t, const esp_lcd_rgb_panel_event_data_t *, void *) {
    BaseType_t woken = pdFALSE;
    if (s_frameSem) xSemaphoreGiveFromISR(s_frameSem, &woken);
    return woken == pdTRUE;
}

static bool displayInit() {
    esp_lcd_rgb_panel_config_t cfg = {};
    cfg.clk_src                   = LCD_CLK_SRC_DEFAULT;
    cfg.timings.pclk_hz           = LCD_PCLK_HZ;
    cfg.timings.h_res             = LCD_W;
    cfg.timings.v_res             = LCD_H;
    cfg.timings.hsync_pulse_width = LCD_HSYNC_PW;
    cfg.timings.hsync_back_porch  = LCD_HSYNC_BP;
    cfg.timings.hsync_front_porch = LCD_HSYNC_FP;
    cfg.timings.vsync_pulse_width = LCD_VSYNC_PW;
    cfg.timings.vsync_back_porch  = LCD_VSYNC_BP;
    cfg.timings.vsync_front_porch = LCD_VSYNC_FP;
    cfg.timings.flags.pclk_active_neg = LCD_PCLK_ACTIVE_NEG;
    cfg.data_width            = 16;           // RGB565
    cfg.bits_per_pixel        = 16;
    cfg.num_fbs               = 1;            // tek çerçeve tamponu (PSRAM)
    cfg.bounce_buffer_size_px = LCD_W * BOUNCE_LINES;   // 8000 px = 16 KB, x2 tampon
    cfg.hsync_gpio_num = PIN_LCD_HSYNC;
    cfg.vsync_gpio_num = PIN_LCD_VSYNC;
    cfg.de_gpio_num    = PIN_LCD_DE;
    cfg.pclk_gpio_num  = PIN_LCD_PCLK;
    cfg.disp_gpio_num  = -1;                  // DISP pini yok
    // DATA0-4 = B0-B4, DATA5-10 = G0-G5, DATA11-15 = R0-R4
    const int data[16] = {
        PIN_LCD_B0, PIN_LCD_B1, PIN_LCD_B2, PIN_LCD_B3, PIN_LCD_B4,
        PIN_LCD_G0, PIN_LCD_G1, PIN_LCD_G2, PIN_LCD_G3, PIN_LCD_G4, PIN_LCD_G5,
        PIN_LCD_R0, PIN_LCD_R1, PIN_LCD_R2, PIN_LCD_R3, PIN_LCD_R4};
    for (int i = 0; i < 16; i++) cfg.data_gpio_nums[i] = data[i];
    cfg.flags.fb_in_psram = 1;

    esp_err_t err = esp_lcd_new_rgb_panel(&cfg, &s_panel);
    if (err != ESP_OK) {
        Serial.printf("[LCD] esp_lcd_new_rgb_panel hata: %s\n", esp_err_to_name(err));
        s_panel = nullptr;
        return false;
    }

    s_frameSem = xSemaphoreCreateBinary();
    esp_lcd_rgb_panel_event_callbacks_t cbs = {};
    cbs.on_frame_buf_complete = onFrameDone;    // IDF 5.5 adı (eski: on_bounce_frame_finish); bounce modunda kare sonu
    esp_lcd_rgb_panel_register_event_callbacks(s_panel, &cbs, nullptr);

    err = esp_lcd_panel_init(s_panel);        // Waveshare örneği gibi: reset çağrısı yok
    if (err != ESP_OK) {
        Serial.printf("[LCD] panel init hata: %s\n", esp_err_to_name(err));
        return false;
    }

    // Çerçeve tamponunu siyaha boya (PSRAM'deki tampona doğrudan yazılır)
    void *fb = nullptr;
    if (esp_lcd_rgb_panel_get_frame_buffer(s_panel, 1, &fb) == ESP_OK && fb) {
        memset(fb, 0, LCD_W * LCD_H * 2);
        // Bounce modunda ISR çerçeve tamponunu CPU önbelleği üzerinden okur;
        // ayrıca önbellek geri yazımı (msync) gerekmez.
    }
    Serial.printf("[LCD] RGB panel: PCLK %lu Hz, bounce %u px x2 (%u B dahili), fb 1 x %u B PSRAM\n",
                  (unsigned long)LCD_PCLK_HZ, (unsigned)(LCD_W * BOUNCE_LINES),
                  (unsigned)(LCD_W * BOUNCE_LINES * 2 * 2), (unsigned)(LCD_W * LCD_H * 2));
    return true;
}

// ---------------------------------------------------------------------
//  GT911 kapasitif dokunmatik (minimal sürücü, tek nokta)
// ---------------------------------------------------------------------
static uint8_t s_gtAddr = 0;

static bool gtWriteReg(uint16_t reg, uint8_t val) {
    Wire.beginTransmission(s_gtAddr);
    Wire.write(reg >> 8);
    Wire.write(reg & 0xFF);
    Wire.write(val);
    return Wire.endTransmission() == 0;
}

static bool gtReadRegs(uint16_t reg, uint8_t *buf, uint8_t len) {
    Wire.beginTransmission(s_gtAddr);
    Wire.write(reg >> 8);
    Wire.write(reg & 0xFF);
    if (Wire.endTransmission(false) != 0) return false;
    if (Wire.requestFrom((int)s_gtAddr, (int)len) != len) return false;
    for (uint8_t i = 0; i < len; i++) buf[i] = Wire.read();
    return true;
}

static bool touchInit() {
    // GT911 adres seçimi: reset bırakılırken INT LOW -> 0x5D, HIGH -> 0x14
    pinMode(PIN_TOUCH_INT, OUTPUT);
    digitalWrite(PIN_TOUCH_INT, LOW);
    exioWrite(EXIO_TP_RST, LOW);
    delay(10);
    exioWrite(EXIO_TP_RST, HIGH);
    delay(10);
    pinMode(PIN_TOUCH_INT, INPUT);
    delay(60);

    const uint8_t cand[2] = {0x5D, 0x14};
    for (uint8_t a : cand) {
        Wire.beginTransmission(a);
        if (Wire.endTransmission() == 0) { s_gtAddr = a; break; }
    }
    if (!s_gtAddr) {
        Serial.println("[TP] GT911 bulunamadi");
        return false;
    }
    uint8_t id[4] = {0};
    gtReadRegs(0x8140, id, 4);   // ürün kimliği, "911"
    Serial.printf("[TP] GT911 adres 0x%02X, ID %c%c%c\n", s_gtAddr, id[0], id[1], id[2]);
    return true;
}

// Tek nokta okur. Dokunma varsa true.
static bool touchRead(uint16_t &x, uint16_t &y) {
    if (!s_gtAddr) return false;
    uint8_t st;
    if (!gtReadRegs(0x814E, &st, 1)) return false;
    if (!(st & 0x80)) return false;          // tampon hazır değil
    uint8_t n = st & 0x0F;
    bool touched = false;
    if (n > 0 && n <= 5) {
        uint8_t p[8];                        // 0x814F: track id, xL, xH, yL, yH, sizeL, sizeH, -
        if (gtReadRegs(0x814F, p, 8)) {
            x = p[1] | (p[2] << 8);
            y = p[3] | (p[4] << 8);
            if (x >= LCD_W) x = LCD_W - 1;
            if (y >= LCD_H) y = LCD_H - 1;
            touched = true;
        }
    }
    gtWriteReg(0x814E, 0);                   // durumu temizle
    return touched;
}

// ---------------------------------------------------------------------
bool boardInit() {
    Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL, 400000);

    // CH422G: IO0-7 çıkış, push-pull
    bool ok = ch422gWrite(CH422G_ADDR_WR_SET, 0x01);
    if (!ok) Serial.println("[EXIO] CH422G yanit vermedi");
    // Başlangıç: TP_RST=1, LCD_RST=1, SD_CS=1 (kart seçili değil), USB_SEL=0 (USB), BL=0
    s_exio = (1u << EXIO_TP_RST) | (1u << EXIO_LCD_RST) | (1u << EXIO_SD_CS);
    ch422gWrite(CH422G_ADDR_WR_IO, s_exio);
    // LCD reset darbesi
    exioWrite(EXIO_LCD_RST, LOW);
    delay(10);
    exioWrite(EXIO_LCD_RST, HIGH);
    delay(50);

    bool disp = displayInit();
    touchInit();                 // dokunmatik yoksa da ekran çalışsın
    boardSetBacklight(true);
    return disp && ok;
}

// ---------------------------------------------------------------------
//  LVGL bağlantısı
// ---------------------------------------------------------------------
static lv_disp_draw_buf_t s_drawBuf;
static lv_disp_drv_t      s_dispDrv;
static lv_indev_drv_t     s_indevDrv;

static void lvFlush(lv_disp_drv_t *drv, const lv_area_t *a, lv_color_t *px) {
#if LCD_FLUSH_WAIT_FRAME
    // Yenilemenin ilk parçasında panel bir kareyi bitirene kadar bekle; tarama
    // yeni karenin başındayken yazmaya başlamak yırtılmayı azaltır. Zaman
    // aşımı (60 ms > 1 kare) panel durursa arayüzün kilitlenmesini önler.
    static bool firstOfRefresh = true;
    if (firstOfRefresh && s_frameSem) {
        xSemaphoreTake(s_frameSem, 0);                       // eski bildirimi at
        xSemaphoreTake(s_frameSem, pdMS_TO_TICKS(60));
    }
    firstOfRefresh = lv_disp_flush_is_last(drv);
#endif
    // ESP-IDF 5.5 RGB sürücüsü (rgb_panel_draw_bitmap): tampon çerçeve
    // tamponunun dışındaysa pikselleri CPU ile PSRAM'deki çerçeve tamponuna
    // SENKRON kopyalar (bounce modunda msync yok, ISR önbellekten okur).
    // Çağrı dönünce kopya bitmiştir; LVGL tamponu hemen yeniden kullanılabilir.
    // (x2/y2 dışlayıcı: +1)
    esp_lcd_panel_draw_bitmap(s_panel, a->x1, a->y1, a->x2 + 1, a->y2 + 1, px);
    lv_disp_flush_ready(drv);
}

static void lvTouch(lv_indev_drv_t *drv, lv_indev_data_t *data) {
    static uint16_t lx = 0, ly = 0;
    uint16_t x, y;
    if (touchRead(x, y)) {
        lx = x; ly = y;
        data->state = LV_INDEV_STATE_PR;
    } else {
        data->state = LV_INDEV_STATE_REL;
    }
    data->point.x = lx;
    data->point.y = ly;
}

bool boardLvglInit() {
    if (!s_panel) {
        Serial.println("[LVGL] HATA: RGB panel yok");
        return false;
    }
    lv_init();

    // Çizim tamponu DAHİLİ RAM'de (20 satır, 32 KB).
    //  Kartta görüldü: tampon PSRAM'deyken LVGL render'ı da PSRAM'e yazıyor ve
    //  RGB panel DMA'sının PSRAM'deki çerçeve tamponunu okumasıyla yarışıyordu;
    //  ekranın alt kısmında kayma/titreme oluştu. Dahili tamponla PSRAM'e yalnız
    //  flush kopyası yazılır. 32 KB, TLS için (~45 KB) yeterli dahili RAM bırakır.
    //  Dahili RAM ayrılamazsa PSRAM'e (40 satır) düşülür.
    const size_t linesInt   = 20;
    const size_t linesPsram = 40;
    size_t lines = linesInt;
    lv_color_t *buf = (lv_color_t *)heap_caps_malloc(LCD_W * linesInt * sizeof(lv_color_t),
                                                     MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    const char *where = "dahili RAM";
    if (!buf) {
        lines = linesPsram;
        buf = (lv_color_t *)heap_caps_malloc(LCD_W * linesPsram * sizeof(lv_color_t),
                                             MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        where = "PSRAM (yedek)";
    }
    if (!buf) {
        Serial.println("[LVGL] HATA: cizim tamponu ayrilamadi (PSRAM ve dahili RAM yok)");
        return false;
    }
    Serial.printf("[LVGL] Cizim tamponu %u satir, %u B, %s\n",
                  (unsigned)lines, (unsigned)(LCD_W * lines * sizeof(lv_color_t)), where);
    lv_disp_draw_buf_init(&s_drawBuf, buf, nullptr, LCD_W * lines);

    lv_disp_drv_init(&s_dispDrv);
    s_dispDrv.hor_res  = LCD_W;
    s_dispDrv.ver_res  = LCD_H;
    s_dispDrv.flush_cb = lvFlush;
    s_dispDrv.draw_buf = &s_drawBuf;
    lv_disp_drv_register(&s_dispDrv);

    lv_indev_drv_init(&s_indevDrv);
    s_indevDrv.type    = LV_INDEV_TYPE_POINTER;
    s_indevDrv.read_cb = lvTouch;
    lv_indev_drv_register(&s_indevDrv);

    // Dahili RAM bütçesi: TLS (mbedTLS el sıkışması ~40-50 KB) için kalan
    Serial.printf("[MEM] Dahili RAM: bos %u B, en buyuk blok %u B, DMA bos %u B; PSRAM bos %u KB\n",
                  (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
                  (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
                  (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA),
                  (unsigned)(heap_caps_get_free_size(MALLOC_CAP_SPIRAM) / 1024));
    return true;
}
