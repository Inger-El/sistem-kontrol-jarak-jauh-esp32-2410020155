/*
 * ============================================================
 * CHALLENGE: Sistem Kontrol Jarak Jauh - LEVEL 2 (MENENGAH)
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

const char* WIFI_SSID      = "Wokwi-GUEST";
const char* WIFI_PASSWORD  = "";
const char* MQTT_BROKER    = "broker.emqx.io";
const int   MQTT_PORT      = 1883;
const char* MQTT_CLIENT_ID = "ESP32_Elma_2410020155_L2B3";

const char* TOPIC_SUHU       = "iot/2410020155/sensor/suhu";
const char* TOPIC_LED_CMD    = "iot/2410020155/aktuator/led";
const char* TOPIC_LED_STATUS = "iot/2410020155/status/led";
const char* TOPIC_PWM_CMD    = "iot/2410020155/aktuator/pwm";
const char* TOPIC_ALARM_SUHU = "iot/2410020155/alarm/suhu";

#define PIN_DHT   4
#define PIN_LED   2
#define DHT_TYPE  DHT22

DHT          dht(PIN_DHT, DHT_TYPE);
WiFiClient   wifiClient;
PubSubClient mqttClient(wifiClient);

unsigned long lastSensorRead = 0;
const unsigned long SENSOR_INTERVAL = 5000;

bool ledOn     = false;
int  pwmValue  = 255;
bool alarmState = false;

// ============================================================
// setLED: ON/OFF visual di Wokwi, nilai PWM dicatat di Serial
void setLED(int val) {
  if (val > 0) {
    digitalWrite(PIN_LED, HIGH);
  } else {
    digitalWrite(PIN_LED, LOW);
  }
}

// ============================================================
void mqttCallback(char* topic, byte* payload, unsigned int length) {
  String msg = "";
  for (unsigned int i = 0; i < length; i++) msg += (char)payload[i];
  msg.trim();
  Serial.println("--------------------------------------------------");
  Serial.print("[MQTT IN] "); Serial.print(topic); Serial.print(" -> "); Serial.println(msg);

  if (String(topic) == TOPIC_LED_CMD) {
    if (msg == "ON")  {
      ledOn = true;
      if (pwmValue == 0) pwmValue = 255;
      setLED(pwmValue);
      Serial.println("[AKSI] LED ON PWM=" + String(pwmValue));
    }
    if (msg == "OFF") {
      ledOn = false;
      setLED(0);
      Serial.println("[AKSI] LED OFF");
    }
    String s = ledOn ? "ON" : "OFF";
    mqttClient.publish(TOPIC_LED_STATUS, s.c_str(), true);
    Serial.print("[MQTT OUT] "); Serial.print(TOPIC_LED_STATUS); Serial.print(" -> "); Serial.println(s);
  }
  else if (String(topic) == TOPIC_PWM_CMD) {
    int v = msg.toInt();
    if (v < 0) v = 0; if (v > 255) v = 255;
    pwmValue = v;
    if (pwmValue > 0) {
      ledOn = true;
      setLED(pwmValue);
      mqttClient.publish(TOPIC_LED_STATUS, "ON", true);
      Serial.println("[AKSI] LED ON PWM=" + String(pwmValue));
    } else {
      ledOn = false;
      setLED(0);
      mqttClient.publish(TOPIC_LED_STATUS, "OFF", true);
      Serial.println("[AKSI] LED OFF (PWM=0)");
    }
  }
  Serial.println("--------------------------------------------------");
}

// ============================================================
void connectWiFi() {
  Serial.print("\n[WiFi] Menghubungkan ke Wokwi-GUEST ");
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD, 6);
  while (WiFi.status() != WL_CONNECTED) { delay(500); Serial.print("."); }
  Serial.println();
  Serial.println("[WiFi] Terhubung!");
  Serial.print("[WiFi] IP: "); Serial.println(WiFi.localIP());
}

void connectMQTT() {
  while (!mqttClient.connected()) {
    Serial.print("[MQTT] Menghubungkan... ");
    if (mqttClient.connect(MQTT_CLIENT_ID)) {
      Serial.println("Terhubung!");
      mqttClient.subscribe(TOPIC_LED_CMD);
      mqttClient.subscribe(TOPIC_PWM_CMD);
      Serial.println("[MQTT] Subscribe: " + String(TOPIC_LED_CMD) + ", " + String(TOPIC_PWM_CMD));
    } else {
      Serial.print("Gagal rc="); Serial.print(mqttClient.state()); Serial.println(". Retry...");
      delay(3000);
    }
  }
}

// ============================================================
void publishSuhu() {
  float suhu = dht.readTemperature();
  if (isnan(suhu)) { Serial.println("[SENSOR] Gagal baca DHT22!"); return; }

  char buf[16]; dtostrf(suhu, 5, 1, buf);
  mqttClient.publish(TOPIC_SUHU, buf);
  Serial.println("==================================================");
  Serial.print("[SENSOR] Suhu: "); Serial.print(suhu); Serial.println(" C");
  Serial.print("[MQTT OUT] "); Serial.print(TOPIC_SUHU); Serial.print(" -> "); Serial.println(buf);

  // Alarm suhu — publish hanya saat status berubah
  if (suhu > 35.0) {
    if (!alarmState) {
      alarmState = true;
      char alarm[64]; snprintf(alarm, sizeof(alarm), "BAHAYA! Suhu %.1f C melebihi 35 C!", suhu);
      mqttClient.publish(TOPIC_ALARM_SUHU, alarm);
      Serial.print("[ALARM] "); Serial.println(alarm);
    }
  } else {
    if (alarmState) {
      alarmState = false;
      mqttClient.publish(TOPIC_ALARM_SUHU, "NORMAL: Suhu dalam batas aman.");
      Serial.println("[ALARM] Suhu normal kembali.");
    }
  }
  Serial.println("==================================================");
}

// ============================================================
void setup() {
  Serial.begin(115200); delay(500);
  Serial.println("\n========================================");
  Serial.println("  CHALLENGE IoT - Level 2 MENENGAH");
  Serial.println("  Mahasiswa : Elma Najaratun Nisa");
  Serial.println("  NPM       : 2410020155");
  Serial.println("========================================");

  dht.begin();
  delay(2000); // DHT22 butuh ~2 detik warm-up
  Serial.println("[INIT] DHT22 GPIO4 siap.");

  connectWiFi();

  pinMode(PIN_LED, OUTPUT);
  digitalWrite(PIN_LED, LOW);
  Serial.println("[INIT] LED GPIO2 siap.");

  mqttClient.setServer(MQTT_BROKER, MQTT_PORT);
  mqttClient.setKeepAlive(60);
  mqttClient.setCallback(mqttCallback);
  connectMQTT();
  lastSensorRead = millis(); // Mulai hitung 5 detik SETELAH setup selesai
  Serial.println("[SISTEM] Siap!\n");
}

void loop() {
  if (!mqttClient.connected()) { Serial.println("[MQTT] Reconnect..."); connectMQTT(); }
  mqttClient.loop();
  unsigned long now = millis();
  if (now - lastSensorRead >= SENSOR_INTERVAL) { lastSensorRead = now; publishSuhu(); }
}
