#pragma once
#include <Arduino.h>

enum DisplayMode {
    MODE_CLOCK,       
    MODE_HOME,        // 2 kart: Sensors / Discovery
    MODE_SENSORS,     // 2 kart: Lights / Weather
    MODE_LIGHTS,      // ON / OFF butonları
    MODE_WEATHER,     // sıcaklık + nem
    MODE_DISCOVERY,   // cihaz listesi + Connect New Device
    MODE_WIFI_SETUP,   // WiFi kurulum ekranı
    MODE_WEATHER_SETTINGS,
    MODE_WEATHER_WEB,
    MODE_WEATHER_MENU,
    MODE_WEATHER_PROVIDER,
    MODE_WEATHER_API_KEY_REQUIRED
};

struct ScreenData {
    String dateStr;
    String timeStr;
    bool   timeSynced;
    bool   hasSensorTemp;
    float  sensorTemp;
    bool   hasSensorHum;
    float  sensorHum;
    float  outdoorTemp;
    float  outdoorHum;
    String cityName;
};

void initializeDisplay();
void updateDisplay(const ScreenData& data);

// Ekrana dokunulduğunda çağrılır (x, y = dokunma koordinatı)
void handleScreenTouch(int x, int y);

// BOOT butonuna kısa basış: bir üst sayfaya dön
void handleBackAction();

void showWiFiSetupScreen();
void exitWiFiSetupScreen();
bool isWiFiSetupScreenActive();