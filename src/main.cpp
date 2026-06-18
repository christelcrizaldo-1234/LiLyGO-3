#include <Arduino.h>
#include <WiFi.h>
#include <esp_now.h>

// ================= BOARD POWER =================
#define BOARD_POWERON_PIN 12
#define MODEM_RESET_PIN   5
#define BOARD_PWRKEY_PIN  4

// ================= ULTRASONIC =================
#define TRIG 32
#define ECHO 33

// ================= BATTERY =================
#define BAT_ADC_PIN 35
#define ADC_REF_VOLTAGE 3.3f
#define ADC_RESOLUTION  4095.0f
#define VOLTAGE_DIVIDER 2.0f   // onboard voltage divider ratio

// ================= ESP-NOW =================
uint8_t HELTEC1[] = {0x24,0x58,0x7C,0x5B,0x3C,0xA8};
uint8_t NODE1[]   = {0x44,0x17,0x93,0xE4,0xDE,0x90};
uint8_t NODE2[]   = {0x68,0xFE,0x71,0x03,0x38,0x1C};

RTC_DATA_ATTR uint32_t bootCount = 0;

// ================= DATA STRUCTURE =================
typedef struct {
  int node_id;
  float soil_moisture;
  float soil_temperature;
  float conductivity;
  float ph;
  float air_temperature;
  float humidity;
  float distance;
  float battery_voltage;   // <-- ADDED
  uint8_t hop;
  uint8_t source_id;
} SensorData;

SensorData data;
SensorData n1, n2;

// ================= BATTERY FUNCTION =================
float getBatteryVoltage() {
  int raw = analogRead(BAT_ADC_PIN);
  return (raw / ADC_RESOLUTION) * ADC_REF_VOLTAGE * VOLTAGE_DIVIDER;
}

// ================= ULTRASONIC FUNCTION =================
float getDistM() {
  digitalWrite(TRIG, LOW);
  delayMicroseconds(2);

  digitalWrite(TRIG, HIGH);
  delayMicroseconds(10);

  digitalWrite(TRIG, LOW);

  long t = pulseIn(ECHO, HIGH, 30000);

  if (t == 0) return 0;

  float raw = (t * 0.0343 / 2.0) / 100.0;

  float tilt_deg = 90.0 - 75.07;
  float tilt_rad = tilt_deg * PI / 180.0;

  return raw * cos(tilt_rad);
}

// ================= RECEIVE CALLBACK =================
#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 0, 0)
void OnRecv(const esp_now_recv_info_t *info, const uint8_t *d, int len)
#else
void OnRecv(const uint8_t *mac, const uint8_t *d, int len)
#endif
{
  SensorData in;
  memcpy(&in, d, sizeof(in));

  if (in.node_id == 1) n1 = in;
  if (in.node_id == 2) n2 = in;
}

// ================= SEND FUNCTION =================
void sendData() {
  if (esp_now_send(HELTEC1, (uint8_t*)&data, sizeof(data)) != ESP_OK) {
    esp_now_send(NODE1, (uint8_t*)&data, sizeof(data));
    esp_now_send(NODE2, (uint8_t*)&data, sizeof(data));
  }

  Serial.println("NODE 3 SENT");
}

// ================= SETUP =================
void setup() {
  Serial.begin(115200);

  // ---------- Power Sequence ----------
  pinMode(BOARD_POWERON_PIN, OUTPUT);
  digitalWrite(BOARD_POWERON_PIN, HIGH);

  delay(5000);

  pinMode(MODEM_RESET_PIN, OUTPUT);
  digitalWrite(MODEM_RESET_PIN, LOW);
  delay(100);
  digitalWrite(MODEM_RESET_PIN, HIGH);
  delay(2600);
  digitalWrite(MODEM_RESET_PIN, LOW);

  pinMode(BOARD_PWRKEY_PIN, OUTPUT);
  digitalWrite(BOARD_PWRKEY_PIN, LOW);
  delay(100);
  digitalWrite(BOARD_PWRKEY_PIN, HIGH);
  delay(100);
  digitalWrite(BOARD_PWRKEY_PIN, LOW);

  bootCount++;
  Serial.print("Boot Count: ");
  Serial.println(bootCount);

  // ---------- Battery ADC ----------
  pinMode(BAT_ADC_PIN, INPUT);
  analogSetAttenuation(ADC_11db);   // allows reading up to ~3.9V (covers 4.2V through divider)

  // ---------- Ultrasonic ----------
  pinMode(TRIG, OUTPUT);
  pinMode(ECHO, INPUT);

  // ---------- ESP-NOW ----------
  WiFi.mode(WIFI_STA);

  if (esp_now_init() != ESP_OK) {
    Serial.println("ESP-NOW INIT FAILED");
    return;
  }

  esp_now_register_recv_cb(OnRecv);

  esp_now_peer_info_t peer{};

  memcpy(peer.peer_addr, HELTEC1, 6);
  esp_now_add_peer(&peer);

  memcpy(peer.peer_addr, NODE1, 6);
  esp_now_add_peer(&peer);

  memcpy(peer.peer_addr, NODE2, 6);
  esp_now_add_peer(&peer);

  data.node_id  = 3;
  data.source_id = 3;

  Serial.println("NODE 3 READY");
}

// ================= LOOP =================
void loop() {
  digitalWrite(BOARD_POWERON_PIN, HIGH);

  data.distance        = getDistM();
  data.battery_voltage = getBatteryVoltage();   // <-- ADDED

  data.soil_moisture    = 0;
  data.soil_temperature = 0;
  data.conductivity     = 0;
  data.ph               = 0;
  data.air_temperature  = 0;
  data.humidity         = 0;
  data.hop              = 0;

  sendData();

  Serial.println("\n===== NODE 3 VIEW =====");
  Serial.print("Distance:        ");
  Serial.print(data.distance, 3);
  Serial.println(" m");
  Serial.print("Battery Voltage: ");
  Serial.print(data.battery_voltage, 2);
  Serial.println(" V");
  Serial.println("======================");

  delay(4000);
}