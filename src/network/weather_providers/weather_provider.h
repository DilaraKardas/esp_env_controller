
#ifndef WEATHER_PROVIDER_H
#define WEATHER_PROVIDER_H

#include <Arduino.h>

// Available weather providers
enum class WeatherProvider : uint8_t {
    OPEN_METEO = 0,
    OPEN_WEATHER = 1,
    MGM = 2
};

// Location information shared by all providers
struct WeatherLocation {
    String city;
    float latitude;
    float longitude;
};

// Normalized weather data
struct WeatherData {
    float temperature = NAN;
    float humidity = NAN;
    float windSpeed = NAN;

    int weatherCode = -1;

    bool isValid = false;
};

#endif
