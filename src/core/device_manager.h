#pragma once
#include <Arduino.h>

static const int MAX_LIGHTS = 8;   // ekrana sığan en fazla kart (4 üst + 4 alt)

struct LightDevice {
    uint8_t     id;     // koda gömülü, benzersiz, değişmeyen kimlik
    const char* name;   // kullanıcının ekranda gördüğü isim
    bool        isOn;   // son bilinen durum
};

int getLightCount();
const LightDevice* getLightByIndex(int index);

// id ile kontrol. Bulunamazsa false döner.
bool lightSetStateById(uint8_t id, bool on);
bool lightToggleById(uint8_t id);

void connectNewDevice();