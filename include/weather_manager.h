#ifndef WEATHER_MANAGER_H
#define WEATHER_MANAGER_H

#include <Arduino.h>

extern float currentWeatherTemperature;
extern float currentWeatherHumidity;

extern String currentCity;
extern float currentLatitude;
extern float currentLongitude;

bool fetchLocationFromIP();
void fetchWeatherData();
void handleWeatherLoop();

#endif