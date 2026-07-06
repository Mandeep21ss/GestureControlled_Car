# ESP32 Gesture-Controlled RC Car

Hand-tilt controlled RC car built with two ESP32 boards communicating over **ESP-NOW** — no WiFi router, no internet, no app. Tilt your hand, the car moves.

---

## Overview

This project uses two ESP32 boards:

- **Controller board** — worn or held in the hand, reads orientation from an MPU6050/6500 motion sensor, and converts tilt into throttle and steering values.
- **Car board** — receives those values wirelessly and drives four DC motors through an L298N motor driver.

The two boards talk directly using **ESP-NOW**, a low-latency, connectionless protocol built into the ESP32's WiFi radio.

> This version is intentionally **open-loop** — no PID or heading correction. The car responds directly to the transmitted throttle/steering values. See [Known Limitations](#known-limitations) and [Future Improvements](#future-improvements--research-directions) below.

---

## Features

- 📡 Direct ESP32-to-ESP32 control over ESP-NOW (~50 ms update rate, no pairing to a network)
- 🎮 Two-axis hand-tilt control (pitch → throttle, roll → steering)
- 🛑 Automatic failsafe — motors stop if no packet is received for 500 ms
- ⚙️ Simple arcade-style motor mixing for differential drive
- 🔧 Configurable dead zone and max-tilt capping for predictable control

---

## Hardware Required

| Qty | Component |
|---|---|
| 2 | ESP32 development boards |
| 1 | MPU6050 or compatible MPU6500/MPU9250 breakout (controller) |
| 1 | L298N dual H-bridge motor driver (car) |
| 4 | DC gear motors with wheels (two per side) |
| 1 | Battery pack for motors (matched to motor voltage) |
| — | Wiring, connectors, chassis |

---

## Wiring

### Controller Board

| Signal | Connects to |
|---|---|
| MPU VCC | 3V3 |
| MPU GND | GND |
| MPU SDA | GPIO21 |
| MPU SCL | GPIO22 |
| MPU AD0 | GND (I2C address `0x68`) |

### Car Board

| Signal | Connects to |
|---|---|
| L298N ENA | GPIO25 (left PWM speed) |
| L298N IN1 | GPIO26 |
| L298N IN2 | GPIO27 |
| L298N ENB | GPIO14 (right PWM speed) |
| L298N IN3 | GPIO32 |
| L298N IN4 | GPIO33 |
| L298N GND | Shared with ESP32 GND |
| L298N VMS / 12V | Motor battery positive |
| L298N OUT1/OUT2 | Left motors (parallel) |
| L298N OUT3/OUT4 | Right motors (parallel) |

> ⚠️ **Important:** L298N motor power (VMS) must come from the motor battery — **never** from the ESP32's 3V3/5V pin. Tie all grounds (ESP32, L298N, battery) together on a common ground net.

---

## How It Works

**Tilt → Command:** The controller computes pitch/roll from its accelerometer, applies a dead zone near level, and caps angles beyond a configured max — giving a predictable `-100` to `100` range for throttle and steering.

**Communication:** Every ~50 ms, the controller packages throttle + steering into a small struct and sends it to the car's fixed MAC address over ESP-NOW.

**Motor mixing:**
```
leftSpeed  = throttle + steering
rightSpeed = throttle - steering
```
Scaled to a `-255` to `255` PWM range and sent to the L298N.

**Failsafe:** If more than 500 ms passes without a new packet, all motors stop immediately — regardless of the last command.

---

## Setup & Flashing Order

Order matters — the controller needs the car's MAC address in advance:

1. Flash the **car** sketch first. Open Serial Monitor at `115200` baud.
2. Copy the car's MAC address from the Serial output.
3. Paste it into `CAR_MAC_ADDRESS` in the **controller** sketch.
4. Flash the **controller** sketch onto the second board.
5. Power both boards and confirm the car responds to tilt **before** mounting anything or connecting the motor battery.

---

## First Test (Do This Before Driving)

With the car propped up, wheels off the ground:

- [ ] No failsafe messages while controller is on and in range
- [ ] Tilt forward/back → wheels respond correctly for throttle
- [ ] Tilt left/right → wheels respond correctly for steering
- [ ] Turn controller off / move out of range → car stops within ~0.5s

Only drive on the ground once all of the above pass.

---

## Troubleshooting

| Symptom | Likely Cause |
|---|---|
| No response at all | MAC mismatch or ESP-NOW not initialized — check Serial Monitor on both boards |
| MAC prints as all zeros | WiFi radio not ready when address was read — read MAC directly from hardware, not `WiFi.macAddress()` |
| Throttle/steering reversed | Flip the sign in the tilt mapping or motor mixing |
| One motor weaker than its parallel partner | Parallel motors don't share current evenly — isolate and test individually |
| Car keeps moving after controller is off | Failsafe not triggering — confirm the stop message prints when signal is lost |
| Car drifts when going straight | Expected — no closed-loop correction in this version (see limitations) |

---

## Known Limitations

- No automatic compensation for mismatched motor speeds or uneven tires
- Straight-line driving depends on mechanical consistency, not software correction
- No sensors on the car itself in this version

---

## Future Improvements / Research Directions

This project is a solid baseline for further study rather than just a build to extend with more parts:

- **State estimation & sensor fusion** — complementary filter, Madgwick/Mahony, or EKF for cleaner tilt readings
- **Closed-loop control** — PID heading correction using gyroscope yaw rate
- **Motor mixing kinematics** — formal differential-drive derivation, alternative steering curves
- **Wireless link analysis** — packet loss vs. distance, latency benchmarking
- **Gesture recognition** — recognizing discrete gestures (flick/shake) beyond continuous tilt
- **Learning-based control** — RL for heading correction, per-user calibration
- **Security** — ESP-NOW packets are currently unauthenticated/unencrypted

---

## Challenges Faced

- MAC address dependency forced a strict flashing order
- Tilt dead zone / max-angle calibration took real-world trial and error
- Parallel-wired motors drew uneven current, causing drift
- Debugging over a wireless link (no single shared serial output)
- Grounding — a missed common ground looked like a firmware bug
- Validating the failsafe was the only safety net, given the open-loop design

---

## Applications

- Robotics / IoT education — camps, classes, workshops
- Hobbyist & competition robotics base platform
- Gesture-based / assistive control interface prototyping
- Research or coursework baseline (control theory, state estimation, wireless link studies)
- Remote-inspection carrier with a larger chassis + camera payload

---

## License

Add your preferred license here (MIT recommended for hobby/education projects).

---

## Author

**Mandeep Kafle**
📧 mangimandip@gmail.com · 🔗 [LinkedIn](https://linkedin.com/in/mandeepkae022) · 💻 [GitHub](https://github.com/Mandeep21ss)
