#include <Arduino.h>
#include <BLE.h>

// Pin, pull-up and interrupt edge recovered from the original firmware.
constexpr int SENSOR_PIN = 26;
// Recovered from the previously installed treadmill firmware.
constexpr float METERS_PER_ACCEPTED_PULSE = 0.710f;
// Leave room for two simultaneous clients. The board package's Bluetooth
// configuration must also permit at least two connections.
constexpr size_t MAX_CLIENTS = 2;

static const BLEUUID RSC_SERVICE("1814");
static const BLEUUID RSC_MEASUREMENT("2A53");
static const BLEUUID SENSOR_POSITION("2A5D");

portMUX_TYPE counterMux = portMUX_INITIALIZER_UNLOCKED;
volatile unsigned int counter = 0;
volatile uint32_t intervalSumUs = 0;
volatile uint32_t lastPulseUs = 0;
volatile uint32_t previousIntervalUs = 0;
volatile bool havePulse = false;
BLEServer server;
BLECharacteristic measurement;
BLEAdvertising advertising;
bool bleReady = false;

void IRAM_ATTR sensorPulse() {
  const uint32_t nowUs = micros();
  portENTER_CRITICAL_ISR(&counterMux);
  if (!havePulse) {
    havePulse = true;
    lastPulseUs = nowUs;
  } else {
    const uint32_t intervalUs = nowUs - lastPulseUs;
    if (intervalUs > 1000000) {
      lastPulseUs = nowUs;
      previousIntervalUs = 0;
    } else if (intervalUs >= 300 && intervalUs > previousIntervalUs / 2) {
      lastPulseUs = nowUs;
      previousIntervalUs = intervalUs;
      intervalSumUs += intervalUs;
      ++counter;
    }
  }
  portEXIT_CRITICAL_ISR(&counterMux);
}

bool initBLE() {
  BTStatus status = BLE.begin("FootpodMimic");
  if (!status) {
    Serial.printf("BLE initialization failed: %s\n", status.toString());
    return false;
  }
  server = BLE.createServer();
  if (!server) return false;
  BLEService service = server.createService(RSC_SERVICE);
  if (!service) return false;
  measurement = service.createCharacteristic(
      RSC_MEASUREMENT, BLEProperty::Notify, BLEPermission::None);
  BLECharacteristic position = service.createCharacteristic(
      SENSOR_POSITION, BLEProperty::Read, BLEPermission::ReadOpen);
  if (!measurement || !position) return false;
  const uint8_t positionValue[] = {1};
  position.setValue(positionValue, sizeof(positionValue));

  // Core 4.0 defaults to this; set it explicitly to document our intent.
  server.advertiseOnDisconnect(true);
  status = server.start();
  if (!status) {
    Serial.printf("BLE server start failed: %s\n", status.toString());
    return false;
  }
  advertising = BLE.getAdvertising();
  advertising.addServiceUUID(RSC_SERVICE);
  status = advertising.start();
  if (!status) {
    Serial.printf("Initial advertising failed: %s (will retry)\n", status.toString());
  }
  return true;
}

void setup() {
  Serial.begin(115200);
  pinMode(SENSOR_PIN, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(SENSOR_PIN), sensorPulse, FALLING);
  bleReady = initBLE();
  if (!bleReady) Serial.println("BLE setup failed; restart after checking configuration");
}

void loop() {
  static uint32_t lastMeasurement = millis();
  static uint32_t lastAdvertisingCheck = 0;
  const uint32_t now = millis();

  // A connection can stop connectable advertising. Check from loop rather
  // than doing potentially blocking BLE work on the Bluetooth callback task.
  if (bleReady && now - lastAdvertisingCheck >= 2000) {
    lastAdvertisingCheck = now;
    if (server.getConnectedCount() < MAX_CLIENTS && !advertising.isAdvertising()) {
      BTStatus status = advertising.start();
      if (!status) Serial.printf("Advertising restart failed: %s\n", status.toString());
    }
  }

  if (now - lastMeasurement >= 1000) {
    lastMeasurement = now;
    portENTER_CRITICAL(&counterMux);
    const unsigned int pulses = counter;
    const uint32_t totalIntervalUs = intervalSumUs;
    counter = 0;
    intervalSumUs = 0;
    portEXIT_CRITICAL(&counterMux);

    const float metersPerSecond = pulses && totalIntervalUs
        ? METERS_PER_ACCEPTED_PULSE * (float)pulses * 1000000.0f / totalIntervalUs
        : 0.0f;
    const uint16_t speed = (uint16_t)(metersPerSecond * 256.0f);
    // Preserve the original placeholder cadence, stride, distance and flags.
    const uint8_t value[] = {3, (uint8_t)speed, (uint8_t)(speed >> 8),
                             1, 1, 0, 10, 0, 0, 0};
    Serial.printf("pulses=%u speed=%.2f km/h clients=%u\n", pulses,
                  metersPerSecond * 3.6f,
                  bleReady ? (unsigned)server.getConnectedCount() : 0);
    if (bleReady) {
      measurement.setValue(value, sizeof(value));
      BTStatus status = measurement.notify();
      if (!status) Serial.printf("Notification failed: %s\n", status.toString());
    }
  }
  delay(10);
}
