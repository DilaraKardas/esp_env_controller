#include <Arduino.h>
#include <WiFi.h>
#include <Preferences.h>
#include <time.h>
#include "config.h"
#include "display/LovyanGFX_Driver.h"
#include "network/wifi_manager.h"
#include "network/web_server.h"
#include "display/display_manager.h"
#include "network/weather_manager.h"
#include "sensor/sensor_manager.h"

extern LGFX gfx;
extern float currentWeatherTemperature;
extern float currentWeatherHumidity;
extern String currentCity;

const int BOOT_BUTTON_PIN = 0; // GPIO pin for the boot button

void setup() {
    Serial.begin(115200);
    pinMode(BOOT_BUTTON_PIN, INPUT_PULLUP);

    initializeSensors();
    initializeDisplay();
    initializeWiFi();
    if (!isWiFiConfigured()) {
        showWiFiSetupScreen();
    }
    initializeWebServer();

    Serial.println("System ready.");
}

void loop() {
    server.handleClient();
    handleWiFiLoop();
    handleWeatherLoop();

    // --- Dokunmatik: parmak ekrana ilk değdiği anda bir kez tetiklenir ---
    static bool touchDown = false;
    static unsigned long lastTouchSeen = 0;

    uint16_t tx, ty;
    if (gfx.getTouch(&tx, &ty)) {
        lastTouchSeen = millis();
        if (!touchDown) {
            touchDown = true;
            // Dokunma yeri yanlış çıkarsa alttaki satırın başındaki // işaretini kaldır:
            // Serial.printf("touch: %u, %u\n", tx, ty);
            handleScreenTouch(tx, ty);
        }
    } else if (touchDown && millis() - lastTouchSeen > 80) {
        touchDown = false;   // parmak kalktı
    }

    // --- BOOT butonu: kısa basış = geri, uzun basış (2 sn) = WiFi kurulum ---
    static bool pressed = false;
    static bool longHandled = false;
    static unsigned long pressStart = 0;

    bool btn = (digitalRead(BOOT_BUTTON_PIN) == LOW);

    if (btn && !pressed) {
        pressed = true;
        longHandled = false;
        pressStart = millis();
    }
    else if (btn && pressed) {
        if (!longHandled && millis() - pressStart >= 2000) {
            longHandled = true;
            startWiFiSetupMode();
            showWiFiSetupScreen();
        }
    }
    else if (!btn && pressed) {
        pressed = false;
        unsigned long dur = millis() - pressStart;
        if (!longHandled && dur > 50 && dur < 2000) {
            handleBackAction();
        }
    }

    // Ağa bağlanınca kurulum ekranından otomatik çık
    if (WiFi.status() == WL_CONNECTED && isWiFiSetupScreenActive()) {
        exitWiFiSetupScreen();
    }

    // Tarih ve saat bilgisini hazırla
    struct tm timeInfo;
    char dateBuffer[11] = "--.--.----";
    char timeBuffer[9] = "--:--:--";
    bool timeSynced = getLocalTime(&timeInfo, 20);

    if (timeSynced) {
        strftime(dateBuffer, sizeof(dateBuffer), "%d.%m.%Y", &timeInfo);
        strftime(timeBuffer, sizeof(timeBuffer), "%H:%M:%S", &timeInfo);
    }

    // Sensör verileri (sensör yoksa false döner ve dış hava durumu kullanılır)
    float sensorTemp = NAN;
    float sensorHum  = NAN;
    bool hasSensorTemp = readSensorTemperature(sensorTemp);
    bool hasSensorHum  = readSensorHumidity(sensorHum);

    // Ekran veri paketini doldur ve çiz
    ScreenData screenData;
    screenData.dateStr       = String(dateBuffer);
    screenData.timeStr       = String(timeBuffer);
    screenData.timeSynced    = timeSynced;
    screenData.hasSensorTemp = hasSensorTemp;
    screenData.sensorTemp    = sensorTemp;
    screenData.hasSensorHum  = hasSensorHum;
    screenData.sensorHum     = sensorHum;
    screenData.outdoorTemp   = currentWeatherTemperature;
    screenData.outdoorHum    = currentWeatherHumidity;
    screenData.cityName      = currentCity;

    updateDisplay(screenData);

    delay(10);
}