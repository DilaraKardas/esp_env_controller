#ifndef OPEN_METEO_H
#define OPEN_METEO_H

#include "weather_provider.h"

namespace WeatherProviders {

    bool fetchOpenMeteo(
        const WeatherLocation& location,
        WeatherData& result
    );

}

#endif
