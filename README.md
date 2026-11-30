# Propeller Dyna Pro

**Modular Static Thrust & Propulsion Dynamometer**  
*Developed by Aiden Ware Bosanko — Mechanical Engineering, Texas A&M University*

Propeller Dyna Pro is an instrumented static thrust dynamometer and real-time data acquisition (DAQ) suite engineered to experimentally characterize brushless motor and propeller combinations. It replaces theoretical eCalc estimates with empirical aerodynamic coefficients ($C_t$, $C_p$), motor constants ($K_v$, $K_t$), and propulsion efficiency curves (g/W).

---

## System Wiring & Architecture

![Propeller Dyna Pro Wiring Diagram](hardware/schematics/Dyna%20Test%20Bench%20Wire%20Diagram.png)

### Repository Layout
- **firmware/** — Teensy 4.1 C++ real-time state machine & DAQ (`src/main.cpp`, `platformio.ini`)
- **software/** — Python mission-control telemetry HUD & step-sweep logger (`dashboard.py`, `requirements.txt`)
- **analysis/** — MATLAB aerodynamic & motor curve-fitting post-processor (`analyze_dyno.m`)
- **hardware/cad/** — SolidWorks parts/assemblies & 3D-printed ABS/PETG mounts
- **hardware/schematics/** — System pinout & wiring harness diagrams
- **hardware/BOM.md** — Complete hardware bill of materials
- **docs/PRELIMINARY_SCOPE.md** — Engineering requirements & project scope
- **logs/** — Recorded test-run & step-sweep CSV exports

---

## Hardware Pinout & Sensor Bus Architecture

All logic and sensors run strictly on **3.3V** via a shared `+3.3V` and `GND` distribution strip inside the Breaker Box enclosure (Teensy 4.1 GPIO pins are not 5V-tolerant).

| Subsystem | Sensor / Actuator | Teensy 4.1 Pin | Power / Bus | Protocol & Physical Notes |
| :--- | :--- | :--- | :--- | :--- |
| **Rotor Speed** | TCRT5000 Optical IR | **Pin 2** (`D0`) | `3.3V` / `GND` Bus | Rising-edge hardware ISR (1 reflective strip/rev) |
| **Thrust Force** | Load Cell + HX711 | **Pin 3** (`DOUT`), **Pin 4** (`SCK`) | `3.3V` / `GND` Bus | 24-bit ADC; hot-swappable 5 kg (`5`) / 10 kg (`0`) scale |
| **Throttle Output** | BLHeli 50A ESC | **Pin 5** (`Signal`) | `GND` Bus Only | 1000–2000 us PWM @ 50 Hz (leave red 5V BEC disconnected) |
| **Motor Temp** | MLX90614 IR Sensor | **Pin 18** (`SDA`), **Pin 19** (`SCL`) | `3.3V` / `GND` Bus | Non-contact I2C (`Wire`, addr `0x5A`) |
| **Bus Electrical** | Holybro PM02D *(Planned)* | **Pin 16** (`SCL1`), **Pin 17** (`SDA1`) | `GND` Bus | Secondary I2C (`Wire1`) high-current LiPo monitoring |
| **Status / Fault** | Onboard LED | **Pin 13** | Internal | 1 Hz Idle, 4 Hz Armed (`TESTING`), 12.5 Hz E-Stop |

---

## Mechanical & CAD Integration Notes (`hardware/cad/`)

- **Structural Frame:** Modular 400 mm 2020 T-slot aluminum extrusion mast in an H-base configuration (reconfigurable to a low-profile horizontal bench mount for high-thrust 10 kg / 110 KV motor tests).
- **Load Cell Mounting:** Bolt the wire-exit end rigidly to the ABS mast bracket and mount the motor adapter plate to the flexing arrow-sticker end. Orient the load cell so the **kg arrow points in the exact direction of motor thrust** (push or pull), and keep propellers right-side up (stamped pitch numbers facing forward).
- **TCRT5000 Optical Tachometer Shroud:** Aim the two protruding IR emitter/receiver bulbs radially at the lower skirt of the rotating motor bell at a **4–8 mm** air gap. Wrap the bell skirt in matte black electrical tape with a single white/silver reflective strip, and leave rear access in the CAD shroud to tune the blue multi-turn sensitivity trimpot.
- **MLX90614 IR Thermal Mount:** Aim radially at the matte-black-taped motor bell at an **8–12 mm** air gap (raw anodized aluminum causes emissivity errors), keeping clear of the propeller plane.

---

## Quick Start

1. **Flash Firmware:** Open `firmware/` in VS Code with PlatformIO and upload to the Teensy 4.1 (`115200` baud).
2. **Launch Control Station:** Run `pip install -r software/requirements.txt` and `python software/dashboard.py` (`Esc` = E-Stop, `Space` = Idle, `5KG/10KG` = Load Cell Toggle).
3. **Run MATLAB Analysis:** Open `analysis/analyze_dyno.m`, set `D_inch`, and run to auto-load the latest sweep CSV from `logs/`.

---

## Project Progress & Development Timeline (~85% Complete)

### Completed
- [x] **Milestone 1 — Embedded State Machine & Failsafe Firmware:** Deterministic `IDLE`, `TESTING`, and `STOP` states on Teensy 4.1 with 500 ms heartbeat watchdog, 20 ms serial timeout, and 50 Hz `DATA` packet streaming.
- [x] **Milestone 2 — Host Telemetry HUD & Step-Sweep Engine:** Python control station with hardware-confirmed state tracking, blitted 30 s strip charts, anti-aliased radial gauges, live motor temp readout, 5 kg / 10 kg load cell toggle, manual CSV capture, and automated staircase sweep.
- [x] **Milestone 3 — MATLAB Propulsion Characterization Pipeline:** Curve-fitting script for quadratic PWM response, $T$ vs. $\text{RPM}^2$ scaling, $C_t$, $C_p$, loaded $K_v$, $K_t$, and g/W efficiency.
- [x] **Milestone 4 — Sensor Bus Integration & USB Dry-Run Calibration:** Wired 3.3V/GND sensor bus inside Breaker Box, integrated `HX711`, `Adafruit_MLX90614`, and `TCRT5000` drivers into `main.cpp`, and verified live telemetry and scale factor calibration over USB.

### Remaining
- [ ] **Milestone 5 — Finalize CAD Sensor Arms & 3D-Printed ABS Mounts:** Finish SolidWorks TCRT5000/MLX90614 dual-slider arm clearances and complete structural ABS bracket prints.
- [ ] **Milestone 6 — High-Current Power Harness & Frame Assembly:** Solder XT60, Bojack fuse, and motor phase leads, bolt sensors and motor mount onto the 2020 extrusion mast, and run final mounted tare/calibration.
- [ ] **Milestone 7 — Live Powered Prop Sweeps:** Run 1100–2000 us sweeps across candidate propellers to generate empirical propulsion lookup tables.
