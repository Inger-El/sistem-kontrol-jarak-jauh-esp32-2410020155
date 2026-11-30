/*
 * ============================================================
 * CHALLENGE: Sistem Kontrol Jarak Jauh - LEVEL 1 (DASAR)
 * ============================================================
 * Mahasiswa : Elma Najaratun Nisa
 * NPM       : 2410020155
 * Board     : ESP32 DevKit C V4 (Wokwi)
 * Broker    : broker.emqx.io : 1883
 * ============================================================
 */

#include <WiFi.h>
#include <PubSubClient.h>
#include <DHT.h>

// ----- Konfigurasi WiFi -----
const char* WIFI_SSID     = "Wokwi-GUEST";
const char* WIFI_PASSWORD = "";

// ----- Konfigurasi MQTT -----
const char* MQTT_BROKER    = "broker.emqx.io";
const int   MQTT_PORT      = 1883;
const char* MQTT_CLIENT_ID = "ESP32_Elma_2410020155_L1A7";

// ----- Topik MQTT -----
const char* TOPIC_SUHU       = "iot/2410020155/sensor/suhu";
const char* TOPIC_LED_CMD    = "iot/2410020155/aktuator/led";
const char* TOPIC_LED_STATUS = "iot/2410020155/status/led";

// ----- Pin Hardware -----
#define PIN_DHT   4
#define PIN_LED   2
#define DHT_TYPE  DHT22

// ----- Objek -----
DHT          dht(PIN_DHT, DHT_TYPE);
WiFiClient   wifiClient;
PubSubClient mqttClient(wifiClient);

// ----- Non-blocking timing -----
unsigned long lastSensorRead = 0;
const unsigned long SENSOR_INTERVAL = 5000;

// ----- State -----
bool ledState = false;

// ============================================================
// MQTT Callback
// ============================================================
void mqttCallback(char* topic, byte* payload, unsigned int length) {
  String message = "";
  for (unsigned int i = 0; i < length; i++) message += (char)payload[i];
  message.trim();

  Serial.println("--------------------------------------------------");
  Serial.print("[MQTT IN] Topik  : "); Serial.println(topic);
  Serial.print("[MQTT IN] Payload: "); Serial.println(message);

  if (String(topic) == TOPIC_LED_CMD) {
    if (message == "ON") {
      digitalWrite(PIN_LED, HIGH);
      ledState = true;
      Serial.println("[AKSI] LED ON");
    } else if (message == "OFF") {
      digitalWrite(PIN_LED, LOW);
      ledState = false;
      Serial.println("[AKSI] LED OFF");
    }
    String s = ledState ? "ON" : "OFF";
    mqttClient.publish(TOPIC_LED_STATUS, s.c_str(), true);
    Serial.print("[MQTT OUT] "); Serial.print(TOPIC_LED_STATUS);
    Serial.print(" -> "); Serial.println(s);
  }
  Serial.println("--------------------------------------------------");
}

// ============================================================
// Koneksi WiFi  — tanpa restart, biarkan loop sampai konek
// ============================================================
void connectWiFi() {
  Serial.print("\n[WiFi] Menghubungkan ke Wokwi-GUEST ");
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD, 6);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println();
  Serial.println("[WiFi] Terhubung!");
  Serial.print("[WiFi] IP: "); Serial.println(WiFi.localIP());
}

// ============================================================
// Koneksi MQTT
// ============================================================
void connectMQTT() {
  while (!mqttClient.connected()) {
    Serial.print("[MQTT] Menghubungkan ke broker.emqx.io:1883 ... ");
    if (mqttClient.connect(MQTT_CLIENT_ID)) {
      Serial.println("Terhubung!");
      mqttClient.subscribe(TOPIC_LED_CMD);
      Serial.print("[MQTT] Subscribe: "); Serial.println(TOPIC_LED_CMD);
    } else {
      Serial.print("Gagal (rc="); Serial.print(mqttClient.state());
      Serial.println("). Coba lagi 3 detik...");
      delay(3000);
    }
  }
}

// ============================================================
// Publish Suhu
// ============================================================
void publishSuhu() {
  float suhu = dht.readTemperature();
  if (isnan(suhu)) {
    Serial.println("[SENSOR] Gagal baca DHT22!");
    return;
  }
  char buf[16];
  dtostrf(suhu, 5, 1, buf);
  mqttClient.publish(TOPIC_SUHU, buf);
  Serial.println("==================================================");
  Serial.print("[SENSOR] Suhu: "); Serial.print(suhu); Serial.println(" C");
  Serial.print("[MQTT OUT] "); Serial.print(TOPIC_SUHU); Serial.print(" -> "); Serial.println(buf);
  Serial.println("==================================================");
}

// ============================================================
// SETUP
// ============================================================
void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println("\n========================================");
  Serial.println("  CHALLENGE IoT - Level 1 DASAR");
  Serial.println("  Mahasiswa : Elma Najaratun Nisa");
  Serial.println("  NPM       : 2410020155");
  Serial.println("========================================");

  pinMode(PIN_LED, OUTPUT);
  digitalWrite(PIN_LED, LOW);
  Serial.println("[INIT] LED GPIO2 siap.");

  dht.begin();
  delay(2000); // DHT22 butuh ~2 detik warm-up sebelum bisa dibaca
  Serial.println("[INIT] DHT22 GPIO4 siap.");

  connectWiFi();

  mqttClient.setServer(MQTT_BROKER, MQTT_PORT);
  mqttClient.setKeepAlive(60);
  mqttClient.setCallback(mqttCallback);
  connectMQTT();

  lastSensorRead = millis(); // Mulai hitung 5 detik SETELAH setup selesai
  Serial.println("[SISTEM] Siap!\n");
}

// ============================================================
// LOOP
// ============================================================
void loop() {
  if (!mqttClient.connected()) {
    Serial.println("[MQTT] Reconnect...");
    connectMQTT();
  }
  mqttClient.loop();

  unsigned long now = millis();
  if (now - lastSensorRead >= SENSOR_INTERVAL) {
    lastSensorRead = now;
    publishSuhu();
  }
}
