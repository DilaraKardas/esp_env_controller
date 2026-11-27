#ifndef OPEN_WEATHER_H
#define OPEN_WEATHER_H

#include "weather_provider.h"

namespace WeatherProviders {

    // API key management
    bool setOpenWeatherApiKey(const String& apiKey);
    String getOpenWeatherApiKey();
    bool hasOpenWeatherApiKey();

    // Fetch current weather data
    bool fetchOpenWeather(
        const WeatherLocation& location,
        WeatherData& result
    );

}

#endif
