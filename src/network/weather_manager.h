#ifndef WEATHER_MANAGER_H
#define WEATHER_MANAGER_H

#include <Arduino.h>
#include "weather_providers/weather_provider.h"

extern float currentWeatherTemperature;
extern float currentWeatherHumidity;

extern String currentCity;
extern float currentLatitude;
extern float currentLongitude;

extern WeatherData currentWeatherData;

enum class LocationMode : uint8_t {
    AUTO = 0,
    MANUAL = 1
};

LocationMode getLocationMode();

bool setLocationMode(LocationMode mode);

bool setWeatherLocation(
    const String& city,
    float latitude,
    float longitude
);

// Initialize provider settings from Preferences
void initializeWeatherManager();

// Provider selection
WeatherProvider getWeatherProvider();
bool setWeatherProvider(WeatherProvider provider);
bool isOpenWeatherApiKeyConfigured();
bool saveOpenWeatherApiKey(const String& apiKey);

// Location and weather operations
bool fetchLocationFromIP();
void fetchWeatherData();

// Periodic weather update
void handleWeatherLoop();

#endif