/*
 * Smart Garden - Irigasi Otomatis (Kelompok 2)
 * Pemrograman Internet of Things (SIF1502)
 *
 * Perangkat : ESP32 (Wokwi)
 * Sensor    : Kelembaban tanah (potensiometer di GPIO34), DHT22 (GPIO15)
 * Aktuator  : Relay pompa (GPIO26), Relay lampu grow light (GPIO27)
 * Protokol  : MQTT (PubSubClient) -> Node-RED
 *
 * Topik MQTT (sesuai Tabel 2.3 laporan):
 *   PUBLISH   iot/kelompok2/sensor/kelembaban   {"nilai":35.2,"satuan":"%"}
 *   PUBLISH   iot/kelompok2/sensor/suhu         {"nilai":29.4,"satuan":"C"}
 *   PUBLISH   iot/kelompok2/status/pompa        ON / OFF (retained)
 *   PUBLISH   iot/kelompok2/status/lampu        ON / OFF (retained)
 *   PUBLISH   iot/kelompok2/status/perangkat    ONLINE / SENSOR_ERROR (LWT: OFFLINE)
 *   SUBSCRIBE iot/kelompok2/aktuator/pompa      ON / OFF
 *   SUBSCRIBE iot/kelompok2/aktuator/lampu      ON / OFF
 */

#include <WiFi.h>
#include <PubSubClient.h>
#include "DHT.h"

// ====================== KONFIGURASI ======================
const char* WIFI_SSID = "Wokwi-GUEST";
const char* WIFI_PASS = "";

// Wokwi (versi gratis) tidak bisa menjangkau localhost, jadi pakai broker publik.
// Node-RED HARUS memakai broker yang sama. Ganti ke broker lain jika perlu.
const char*    MQTT_HOST = "broker.hivemq.com";
const uint16_t MQTT_PORT = 1883;
const char*    MQTT_USER = nullptr;   // isi jika broker memakai autentikasi
const char*    MQTT_PASS = nullptr;

#define BASE "iot/kelompok2/"
#define T_KELEMBABAN  BASE "sensor/kelembaban"
#define T_SUHU        BASE "sensor/suhu"
#define T_CMD_POMPA   BASE "aktuator/pompa"
#define T_CMD_LAMPU   BASE "aktuator/lampu"
#define T_ST_POMPA    BASE "status/pompa"
#define T_ST_LAMPU    BASE "status/lampu"
#define T_ST_PERANGKAT BASE "status/perangkat"

// ====================== PIN ======================
#define PIN_SOIL         34   // potensiometer (simulasi sensor kelembaban tanah)
#define PIN_DHT          15
#define PIN_RELAY_POMPA  26
#define PIN_RELAY_LAMPU  27
#define DHTTYPE          DHT22

// Level logika yang MENYALAKAN relay. Ubah ke LOW bila modul relay active-low.
#define RELAY_ON   HIGH
#define RELAY_OFF  LOW

// Kalibrasi sensor kelembaban (nilai ADC 0-4095).
// Potensiometer Wokwi: putar kanan = makin basah.
// Sensor asli biasanya kebalikannya, mis. SOIL_RAW_DRY=3200 dan SOIL_RAW_WET=1400.
const int SOIL_RAW_DRY = 0;
const int SOIL_RAW_WET = 4095;

const unsigned long INTERVAL_SENSOR_MS = 5000;   // F-01: baca & kirim tiap 5 detik
const unsigned long INTERVAL_RECONNECT_MS = 5000; // reconnect otomatis tiap 5 detik

// ====================== OBJEK ======================
WiFiClient espClient;
PubSubClient mqtt(espClient);
DHT dht(PIN_DHT, DHTTYPE);

bool pompaOn = false;
bool lampuOn = false;
bool sensorError = false;
unsigned long lastSensor = 0;
unsigned long lastReconnect = 0;
String clientId;

// ====================== FUNGSI BANTU ======================
void publishStatusAktuator() {
  mqtt.publish(T_ST_POMPA, pompaOn ? "ON" : "OFF", true);
  mqtt.publish(T_ST_LAMPU, lampuOn ? "ON" : "OFF", true);
}

void setPompa(bool on) {
  pompaOn = on;
  digitalWrite(PIN_RELAY_POMPA, on ? RELAY_ON : RELAY_OFF);
  mqtt.publish(T_ST_POMPA, on ? "ON" : "OFF", true);
  Serial.printf("[AKTUATOR] Pompa  -> %s\n", on ? "ON" : "OFF");
}

void setLampu(bool on) {
  lampuOn = on;
  digitalWrite(PIN_RELAY_LAMPU, on ? RELAY_ON : RELAY_OFF);
  mqtt.publish(T_ST_LAMPU, on ? "ON" : "OFF", true);
  Serial.printf("[AKTUATOR] Lampu  -> %s\n", on ? "ON" : "OFF");
}

void onMessage(char* topic, byte* payload, unsigned int length) {
  String msg;
  for (unsigned int i = 0; i < length; i++) msg += (char)payload[i];
  msg.trim();
  msg.toUpperCase();
  Serial.printf("[MQTT] %s = %s\n", topic, msg.c_str());

  if (msg != "ON" && msg != "OFF") return;   // abaikan payload tak dikenal
  bool on = (msg == "ON");

  if (strcmp(topic, T_CMD_POMPA) == 0)      setPompa(on);
  else if (strcmp(topic, T_CMD_LAMPU) == 0) setLampu(on);
}

void connectWiFi() {
  Serial.print("Menghubungkan WiFi");
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS, 6);
  while (WiFi.status() != WL_CONNECTED) {
    delay(300);
    Serial.print(".");
  }
  Serial.println(" terhubung");
}

bool connectMqtt() {
  Serial.printf("Menghubungkan MQTT ke %s:%u ... ", MQTT_HOST, MQTT_PORT);
  // Last Will: bila perangkat mati mendadak, broker menerbitkan OFFLINE (retained)
  bool ok = mqtt.connect(clientId.c_str(), MQTT_USER, MQTT_PASS,
                         T_ST_PERANGKAT, 1, true, "OFFLINE");
  if (!ok) {
    Serial.printf("gagal (rc=%d)\n", mqtt.state());
    return false;
  }
  Serial.println("terhubung");
  mqtt.subscribe(T_CMD_POMPA, 1);
  mqtt.subscribe(T_CMD_LAMPU, 1);
  mqtt.publish(T_ST_PERANGKAT, sensorError ? "SENSOR_ERROR" : "ONLINE", true);
  publishStatusAktuator();
  return true;
}

void bacaDanKirimSensor() {
  // --- Kelembaban tanah ---
  int raw = analogRead(PIN_SOIL);
  float kelembaban = (float)(raw - SOIL_RAW_DRY) * 100.0f / (float)(SOIL_RAW_WET - SOIL_RAW_DRY);
  bool kelembabanValid = !(kelembaban < -5.0f || kelembaban > 105.0f);
  kelembaban = constrain(kelembaban, 0.0f, 100.0f);

  // --- Suhu udara ---
  float suhu = dht.readTemperature();
  bool suhuValid = !isnan(suhu);

  // Data tidak valid -> jangan kirim nilai korup, kirim status SENSOR_ERROR
  if (!kelembabanValid || !suhuValid) {
    if (!sensorError) {
      sensorError = true;
      mqtt.publish(T_ST_PERANGKAT, "SENSOR_ERROR", true);
    }
    Serial.println("[SENSOR] Pembacaan tidak valid -> SENSOR_ERROR");
    return;
  }

  if (sensorError) {   // sensor pulih
    sensorError = false;
    mqtt.publish(T_ST_PERANGKAT, "ONLINE", true);
  }

  char buf[64];
  snprintf(buf, sizeof(buf), "{\"nilai\":%.1f,\"satuan\":\"%%\"}", kelembaban);
  mqtt.publish(T_KELEMBABAN, buf);

  snprintf(buf, sizeof(buf), "{\"nilai\":%.1f,\"satuan\":\"C\"}", suhu);
  mqtt.publish(T_SUHU, buf);

  Serial.printf("[SENSOR] Kelembaban=%.1f%%  Suhu=%.1fC  Pompa=%s  Lampu=%s\n",
                kelembaban, suhu, pompaOn ? "ON" : "OFF", lampuOn ? "ON" : "OFF");
}

// ====================== SETUP & LOOP ======================
void setup() {
  Serial.begin(115200);

  // Relay dipastikan OFF saat boot (aman)
  pinMode(PIN_RELAY_POMPA, OUTPUT);
  pinMode(PIN_RELAY_LAMPU, OUTPUT);
  digitalWrite(PIN_RELAY_POMPA, RELAY_OFF);
  digitalWrite(PIN_RELAY_LAMPU, RELAY_OFF);

  analogReadResolution(12);
  dht.begin();

  clientId = "esp32-smartgarden-kel2-" + String((uint32_t)ESP.getEfuseMac(), HEX);

  connectWiFi();
  mqtt.setServer(MQTT_HOST, MQTT_PORT);
  mqtt.setCallback(onMessage);
  mqtt.setKeepAlive(15);
  lastReconnect = millis() - INTERVAL_RECONNECT_MS;   // langsung coba konek saat boot
}

void loop() {
  unsigned long now = millis();

  // Reconnect otomatis (non-blocking, tiap 5 detik)
  if (WiFi.status() != WL_CONNECTED) {
    if (now - lastReconnect >= INTERVAL_RECONNECT_MS) {
      lastReconnect = now;
      Serial.println("WiFi terputus, mencoba menyambung ulang...");
      WiFi.reconnect();
    }
    return;
  }

  if (!mqtt.connected()) {
    if (now - lastReconnect >= INTERVAL_RECONNECT_MS) {
      lastReconnect = now;
      connectMqtt();
    }
    return;
  }

  mqtt.loop();

  if (now - lastSensor >= INTERVAL_SENSOR_MS) {
    lastSensor = now;
    bacaDanKirimSensor();
  }
}
