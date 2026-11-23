#include "weather_manager.h"
#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <WiFiClientSecure.h>

float currentWeatherTemperature = 0.0f;
float currentWeatherHumidity = 0.0f;

String currentCity = "Bursa";
float currentLatitude = 40.1828f;
float currentLongitude = 29.0665f;

//weather update settings
const unsigned long WEATHER_UPDATE_INTERVAL = 600000; // 10 minutes
const unsigned long LOCATION_RETRY_INTERVAL = 60000;   // 1 minute

static bool locationResolved = false;
static bool weatherAttempted = false;

static unsigned long lastLocationAttempt = 0;
static unsigned long lastWeatherAttempt = 0;

bool fetchLocationFromIP(){
    if (WiFi.status() != WL_CONNECTED) {
        Serial.println("WiFi is not connected. Cannot fetch location data.");
        return false;
    }
    HTTPClient http;
    http.begin("http://ip-api.com/json/");
    int httpResponseCode = http.GET();

    if (httpResponseCode == HTTP_CODE_OK ) {
        String payload = http.getString();
        JsonDocument doc;
        DeserializationError error = deserializeJson(doc, payload);

        if (!error && doc["status"] == "success") {
            currentLatitude = doc["lat"];
            currentLongitude = doc["lon"];
            
            Serial.print("Dynamic Position taken -> Latitude: ");
            Serial.print(currentLatitude);
            Serial.print(", Longitude: ");
            Serial.println(currentLongitude);
            http.end();
            return true;
        } else {
            Serial.println("Location data JSON parse error!!");
        }
    } else {
        Serial.print("Location HTTP error code: ");
        Serial.println(httpResponseCode);
    }

    http.end();
    return false;
}


void fetchWeatherData() {
    if (WiFi.status() != WL_CONNECTED) {
        Serial.println("WiFi is not connected. Cannot fetch weather data.");
        return;
    }

    HTTPClient http;

    String url = "http://api.open-meteo.com/v1/forecast?latitude=" +
                 String(currentLatitude, 4) +
                 "&longitude=" + String(currentLongitude, 4) +
                 "&current=temperature_2m,relative_humidity_2m";

    Serial.println("Fetching weather data...");
    Serial.println(url);

    http.begin(url);
    int httpResponseCode = http.GET();

    if (httpResponseCode == HTTP_CODE_OK) {

        String payload = http.getString();

        JsonDocument doc;
        DeserializationError error = deserializeJson(doc, payload);

        if (!error) {

            JsonVariantConst temperature =
                doc["current"]["temperature_2m"];

            JsonVariantConst humidity =
                doc["current"]["relative_humidity_2m"];

            if (!temperature.isNull() && !humidity.isNull()) {

                currentWeatherTemperature = temperature.as<float>();
                currentWeatherHumidity = humidity.as<float>();

                Serial.println("Weather data updated successfully.");

                Serial.print("Temperature: ");
                Serial.print(currentWeatherTemperature);
                Serial.println(" °C");

                Serial.print("Humidity: ");
                Serial.print(currentWeatherHumidity);
                Serial.println(" %");

            } else {
                Serial.println("Weather data fields are missing!");
            }

        } else {
            Serial.println("Weather data JSON parse error!");
        }

    } else {
        Serial.print("Weather HTTP error code: ");
        Serial.println(httpResponseCode);
    }

    http.end();
}

void handleWeatherLoop() {

    if (WiFi.status() != WL_CONNECTED) {
        return;
    }

    unsigned long currentMillis = millis();

    if (!locationResolved &&
        (lastLocationAttempt == 0 ||
         currentMillis - lastLocationAttempt >= LOCATION_RETRY_INTERVAL)) {

        lastLocationAttempt = currentMillis;

        Serial.println("Attempting to detect location...");

        if (fetchLocationFromIP()) {
            locationResolved = true;

            Serial.println("Location detected successfully.");

            weatherAttempted = false;

        } else {
            Serial.println("Location detection failed.");
            Serial.println("Last known coordinates will be used.");
        }
    }

    // Update weather periodically
    if (!weatherAttempted ||
        currentMillis - lastWeatherAttempt >= WEATHER_UPDATE_INTERVAL) {

        lastWeatherAttempt = currentMillis;
        weatherAttempted = true;

        fetchWeatherData();
    }
}

