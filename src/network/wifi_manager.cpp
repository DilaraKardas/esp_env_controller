#include "wifi_manager.h"
#include "config.h"
#include <WiFi.h>
#include <Preferences.h>

static Preferences preferences;

String apSSID = "";

String pendingSSID = "";
String pendingPassword = "";
bool connectionInProgress = false;
unsigned long connectionStartTime = 0;
static bool ntpConfigured = false;

// AP'nin MAC adresinin son 4 hanesinden ağ adını üretir.
// WiFi.mode() çağrıldıktan SONRA kullanılmalı.
static void buildApSsid() {
    uint8_t mac[6];
    WiFi.macAddress(mac);   // çipin asıl (fabrika) MAC adresi
    char suffix[7];
    snprintf(suffix, sizeof(suffix), "%02X%02X%02X", mac[3], mac[4], mac[5]);
    apSSID = String("smart_home_") + suffix;
}

void initializeWiFi() {
    WiFi.mode(WIFI_AP_STA);
    buildApSsid();

    bool apStarted = WiFi.softAP(apSSID.c_str(), apPassword);

    if (apStarted) {
        Serial.println("Access Point started.");
        Serial.print("AP SSID: ");
        Serial.println(apSSID);
        Serial.print("AP IP: ");
        Serial.println(WiFi.softAPIP());
        Serial.print("AP MAC: ");
        Serial.println(WiFi.softAPmacAddress());
    } else {
        Serial.println("Access Point failed!");
    }

    preferences.begin("wifi", false);
    String savedSSID = preferences.getString("ssid", "");
    String savedPassword = preferences.getString("password", "");

    if (savedSSID.length() > 0) {
        Serial.println("Saved WiFi credentials found.");
        pendingSSID = savedSSID;
        pendingPassword = savedPassword;
        WiFi.begin(pendingSSID.c_str(), pendingPassword.c_str());
    }
}

void handleWiFiLoop() {
    // NTP sencronization
    if (WiFi.status() == WL_CONNECTED && !ntpConfigured) {
        configTzTime("TRT-3", "pool.ntp.org", "time.nist.gov");
        ntpConfigured = true;
        Serial.println("NTP synchronization started.");
    }

    // save the process if connection success
    if (connectionInProgress && WiFi.status() == WL_CONNECTED) {
        connectionInProgress = false;
        Serial.println("\nWiFi connected successfully!");
        Serial.print("IP Address: ");
        Serial.println(WiFi.localIP());

        preferences.putString("ssid", pendingSSID);
        preferences.putString("password", pendingPassword);
        Serial.println("Credentials saved!");
    }

    // time expire controller
    if (connectionInProgress && millis() - connectionStartTime > CONNECTION_TIMEOUT) {
        connectionInProgress = false;
        Serial.println("\nERROR: WiFi connection timeout!");
        Serial.print("WiFi status code: ");
        Serial.println(WiFi.status());
    }
}

bool isWiFiConfigured() {
    return pendingSSID.length() > 0;
}

void startWiFiSetupMode() {
    Serial.println("\n[WIFI SETUP] Kayitli ag silindi, kurulum moduna geciliyor...");

    // Kayıtlı bilgileri sil
    preferences.clear();

    pendingSSID = "";
    pendingPassword = "";
    connectionInProgress = false;
    ntpConfigured = false;

    // Mevcut ağdan kop, sonra AP'yi temiz şekilde yeniden başlat
    WiFi.disconnect(true, true);
    delay(100);
    WiFi.mode(WIFI_AP_STA);
    WiFi.softAP(apSSID.c_str(), apPassword);

    Serial.print("AP IP: ");
    Serial.println(WiFi.softAPIP());
}