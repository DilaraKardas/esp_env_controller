#ifndef MGM_H
#define MGM_H

#include "weather_provider.h"

namespace WeatherProviders {

    bool fetchMGM(
        const WeatherLocation& location,
        WeatherData& result
    );

}

#endif
//