#include <Arduino.h>
#include <Wire.h>
#include <Servo.h>
#include <Adafruit_MLX90614.h>
#include "HX711.h"

// ==========================================
// 1. PIN DEFINITIONS (MATCHED TO BREAKER BOX)
// ==========================================
const int RPM_PIN       = 2;   // TCRT5000 D0 interrupt pin
const int HX_DOUT_PIN   = 3;   // HX711 DOUT
const int HX_SCK_PIN    = 4;   // HX711 SCK
const int ESC_PIN       = 5;   // BLHeli 50A ESC PWM signal
const int LED_PIN       = 13;  // Built-in status LED

// Calibration constants (tune during dry run)
float thrust_scale       = -227.4f; // Adjust using a known mass (e.g., 385g soda can)
const int PULSES_PER_REV = 1;       // 1 reflective tape strip on motor bell = 1 pulse/rev

// ==========================================
// 2. HARDWARE OBJECTS & STATE MACHINE
// ==========================================
enum SystemState {
  STATE_IDLE,
  STATE_TESTING,
  STATE_STOP
};

SystemState currentState = STATE_IDLE;
Servo esc;
HX711 scale;
Adafruit_MLX90614 mlx = Adafruit_MLX90614();
bool mlxConnected = false;

int targetThrottle = 1000;
unsigned long lastHeartbeatTime = 0;
const unsigned long FAILSAFE_TIMEOUT_MS = 500;

// Telemetry & LED timers
unsigned long lastTelemetryTime = 0;
const unsigned long TELEMETRY_INTERVAL_MS = 20; // 50 Hz broadcast rate

unsigned long lastBlinkTime = 0;
bool ledState = false;

// Sensor caches (non-blocking reads so 50 Hz loop never stalls)
float latestThrust_g = 0.0f;
float latestTemp_C   = 0.0f;

// RPM interrupt counter
volatile unsigned long rpmPulseCount = 0;
unsigned long lastRpmCalcTime = 0;
int currentRpm = 0;

void rpmISR() {
  rpmPulseCount++;
}

// ==========================================
// 3. SENSOR READ & TARE FUNCTIONS
// ==========================================
void updateLoadCell() {
  // Non-blocking check: only reads when HX711 conversion is ready (10 Hz or 80 Hz)
  if (scale.is_ready()) {
    latestThrust_g = scale.get_units(1);
  }
}

void tareLoadCell() {
  if (scale.wait_ready_timeout(500)) {
    scale.tare(10);
    latestThrust_g = 0.0f;
    Serial.println("INFO: Load cell tared");
  } else {
    Serial.println("WARN: HX711 not ready to tare (check Pins 3/4 & 3.3V)");
  }
}

int updateRpm() {
  unsigned long now = millis();
  unsigned long dt = now - lastRpmCalcTime;
  if (dt >= 250) { // 250 ms window gives clean resolution down to 240 RPM
    noInterrupts();
    unsigned long pulses = rpmPulseCount;
    rpmPulseCount = 0;
    interrupts();

    float revs = (float)pulses / (float)PULSES_PER_REV;
    currentRpm = (int)((revs / (dt / 1000.0f)) * 60.0f);
    lastRpmCalcTime = now;
  }
  return currentRpm;
}

// ==========================================
// 4. LED STATUS FEEDBACK
// ==========================================
void updateStatusLED() {
  unsigned long now = millis();
  unsigned long interval = (currentState == STATE_IDLE) ? 1000 :
                           (currentState == STATE_TESTING) ? 250 : 80;

  if (now - lastBlinkTime >= interval) {
    ledState = !ledState;
    digitalWrite(LED_PIN, ledState);
    lastBlinkTime = now;
  }
}

// ==========================================
// 5. SETUP
// ==========================================
void setup() {
  Serial.begin(115200);
  Serial.setTimeout(20);

  pinMode(LED_PIN, OUTPUT);

  // 1. TCRT5000 Optical Tachometer (Pin 2)
  pinMode(RPM_PIN, INPUT);
  attachInterrupt(digitalPinToInterrupt(RPM_PIN), rpmISR, RISING);

  // 2. HX711 Load Cell (Pins 3 & 4)
  scale.begin(HX_DOUT_PIN, HX_SCK_PIN);
  scale.set_scale(thrust_scale);
  tareLoadCell();

  // 3. MLX90614 IR Temperature Sensor (Pins 18 SDA / 19 SCL)
  Wire.begin();
  if (mlx.begin()) {
    mlxConnected = true;
    Serial.println("INFO: MLX90614 online");
  } else {
    Serial.println("WARN: MLX90614 not detected on Pins 18/19");
  }

  // 4. ESC Arm at Safe Idle (Pin 5)
  esc.attach(ESC_PIN, 1000, 2000);
  esc.writeMicroseconds(1000);

  Serial.println("STATE: IDLE");
}

// ==========================================
// 6. MAIN REAL-TIME CONTROL LOOP
// ==========================================
void loop() {
  unsigned long now = millis();

  // --- A. PARSE INCOMING SERIAL COMMANDS ---
  while (Serial.available() > 0) {
    char cmd = Serial.read();
    if (cmd == '\n' || cmd == '\r' || cmd == ' ') continue;

    if (cmd == 'E') {
      targetThrottle = 1000;
      esc.writeMicroseconds(1000);
      currentState = STATE_STOP;
      Serial.println("STATE: STOP");
    }
    else if (cmd == 'Z') {
      tareLoadCell();
    }
    else if (cmd == 'A') {
      if (currentState == STATE_IDLE) {
        targetThrottle = 1000;
        esc.writeMicroseconds(1000);
        lastHeartbeatTime = now;
        currentState = STATE_TESTING;
        Serial.println("STATE: TESTING");
      }
    }
    else if (cmd == 'I') {
      if (currentState == STATE_TESTING || currentState == STATE_STOP) {
        targetThrottle = 1000;
        esc.writeMicroseconds(1000);
        currentState = STATE_IDLE;
        Serial.println("STATE: IDLE");
      }
    }
    else if (cmd == 'T') {
      int val = Serial.parseInt();
      if (currentState == STATE_TESTING) {
        targetThrottle = constrain(val, 1000, 2000);
        lastHeartbeatTime = now;
      }
    }
    else if (cmd == '5') {
      thrust_scale = -227.4f;
      scale.set_scale(thrust_scale);
      tareLoadCell();
      Serial.println("INFO: 5kg Load Cell Active");
    }
    else if (cmd == '0') {
      thrust_scale = -113.7f; // Fine-tune once 10kg cell is mounted
      scale.set_scale(thrust_scale);
      tareLoadCell();
      Serial.println("INFO: 10kg Load Cell Active");
    }
  }

  // --- B. STATE MACHINE EXECUTION ---
  if (currentState == STATE_TESTING) {
    if (now - lastHeartbeatTime > FAILSAFE_TIMEOUT_MS) {
      targetThrottle = 1000;
      esc.writeMicroseconds(1000);
      currentState = STATE_STOP;
      Serial.println("FAILSAFE: HEARTBEAT TIMEOUT");
      Serial.println("STATE: STOP");
    } else {
      esc.writeMicroseconds(targetThrottle);
    }
  } else {
    targetThrottle = 1000;
    esc.writeMicroseconds(1000);
  }

  // --- C. UPDATE SENSORS & 50 HZ TELEMETRY ---
  updateLoadCell();
  int rpm = updateRpm();

  if (now - lastTelemetryTime >= TELEMETRY_INTERVAL_MS) {
    lastTelemetryTime = now;

    if (mlxConnected) {
      latestTemp_C = mlx.readObjectTempC();
    }

    // Nominal placeholders until PM02D is wired to Pins 16/17
    float voltage = 0.00f;
    float current = 0.00f;

    // Exact 5-field CSV format expected by dashboard.py: DATA,thrust,rpm,volt,curr
    Serial.printf("DATA,%.1f,%d,%.2f,%.2f\n", latestThrust_g, rpm, voltage, current);
    Serial.printf("TEMP,%.1f\n", latestTemp_C);
  }

  // --- D. UPDATE VISUAL STATUS LED ---
  updateStatusLED();
}
