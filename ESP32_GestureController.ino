// =====================================================================
//  ESP32_GestureController.ino
//
//  Wears an MPU6050 (or compatible MPU6500/9250 — see notes below) and
//  turns hand tilt into drive commands, sent to the car over ESP-NOW:
//
//    Tilt forward/back (pitch)  -> throttle  (-100 = full reverse,
//                                              +100 = full forward)
//    Tilt left/right   (roll)   -> steering  (-100 = full left,
//                                              +100 = full right)
//
//  SETUP STEPS (do these in order):
//    1. Flash this sketch onto the CONTROLLER board first.
//    2. Open Serial Monitor at 115200 — it prints this board's own MAC
//       address at boot. You don't need it for this sketch, but note
//       it down in case you ever want to send data back the other way.
//    3. Flash ESP32_RCCar.ino onto the CAR board, and copy its printed
//       MAC address into CAR_MAC_ADDRESS below.
//    4. Re-flash this sketch with the correct CAR_MAC_ADDRESS filled in.
//
//  Wiring (same as the weather-pet project):
//    MPU6050/6500 SDA -> GPIO21, SCL -> GPIO22 (I2C, address 0x68,
//    AD0 -> GND)
//
//  Library needed: MPU6050 (classic Jeff Rowberg / ElectronicCats API)
// =====================================================================

#include <Wire.h>
#include <MPU6050.h>
#include <WiFi.h>
#include <esp_now.h>
#include "esp_mac.h"

// ---- EDIT THIS: the car board's MAC address (from its Serial output) ----
uint8_t CAR_MAC_ADDRESS[] = {0xB0, 0xCB, 0xD8, 0x04, 0x11, 0x88};

#define I2C_SDA 21
#define I2C_SCL 22
#define MPU_I2C_ADDR 0x68 // change to 0x69 if AD0 is tied high

#define SEND_INTERVAL_MS 50   // how often to send a command packet
#define TILT_DEADZONE_DEG 8   // ignore small tilts around "level"
#define TILT_MAX_DEG 35       // tilt angle that maps to +/-100

MPU6050 mpu;
bool mpuReady = false;

// Must match the struct in ESP32_RCCar.ino exactly.
typedef struct {
  int8_t throttle; // -100..100
  int8_t steering; // -100..100
} DriveCommand;

DriveCommand cmd = {0, 0};
unsigned long lastSend = 0;

// Same detection approach used in the weather-pet project: many
// "MPU6050" breakout boards actually contain an MPU6500 (WHO_AM_I
// 0x70) or MPU9250 (0x71) instead of a genuine MPU6050 (0x68). All
// three share the same accel/gyro register layout, so we accept any
// of them rather than relying on the library's stricter testConnection().
bool checkMpuPresent() {
  Wire.beginTransmission(MPU_I2C_ADDR);
  Wire.write(0x75); // WHO_AM_I register
  if (Wire.endTransmission(false) != 0) return false;
  Wire.requestFrom((int)MPU_I2C_ADDR, 1);
  if (!Wire.available()) return false;
  uint8_t who = Wire.read();
  return (who == 0x68 || who == 0x70 || who == 0x71);
}

void onDataSent(const wifi_tx_info_t *tx_info, esp_now_send_status_t status) {
  // Optional: uncomment for debugging send failures.
  // Serial.println(status == ESP_NOW_SEND_SUCCESS ? "Sent OK" : "Send failed");
}

void setup() {
  Serial.begin(115200);
  delay(500);

  Wire.begin(I2C_SDA, I2C_SCL);
  mpu.initialize();
  mpuReady = checkMpuPresent();
  if (!mpuReady) {
    Serial.println("MPU not detected! Check wiring. Halting.");
    while (1) delay(1000);
  }
  Serial.println("MPU detected OK.");

  WiFi.mode(WIFI_STA);
  uint8_t mac[6];
  esp_read_mac(mac, ESP_MAC_WIFI_STA);
  Serial.printf("This board's MAC address: %02X:%02X:%02X:%02X:%02X:%02X\n",
                mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);

  if (esp_now_init() != ESP_OK) {
    Serial.println("ESP-NOW init failed! Halting.");
    while (1) delay(1000);
  }
  esp_now_register_send_cb(onDataSent);

  esp_now_peer_info_t peerInfo = {};
  memcpy(peerInfo.peer_addr, CAR_MAC_ADDRESS, 6);
  peerInfo.channel = 0;
  peerInfo.encrypt = false;
  if (esp_now_add_peer(&peerInfo) != ESP_OK) {
    Serial.println("Failed to add car as ESP-NOW peer! Check CAR_MAC_ADDRESS.");
    while (1) delay(1000);
  }

  Serial.println("Controller ready. Tilt to drive.");
}

// Maps a tilt angle (deadzone applied) onto a -100..100 output value.
int8_t mapTilt(float angleDeg) {
  float mag = fabs(angleDeg);
  if (mag < TILT_DEADZONE_DEG) return 0;
  mag = min(mag, (float)TILT_MAX_DEG);
  float scaled = (mag - TILT_DEADZONE_DEG) / (TILT_MAX_DEG - TILT_DEADZONE_DEG) * 100.0;
  return (int8_t)(angleDeg > 0 ? scaled : -scaled);
}

void loop() {
  int16_t ax, ay, az, gx, gy, gz;
  mpu.getMotion6(&ax, &ay, &az, &gx, &gy, &gz);

  // Standard accelerometer-only tilt estimate. Fine for a hand
  // controller — no gyro fusion needed for something this responsive.
  float pitch = atan2(-(float)ax, sqrt((float)ay * ay + (float)az * az)) * 180.0 / PI;
  float roll  = atan2((float)ay, (float)az) * 180.0 / PI;

  cmd.throttle = mapTilt(pitch);
  cmd.steering = mapTilt(roll);

  unsigned long now = millis();
  if (now - lastSend >= SEND_INTERVAL_MS) {
    lastSend = now;
    esp_now_send(CAR_MAC_ADDRESS, (uint8_t *)&cmd, sizeof(cmd));
  }
}
