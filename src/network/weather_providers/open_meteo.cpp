
#include "open_meteo.h"

#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <ArduinoJson.h>

namespace WeatherProviders {

bool fetchOpenMeteo(
    const WeatherLocation& location,
    WeatherData& result
) {
    result = WeatherData{};
    
    if (WiFi.status() != WL_CONNECTED) {
        Serial.println("[Open-Meteo] WiFi disconnected.");
        return false;
    }

    WiFiClientSecure client;

    // Prototype configuration.
    // Production version should validate the server certificate.
    client.setInsecure();

    HTTPClient http;

    String url =
        "https://api.open-meteo.com/v1/forecast?"
        "latitude=" + String(location.latitude, 4) +
        "&longitude=" + String(location.longitude, 4) +
        "&current=temperature_2m,relative_humidity_2m,"
        "wind_speed_10m,weather_code";

    Serial.println("[Open-Meteo] Fetching weather...");
    Serial.println(url);

    if (!http.begin(client, url)) {
        Serial.println("[Open-Meteo] HTTP initialization failed.");
        return false;
    }

    http.setTimeout(10000);

    int responseCode = http.GET();

    if (responseCode != HTTP_CODE_OK) {
        Serial.printf(
            "[Open-Meteo] HTTP error: %d\n",
            responseCode
        );

        String errorBody = http.getString();

        if (errorBody.length() > 0) {
            Serial.println("[Open-Meteo] Server response:");
            Serial.println(errorBody);
        }

        http.end();
        return false;
    }

    // Read the HTTP response before parsing.
    String payload = http.getString();

    http.end();

    Serial.println("[Open-Meteo] HTTP response received.");
    Serial.printf(
        "[Open-Meteo] Response size: %u bytes\n",
        static_cast<unsigned int>(payload.length())
    );

    JsonDocument doc;

    DeserializationError error =
        deserializeJson(doc, payload);

    if (error) {
        Serial.print("[Open-Meteo] JSON parsing failed: ");
        Serial.println(error.c_str());

        Serial.println("[Open-Meteo] Received response:");
        Serial.println(payload);

        return false;
    }

    JsonObjectConst current = doc["current"];

    if (current.isNull()) {
        Serial.println("[Open-Meteo] Missing current data.");
        return false;
    }

    JsonVariantConst temperature =
        current["temperature_2m"];

    JsonVariantConst humidity =
        current["relative_humidity_2m"];

    JsonVariantConst windSpeed =
        current["wind_speed_10m"];

    JsonVariantConst weatherCode =
        current["weather_code"];

    if (temperature.isNull() ||
        humidity.isNull() ||
        windSpeed.isNull() ||
        weatherCode.isNull()) {

        Serial.println("[Open-Meteo] Required fields missing.");
        return false;
    }

    result.temperature = temperature.as<float>();
    result.humidity = humidity.as<float>();
    result.windSpeed = windSpeed.as<float>();
    result.weatherCode = weatherCode.as<int>();
    result.isValid = true;

    Serial.println("[Open-Meteo] Weather updated.");

    return true;
}

}