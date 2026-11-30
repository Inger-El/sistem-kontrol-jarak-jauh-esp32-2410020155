/*
 * ============================================================
 * CHALLENGE: Sistem Kontrol Jarak Jauh - LEVEL 3 (LANJUTAN)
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
#include <ESP32Servo.h>

const char* WIFI_SSID      = "Wokwi-GUEST";
const char* WIFI_PASSWORD  = "";
const char* MQTT_BROKER    = "broker.emqx.io";
const int   MQTT_PORT      = 1883;
const char* MQTT_CLIENT_ID = "ESP32_Elma_2410020155_L3C9";

// Topik Uplink
const char* TOPIC_SUHU          = "iot/2410020155/sensor/suhu";
const char* TOPIC_ALARM_SUHU    = "iot/2410020155/alarm/suhu";
const char* TOPIC_STATUS_LED    = "iot/2410020155/status/led";
const char* TOPIC_STATUS_BUZZER = "iot/2410020155/status/buzzer";
const char* TOPIC_STATUS_SERVO  = "iot/2410020155/status/servo";
const char* TOPIC_STATUS_MODE   = "iot/2410020155/status/mode";
// Topik Downlink
const char* TOPIC_LED_CMD    = "iot/2410020155/aktuator/led";
const char* TOPIC_PWM_CMD    = "iot/2410020155/aktuator/pwm";
const char* TOPIC_BUZZER_CMD = "iot/2410020155/aktuator/buzzer";
const char* TOPIC_SERVO_CMD  = "iot/2410020155/aktuator/servo";
const char* TOPIC_MODE_CMD   = "iot/2410020155/mode";

#define PIN_DHT    14
#define PIN_LED    2
#define PIN_BUZZER 4
#define PIN_SERVO  13
#define DHT_TYPE   DHT22

// LEDC untuk LED (ESP32 Core v3 - tanpa channel)
#define LED_FREQ 5000
#define LED_RES  8

DHT          dht(PIN_DHT, DHT_TYPE);
Servo        myServo;
WiFiClient   wifiClient;
PubSubClient mqttClient(wifiClient);

unsigned long lastSensorRead    = 0;
unsigned long lastStatusPublish = 0;
const unsigned long SENSOR_INTERVAL = 5000;
const unsigned long STATUS_INTERVAL = 10000;

bool ledOn     = false;
int  pwmValue  = 255;
bool buzzerOn  = false;
int  servoAngle = 0;
bool modeAuto  = true;
bool alarmState = false;

// ============================================================
void setLED(int val)         { analogWrite(PIN_LED, val); }

void setBuzzer(bool state) {
  buzzerOn = state;
  if (state) tone(PIN_BUZZER, 1000); else noTone(PIN_BUZZER);
  String s = buzzerOn ? "ON" : "OFF";
  mqttClient.publish(TOPIC_STATUS_BUZZER, s.c_str(), true);
  Serial.print("[MQTT OUT] "); Serial.print(TOPIC_STATUS_BUZZER); Serial.print(" -> "); Serial.println(s);
}

void setServo(int angle) {
  if (angle < 0) angle = 0; if (angle > 180) angle = 180;
  servoAngle = angle; myServo.write(servoAngle);
  char buf[8]; itoa(servoAngle, buf, 10);
  mqttClient.publish(TOPIC_STATUS_SERVO, buf, true);
  Serial.print("[MQTT OUT] "); Serial.print(TOPIC_STATUS_SERVO); Serial.print(" -> "); Serial.println(buf);
}

// ============================================================
void mqttCallback(char* topic, byte* payload, unsigned int length) {
  String msg = "";
  for (unsigned int i = 0; i < length; i++) msg += (char)payload[i];
  msg.trim();
  String t = String(topic);
  Serial.println("--------------------------------------------------");
  Serial.print("[MQTT IN] "); Serial.print(topic); Serial.print(" -> "); Serial.println(msg);

  if (t == TOPIC_MODE_CMD) {
    if (msg == "AUTO")   modeAuto = true;
    if (msg == "MANUAL") modeAuto = false;
    String s = modeAuto ? "AUTO" : "MANUAL";
    mqttClient.publish(TOPIC_STATUS_MODE, s.c_str(), true);
    Serial.println("[MODE] " + s);
  }
  else if (t == TOPIC_LED_CMD) {
    if (msg == "ON")  {
      ledOn = true;
      if (pwmValue == 0) pwmValue = 255;
      setLED(pwmValue);
    }
    if (msg == "OFF") { ledOn = false; setLED(0); }
    String s = ledOn ? "ON" : "OFF";
    mqttClient.publish(TOPIC_STATUS_LED, s.c_str(), true);
    Serial.print("[MQTT OUT] "); Serial.print(TOPIC_STATUS_LED); Serial.print(" -> "); Serial.println(s);
  }
  else if (t == TOPIC_PWM_CMD) {
    int v = msg.toInt();
    if (v < 0) v = 0; if (v > 255) v = 255;
    pwmValue = v;
    if (pwmValue > 0) {
      ledOn = true;
      setLED(pwmValue);
      mqttClient.publish(TOPIC_STATUS_LED, "ON", true);
      Serial.println("[AKSI] LED ON PWM=" + String(pwmValue));
    } else {
      ledOn = false;
      setLED(0);
      mqttClient.publish(TOPIC_STATUS_LED, "OFF", true);
      Serial.println("[AKSI] LED OFF (PWM=0)");
    }
  }
  else if (t == TOPIC_BUZZER_CMD) {
    if (!modeAuto) {
      if (msg == "ON")  setBuzzer(true);
      if (msg == "OFF") setBuzzer(false);
    } else Serial.println("[INFO] Buzzer cmd diabaikan (Mode AUTO)");
  }
  else if (t == TOPIC_SERVO_CMD) {
    if (!modeAuto) setServo(msg.toInt());
    else           Serial.println("[INFO] Servo cmd diabaikan (Mode AUTO)");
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
      mqttClient.subscribe(TOPIC_MODE_CMD);
      mqttClient.subscribe(TOPIC_LED_CMD);
      mqttClient.subscribe(TOPIC_PWM_CMD);
      mqttClient.subscribe(TOPIC_BUZZER_CMD);
      mqttClient.subscribe(TOPIC_SERVO_CMD);
      Serial.println("[MQTT] Subscribe 5 topik selesai.");
      // Publish status awal
      mqttClient.publish(TOPIC_STATUS_MODE,   "AUTO", true);
      mqttClient.publish(TOPIC_STATUS_LED,    "OFF",  true);
      mqttClient.publish(TOPIC_STATUS_BUZZER, "OFF",  true);
      mqttClient.publish(TOPIC_STATUS_SERVO,  "0",    true);
      Serial.println("[MQTT] Status awal dipublish.");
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
  Serial.print("[MODE  ] "); Serial.println(modeAuto ? "AUTO" : "MANUAL");

  if (suhu > 35.0) {
    if (!alarmState) {
      alarmState = true;
      char alarm[64]; snprintf(alarm, sizeof(alarm), "BAHAYA! Suhu %.1f C melebihi 35 C!", suhu);
      mqttClient.publish(TOPIC_ALARM_SUHU, alarm);
      Serial.print("[ALARM] "); Serial.println(alarm);
    }
    if (modeAuto) {
      Serial.println("[AUTO] Suhu tinggi -> Buzzer ON, Servo 90");
      if (!buzzerOn)   setBuzzer(true);
      if (servoAngle != 90) setServo(90);
    }
  } else {
    if (alarmState) {
      alarmState = false;
      mqttClient.publish(TOPIC_ALARM_SUHU, "NORMAL: Suhu dalam batas aman.");
      Serial.println("[ALARM] Suhu kembali normal.");
    }
    if (modeAuto) {
      Serial.println("[AUTO] Suhu normal -> Buzzer OFF, Servo 0");
      if (buzzerOn)   setBuzzer(false);
      if (servoAngle != 0) setServo(0);
    }
  }
  Serial.println("==================================================");
}

void publishStatusPeriodik() {
  mqttClient.publish(TOPIC_STATUS_MODE,   modeAuto ? "AUTO" : "MANUAL", true);
  mqttClient.publish(TOPIC_STATUS_LED,    ledOn    ? "ON"   : "OFF",    true);
  mqttClient.publish(TOPIC_STATUS_BUZZER, buzzerOn ? "ON"   : "OFF",    true);
  char buf[8]; itoa(servoAngle, buf, 10);
  mqttClient.publish(TOPIC_STATUS_SERVO, buf, true);
  Serial.println("[STATUS] Periodik: mode=" + String(modeAuto?"AUTO":"MANUAL") +
                 " led=" + String(ledOn?"ON":"OFF") +
                 " buzzer=" + String(buzzerOn?"ON":"OFF") +
                 " servo=" + String(servoAngle));
}

// ============================================================
void setup() {
  Serial.begin(115200); delay(500);
  Serial.println("\n========================================");
  Serial.println("  CHALLENGE IoT - Level 3 LANJUTAN");
  Serial.println("  Mahasiswa : Elma Najaratun Nisa");
  Serial.println("  NPM       : 2410020155");
  Serial.println("========================================");

  // Buzzer
  pinMode(PIN_BUZZER, OUTPUT);
  noTone(PIN_BUZZER);
  Serial.println("[INIT] Buzzer GPIO4 siap.");

  // Servo
  ESP32PWM::allocateTimer(1);
  myServo.setPeriodHertz(50);
  myServo.attach(PIN_SERVO, 500, 2400);
  myServo.write(0);
  Serial.println("[INIT] Servo GPIO13 siap, posisi 0 derajat.");

  // DHT
  dht.begin();
  delay(2000); // DHT22 butuh ~2 detik warm-up
  Serial.println("[INIT] DHT22 GPIO14 siap.");

  connectWiFi();

  // LED PWM
  pinMode(PIN_LED, OUTPUT);
  analogWrite(PIN_LED, 0);
  Serial.println("[INIT] LED PWM GPIO2 siap.");

  mqttClient.setServer(MQTT_BROKER, MQTT_PORT);
  mqttClient.setCallback(mqttCallback);
  mqttClient.setKeepAlive(60);
  mqttClient.setBufferSize(512);
  connectMQTT();
  lastSensorRead    = millis(); // Mulai hitung SETELAH setup selesai
  lastStatusPublish = millis();
  Serial.println("[SISTEM] Level 3 siap! Mode awal: AUTO\n");
}

void loop() {
  if (!mqttClient.connected()) { Serial.println("[MQTT] Reconnect..."); connectMQTT(); }
  mqttClient.loop();
  unsigned long now = millis();
  if (now - lastSensorRead    >= SENSOR_INTERVAL) { lastSensorRead    = now; publishSuhu(); }
  if (now - lastStatusPublish >= STATUS_INTERVAL)  { lastStatusPublish = now; publishStatusPeriodik(); }
}
