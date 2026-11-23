#include "sensor_manager.h"
#include <math.h>

extern float currentWeatherTemperature;
extern float currentWeatherHumidity;

void initializeSensors() {
    // İleride gerçek sensör (I2C / OneWire / SPI) init kodları buraya eklenecek.
}

bool readSensorTemperature(float& outTemp) {
    // sensör kodu gelecek
    outTemp = NAN;
    return false;
}

bool readSensorHumidity(float& outHum) {
    // sensör kodu gelecek
    outHum = NAN;
    return false;
}

float getEffectiveTemperature(bool& isFallback) {
    float sensorVal = NAN;
    if (readSensorTemperature(sensorVal) && !isnan(sensorVal)) {
        isFallback = false;
        return sensorVal;
    }
    isFallback = true;
    return currentWeatherTemperature;
}

float getEffectiveHumidity(bool& isFallback) {
    float sensorVal = NAN;
    if (readSensorHumidity(sensorVal) && !isnan(sensorVal)) {
        isFallback = false;
        return sensorVal;
    }
    isFallback = true;
    return currentWeatherHumidity;
}