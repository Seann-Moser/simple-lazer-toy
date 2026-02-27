# Simple Lazer Toy Controller

ESP32-C6 + Dual Servo + Laser Control System

This project uses a **CodeCell C6 (ESP32-C6)** to control:

* Two MG90S servos driving a 3-gear 45° bevel system
* A laser diode module
* A relay for high-power laser switching
* All powered from a single 5V USB source

The dual servo system allows:

* **Spin Mode** → Both servos move together
* **Tilt Mode** → Servos move opposite directions

The third bevel gear either spins or tilts depending on the input mix.

---

# System Overview

## Controller

* **Board:** CodeCell C6 (ESP32-C6)
* I2C pins:

  * SDA → GPIO8
  * SCL → GPIO9
* USB-C provides 5V system power

## Motion Control

* **Driver:** PCA9685 16-channel servo controller (I2C)
* **Servos:** 2× MG90S metal gear micro servos

## Laser Control

* **Laser diode module**
* Controlled via relay module
* Relay triggered from CodeCell GPIO

---

# 📦 Parts List

| Part                               | Link                                                                                   | Qty |
| ---------------------------------- | -------------------------------------------------------------------------------------- | --- |
| CodeCell C6                        | [https://microbots.io/products/codecell-c6](https://microbots.io/products/codecell-c6) | 1   |
| Laser Diode Module (Adafruit #815) | [https://www.adafruit.com/product/815](https://www.adafruit.com/product/815)           | 1   |
| 5V Relay Module                    | [https://www.amazon.com/dp/B09G6H7JDT](https://www.amazon.com/dp/B09G6H7JDT)           | 1   |
| MG90S Servos                       | [https://www.amazon.com/dp/B0BWJ26PX2](https://www.amazon.com/dp/B0BWJ26PX2)           | 2   |
| USB Female 5V Power Connector      | [https://www.amazon.com/dp/B0BFHW7PXD](https://www.amazon.com/dp/B0BFHW7PXD)           | 1   |
| PCA9685 Servo Driver               | (generic)                                                                              | 1   |

---

# ⚡ Power Architecture

All components are powered from a single 5V USB source.

```
USB 5V
  |
  +----> CodeCell C6 (USB-C)
  |
  +----> PCA9685 V+
  |
  +----> Relay VCC
```

Grounds must all be connected together:

```
CodeCell GND
   ↕
PCA9685 GND
   ↕
Relay GND
   ↕
Servo Power GND
```

No additional capacitors were required in this build.

---

# 🔌 Wiring Guide

## I2C: CodeCell → PCA9685

| CodeCell    | PCA9685 |
| ----------- | ------- |
| GPIO8 (SDA) | SDA     |
| GPIO9 (SCL) | SCL     |
| 3.3V        | VCC     |
| GND         | GND     |

Servo power:

| PCA9685 | Connection    |
| ------- | ------------- |
| V+      | 5V USB supply |
| GND     | Common Ground |

---

## Servos → PCA9685

* Servo 1 → Channel 0
* Servo 2 → Channel 1

Servo wiring:

| Servo Wire    | PCA9685        |
| ------------- | -------------- |
| Brown/Black   | GND            |
| Red           | V+ (5V)        |
| Orange/Yellow | Channel Signal |

---

## Relay → CodeCell

Example:

| Relay | CodeCell        |
| ----- | --------------- |
| IN    | GPIO2 (example) |
| VCC   | 5V              |
| GND   | GND             |

Laser positive line goes through relay COM/NO contacts.

---

# 🎛 Control Logic

The two servos are mixed mathematically:

```
left  = spin + tilt
right = spin - tilt
```

* spin > 0 → rotate system
* tilt > 0 → tilt system
* spin=0, tilt=0 → neutral

---

# 🖥 Example Servo Control Snippet

```cpp
setSpinTiltPCA(pca, mixCfg, 0.6f, 0.0f); // Spin
setSpinTiltPCA(pca, mixCfg, 0.0f, 0.6f); // Tilt
setSpinTiltPCA(pca, mixCfg, 0.0f, 0.0f); // Neutral
```

---


# 🛠 Mechanical Files

Included STL files:

* Base structure
* 45° bevel gears (1M 30T)
* Mount plates
* Servo brackets

Designed for dual-axis control using paired bevel gears.

---

# 🧪 System Behavior

When running:

* I2C devices detected:

  * 0x40 → PCA9685
  * 0x4A → IMU
  * 0x60 → Light sensor
* Servos respond to 1000–2000µs pulses
* Laser toggles via relay

---

# Safety

Laser modules can damage eyes.

* Never look directly into the beam
* Avoid reflective surfaces
* Use proper eye protection if necessary

---

# Future Improvements

* Add motion stabilization using onboard IMU
* Add wireless control via WiFi 6
* Add closed-loop tilt control
* Add power filtering for extreme servo loads
