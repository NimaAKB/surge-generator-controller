# ESP32 Capacitor Bank Surge Test Controller

## 📌 Overview
This project is an **ESP32-based control system** for managing a **high-voltage capacitor bank** used in **surge protection testing**.  
It provides both **manual** and **automatic** modes to control charging, discharging, and spark generation of the capacitor bank.  
A built-in **web server** allows remote monitoring and control through any device with Wi-Fi capability.

⚠️ **Important:** This system involves **high voltages (up to several kV)** and should only be implemented in a controlled laboratory environment by qualified personnel. Safety precautions are critical.

---

## 🚀 Features
- Wi-Fi Access Point mode (no external router required).
- Web-based control panel (HTML/CSS interface).
- Control of three relays:
  - **Charge Relay** → connects the capacitor bank to the HV source.
  - **Discharge Relay** → safely discharges the capacitor bank.
  - **Spark Relay** → connects the capacitor bank to the spark gap/load.
- Real-time monitoring of capacitor voltage using an ADC input.
- Two operating modes:
  1. **Manual Mode** → user directly controls each relay.
  2. **Automatic Mode** → system runs a predefined cycle of charge–spark–discharge.
- Error detection and logging (failed charge, failed discharge, out-of-range voltage).
- Cycle history stored and displayed on the web interface.

---

## 🔧 Hardware Components
- **ESP32 Development Board**
- **Relay Module (3 channels, opto-isolated recommended)**
- **High-voltage Capacitor Bank (up to 5 kV)**
- **High-value Resistor Divider Network**  
  (e.g., 1 GΩ + 1 MΩ + 1.8 MΩ + 100 kΩ) to step down HV to <3.3V for ADC.
- **Bleeder Resistor** for safe discharge after each cycle.
- **High-voltage DC power supply** for charging the capacitor bank.

---

## ⚙️ Pin Configuration
| Function       | ESP32 GPIO |
|----------------|------------|
| Charge Relay   | GPIO 27    |
| Discharge Relay| GPIO 26    |
| Spark Relay    | GPIO 25    |
| Voltage Sense  | GPIO 34 (ADC) |

---

## 🌐 Web Interface
The ESP32 hosts a simple web server that provides:
- **Live voltage display** (ADC value + calculated HV).
- **Manual control buttons** for Charge, Discharge, Spark.
- **Mode selection** (Manual / Automatic).
- **Cycle counter** and **error log** (cycle history).
- **Visual status indicators** for each relay.

---

## 🔄 Automatic Mode Cycle
1. Ensure bank is discharged (initial discharge step).
2. Charge capacitor bank to the target range (4900–5000 V).
3. Check voltage range:
   - If valid → trigger spark relay.
   - If invalid → log error.
4. Discharge capacitor bank for safety.
5. Record results in cycle history (success or error).

---

## ⚠️ Safety Notes
- High voltage is extremely dangerous.  
- Always use proper **insulation, grounding, and protective equipment**.  
- Add **bleeder resistors** across capacitors to avoid residual charge.  
- Only qualified personnel should test this system.

---

## 📊 Applications
- Surge protector (SPD) testing.
- Lightning impulse and transient simulation.
- Laboratory research in **power electronics** and **electrical safety**.
- Teaching and demonstration of high-voltage surge effects.

---

## 📝 License
This project is provided for **educational and research purposes** only.  
The author assumes **no responsibility** for damage or injury caused by misuse.
