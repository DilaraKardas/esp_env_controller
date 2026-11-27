#include "display_manager.h"
#include "LovyanGFX_Driver.h"
#include "core/device_manager.h"
#include <WiFi.h>
#include "config.h"
#include "network/weather_manager.h"
#include <math.h>

LGFX gfx;

static const uint32_t COLOR_BG         = 0xFFFFFF;
static const uint32_t COLOR_CARD       = 0xFDF4F6;
static const uint32_t COLOR_BORDER     = 0xAB2041;
static const uint32_t COLOR_LINE       = 0xE8C5CE;
static const uint32_t COLOR_TEXT       = 0x2A161B;
static const uint32_t COLOR_TEXT_DIM   = 0x7A5C63;
static const uint32_t COLOR_TEXT_MUTED = 0x9E7B83;
static const uint32_t COLOR_GREEN      = 0x15803D;
static const uint32_t COLOR_BTN_ON     = 0x16A34A;
static const uint32_t COLOR_BTN_OFF    = 0xDC2626;

// ===================== Durum =====================
static DisplayMode currentMode = MODE_CLOCK;
static bool pageDirty = true;          // true ise sayfa baştan çizilir

static String lastClockTime   = "";
static String lastClockDate   = "";
static String lastHeaderDrawn = "";
static float lastShownTemp = NAN;
static float lastShownHum  = NAN;

static int8_t lastLightDrawn[MAX_LIGHTS];   // -1: henüz çizilmedi, 0: OFF, 1: ON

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

static Rect weatherSettingsButtonRect() {
    return { gfx.width() - 100, HEADER_H + 5, 88, 30 };
}

// ===================== Weather menü butonları =====================
static Rect weatherMenuOptionRect(int index) {
    const int buttonW = gfx.width() - 40;
    const int buttonH = 42;
    const int x = 20;
    const int y = HEADER_H + 35;

    return { x, y + index * (buttonH + 14), buttonW, buttonH };
}

static Rect weatherProviderOptionRect(int index) {
    return weatherMenuOptionRect(index);
}

static Rect weatherLeftCardRect() {
    int top = HEADER_H + 40;
    int cardW = (gfx.width() - 36) / 2;
    int cardH = gfx.height() - top - BACK_H - 18;

    return { 12, top, cardW, cardH };
}

static Rect weatherRightCardRect() {
    Rect r = weatherLeftCardRect();
    r.x = 24 + r.w;

    return r;
}

static Rect weatherOptionRect(int index) {
    const int margin = 12;
    const int gap = 5;
    const int top = HEADER_H + 12;
    const int buttonH = 30;

    int width = (gfx.width() - 2 * margin - gap) / 2;

    if (index == 0) {
        return { margin, top, gfx.width() - 2 * margin, buttonH };
    }

    if (index >= 1 && index <= 4) {
        int cityIndex = index - 1;
        int col = cityIndex % 2;
        int row = cityIndex / 2;

        return {
            margin + col * (width + gap),
            top + buttonH + gap + row * (buttonH + gap),
            width,
            buttonH
        };
    }

    return {
        margin,
        top + 3 * (buttonH + gap),
        gfx.width() - 2 * margin,
        buttonH
    };
}

// Işık kartları: 4 sütun x 2 satır ızgara (index 0-3 üst satır, 4-7 alt satır)
static Rect lightCardRect(int index) {
    const int cols = 4, gap = 6, margin = 12;
    int top    = HEADER_H + 12;
    int areaH  = gfx.height() - top - BACK_H - 18;
    int cardW  = (gfx.width() - 2 * margin - (cols - 1) * gap) / cols;
    int cardH  = (areaH - gap) / 2;
    int col    = index % cols;
    int row    = index / cols;
    return { margin + col * (cardW + gap), top + row * (cardH + gap), cardW, cardH };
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
    gfx.setTextColor(COLOR_BORDER, COLOR_CARD);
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

    drawButton(backButtonRect(), "< Back", COLOR_CARD, COLOR_BORDER, COLOR_BORDER, 2);

    gfx.setTextDatum(MR_DATUM);
    gfx.setTextColor(COLOR_BORDER, COLOR_BG);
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
    gfx.setTextColor(isFallback ? COLOR_GREEN : COLOR_BORDER, COLOR_CARD);
    gfx.setTextSize(3);
    gfx.drawString(value, cx, r.y + r.h / 2 + 4);

    if (isFallback && city.length() > 0) {
        gfx.setTextDatum(BC_DATUM);
        gfx.setTextColor(COLOR_TEXT_MUTED, COLOR_CARD);
        gfx.setTextSize(1);
        gfx.drawString(city, cx, r.y + r.h - 8);
    }
}

static void drawLightCard(int index) {
    const LightDevice* l = getLightByIndex(index);
    if (!l) return;

    Rect r = lightCardRect(index);
    uint32_t fill       = l->isOn ? COLOR_BTN_ON : COLOR_CARD;
    uint32_t border     = l->isOn ? COLOR_BTN_ON : COLOR_BORDER;
    uint32_t nameColor  = l->isOn ? (uint32_t)TFT_WHITE : COLOR_TEXT;
    uint32_t stateColor = l->isOn ? (uint32_t)TFT_WHITE : COLOR_BORDER;

    gfx.fillRoundRect(r.x, r.y, r.w, r.h, 8, fill);
    gfx.drawRoundRect(r.x, r.y, r.w, r.h, 8, border);

    int cx = r.x + r.w / 2;
    int cy = r.y + r.h / 2;

    gfx.setTextDatum(MC_DATUM);
    gfx.setTextColor(nameColor, fill);
    gfx.setTextSize(1);
    gfx.drawString(l->name, cx, cy - 12);

    gfx.setTextColor(stateColor, fill);
    gfx.setTextSize(2);
    gfx.drawString(l->isOn ? "ON" : "OFF", cx, cy + 10);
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
        gfx.setTextColor(COLOR_BORDER, COLOR_BG);
        gfx.setTextSize(4);
        gfx.drawString(data.timeStr.length() ? data.timeStr : "--:--:--", w / 2, h / 2 - 18);
        lastClockTime = data.timeStr;
    }

    if (data.dateStr != lastClockDate) {
        gfx.fillRect(0, h / 2 + 25, w, 40, COLOR_BG);
        gfx.setTextDatum(MC_DATUM);
        gfx.setTextColor(COLOR_TEXT, COLOR_BG);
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
        for (int i = 0; i < MAX_LIGHTS; i++) lastLightDrawn[i] = -1;

        if (getLightCount() == 0) {
            gfx.setTextDatum(MC_DATUM);
            gfx.setTextColor(COLOR_TEXT_MUTED, COLOR_BG);
            gfx.setTextSize(1);
            gfx.drawString("No lights defined", gfx.width() / 2, gfx.height() / 2);
        }
    }
    drawHeader(d, pageDirty);

    // Sadece durumu değişen kartı yeniden çiz
    for (int i = 0; i < getLightCount(); i++) {
        const LightDevice* l = getLightByIndex(i);
        int8_t s = l->isOn ? 1 : 0;
        if (lastLightDrawn[i] != s) {
            drawLightCard(i);
            lastLightDrawn[i] = s;
        }
    }
}

static void drawWeatherPage(const ScreenData& d) {
    if (pageDirty) {
        drawPageChrome("Weather");

        Rect l = weatherLeftCardRect();
        Rect r = weatherRightCardRect();

        gfx.fillRoundRect(l.x, l.y, l.w, l.h, 10, COLOR_CARD);
        gfx.drawRoundRect(l.x, l.y, l.w, l.h, 10, COLOR_BORDER);

        gfx.fillRoundRect(r.x, r.y, r.w, r.h, 10, COLOR_CARD);
        gfx.drawRoundRect(r.x, r.y, r.w, r.h, 10, COLOR_BORDER);

        drawButton(
            weatherSettingsButtonRect(),
            "Settings",
            COLOR_CARD,
            COLOR_BORDER,
            COLOR_BORDER,
            1
        );
    }

    drawHeader(d, pageDirty);

    bool tempIsOutdoor = false;
    bool humIsOutdoor = false;

    float tempVal = resolveTemperature(d, tempIsOutdoor);
    float humVal = resolveHumidity(d, humIsOutdoor);

    if (isnan(lastShownTemp) || fabsf(tempVal - lastShownTemp) > 0.05f) {
        drawValueCard(
            weatherLeftCardRect(),
            tempIsOutdoor ? "OUTDOOR TEMP" : "SENSOR TEMP",
            String(tempVal, 1) + " C",
            tempIsOutdoor,
            d.cityName
        );

        lastShownTemp = tempVal;
    }

    if (isnan(lastShownHum) || fabsf(humVal - lastShownHum) > 0.05f) {
        drawValueCard(
            weatherRightCardRect(),
            humIsOutdoor ? "OUTDOOR HUM" : "SENSOR HUM",
            String(humVal, 1) + " %",
            humIsOutdoor,
            d.cityName
        );

        lastShownHum = humVal;
    }
}

static void drawWeatherMenuPage(const ScreenData& d) {
    if (pageDirty) {
        drawPageChrome("Weather Settings");

        drawButton(
            weatherMenuOptionRect(0),
            "Location Settings",
            COLOR_CARD,
            COLOR_BORDER,
            COLOR_BORDER,
            1
        );

        drawButton(
            weatherMenuOptionRect(1),
            "Weather Provider",
            COLOR_CARD,
            COLOR_BORDER,
            COLOR_BORDER,
            1
        );
    }

    drawHeader(d, pageDirty);
}

static void drawWeatherProviderPage(const ScreenData& d) {
    if (pageDirty) {
        drawPageChrome("Weather Provider");

        // Highlight the currently selected provider.
        WeatherProvider selectedProvider = getWeatherProvider();

        uint32_t openMeteoFill = COLOR_CARD;
        uint32_t openMeteoText = COLOR_BORDER;

        uint32_t openWeatherFill = COLOR_CARD;
        uint32_t openWeatherText = COLOR_BORDER;

        if (selectedProvider == WeatherProvider::OPEN_METEO) {
            openMeteoFill = COLOR_GREEN;
            openMeteoText = TFT_WHITE;
        } else if (selectedProvider == WeatherProvider::OPEN_WEATHER) {
            openWeatherFill = COLOR_GREEN;
            openWeatherText = TFT_WHITE;
        }

        drawButton(
            weatherProviderOptionRect(0),
            "Open-Meteo",
            openMeteoFill,
            COLOR_BORDER,
            openMeteoText,
            2
        );

        drawButton(
            weatherProviderOptionRect(1),
            "OpenWeather",
            openWeatherFill,
            COLOR_BORDER,
            openWeatherText,
            2
        );
    }

    drawHeader(d, pageDirty);
}

static void drawWeatherApiKeyRequiredPage(const ScreenData& d) {
    if (pageDirty) {
        drawPageChrome("API Key Required");

        gfx.setTextDatum(MC_DATUM);

        gfx.setTextColor(COLOR_BORDER, COLOR_BG);
        gfx.setTextSize(2);
        gfx.drawString("OpenWeather", gfx.width() / 2, 95);

        gfx.setTextColor(COLOR_TEXT, COLOR_BG);
        gfx.setTextSize(1);
        gfx.drawString("API key is not configured.", gfx.width() / 2, 130);
        gfx.drawString("Please add your API key", gfx.width() / 2, 155);
        gfx.drawString("through the web dashboard.", gfx.width() / 2, 175);
    }

    drawHeader(d, pageDirty);
}

static void drawWeatherSettingsPage(const ScreenData& d) {
    if (pageDirty) {
        drawPageChrome("Location");

        const char* labels[] = {
            "Automatic",
            "Istanbul",
            "Ankara",
            "Izmir",
            "Bursa",
            "More Cities"
        };

        for (int i = 0; i < 6; i++) {
            uint32_t fill = COLOR_CARD;
            uint32_t text = COLOR_BORDER;

            if (i == 0 && getLocationMode() == LocationMode::AUTO) {
                fill = COLOR_GREEN;
                text = TFT_WHITE;
            }

            if (i >= 1 && i <= 4 &&
                getLocationMode() == LocationMode::MANUAL) {

                String selectedCity = currentCity;

                if (selectedCity == labels[i]) {
                    fill = COLOR_GREEN;
                    text = TFT_WHITE;
                }
            }

            drawButton(
                weatherOptionRect(i),
                labels[i],
                fill,
                COLOR_BORDER,
                text,
                1
            );
        }
    }

    drawHeader(d, pageDirty);
}

static void drawWeatherWebPage(const ScreenData& d) {
    if (!pageDirty) {
        drawHeader(d, false);
        return;
    }

    drawPageChrome("More Cities");

    String ip;

    if (WiFi.status() == WL_CONNECTED) {
        ip = WiFi.localIP().toString();
    } else {
        ip = WiFi.softAPIP().toString();
    }

    gfx.setTextDatum(MC_DATUM);

    gfx.setTextColor(COLOR_TEXT, COLOR_BG);
    gfx.setTextSize(1);
    gfx.drawString("Open this address in your browser:", gfx.width() / 2, 85);

    gfx.setTextColor(COLOR_GREEN, COLOR_BG);
    gfx.setTextSize(2);
    gfx.drawString("http://" + ip, gfx.width() / 2, 120);

    gfx.setTextColor(COLOR_TEXT_DIM, COLOR_BG);
    gfx.setTextSize(1);
    gfx.drawString("Search and select another city", gfx.width() / 2, 155);

    drawHeader(d, true);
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
    int h = gfx.height();
    gfx.fillScreen(COLOR_BG);
    gfx.setTextDatum(MC_DATUM);

    gfx.setTextColor(COLOR_BORDER, COLOR_BG);
    gfx.setTextSize(2);
    gfx.drawString("WiFi Setup", w / 2, h * 8 / 100);

    gfx.setTextSize(1);
    gfx.setTextColor(COLOR_TEXT_DIM, COLOR_BG);
    gfx.drawString("1) Connect your phone to:", w / 2, h * 23 / 100);

    gfx.setTextSize(2);
    gfx.setTextColor(COLOR_GREEN, COLOR_BG);
    gfx.drawString(apSSID, w / 2, h * 33 / 100);

    gfx.setTextSize(1);
    gfx.setTextColor(COLOR_TEXT_DIM, COLOR_BG);
    gfx.drawString(String("Password: ") + apPassword, w / 2, h * 44 / 100);

    gfx.drawString("2) Open in browser:", w / 2, h * 56 / 100);
    gfx.setTextSize(2);
    gfx.setTextColor(COLOR_BORDER, COLOR_BG);
    gfx.drawString(WiFi.softAPIP().toString(), w / 2, h * 67 / 100);

    gfx.setTextSize(1);
    gfx.setTextColor(COLOR_TEXT_MUTED, COLOR_BG);
    gfx.drawString(String("Device MAC: ") + WiFi.macAddress(), w / 2, h * 82 / 100);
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

static void selectWeatherCity(int index) {
    switch (index) {
        case 0:
            setLocationMode(LocationMode::AUTO);
            break;

        case 1:
            setWeatherLocation("Istanbul", 41.0082f, 28.9784f);
            break;

        case 2:
            setWeatherLocation("Ankara", 39.9334f, 32.8597f);
            break;

        case 3:
            setWeatherLocation("Izmir", 38.4237f, 27.1428f);
            break;

        case 4:
            setWeatherLocation("Bursa", 40.1828f, 29.0665f);
            break;

        case 5:
            setMode(MODE_WEATHER_WEB);
            return;
    }

    setMode(MODE_WEATHER);
}

void handleScreenTouch(int x, int y) {
    switch (currentMode) {
        case MODE_WIFI_SETUP:
            return;

        case MODE_CLOCK:
            setMode(MODE_HOME);
            break;

        case MODE_HOME:
            if (backHitRect().contains(x, y))          setMode(MODE_CLOCK);
            else if (leftCardRect().contains(x, y))    setMode(MODE_SENSORS);
            else if (rightCardRect().contains(x, y))   setMode(MODE_DISCOVERY);
            break;

        case MODE_SENSORS:
            if (backHitRect().contains(x, y))          setMode(MODE_HOME);
            else if (leftCardRect().contains(x, y))    setMode(MODE_LIGHTS);
            else if (rightCardRect().contains(x, y))   setMode(MODE_WEATHER);
            break;

        case MODE_LIGHTS:
            if (backHitRect().contains(x, y)) {
                setMode(MODE_SENSORS);
            } else {
                for (int i = 0; i < getLightCount(); i++) {
                    if (lightCardRect(i).contains(x, y)) {
                        lightToggleById(getLightByIndex(i)->id);
                        break;
                    }
                }
            }
            break;

        case MODE_WEATHER:
            if (backHitRect().contains(x, y)) {
                setMode(MODE_SENSORS);
            }
            else if (weatherSettingsButtonRect().contains(x, y)) {
                setMode(MODE_WEATHER_MENU);
            }
            break;

        case MODE_WEATHER_MENU:
            if (backHitRect().contains(x, y)) {
                setMode(MODE_WEATHER);
            }
            else if (weatherMenuOptionRect(0).contains(x, y)) {
                setMode(MODE_WEATHER_SETTINGS);
            }
            else if (weatherMenuOptionRect(1).contains(x, y)) {
                setMode(MODE_WEATHER_PROVIDER);
            }
            break;

        case MODE_WEATHER_PROVIDER:
            if (backHitRect().contains(x, y)) {
                setMode(MODE_WEATHER_MENU);
            }
            else if (weatherProviderOptionRect(0).contains(x, y)) {
                if (setWeatherProvider(WeatherProvider::OPEN_METEO)) {
                    setMode(MODE_WEATHER);
                }
            }
            else if (weatherProviderOptionRect(1).contains(x, y)) {

                if (!isOpenWeatherApiKeyConfigured()) {
                    setMode(MODE_WEATHER_API_KEY_REQUIRED);
                }
                else if (setWeatherProvider(WeatherProvider::OPEN_WEATHER)) {
                    setMode(MODE_WEATHER);
                }
            }
            break;

        case MODE_WEATHER_API_KEY_REQUIRED:
            if (backHitRect().contains(x, y)) {
                setMode(MODE_WEATHER_PROVIDER);
            }
            break;

        case MODE_WEATHER_SETTINGS:
            if (backHitRect().contains(x, y)) {
                setMode(MODE_WEATHER);
            }
            else {
                for (int i = 0; i < 6; i++) {
                    if (weatherOptionRect(i).contains(x, y)) {
                        selectWeatherCity(i);
                        break;
                    }
                }
            }
            break;

        case MODE_WEATHER_WEB:
            if (backHitRect().contains(x, y)) {
                setMode(MODE_WEATHER_SETTINGS);
            }
            break;

        case MODE_DISCOVERY:
            if (backHitRect().contains(x, y))            setMode(MODE_HOME);
            else if (centerButtonRect().contains(x, y))  connectNewDevice();
            break;
    }
}

void handleBackAction() {
    switch (currentMode) {
        case MODE_WIFI_SETUP: return;
        case MODE_CLOCK:                        setMode(MODE_HOME);                         break;
        case MODE_HOME:                         setMode(MODE_CLOCK);                        break;
        case MODE_SENSORS:                      setMode(MODE_HOME);                         break;
        case MODE_LIGHTS:                       setMode(MODE_SENSORS);                      break;
        case MODE_WEATHER:                      setMode(MODE_SENSORS);                      break;
        case MODE_DISCOVERY:                    setMode(MODE_HOME);                         break;
        case MODE_WEATHER_SETTINGS:             setMode(MODE_WEATHER);                      break;
        case MODE_WEATHER_WEB:                  setMode(MODE_WEATHER_SETTINGS);             break;
        case MODE_WEATHER_MENU:                 setMode(MODE_WEATHER);                      break;
        case MODE_WEATHER_PROVIDER:             setMode(MODE_WEATHER_MENU);                 break;
        case MODE_WEATHER_API_KEY_REQUIRED:     setMode(MODE_WEATHER_PROVIDER);             break;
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
        case MODE_CLOCK:                        drawClockScreen(data);                  break;
        case MODE_HOME:                         drawHomePage(data);                     break;
        case MODE_SENSORS:                      drawSensorsPage(data);                  break;
        case MODE_LIGHTS:                       drawLightsPage(data);                   break;
        case MODE_WEATHER:                      drawWeatherPage(data);                  break;
        case MODE_DISCOVERY:                    drawDiscoveryPage(data);                break;
        case MODE_WIFI_SETUP:                   drawWiFiSetupScreen();                  break;
        case MODE_WEATHER_MENU:                 drawWeatherMenuPage(data);              break;
        case MODE_WEATHER_PROVIDER:             drawWeatherProviderPage(data);          break;
        case MODE_WEATHER_SETTINGS:             drawWeatherSettingsPage(data);          break;
        case MODE_WEATHER_WEB:                  drawWeatherWebPage(data);               break;
        case MODE_WEATHER_API_KEY_REQUIRED:     drawWeatherApiKeyRequiredPage(data);    break;
    }
    pageDirty = false;
}