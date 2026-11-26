#include "device_manager.h"
#include <Arduino.h>

// ===================== ID - İSİM EŞLEŞMESİ =====================
// Yeni oda eklemek için sadece buraya bir satır ekle.
// - id   : benzersiz olmalı, sonradan değiştirme (backend bunu kullanır)
// - name : ekranda görünür, en fazla ~10 karakter (kart küçük)
static LightDevice lights[] = {
    { 1, "Living",  false },
    { 2, "Bedroom", false },
    // { 3, "Kitchen", false },
    // { 4, "Hall",    false },
};

static const int lightCount = sizeof(lights) / sizeof(lights[0]);
static_assert(sizeof(lights) / sizeof(lights[0]) <= MAX_LIGHTS,
              "En fazla 8 isik tanimlanabilir");

int getLightCount() {
    return lightCount;
}

const LightDevice* getLightByIndex(int index) {
    if (index < 0 || index >= lightCount) return nullptr;
    return &lights[index];
}

// ===================== BACKEND (şimdilik boş) =====================
// Gerçek donanım komutu buraya gelecek. id'ye göre ayrım yapılır, örnek:
//   switch (l.id) {
//       case 1: digitalWrite(RELAY_PIN_1, on ? HIGH : LOW); break;
//       case 2: digitalWrite(RELAY_PIN_2, on ? HIGH : LOW); break;
//   }
static void sendLightCommand(const LightDevice& l, bool on) {
    Serial.printf("[CHECK] Light id=%u (%s) -> %s (backend empty)\n",
                  l.id, l.name, on ? "ON" : "OFF");
}

static LightDevice* findLightById(uint8_t id) {
    for (int i = 0; i < lightCount; i++) {
        if (lights[i].id == id) return &lights[i];
    }
    return nullptr;
}

bool lightSetStateById(uint8_t id, bool on) {
    LightDevice* l = findLightById(id);
    if (!l) {
        Serial.printf("[CHECK] Light id=%u not found\n", id);
        return false;
    }
    sendLightCommand(*l, on);
    l->isOn = on;
    return true;
}

bool lightToggleById(uint8_t id) {
    LightDevice* l = findLightById(id);
    if (!l) return false;
    return lightSetStateById(id, !l->isOn);
}

void connectNewDevice() {
    // TODO: Cihaz keşfi / eşleştirme kodu buraya gelecek.
    Serial.println("[CHECK] Connect New Device pressed (backend empty)");
}