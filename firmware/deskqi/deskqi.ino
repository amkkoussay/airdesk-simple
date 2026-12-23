/*
 * DeskQi firmware — ESP32 (Arduino core), simple draft
 * -----------------------------------------------------
 * A Qi charging coil on an XY gantry under a desktop. Camera + PC +
 * sensor hybrid: a camera above the desk sees the phone, a weak PC
 * (8 GB RAM is plenty) does the processing/decisions and sends the
 * phone centre coordinates in the desk plane (OXY, mm) over serial;
 * the coil drives straight
 * under that centre, the Qi module's receiver-detection signal confirms
 * it, a light fine-tune settles the last millimetres, and charging runs
 * until the phone is lifted or the coil gets too hot. With no camera
 * fix, the coil falls back to scanning the surface with the Qi signal.
 *
 * Status: design + simulation only. Not built, not tested on hardware,
 * and no hardware test is planned (see README). The camera feeds the
 * PC, which processes frames locally and sends coordinates only; here
 * those coordinates arrive over serial (`centre X Y`).
 *
 * Serial commands (115200 baud):
 *   home            home both axes
 *   centre X Y      queue a camera phone-centre fix (desk OXY mm)
 *   scan            locate + charge (camera fix if queued, else scan)
 *   move X Y        move carriage to X,Y in mm (coil centre)
 *   qi on|off       force Qi module on/off
 *   status          print state, position, temperature
 *   stop            abort motion/search, coil off, drivers disabled
 *   park            return to park corner and sleep
 */

#include <Arduino.h>
#include <math.h>

// ------------------------------------------------------------------ config
// Geometry (mm). Coil-centre travel = charging area minus coil radius margins.
static const float AREA_X_MM      = 400.0f;
static const float AREA_Y_MM      = 300.0f;
static const float TRAVEL_X_MM    = 340.0f;   // coil centre range
static const float TRAVEL_Y_MM    = 240.0f;
static const float SCAN_STEP_MM   = 30.0f;    // coarse probe grid
static const float FINE_STEP_MM   = 5.0f;     // lock-on refinement
static const float FINE_RADIUS_MM = 30.0f;    // search window around a hit
static const float LIGHT_STEP_MM  = 10.0f;    // camera light-align grid
static const float LIGHT_RADIUS_MM = 15.0f;   // 4x4 probes around centre
static const float LOCAL_RADIUS_MM = 120.0f;  // spiral fallback, wrong fix

// Motion. GT2 belt, 20T pulley, 1/16 microstepping = 80 steps/mm.
// T8 lead screw (8 mm lead), 1/16 = 400 steps/mm. Measure and adjust.
static const float STEPS_PER_MM_X = 80.0f;
static const float STEPS_PER_MM_Y = 80.0f;
static const float MAX_SPEED_MM_S = 120.0f;    // scan travel speed
static const float HOME_SPEED_MM_S = 25.0f;
static const float ACCEL_MM_S2    = 250.0f;

// Qi probing / charging
static const uint32_t PROBE_DWELL_MS   = 150; // coil on per probe point
static const uint32_t PROBE_SETTLE_MS  = 60;  // wait before reading detect
static const bool     QI_DETECT_ACTIVE_HIGH = true; // module-dependent
static const uint32_t COUPLING_LOST_MS = 4000;      // phone lifted timeout
static const uint32_t CHARGE_CAP_MS    = 4UL * 60UL * 60UL * 1000UL; // 4 h

// Thermal cutoff (NTC on coil)
static const float TEMP_CUTOFF_C = 55.0f;
static const float TEMP_RESUME_C = 45.0f;

// ------------------------------------------------------------------ pins
#define PIN_X_STEP   26
#define PIN_X_DIR    27
#define PIN_Y_STEP   14
#define PIN_Y_DIR    12
#define PIN_DRV_EN   13   // active LOW
#define PIN_X_END    34   // input only, external pull-up, LOW = triggered
#define PIN_Y_END    35
#define PIN_QI_EN    25
#define PIN_QI_DETECT 33
#define PIN_NTC      32
#define PIN_LED      2
#define PIN_BUTTON   0    // BOOT button = manual trigger (v1)

// ------------------------------------------------------------------ state
enum State { ST_IDLE, ST_HOMING, ST_SEARCH, ST_FINE, ST_CHARGING, ST_PARK, ST_FAULT };
static State state = ST_IDLE;
static float posX = 0, posY = 0;        // mm, coil centre, from home corner
static bool homed = false;
static volatile bool abortRequested = false;
static uint32_t chargeStartMs = 0;
static uint32_t couplingLostSinceMs = 0;
static bool thermalPaused = false;
static bool haveCentreFix = false;   // queued camera centre (desk OXY mm)
static float centreFixX = 0, centreFixY = 0;

// ------------------------------------------------------------------ helpers
static void driversEnable(bool on) { digitalWrite(PIN_DRV_EN, on ? LOW : HIGH); }
static void qiEnable(bool on)      { digitalWrite(PIN_QI_EN, on ? HIGH : LOW); }

static bool qiReceiverDetected() {
  int v = digitalRead(PIN_QI_DETECT);
  return QI_DETECT_ACTIVE_HIGH ? (v == HIGH) : (v == LOW);
}

// NTC: 3.3V - 10k fixed - node(ADC) - NTC 10k B=3950 - GND
static float readCoilTempC() {
  int raw = analogRead(PIN_NTC);
  if (raw <= 0 || raw >= 4095) return NAN;
  float rNtc = 10000.0f * (4095.0f / raw - 1.0f);
  float steinhart = logf(rNtc / 10000.0f) / 3950.0f + 1.0f / (25.0f + 273.15f);
  return 1.0f / steinhart - 273.15f;
}

// One trapezoidal-ish move: simple accel ramp on step interval, both axes
// stepped proportionally (Bresenham-style) so the carriage moves in a line.
static bool moveTo(float targetX, float targetY, float speedMmS) {
  targetX = constrain(targetX, 0.0f, TRAVEL_X_MM);
  targetY = constrain(targetY, 0.0f, TRAVEL_Y_MM);
  long stepsX = lroundf((targetX - posX) * STEPS_PER_MM_X);
  long stepsY = lroundf((targetY - posY) * STEPS_PER_MM_Y);
  if (stepsX == 0 && stepsY == 0) return true;

  digitalWrite(PIN_X_DIR, stepsX >= 0 ? HIGH : LOW);
  digitalWrite(PIN_Y_DIR, stepsY >= 0 ? HIGH : LOW);
  long ax = labs(stepsX), ay = labs(stepsY);
  long major = max(ax, ay);
  float distMm = sqrtf(powf(targetX - posX, 2) + powf(targetY - posY, 2));
  float cruiseUs = 1e6f / (speedMmS * (major / max(distMm, 0.001f))); // us per major step
  float intervalUs = 1e6f / (8.0f * (major / max(distMm, 0.001f)));  // start ~8 mm/s

  long errX = 0, errY = 0;
  for (long i = 0; i < major; i++) {
    if (abortRequested) { return false; }
    errX += ax; errY += ay;
    if (errX >= major) { errX -= major; digitalWrite(PIN_X_STEP, HIGH); }
    if (errY >= major) { errY -= major; digitalWrite(PIN_Y_STEP, HIGH); }
    delayMicroseconds(3);
    digitalWrite(PIN_X_STEP, LOW);
    digitalWrite(PIN_Y_STEP, LOW);
    // accelerate toward cruise interval
    if (intervalUs > cruiseUs) intervalUs = max(cruiseUs, intervalUs * 0.995f);
    delayMicroseconds((uint32_t)intervalUs);
  }
  posX = targetX; posY = targetY;
  return true;
}

// Drive one axis toward its endstop until triggered, then back off.
static bool homeAxis(bool xAxis) {
  int stepPin = xAxis ? PIN_X_STEP : PIN_Y_STEP;
  int dirPin  = xAxis ? PIN_X_DIR  : PIN_Y_DIR;
  int endPin  = xAxis ? PIN_X_END  : PIN_Y_END;
  float spmm  = xAxis ? STEPS_PER_MM_X : STEPS_PER_MM_Y;
  long maxSteps = (long)((xAxis ? TRAVEL_X_MM : TRAVEL_Y_MM) + 30) * (long)spmm;
  uint32_t intervalUs = (uint32_t)(1e6f / (HOME_SPEED_MM_S * spmm));

  digitalWrite(dirPin, LOW); // toward home corner; flip if your wiring differs
  for (long i = 0; i < maxSteps; i++) {
    if (abortRequested) return false;
    if (digitalRead(endPin) == LOW) {
      // back off 3 mm, then slow re-approach for repeatability
      digitalWrite(dirPin, HIGH);
      for (long j = 0; j < (long)(3 * spmm); j++) {
        digitalWrite(stepPin, HIGH); delayMicroseconds(3);
        digitalWrite(stepPin, LOW);  delayMicroseconds(intervalUs);
      }
      digitalWrite(dirPin, LOW);
      for (long j = 0; j < (long)(6 * spmm); j++) {
        if (digitalRead(endPin) == LOW) break;
        digitalWrite(stepPin, HIGH); delayMicroseconds(3);
        digitalWrite(stepPin, LOW);  delayMicroseconds(intervalUs * 3);
      }
      if (xAxis) posX = 0; else posY = 0;
      return true;
    }
    digitalWrite(stepPin, HIGH); delayMicroseconds(3);
    digitalWrite(stepPin, LOW);  delayMicroseconds(intervalUs);
  }
  return false; // endstop never seen: wiring/mechanics fault
}

static bool homeAll() {
  state = ST_HOMING;
  driversEnable(true);
  qiEnable(false);
  bool ok = homeAxis(true) && homeAxis(false);
  homed = ok;
  state = ok ? ST_IDLE : ST_FAULT;
  Serial.println(ok ? "homed" : "FAULT: homing failed (check endstops)");
  return ok;
}

// Probe current position: pulse the Qi module, read detection.
static bool probeHere() {
  qiEnable(true);
  delay(PROBE_SETTLE_MS);
  bool found = qiReceiverDetected();
  delay(PROBE_DWELL_MS - PROBE_SETTLE_MS);
  qiEnable(false);
  return found;
}

// Fine-tune around a coarse hit: probe a small grid, settle on the centre
// of the detecting region (works with a yes/no detection signal).
static bool fineTune(float hitX, float hitY, float &bestX, float &bestY) {
  state = ST_FINE;
  float sumX = 0, sumY = 0; int hits = 0;
  for (float dy = -FINE_RADIUS_MM; dy <= FINE_RADIUS_MM; dy += FINE_STEP_MM * 2) {
    for (float dx = -FINE_RADIUS_MM; dx <= FINE_RADIUS_MM; dx += FINE_STEP_MM * 2) {
      if (abortRequested) return false;
      float x = constrain(hitX + dx, 0.0f, TRAVEL_X_MM);
      float y = constrain(hitY + dy, 0.0f, TRAVEL_Y_MM);
      if (!moveTo(x, y, MAX_SPEED_MM_S)) return false;
      if (probeHere()) { sumX += x; sumY += y; hits++; }
    }
  }
  if (hits == 0) return false;
  bestX = sumX / hits; bestY = sumY / hits;
  return moveTo(bestX, bestY, MAX_SPEED_MM_S);
}

// Light fine-tune after a camera fix: 4x4 probe grid around the centre,
// settle on the centre of the detecting region. Fewer probes than the
// full fineTune — the camera already did the locating.
static bool lightTune(float cx, float cy, float &bestX, float &bestY) {
  state = ST_FINE;
  float sumX = 0, sumY = 0; int hits = 0;
  for (float dy = -LIGHT_RADIUS_MM; dy <= LIGHT_RADIUS_MM; dy += LIGHT_STEP_MM) {
    for (float dx = -LIGHT_RADIUS_MM; dx <= LIGHT_RADIUS_MM; dx += LIGHT_STEP_MM) {
      if (abortRequested) return false;
      float x = constrain(cx + dx, 0.0f, TRAVEL_X_MM);
      float y = constrain(cy + dy, 0.0f, TRAVEL_Y_MM);
      if (!moveTo(x, y, MAX_SPEED_MM_S)) return false;
      if (probeHere()) { sumX += x; sumY += y; hits++; }
    }
  }
  if (hits == 0) return false;
  bestX = sumX / hits; bestY = sumY / hits;
  return moveTo(bestX, bestY, MAX_SPEED_MM_S);
}

static bool startChargingAt(float x, float y) {
  Serial.printf("locked at (%.1f, %.1f) - charging\n", x, y);
  qiEnable(true);
  chargeStartMs = millis();
  couplingLostSinceMs = 0;
  thermalPaused = false;
  state = ST_CHARGING;
  return true;
}

// Camera path: drive straight to the phone centre coordinates, confirm
// with the Qi signal, light-tune. Wrong fix -> local spiral around it.
// Returns false to fall back to the full surface scan.
static bool cameraLocate(float cx, float cy) {
  state = ST_SEARCH;
  driversEnable(true);
  cx = constrain(cx, 0.0f, TRAVEL_X_MM);
  cy = constrain(cy, 0.0f, TRAVEL_Y_MM);
  Serial.printf("camera centre (%.0f, %.0f) - driving there\n", cx, cy);
  if (!moveTo(cx, cy, MAX_SPEED_MM_S)) return false;
  float bx, by;
  if (probeHere() && lightTune(cx, cy, bx, by)) return startChargingAt(bx, by);
  // No receiver at the reported centre: spiral locally around the fix.
  for (float r = SCAN_STEP_MM; r <= LOCAL_RADIUS_MM; r += SCAN_STEP_MM) {
    const float ring[8][2] = {{r,0},{r,r},{0,r},{-r,r},
                              {-r,0},{-r,-r},{0,-r},{r,-r}};
    for (auto &o : ring) {
      if (abortRequested) return false;
      float x = constrain(cx + o[0], 0.0f, TRAVEL_X_MM);
      float y = constrain(cy + o[1], 0.0f, TRAVEL_Y_MM);
      if (!moveTo(x, y, MAX_SPEED_MM_S)) return false;
      if (probeHere() && lightTune(x, y, bx, by))
        return startChargingAt(bx, by);
    }
  }
  Serial.println("camera fix not confirmed - falling back to scan");
  return false;
}

// Locate + charge: camera centre fix if one is queued, else full
// serpentine coarse scan with fine-tune on first hit.
static bool searchPhone() {
  if (!homed && !homeAll()) return false;
  if (haveCentreFix) {
    haveCentreFix = false;
    if (cameraLocate(centreFixX, centreFixY)) return true;
    if (abortRequested) { qiEnable(false); state = ST_IDLE; return false; }
  }
  state = ST_SEARCH;
  driversEnable(true);
  bool leftToRight = true;
  for (float y = 0; y <= TRAVEL_Y_MM; y += SCAN_STEP_MM) {
    float xStart = leftToRight ? 0 : TRAVEL_X_MM;
    float xEnd   = leftToRight ? TRAVEL_X_MM : 0;
    float xStep  = leftToRight ? SCAN_STEP_MM : -SCAN_STEP_MM;
    for (float x = xStart; leftToRight ? (x <= xEnd) : (x >= xEnd); x += xStep) {
      if (abortRequested) { qiEnable(false); state = ST_IDLE; return false; }
      if (!moveTo(x, y, MAX_SPEED_MM_S)) { state = ST_IDLE; return false; }
      if (probeHere()) {
        Serial.printf("receiver near (%.0f, %.0f), fine-tuning...\n", x, y);
        float bx, by;
        if (fineTune(x, y, bx, by)) {
          Serial.printf("locked at (%.1f, %.1f) - charging\n", bx, by);
          qiEnable(true);
          chargeStartMs = millis();
          couplingLostSinceMs = 0;
          thermalPaused = false;
          state = ST_CHARGING;
          return true;
        }
        state = ST_SEARCH; // false alarm, keep scanning
      }
    }
    leftToRight = !leftToRight;
  }
  Serial.println("scan complete: no receiver found");
  state = ST_IDLE;
  return false;
}

static void park() {
  qiEnable(false);
  if (homed) moveTo(0, 0, MAX_SPEED_MM_S);
  driversEnable(false);
  state = ST_IDLE;
  Serial.println("parked");
}

// Manual trigger: BOOT button. The camera unit / app command is the
// intended trigger; the button stays as the no-camera fallback.
static bool phonePlacedTrigger() {
  static bool last = HIGH;
  bool now = digitalRead(PIN_BUTTON);
  bool pressed = (last == HIGH && now == LOW);
  last = now;
  return pressed;
}

// ------------------------------------------------------------------ serial
static void handleSerial() {
  if (!Serial.available()) return;
  String line = Serial.readStringUntil('\n');
  line.trim();
  if (line == "home")        { abortRequested = false; homeAll(); }
  else if (line.startsWith("centre ")) {
    float x, y;
    if (sscanf(line.c_str(), "centre %f %f", &x, &y) == 2) {
      centreFixX = x; centreFixY = y; haveCentreFix = true;
      Serial.printf("centre queued (%.0f, %.0f); run: scan\n", x, y);
    }
  }
  else if (line == "scan")   { abortRequested = false; searchPhone(); }
  else if (line == "park")   { abortRequested = false; park(); }
  else if (line == "stop")   { abortRequested = true; qiEnable(false); driversEnable(false); state = ST_IDLE; Serial.println("stopped"); }
  else if (line == "qi on")  { qiEnable(true);  Serial.println("qi on"); }
  else if (line == "qi off") { qiEnable(false); Serial.println("qi off"); }
  else if (line.startsWith("move ")) {
    float x, y;
    if (sscanf(line.c_str(), "move %f %f", &x, &y) == 2) {
      abortRequested = false; driversEnable(true);
      if (!homed) homeAll();
      moveTo(x, y, MAX_SPEED_MM_S);
      Serial.printf("at (%.1f, %.1f)\n", posX, posY);
    }
  }
  else if (line == "status") {
    const char *names[] = {"IDLE","HOMING","SEARCH","FINE","CHARGING","PARK","FAULT"};
    Serial.printf("state=%s pos=(%.1f,%.1f) homed=%d coil=%.1fC detect=%d\n",
                  names[state], posX, posY, homed, readCoilTempC(),
                  qiReceiverDetected() ? 1 : 0);
  }
  else if (line.length()) Serial.println("commands: home centre X Y scan move X Y qi on|off status stop park");
}

// ------------------------------------------------------------------ main
void setup() {
  Serial.begin(115200);
  pinMode(PIN_X_STEP, OUTPUT); pinMode(PIN_X_DIR, OUTPUT);
  pinMode(PIN_Y_STEP, OUTPUT); pinMode(PIN_Y_DIR, OUTPUT);
  pinMode(PIN_DRV_EN, OUTPUT); pinMode(PIN_QI_EN, OUTPUT);
  pinMode(PIN_LED, OUTPUT);
  pinMode(PIN_X_END, INPUT);   // external pull-ups fitted (34/35 have none)
  pinMode(PIN_Y_END, INPUT);
  pinMode(PIN_QI_DETECT, INPUT);
  pinMode(PIN_BUTTON, INPUT_PULLUP);
  driversEnable(false);
  qiEnable(false);
  Serial.println("DeskQi firmware (design + simulation only)");
  Serial.println("commands: home centre X Y scan move X Y qi on|off status stop park");
}

void loop() {
  handleSerial();

  if (state == ST_IDLE && phonePlacedTrigger()) {
    abortRequested = false;
    searchPhone();
  }

  if (state == ST_CHARGING) {
    float t = readCoilTempC();
    if (!thermalPaused && !isnan(t) && t >= TEMP_CUTOFF_C) {
      thermalPaused = true;
      qiEnable(false);
      Serial.printf("thermal pause at %.1fC\n", t);
    } else if (thermalPaused && !isnan(t) && t <= TEMP_RESUME_C) {
      thermalPaused = false;
      qiEnable(true);
      Serial.printf("thermal resume at %.1fC\n", t);
    }

    if (!thermalPaused && !qiReceiverDetected()) {
      if (couplingLostSinceMs == 0) couplingLostSinceMs = millis();
      if (millis() - couplingLostSinceMs > COUPLING_LOST_MS) {
        Serial.println("phone lifted - parking");
        park();
      }
    } else {
      couplingLostSinceMs = 0;
    }

    if (state == ST_CHARGING && millis() - chargeStartMs > CHARGE_CAP_MS) {
      Serial.println("charge session cap reached - parking");
      park();
    }
  }

  digitalWrite(PIN_LED, state == ST_CHARGING ? HIGH : LOW);
  delay(10);
}
