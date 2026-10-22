#define BLYNK_TEMPLATE_ID "TMPL6DVWwdS5F"
#define BLYNK_TEMPLATE_NAME "WaterPump"
#include "secrets.h"  // BLYNK_AUTH_TOKEN, WIFI_SSID, WIFI_PASS, GOOGLE_SHEETS_URL

#include <ESP8266WiFi.h>
#include <NTPClient.h>
#include <WiFiUdp.h>
#include <BlynkSimpleEsp8266.h>
#include <ESP8266HTTPClient.h>
#include <WiFiClientSecure.h>

#define RELAY1 14  // Pompa Air 1 (Flushing)
#define RELAY2 12  // Pompa Air 2 (Draining)
#define TRIG 5     // Pin Trigger HC-SR04
#define ECHO 4     // Pin Echo HC-SR04

const char* ssid = WIFI_SSID;
const char* password = WIFI_PASS;
const char* googleSheetsUrl = GOOGLE_SHEETS_URL;

WiFiUDP ntpUDP;
NTPClient timeClient(ntpUDP, "pool.ntp.org", 25200, 60000);  // GMT+7 (Jakarta)

unsigned long previousMillis = 0;
bool flushingReady = false;
unsigned long flushingStart = 0;
bool drainingActive = false;
unsigned long drainingStartTime;

BlynkTimer timer;

void setup() {
    Serial.begin(115200);
    pinMode(RELAY1, OUTPUT);
    pinMode(RELAY2, OUTPUT);
    pinMode(TRIG, OUTPUT);
    pinMode(ECHO, INPUT);

    digitalWrite(RELAY1, HIGH); // Relay OFF by default
    digitalWrite(RELAY2, HIGH);

    WiFi.begin(ssid, password);
    Serial.print("Connecting to WiFi");
    while (WiFi.status() != WL_CONNECTED) {
        delay(500);
        Serial.print(".");
    }
    Serial.println("\nConnected to WiFi!");
    Serial.print("IP Address: ");
    Serial.println(WiFi.localIP());

    Blynk.config(BLYNK_AUTH_TOKEN);
    timeClient.begin();
    timer.setInterval(10000L, sendDataToGoogleSheets);
}

float getDistance() {
    digitalWrite(TRIG, LOW);
    delayMicroseconds(2);
    digitalWrite(TRIG, HIGH);
    delayMicroseconds(10);
    digitalWrite(TRIG, LOW);
    long duration = pulseIn(ECHO, HIGH);
    float distance = duration * 0.034 / 2;

    // Debugging sensor
    Serial.print("Jarak Air: ");
    Serial.print(distance);
    Serial.println(" cm");

    return distance ;  // Jika nilai 0, anggap ada kesalahan baca
}

void sendDataToGoogleSheets() {
    float distance = getDistance();
    Serial.print("Mengirim data ke Google Sheets: ");
    Serial.println(distance);

    if (WiFi.status() == WL_CONNECTED) {
        WiFiClientSecure client;
        client.setInsecure();
        HTTPClient http;
        String url = String(googleSheetsUrl) + "?jarak=" + String(distance);

        Serial.print("Mengakses URL: ");
        Serial.println(url);

        http.begin(client, url);
        int httpCode = http.GET();

        Serial.print("HTTP Response code: ");
        Serial.println(httpCode);

        if (httpCode == 200) {
            String payload = http.getString();
            Serial.print("Response dari server: ");
            Serial.println(payload);
        } else {
            Serial.println("Gagal mengirim data ke Google Sheets! Cek koneksi atau izin Google Apps Script.");
        }

        http.end();
    } else {
        Serial.println("WiFi tidak terhubung! Cek koneksi.");
    }

    Blynk.virtualWrite(V1, distance);
}

void checkAndFlushWater() {
    float distance = getDistance();
    if (distance > 10) {
        Serial.println("Flushing otomatis dimulai...");
        digitalWrite(RELAY1, LOW);

        unsigned long startTime = millis();
        while (getDistance() > 10) {
            Serial.print("Flushing... Jarak: ");
            Serial.println(getDistance());
            delay(5000);

            // Timeout agar tidak infinite loop
            if (millis() - startTime > 60000) {
                Serial.println("Flushing otomatis dihentikan karena timeout.");
                break;
            }
        }

        digitalWrite(RELAY1, HIGH);
        Serial.println("Flushing selesai");
    }
}

BLYNK_WRITE(V5) {  // Draining manual
    if (param.asInt() == 1) {
        Serial.println("Draining manual dimulai...");
        drainingStartTime = millis();

        unsigned long startTime = millis();
        while (getDistance() < 20) {
            digitalWrite(RELAY2, LOW);
            Serial.print("Draining... Jarak: ");
            Serial.println(getDistance());
            delay(5000);

            // Timeout agar tidak infinite loop
            if (millis() - startTime > 60000) {
                Serial.println("Draining dihentikan karena timeout.");
                break;
            }
        }

        digitalWrite(RELAY2, HIGH);
        Serial.println("Draining selesai");
    }
}

BLYNK_WRITE(V6) {  // Flushing manual
    if (param.asInt() == 1) {
        Serial.println("Flushing manual dimulai...");
        digitalWrite(RELAY1, LOW);

        unsigned long startTime = millis();
        while (getDistance() > 10) {
            Serial.print("Flushing... Jarak: ");
            Serial.println(getDistance());
            delay(5000);

            // Timeout agar tidak infinite loop
            if (millis() - startTime > 60000) {
                Serial.println("Flushing manual dihentikan karena timeout.");
                break;
            }
        }

        digitalWrite(RELAY1, HIGH);
        Serial.println("Flushing selesai");
    }
}

void loop() {
    Blynk.run();
    timer.run();
    checkAndFlushWater();
}