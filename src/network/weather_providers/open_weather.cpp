
#include "open_weather.h"

#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <ArduinoJson.h>
#include <Preferences.h>

namespace WeatherProviders {

// Save API key to ESP32 Preferences
bool setOpenWeatherApiKey(const String& apiKey) {

    if (apiKey.isEmpty()) {
        Serial.println("[OpenWeather] API key cannot be empty.");
        return false;
    }

    Preferences preferences;

    if (!preferences.begin("weather", false)) {
        Serial.println("[OpenWeather] Preferences initialization failed.");
        return false;
    }

    size_t savedBytes =
        preferences.putString("ow_api_key", apiKey);

    preferences.end();

    if (savedBytes == 0) {
        Serial.println("[OpenWeather] API key could not be saved.");
        return false;
    }

    Serial.println("[OpenWeather] API key saved.");
    return true;
}


// Read API key from ESP32 Preferences
String getOpenWeatherApiKey() {

    Preferences preferences;

    if (!preferences.begin("weather", true)) {
        Serial.println("[OpenWeather] Preferences initialization failed.");
        return "";
    }

    String apiKey =
        preferences.getString("ow_api_key", "");

    preferences.end();

    return apiKey;
}

// Check whether an API key is stored
bool hasOpenWeatherApiKey() {
    String apiKey = getOpenWeatherApiKey();

    return apiKey.length() > 0;
}

// Fetch current weather from OpenWeather
bool fetchOpenWeather(
    const WeatherLocation& location,
    WeatherData& result
) {

    // Clear previous data
    result = WeatherData{};

    if (WiFi.status() != WL_CONNECTED) {
        Serial.println("[OpenWeather] WiFi disconnected.");
        return false;
    }

    // Read stored API key
    String apiKey = getOpenWeatherApiKey();

    if (apiKey.isEmpty()) {
        Serial.println("[OpenWeather] API key not configured.");
        return false;
    }

    WiFiClientSecure client;

    // Prototype configuration.
    // Production version should validate the server certificate.
    client.setInsecure();

    HTTPClient http;

    String url =
        "https://api.openweathermap.org/data/2.5/weather?"
        "lat=" + String(location.latitude, 4) +
        "&lon=" + String(location.longitude, 4) +
        "&appid=" + apiKey +
        "&units=metric";

    Serial.println("[OpenWeather] Fetching weather...");

    if (!http.begin(client, url)) {
        Serial.println("[OpenWeather] HTTP initialization failed.");
        return false;
    }

    http.setTimeout(10000);

    int responseCode = http.GET();

    if (responseCode != HTTP_CODE_OK) {

        Serial.printf(
            "[OpenWeather] HTTP error: %d\n",
            responseCode
        );

        String errorBody = http.getString();

        if (errorBody.length() > 0) {
            Serial.println("[OpenWeather] Server response:");
            Serial.println(errorBody);
        }

        http.end();
        return false;
    }

    // Read HTTP response
    String payload = http.getString();

    http.end();

    Serial.println("[OpenWeather] HTTP response received.");

    JsonDocument doc;

    DeserializationError error =
        deserializeJson(doc, payload);

    if (error) {
        Serial.print("[OpenWeather] JSON parsing failed: ");
        Serial.println(error.c_str());
        return false;
    }

    // Extract current weather information
    JsonObjectConst main = doc["main"];
    JsonArrayConst weather = doc["weather"];

    JsonVariantConst temperature = main["temp"];
    JsonVariantConst humidity = main["humidity"];
    JsonVariantConst windSpeed = doc["wind"]["speed"];

    if (main.isNull() ||
        weather.isNull() ||
        weather.size() == 0 ||
        temperature.isNull() ||
        humidity.isNull() ||
        windSpeed.isNull()) {

        Serial.println("[OpenWeather] Required fields missing.");
        return false;
    }

    JsonVariantConst weatherCode =
        weather[0]["id"];

    if (weatherCode.isNull()) {
        Serial.println("[OpenWeather] Weather code missing.");
        return false;
    }

    // Convert wind speed from m/s to km/h
    result.temperature = temperature.as<float>();
    result.humidity = humidity.as<float>();
    result.windSpeed = windSpeed.as<float>() * 3.6f; //open meteo ve open weather aynı brimde (km/h) rüzgar ölçümü yapsın diye
    result.weatherCode = weatherCode.as<int>();

    result.isValid = true;

    Serial.println("[OpenWeather] Weather updated.");

    return true;
}

}
