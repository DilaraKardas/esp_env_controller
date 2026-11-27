#include "weather_manager.h"
#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <WiFiClientSecure.h>
#include <Preferences.h>
#include <math.h>

#include "weather_providers/open_meteo.h"
#include "weather_providers/open_weather.h"

//shared weather data
float currentWeatherTemperature = 0.0f;
float currentWeatherHumidity = 0.0f;

String currentCity = "Bursa";
float currentLatitude = 40.1828f;
float currentLongitude = 29.0665f;

WeatherData currentWeatherData;


//weather settings
const unsigned long WEATHER_UPDATE_INTERVAL = 600000; // 10 minutes
static const unsigned long RETRY_INTERVAL = 60000;           
const unsigned long LOCATION_RETRY_INTERVAL = 60000;   // 1 minute

static WeatherProvider currentProvider = WeatherProvider::OPEN_METEO;

static bool locationResolved = false;
static bool weatherAttempted = false;
static bool weatherDataAvailable = false;

static unsigned long lastLocationAttempt = 0;
static unsigned long lastWeatherAttempt = 0;

static LocationMode currentLocationMode = LocationMode::AUTO;

//provider settings


void initializeWeatherManager() {

    Preferences preferences;

    if (!preferences.begin("weather", false)) {
        Serial.println("[Weather] Preferences initialization failed.");
        return;
    }

    // Load saved weather provider.
uint8_t storedProvider =
    preferences.getUChar("provider", 0);

if (storedProvider <=
    static_cast<uint8_t>(WeatherProvider::OPEN_WEATHER)) {

    currentProvider =
        static_cast<WeatherProvider>(storedProvider);

} else {

    currentProvider = WeatherProvider::OPEN_METEO;

    Serial.println(
        "[Weather] Invalid provider. Using Open-Meteo."
    );
}

    // Load location mode.
    uint8_t storedMode =
        preferences.getUChar("location_mode", 0);

    if (storedMode <= 1) {
        currentLocationMode =
            static_cast<LocationMode>(storedMode);
    } else {
        currentLocationMode = LocationMode::AUTO;
    }

    // Load manually selected location.
    if (currentLocationMode == LocationMode::MANUAL) {

        String savedCity =
            preferences.getString("city", "Bursa");

        float savedLatitude =
            preferences.getFloat("latitude", 40.1828f);

        float savedLongitude =
            preferences.getFloat("longitude", 29.0665f);

        if (savedCity.length() > 0 &&
            isfinite(savedLatitude) &&
            isfinite(savedLongitude) &&
            savedLatitude >= -90.0f &&
            savedLatitude <= 90.0f &&
            savedLongitude >= -180.0f &&
            savedLongitude <= 180.0f) {

            currentCity = savedCity;
            currentLatitude = savedLatitude;
            currentLongitude = savedLongitude;

            locationResolved = true;

            Serial.println("[Weather] Manual location loaded.");

        } else {

            currentLocationMode = LocationMode::AUTO;
            Serial.println("[Weather] Invalid saved location. Using AUTO mode.");
        }
    }

    preferences.end();

    Serial.println("[Weather] Manager initialized.");

    if (currentProvider == WeatherProvider::OPEN_METEO) {
        Serial.println("[Weather] Active provider: Open-Meteo");
    } else {
        Serial.println("[Weather] Active provider: OpenWeather");
    }

    if (currentLocationMode == LocationMode::AUTO) {
        Serial.println("[Weather] Location mode: AUTO");
    } else {
        Serial.println("[Weather] Location mode: MANUAL");
        Serial.printf("[Weather] City: %s\n", currentCity.c_str());
    }
}


LocationMode getLocationMode() {
    return currentLocationMode;
}


bool setWeatherLocation(
    const String& city,
    float latitude,
    float longitude
) {

    if (city.length() == 0 ||
        !isfinite(latitude) ||
        !isfinite(longitude) ||
        latitude < -90.0f ||
        latitude > 90.0f ||
        longitude < -180.0f ||
        longitude > 180.0f) {

        Serial.println("[Weather] Invalid location data.");
        return false;
    }

    Preferences preferences;

    if (!preferences.begin("weather", false)) {
        Serial.println("[Weather] Cannot save location.");
        return false;
    }

    preferences.putUChar(
        "location_mode",
        static_cast<uint8_t>(LocationMode::MANUAL)
    );

    preferences.putString("city", city);
    preferences.putFloat("latitude", latitude);
    preferences.putFloat("longitude", longitude);

    preferences.end();

    currentCity = city;
    currentLatitude = latitude;
    currentLongitude = longitude;

    currentLocationMode = LocationMode::MANUAL;
    locationResolved = true;

    // Force an immediate weather update.
    weatherAttempted = false;
    weatherDataAvailable = false;

    Serial.println("[Weather] Manual location saved.");
    Serial.printf("[Weather] City: %s\n", currentCity.c_str());

    return true;
}


bool setLocationMode(LocationMode mode) {

    Preferences preferences;

    if (!preferences.begin("weather", false)) {
        Serial.println("[Weather] Cannot save location mode.");
        return false;
    }

    preferences.putUChar(
        "location_mode",
        static_cast<uint8_t>(mode)
    );

    preferences.end();

    currentLocationMode = mode;

    locationResolved = (mode == LocationMode::MANUAL);

    weatherAttempted = false;
    weatherDataAvailable = false;

    if (mode == LocationMode::AUTO) {
        lastLocationAttempt = 0;
        Serial.println("[Weather] Location mode changed to AUTO.");
    } else {
        Serial.println("[Weather] Location mode changed to MANUAL.");
    }

    return true;
}


WeatherProvider getWeatherProvider() {
    return currentProvider;
}

bool setWeatherProvider(WeatherProvider provider) {

    // Validate the requested provider.
    if (provider != WeatherProvider::OPEN_METEO &&
        provider != WeatherProvider::OPEN_WEATHER) {

        Serial.println("[Weather] Invalid provider.");
        return false;
    }

    Preferences preferences;

    if (!preferences.begin("weather", false)) {
        Serial.println("[Weather] Cannot open Preferences.");
        return false;
    }

    size_t savedBytes = preferences.putUChar(
        "provider",
        static_cast<uint8_t>(provider)
    );

    preferences.end();

    if (savedBytes == 0) {
        Serial.println("[Weather] Provider could not be saved.");
        return false;
    }

    currentProvider = provider;

    // Request fresh data from the newly selected provider.
    weatherAttempted = false;
    weatherDataAvailable = false;

    if (provider == WeatherProvider::OPEN_METEO) {
        Serial.println("[Weather] Provider changed to Open-Meteo.");
    } else {
        Serial.println("[Weather] Provider changed to OpenWeather.");
    }

    return true;
}
bool isOpenWeatherApiKeyConfigured() {
    String apiKey = WeatherProviders::getOpenWeatherApiKey();

    return !apiKey.isEmpty();
}

bool saveOpenWeatherApiKey(const String& apiKey) {
    return WeatherProviders::setOpenWeatherApiKey(apiKey);
}

// LOCATION DETECTION
bool fetchLocationFromIP() {

    if (WiFi.status() != WL_CONNECTED) {
        Serial.println("[Weather] WiFi is not connected.");
        return false;
    }

    HTTPClient http;

    String url =
        "http://ip-api.com/json/?fields=status,city,lat,lon";

    if (!http.begin(url)) {
        Serial.println("[Weather] Location HTTP initialization failed.");
        return false;
    }

    http.setTimeout(10000);

    int responseCode = http.GET();

    if (responseCode != HTTP_CODE_OK) {

        Serial.printf(
            "[Weather] Location HTTP error: %d\n",
            responseCode
        );

        http.end();
        return false;
    }

    JsonDocument doc;

    DeserializationError error =
        deserializeJson(doc, http.getStream());

    http.end();

    if (error) {
        Serial.println("[Weather] Location JSON parsing failed.");
        return false;
    }

    if (doc["status"] != "success") {
        Serial.println("[Weather] Location service returned an error.");
        return false;
    }

    JsonVariantConst latitude = doc["lat"];
    JsonVariantConst longitude = doc["lon"];

    if (latitude.isNull() || longitude.isNull()) {
        Serial.println("[Weather] Location coordinates are missing.");
        return false;
    }

    Serial.println("[Weather] Raw IP location response:");
    serializeJson(doc, Serial);
    Serial.println();

    currentLatitude = latitude.as<float>();
    currentLongitude = longitude.as<float>();

    if (!doc["city"].isNull()) {

        String detectedCity = doc["city"].as<String>();

        if (detectedCity.length() > 0) {
            currentCity = detectedCity;
        }
    }

    Serial.println("[Weather] Location detected.");

    Serial.print("City: ");
    Serial.println(currentCity);

    Serial.print("Latitude: ");
    Serial.println(currentLatitude, 4);

    Serial.print("Longitude: ");
    Serial.println(currentLongitude, 4);

    return true;
}

// weather fetching
void fetchWeatherData() {

    if (WiFi.status() != WL_CONNECTED) {
        Serial.println("[Weather] WiFi is not connected.");
        return;
    }

    WeatherLocation location;

    location.city = currentCity;
    location.latitude = currentLatitude;
    location.longitude = currentLongitude;

    WeatherData newWeatherData;

    bool success = false;

    switch (currentProvider) {

    case WeatherProvider::OPEN_METEO:

        success = WeatherProviders::fetchOpenMeteo(
            location,
            newWeatherData
        );

        break;

    case WeatherProvider::OPEN_WEATHER:

        success = WeatherProviders::fetchOpenWeather(
            location,
            newWeatherData
        );

        break;

    default:

        Serial.println("[Weather] Invalid provider.");
        break;
}

    if (!success || !newWeatherData.isValid) {

        Serial.println("[Weather] Update failed.");

        // Preserve the last successful weather data.
        return;
    }

    // Update shared data only after a successful response.
    currentWeatherData = newWeatherData;

    currentWeatherTemperature =
        currentWeatherData.temperature;

    currentWeatherHumidity =
        currentWeatherData.humidity;

    weatherDataAvailable = true;

    Serial.println("[Weather] Shared weather data updated.");

    Serial.printf(
        "Temperature: %.1f C\n",
        currentWeatherTemperature
    );

    Serial.printf(
        "Humidity: %.1f %%\n",
        currentWeatherHumidity
    );

    Serial.printf(
        "Wind speed: %.1f km/h\n",
        currentWeatherData.windSpeed
    );
}
// periodic weather loop
void handleWeatherLoop() {

    if (WiFi.status() != WL_CONNECTED) {
        return;
    }

    unsigned long currentMillis = millis();

    // Retry automatic location detection periodically.
    if (currentLocationMode == LocationMode::AUTO &&
    !locationResolved &&
    (lastLocationAttempt == 0 ||
     currentMillis - lastLocationAttempt >=
     LOCATION_RETRY_INTERVAL)) {

        lastLocationAttempt = currentMillis;

        Serial.println("[Weather] Detecting location...");

        if (fetchLocationFromIP()) {

            locationResolved = true;

            Serial.println("[Weather] Location detection successful.");

            // Fetch weather immediately with the new coordinates.
            weatherAttempted = false;

        } else {

            Serial.println(
                "[Weather] Using last known coordinates."
            );
        }
    }

    unsigned long updateInterval =
        weatherDataAvailable
            ? WEATHER_UPDATE_INTERVAL
            : RETRY_INTERVAL;

    if (!weatherAttempted ||
        currentMillis - lastWeatherAttempt >= updateInterval) {

        lastWeatherAttempt = currentMillis;
        weatherAttempted = true;

        fetchWeatherData();
    }
}