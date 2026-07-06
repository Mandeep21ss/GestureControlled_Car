// =====================================================================
//  ESP32_RCCar.ino
//
//  Receives {throttle, steering} commands over ESP-NOW from the
//  gesture controller and drives 4 motors (2 per side, wired in
//  parallel per channel) through an L298N dual H-bridge driver.
//
//  SAFETY: if no packet arrives for COMMAND_TIMEOUT_MS, the car stops
//  automatically. A lost wireless link should never mean "keep going."
//
//  (PID heading-hold has been removed for now, to isolate it from an
//  unrelated bug being debugged. The car's own MPU is no longer used.)
//
//  SETUP STEPS:
//    1. Flash this sketch onto the CAR board first.
//    2. Open Serial Monitor at 115200 — it prints this board's MAC
//       address at boot. Copy that into CAR_MAC_ADDRESS in
//       ESP32_GestureController.ino, then flash that sketch onto the
//       controller board.
//
//  Wiring (L298N, 4 motors / 2 per side):
//    Left  motors (both, wired in parallel) -> L298N OUT1 / OUT2
//    Right motors (both, wired in parallel) -> L298N OUT3 / OUT4
//    L298N ENA  -> ESP32 GPIO25  (PWM speed, left side)
//    L298N IN1  -> ESP32 GPIO26
//    L298N IN2  -> ESP32 GPIO27
//    L298N ENB  -> ESP32 GPIO14  (PWM speed, right side)
//    L298N IN3  -> ESP32 GPIO32
//    L298N IN4  -> ESP32 GPIO33
//    L298N 12V/VMS -> motor battery pack (NOT the ESP32's 5V/3V3 pin)
//    L298N GND     -> shared with ESP32 GND
//
//  IMPORTANT: the L298N's motor supply (VMS) should come from your
//  drive battery pack, sized for 4 small DC motors. If your L298N
//  module's 5V regulator jumper is enabled and your battery voltage is
//  within its regulator's input range, you can power the ESP32 from
//  the module's 5V pin — otherwise power the ESP32 separately.
// =====================================================================

#include <WiFi.h>
#include <esp_now.h>
#include "esp_mac.h"

// ---- Left side ----
#define ENA 25
#define IN1 26
#define IN2 27
// ---- Right side ----
#define ENB 14
#define IN3 32
#define IN4 33

#define COMMAND_TIMEOUT_MS 500 // stop the car if no packet in this long

// Must match the struct in ESP32_GestureController.ino exactly.
typedef struct {
  int8_t throttle; // -100..100
  int8_t steering; // -100..100
} DriveCommand;

volatile DriveCommand lastCommand = {0, 0};
volatile unsigned long lastPacketTime = 0;

void onDataRecv(const esp_now_recv_info_t *recvInfo, const uint8_t *incomingData, int len) {
  if (len != sizeof(DriveCommand)) return; // ignore malformed packets
  memcpy((void *)&lastCommand, incomingData, sizeof(DriveCommand));
  lastPacketTime = millis();
}

void setup() {
  Serial.begin(115200);
  delay(500);

  pinMode(ENA, OUTPUT);
  pinMode(IN1, OUTPUT);
  pinMode(IN2, OUTPUT);
  pinMode(ENB, OUTPUT);
  pinMode(IN3, OUTPUT);
  pinMode(IN4, OUTPUT);
  stopMotors();

  WiFi.mode(WIFI_STA);
  uint8_t mac[6];
  esp_read_mac(mac, ESP_MAC_WIFI_STA);
  Serial.printf("This board's MAC address: %02X:%02X:%02X:%02X:%02X:%02X\n",
                mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
  Serial.println("^ Copy this into CAR_MAC_ADDRESS in the controller sketch.");

  if (esp_now_init() != ESP_OK) {
    Serial.println("ESP-NOW init failed! Halting.");
    while (1) delay(1000);
  }
  esp_now_register_recv_cb(onDataRecv);

  Serial.println("Car ready, waiting for commands...");
}

// Drives one side given a signed speed (-255..255): sign sets
// direction, magnitude sets PWM duty cycle.
void driveSide(int pwmPin, int inPinA, int inPinB, int speed) {
  speed = constrain(speed, -255, 255);
  if (speed > 0) {
    digitalWrite(inPinA, HIGH);
    digitalWrite(inPinB, LOW);
  } else if (speed < 0) {
    digitalWrite(inPinA, LOW);
    digitalWrite(inPinB, HIGH);
  } else {
    digitalWrite(inPinA, LOW);
    digitalWrite(inPinB, LOW);
  }
  analogWrite(pwmPin, abs(speed));
}

void stopMotors() {
  digitalWrite(IN1, LOW);
  digitalWrite(IN2, LOW);
  digitalWrite(IN3, LOW);
  digitalWrite(IN4, LOW);
  analogWrite(ENA, 0);
  analogWrite(ENB, 0);
}

void loop() {
  unsigned long now = millis();

  if (now - lastPacketTime > COMMAND_TIMEOUT_MS) {
    stopMotors(); // failsafe: no recent signal, don't keep driving
    return;
  }

  DriveCommand cmd;
  noInterrupts();
  cmd = *(DriveCommand *)&lastCommand;
  interrupts();

  // Simple differential mixing: steering biases one side up and the
  // other down relative to throttle.
  int leftSpeed  = cmd.throttle + cmd.steering;
  int rightSpeed = cmd.throttle - cmd.steering;

  // Both inputs are -100..100 combined range up to ~200; scale to the
  // PWM range (0..255) while preserving the ratio between sides.
  leftSpeed  = map(constrain(leftSpeed, -200, 200), -200, 200, -255, 255);
  rightSpeed = map(constrain(rightSpeed, -200, 200), -200, 200, -255, 255);

  driveSide(ENA, IN1, IN2, leftSpeed);
  driveSide(ENB, IN3, IN4, rightSpeed);
}
