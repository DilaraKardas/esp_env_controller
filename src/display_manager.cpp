#include "display_manager.h"
#include "LovyanGFX_Driver.h"
#include "device_manager.h"
#include <WiFi.h>
#include "config.h"
#include <math.h>

LGFX gfx;

// ===================== Renkler =====================
static const uint32_t COLOR_BG         = 0x1803;
static const uint32_t COLOR_CARD       = 0x291017;
static const uint32_t COLOR_BORDER     = 0xAB2041;
static const uint32_t COLOR_LINE       = 0x5A2330;
static const uint32_t COLOR_TEXT       = 0xF3E2E6;
static const uint32_t COLOR_TEXT_DIM   = 0xE5B8C2;
static const uint32_t COLOR_TEXT_MUTED = 0x9E7B83;
static const uint32_t COLOR_GREEN      = 0x4ADE80;
static const uint32_t COLOR_BTN_ON     = 0x16A34A;
static const uint32_t COLOR_BTN_OFF    = 0xDC2626;

// ===================== Durum =====================
static DisplayMode currentMode = MODE_CLOCK;
static bool pageDirty = true;          // true ise sayfa baştan çizilir

static String lastClockTime  = "";
static String lastClockDate  = "";
static String lastHeaderDrawn = "";
static float lastShownTemp = NAN;
static float lastShownHum  = NAN;

static void setMode(DisplayMode m) {
    currentMode = m;
    pageDirty = true;
    lastClockTime = "";
    lastClockDate = "";
    lastHeaderDrawn = "";
    lastShownTemp = NAN;
    lastShownHum = NAN;
}

// ===================== Yerleşim =====================
struct Rect {
    int x, y, w, h;
    bool contains(int px, int py) const {
        return px >= x && px < x + w && py >= y && py < y + h;
    }
};

static const int HEADER_H = 34;   // üstteki tarih/saat bölümünün yüksekliği
static const int BACK_W   = 90;
static const int BACK_H   = 36;

// Ekranda çizilen buton
static Rect backButtonRect() {
    return { 8, gfx.height() - BACK_H - 6, BACK_W, BACK_H };
}

// Dokunma alanı, çizilen butondan daha büyük (kenarlarda hassasiyet düşük olduğu için)
static Rect backHitRect() {
    return { 0, gfx.height() - 52, 140, 52 };
}

static Rect leftCardRect() {
    int top   = HEADER_H + 12;
    int cardW = (gfx.width() - 36) / 2;
    int cardH = gfx.height() - top - BACK_H - 18;
    return { 12, top, cardW, cardH };
}

static Rect rightCardRect() {
    Rect r = leftCardRect();
    r.x = 24 + r.w;
    return r;
}

static Rect centerButtonRect() {
    int bw = gfx.width() - 40;
    if (bw > 260) bw = 260;
    int bh = 44;
    return { (gfx.width() - bw) / 2, (gfx.height() - bh) / 2, bw, bh };
}

// ===================== Çizim yardımcıları =====================
static void drawButton(const Rect& r, const char* label, uint32_t fill,
                       uint32_t border, uint32_t textColor, int textSize) {
    gfx.fillRoundRect(r.x, r.y, r.w, r.h, 10, fill);
    gfx.drawRoundRect(r.x, r.y, r.w, r.h, 10, border);
    gfx.setTextDatum(MC_DATUM);
    gfx.setTextColor(textColor, fill);
    gfx.setTextSize(textSize);
    gfx.drawString(label, r.x + r.w / 2, r.y + r.h / 2);
}

static void drawMenuCard(const Rect& r, const char* title, const char* subtitle) {
    gfx.fillRoundRect(r.x, r.y, r.w, r.h, 10, COLOR_CARD);
    gfx.drawRoundRect(r.x, r.y, r.w, r.h, 10, COLOR_BORDER);

    gfx.setTextDatum(MC_DATUM);
    gfx.setTextColor(TFT_WHITE, COLOR_CARD);
    gfx.setTextSize(2);
    gfx.drawString(title, r.x + r.w / 2, r.y + r.h / 2 - 8);

    gfx.setTextColor(COLOR_TEXT_DIM, COLOR_CARD);
    gfx.setTextSize(1);
    gfx.drawString(subtitle, r.x + r.w / 2, r.y + r.h / 2 + 16);
}

// Tüm alt sayfalarda ortak iskelet: arka plan, çizgi, Back butonu, sayfa adı
static void drawPageChrome(const char* title) {
    int w = gfx.width();
    int h = gfx.height();

    gfx.fillScreen(COLOR_BG);
    gfx.drawFastHLine(12, HEADER_H, w - 24, COLOR_LINE);

    drawButton(backButtonRect(), "< Back", COLOR_CARD, COLOR_BORDER, COLOR_TEXT, 2);

    gfx.setTextDatum(MR_DATUM);
    gfx.setTextColor(COLOR_TEXT_DIM, COLOR_BG);
    gfx.setTextSize(2);
    gfx.drawString(title, w - 12, h - 6 - BACK_H / 2);
}

// Tüm alt sayfalarda en üstte tarih + saat
static void drawHeader(const ScreenData& d, bool force) {
    String header = d.dateStr + "   " + d.timeStr;
    if (!force && header == lastHeaderDrawn) return;

    int w = gfx.width();
    gfx.fillRect(0, 0, w, HEADER_H - 2, COLOR_BG);
    gfx.setTextDatum(MC_DATUM);
    gfx.setTextColor(COLOR_TEXT, COLOR_BG);
    gfx.setTextSize(2);
    gfx.drawString(header, w / 2, 16);
    lastHeaderDrawn = header;
}

// Sensör varsa sensör değeri, yoksa dış hava durumu (yeşil) gösterilir
static float resolveTemperature(const ScreenData& d, bool& isFallback) {
    if (d.hasSensorTemp && !isnan(d.sensorTemp)) {
        isFallback = false;
        return d.sensorTemp;
    }
    isFallback = true;
    return d.outdoorTemp;
}

static float resolveHumidity(const ScreenData& d, bool& isFallback) {
    if (d.hasSensorHum && !isnan(d.sensorHum)) {
        isFallback = false;
        return d.sensorHum;
    }
    isFallback = true;
    return d.outdoorHum;
}

static void drawValueCard(const Rect& r, const char* label, const String& value,
                          bool isFallback, const String& city) {
    int cx = r.x + r.w / 2;

    gfx.fillRect(r.x + 6, r.y + 8, r.w - 12, r.h - 16, COLOR_CARD);

    gfx.setTextDatum(TC_DATUM);
    gfx.setTextColor(COLOR_TEXT_DIM, COLOR_CARD);
    gfx.setTextSize(1);
    gfx.drawString(label, cx, r.y + 12);

    gfx.setTextDatum(MC_DATUM);
    gfx.setTextColor(isFallback ? COLOR_GREEN : (uint32_t)TFT_WHITE, COLOR_CARD);
    gfx.setTextSize(3);
    gfx.drawString(value, cx, r.y + r.h / 2 + 4);

    if (isFallback && city.length() > 0) {
        gfx.setTextDatum(BC_DATUM);
        gfx.setTextColor(COLOR_TEXT_MUTED, COLOR_CARD);
        gfx.setTextSize(1);
        gfx.drawString(city, cx, r.y + r.h - 8);
    }
}

// ===================== Sayfalar =====================
static void drawClockScreen(const ScreenData& data) {
    int w = gfx.width();
    int h = gfx.height();

    if (pageDirty) {
        gfx.fillScreen(COLOR_BG);
        gfx.setTextDatum(BC_DATUM);
        gfx.setTextColor(COLOR_TEXT_MUTED, COLOR_BG);
        gfx.setTextSize(1);
        gfx.drawString("Tap screen for menu", w / 2, h - 8);
    }

    if (data.timeStr != lastClockTime) {
        gfx.fillRect(0, h / 2 - 55, w, 75, COLOR_BG);
        gfx.setTextDatum(MC_DATUM);
        gfx.setTextColor(TFT_WHITE, COLOR_BG);
        gfx.setTextSize(4);
        gfx.drawString(data.timeStr.length() ? data.timeStr : "--:--:--", w / 2, h / 2 - 18);
        lastClockTime = data.timeStr;
    }

    if (data.dateStr != lastClockDate) {
        gfx.fillRect(0, h / 2 + 25, w, 40, COLOR_BG);
        gfx.setTextDatum(MC_DATUM);
        gfx.setTextColor(COLOR_TEXT_DIM, COLOR_BG);
        gfx.setTextSize(2);
        gfx.drawString(data.dateStr.length() ? data.dateStr : "--.--.----", w / 2, h / 2 + 42);
        lastClockDate = data.dateStr;
    }
}

static void drawHomePage(const ScreenData& d) {
    if (pageDirty) {
        drawPageChrome("Home");
        drawMenuCard(leftCardRect(),  "Sensors",   "Lights & weather");
        drawMenuCard(rightCardRect(), "Discovery", "Find smart devices");
    }
    drawHeader(d, pageDirty);
}

static void drawSensorsPage(const ScreenData& d) {
    if (pageDirty) {
        drawPageChrome("Sensors");
        drawMenuCard(leftCardRect(),  "Lights",  "Turn on / off");
        drawMenuCard(rightCardRect(), "Weather", "Temp & humidity");
    }
    drawHeader(d, pageDirty);
}

static void drawLightsPage(const ScreenData& d) {
    if (pageDirty) {
        drawPageChrome("Lights");
        drawButton(leftCardRect(),  "ON",  COLOR_BTN_ON,  COLOR_BTN_ON,  TFT_WHITE, 4);
        drawButton(rightCardRect(), "OFF", COLOR_BTN_OFF, COLOR_BTN_OFF, TFT_WHITE, 4);
    }
    drawHeader(d, pageDirty);
}

static void drawWeatherPage(const ScreenData& d) {
    if (pageDirty) {
        drawPageChrome("Weather");
        Rect l = leftCardRect();
        Rect r = rightCardRect();
        gfx.fillRoundRect(l.x, l.y, l.w, l.h, 10, COLOR_CARD);
        gfx.drawRoundRect(l.x, l.y, l.w, l.h, 10, COLOR_BORDER);
        gfx.fillRoundRect(r.x, r.y, r.w, r.h, 10, COLOR_CARD);
        gfx.drawRoundRect(r.x, r.y, r.w, r.h, 10, COLOR_BORDER);
    }
    drawHeader(d, pageDirty);

    bool tempIsOutdoor = false;
    bool humIsOutdoor  = false;
    float tempVal = resolveTemperature(d, tempIsOutdoor);
    float humVal  = resolveHumidity(d, humIsOutdoor);

    if (isnan(lastShownTemp) || fabsf(tempVal - lastShownTemp) > 0.05f) {
        drawValueCard(leftCardRect(),
                      tempIsOutdoor ? "OUTDOOR TEMP" : "SENSOR TEMP",
                      String(tempVal, 1) + " C", tempIsOutdoor, d.cityName);
        lastShownTemp = tempVal;
    }

    if (isnan(lastShownHum) || fabsf(humVal - lastShownHum) > 0.05f) {
        drawValueCard(rightCardRect(),
                      humIsOutdoor ? "OUTDOOR HUM" : "SENSOR HUM",
                      String(humVal, 1) + " %", humIsOutdoor, d.cityName);
        lastShownHum = humVal;
    }
}

static void drawDiscoveryPage(const ScreenData& d) {
    if (pageDirty) {
        drawPageChrome("Discovery");

        // Cihaz listesi alanı (şimdilik boş)
        gfx.setTextDatum(TC_DATUM);
        gfx.setTextColor(COLOR_TEXT_MUTED, COLOR_BG);
        gfx.setTextSize(1);
        gfx.drawString("No devices found", gfx.width() / 2, HEADER_H + 16);

        drawButton(centerButtonRect(), "Connect New Device",
                   COLOR_BORDER, COLOR_BORDER, TFT_WHITE, 2);
    }
    drawHeader(d, pageDirty);
}

static void drawWiFiSetupScreen() {
    if (!pageDirty) return;   // bir kez çiz

    int w = gfx.width();
    gfx.fillScreen(COLOR_BG);
    gfx.setTextDatum(MC_DATUM);

    gfx.setTextColor(TFT_WHITE, COLOR_BG);
    gfx.setTextSize(2);
    gfx.drawString("WiFi Setup", w / 2, 20);

    gfx.setTextSize(1);
    gfx.setTextColor(COLOR_TEXT_DIM, COLOR_BG);
    gfx.drawString("1) Connect your phone to:", w / 2, 55);

    gfx.setTextSize(2);
    gfx.setTextColor(COLOR_GREEN, COLOR_BG);
    gfx.drawString(apSSID, w / 2, 80);

    gfx.setTextSize(1);
    gfx.setTextColor(COLOR_TEXT_DIM, COLOR_BG);
    gfx.drawString(String("Password: ") + apPassword, w / 2, 105);

    gfx.drawString("2) Open in browser:", w / 2, 135);
    gfx.setTextSize(2);
    gfx.setTextColor(TFT_WHITE, COLOR_BG);
    gfx.drawString(WiFi.softAPIP().toString(), w / 2, 160);
}

// ===================== Dışarıya açık fonksiyonlar =====================
void initializeDisplay() {
    pinMode(LCD_BL, OUTPUT);
    digitalWrite(LCD_BL, HIGH);
    gfx.init();

    gfx.setRotation(1); // Yatay ekran için gerekirse 0-3 arası ayarla
    gfx.fillScreen(COLOR_BG);
    gfx.setTextDatum(MC_DATUM);
}

void handleScreenTouch(int x, int y) {
    Serial.printf("[TOUCH] x=%d y=%d | ekran=%dx%d | mode=%d\n",
              x, y, (int)gfx.width(), (int)gfx.height(), (int)currentMode);
    switch (currentMode) {
        case MODE_WIFI_SETUP:
            return;

        case MODE_CLOCK:
            setMode(MODE_HOME);
            break;

        case MODE_HOME:
            if (backHitRect().contains(x, y))       setMode(MODE_CLOCK);
            else if (leftCardRect().contains(x, y))    setMode(MODE_SENSORS);
            else if (rightCardRect().contains(x, y))   setMode(MODE_DISCOVERY);
            break;

        case MODE_SENSORS:
            if (backHitRect().contains(x, y))       setMode(MODE_HOME);
            else if (leftCardRect().contains(x, y))    setMode(MODE_LIGHTS);
            else if (rightCardRect().contains(x, y))   setMode(MODE_WEATHER);
            break;

        case MODE_LIGHTS:
            if (backHitRect().contains(x, y))       setMode(MODE_SENSORS);
            else if (leftCardRect().contains(x, y))    lightsTurnOn();
            else if (rightCardRect().contains(x, y))   lightsTurnOff();
            break;

        case MODE_WEATHER:
            if (backHitRect().contains(x, y))       setMode(MODE_SENSORS);
            break;

        case MODE_DISCOVERY:
            if (backHitRect().contains(x, y))       setMode(MODE_HOME);
            else if (centerButtonRect().contains(x, y)) connectNewDevice();
            break;
    }
}

void handleBackAction() {
    switch (currentMode) {
        case MODE_WIFI_SETUP: return;
        case MODE_CLOCK:      setMode(MODE_HOME);    break;
        case MODE_HOME:       setMode(MODE_CLOCK);   break;
        case MODE_SENSORS:    setMode(MODE_HOME);    break;
        case MODE_LIGHTS:     setMode(MODE_SENSORS); break;
        case MODE_WEATHER:    setMode(MODE_SENSORS); break;
        case MODE_DISCOVERY:  setMode(MODE_HOME);    break;
    }
}

void showWiFiSetupScreen() {
    setMode(MODE_WIFI_SETUP);
}

void exitWiFiSetupScreen() {
    setMode(MODE_CLOCK);
}

bool isWiFiSetupScreenActive() {
    return currentMode == MODE_WIFI_SETUP;
}

void updateDisplay(const ScreenData& data) {
    switch (currentMode) {
        case MODE_CLOCK:      drawClockScreen(data);    break;
        case MODE_HOME:       drawHomePage(data);       break;
        case MODE_SENSORS:    drawSensorsPage(data);    break;
        case MODE_LIGHTS:     drawLightsPage(data);     break;
        case MODE_WEATHER:    drawWeatherPage(data);    break;
        case MODE_DISCOVERY:  drawDiscoveryPage(data);  break;
        case MODE_WIFI_SETUP: drawWiFiSetupScreen();    break;
    }
    pageDirty = false;
}