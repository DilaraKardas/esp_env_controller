#pragma once
#include <Arduino.h>

void initializeSensors();

bool readSensorTemperature(float& outTemp);
bool readSensorHumidity(float& outHum);

float getEffectiveTemperature(bool& isFallback);
float getEffectiveHumidity(bool& isFallback);