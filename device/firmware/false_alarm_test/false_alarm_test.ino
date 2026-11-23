// False-alarm test (validation T5) for the sensor node. Board: Arduino MKR WAN 1300.
// Same alarm logic as sensor_alarm.ino, plus a test frame: after the 5-minute warm-up and the
// 1-minute baseline it watches 30 minutes of clean air and prints a result block at the end.
#include <Wire.h>
#include <Adafruit_BME280.h>

Adafruit_BME280 bme;
bool bmeOk = false;

const int MQ_PINS[4] = {A0, A1, A2, A3};   // MQ-2 (not fitted), MQ-7, MQ-9, MQ-135

// --- alarm program (same as the program under test) ---
const unsigned long WARMUP_S   = 300;   // no alarm, the sensors settle
const unsigned long BASELINE_S = 60;    // learn the clean-air level
const float MQ7_RISE = 0.15;
const float MQ9_RISE = 0.15;
const int CONFIRM_COUNT = 3;
const int CLEAR_COUNT = 5;

// --- false-alarm test (T5) ---
const unsigned long TEST_S = 1800;       // 30 minutes of clean air after the baseline
const bool PRINT_EVERY_SECOND = false;   // true = one line per second (for timing tests)

const int N = 5;
int hist7[N], hist9[N];
int idx = 0, filled = 0;
int highCount = 0, lowCount = 0;
bool alarmOn = false;

long sum7 = 0, sum9 = 0;
int nBase = 0;
bool baseReady = false;
int base7 = 0, base9 = 0;

// test bookkeeping
unsigned long testStartMs = 0, alarmStartMs = 0, lastMinuteMs = 0;
bool testRunning = false, testDone = false;
int alarmEvents = 0;
unsigned long alarmSeconds = 0;
long glitches = 0;                 // single readings far from their median
int max7 = 0, max9 = 0;            // highest medians seen during the test
int co2Min = 32000, co2Max = 0, co2Bad = 0;
float tMin = 99, tMax = -99;

int median5(const int *a) {
  int b[N];
  for (int i = 0; i < N; i++) b[i] = a[i];
  for (int i = 1; i < N; i++) {
    int k = b[i], j = i - 1;
    while (j >= 0 && b[j] > k) { b[j + 1] = b[j]; j--; }
    b[j + 1] = k;
  }
  return b[N / 2];
}

int readCO2() {
  byte cmd[9] = {0xFF, 0x01, 0x86, 0x00, 0x00, 0x00, 0x00, 0x00, 0x79};
  byte resp[9];
  while (Serial1.available()) Serial1.read();
  Serial1.write(cmd, 9);
  delay(100);
  if (Serial1.available() < 9) return -1;
  for (int i = 0; i < 9; i++) resp[i] = Serial1.read();
  if (resp[0] != 0xFF || resp[1] != 0x86) return -1;
  return resp[2] * 256 + resp[3];
}

long pct(int value, int base) {
  if (base <= 0) return 0;
  return ((long)(value - base) * 100L) / base;
}

void printSummary() {
  Serial.println("==== T5 RESULT ====");
  Serial.print("alarm events: "); Serial.println(alarmEvents);
  Serial.print("seconds in ALARM: "); Serial.println(alarmSeconds);
  Serial.print("baseline MQ7/MQ9: "); Serial.print(base7); Serial.print(" / "); Serial.println(base9);
  Serial.print("highest median MQ7: "); Serial.print(max7); Serial.print(" ("); Serial.print(pct(max7, base7)); Serial.println(" % vs baseline)");
  Serial.print("highest median MQ9: "); Serial.print(max9); Serial.print(" ("); Serial.print(pct(max9, base9)); Serial.println(" % vs baseline)");
  Serial.print("single-reading glitches: "); Serial.println(glitches);
  Serial.print("CO2 min/max: "); Serial.print(co2Min); Serial.print(" / "); Serial.print(co2Max);
  Serial.print("  (bad reads: "); Serial.print(co2Bad); Serial.println(")");
  Serial.print("temperature min/max: "); Serial.print(tMin, 1); Serial.print(" / "); Serial.println(tMax, 1);
  Serial.println(alarmEvents == 0 ? "RESULT: PASS (no alarm in clean air)" : "RESULT: FAIL (alarm in clean air)");
}

void setup() {
  Serial.begin(115200);
  Serial1.begin(9600);
  analogReadResolution(12);
  bmeOk = bme.begin(0x76);
  if (bmeOk) {
    bme.setSampling(Adafruit_BME280::MODE_NORMAL,
                    Adafruit_BME280::SAMPLING_X1,
                    Adafruit_BME280::SAMPLING_X1,
                    Adafruit_BME280::SAMPLING_X1,
                    Adafruit_BME280::FILTER_OFF,
                    Adafruit_BME280::STANDBY_MS_500);
  }
  delay(1000);
  Serial.println(bmeOk ? "BME280 OK" : "BME280 NOT FOUND");
  Serial.println("# T5: 5 min warm-up, 1 min baseline, then 30 min test. Keep the air clean.");
}

void loop() {
  int r7 = analogRead(MQ_PINS[1]);
  int r9 = analogRead(MQ_PINS[2]);
  int r135 = analogRead(MQ_PINS[3]);

  hist7[idx] = r7;
  hist9[idx] = r9;
  idx = (idx + 1) % N;
  if (filled < N) filled++;
  int m7 = median5(hist7);
  int m9 = median5(hist9);

  int co2 = readCO2();
  float temp = bmeOk ? bme.readTemperature() : 0;

  unsigned long nowMs = millis();
  unsigned long t = nowMs / 1000;
  const char *state = "WARMUP";

  if (t >= WARMUP_S && t < WARMUP_S + BASELINE_S) {
    state = "BASELINE";
    if (filled >= N) { sum7 += m7; sum9 += m9; nBase++; }
  } else if (t >= WARMUP_S + BASELINE_S) {
    if (!baseReady && nBase > 0) {
      base7 = sum7 / nBase;
      base9 = sum9 / nBase;
      baseReady = true;
      testRunning = true;
      testStartMs = nowMs;
      lastMinuteMs = nowMs;
      Serial.print("# TEST START  base7="); Serial.print(base7);
      Serial.print(" base9="); Serial.println(base9);
    }
    if (!baseReady) {
      state = "BASELINE";
    } else {
      bool was = alarmOn;
      bool high = (m7 > base7 * (1.0 + MQ7_RISE)) && (m9 > base9 * (1.0 + MQ9_RISE));
      if (high) { highCount++; lowCount = 0; }
      else      { lowCount++; highCount = 0; }
      if (!alarmOn && highCount >= CONFIRM_COUNT) alarmOn = true;
      if (alarmOn && lowCount >= CLEAR_COUNT) alarmOn = false;
      if (!was && alarmOn) {
        alarmStartMs = nowMs;
        if (testRunning) alarmEvents++;
        Serial.print("ALARM START  t="); Serial.print(t);
        Serial.print("s  med7="); Serial.print(m7); Serial.print(" med9="); Serial.println(m9);
      }
      if (was && !alarmOn) {
        if (testRunning) alarmSeconds += (nowMs - alarmStartMs) / 1000;
        Serial.print("ALARM END    t="); Serial.print(t);
        Serial.print("s  med7="); Serial.print(m7); Serial.print(" med9="); Serial.println(m9);
      }
      state = alarmOn ? "ALARM" : "OK";
    }
  }

  // statistics, only while the test runs
  if (testRunning) {
    if (m7 > max7) max7 = m7;
    if (m9 > max9) max9 = m9;
    if (filled >= N) {
      if (abs(r7 - m7) > m7 / 4) glitches++;
      if (abs(r9 - m9) > m9 / 4) glitches++;
    }
    if (co2 < 0) co2Bad++;
    else { if (co2 < co2Min) co2Min = co2; if (co2 > co2Max) co2Max = co2; }
    if (bmeOk) { if (temp < tMin) tMin = temp; if (temp > tMax) tMax = temp; }

    if (nowMs - testStartMs >= TEST_S * 1000UL) {
      if (alarmOn) alarmSeconds += (nowMs - alarmStartMs) / 1000;
      testRunning = false;
      testDone = true;
      printSummary();
    }
  }

  if (PRINT_EVERY_SECOND) {
    Serial.print("t="); Serial.print(t);
    Serial.print("  CO2="); Serial.print(co2);
    Serial.print("  MQ7="); Serial.print(r7);
    Serial.print(" MQ9="); Serial.print(r9);
    Serial.print(" MQ135="); Serial.print(r135);
    Serial.print("  med7="); Serial.print(m7);
    Serial.print(" med9="); Serial.print(m9);
    Serial.print("  state="); Serial.println(state);
  }

  // one line per minute
  if (nowMs - lastMinuteMs >= 60000UL || (!baseReady && t % 60 == 0 && nowMs - lastMinuteMs >= 1000UL)) {
    lastMinuteMs = nowMs;
    if (testDone) {
      printSummary();
    } else {
      Serial.print("t="); Serial.print(t); Serial.print("s  "); Serial.print(state);
      Serial.print("  med7="); Serial.print(m7); Serial.print(" med9="); Serial.print(m9);
      Serial.print("  base7="); Serial.print(base7); Serial.print(" base9="); Serial.print(base9);
      Serial.print("  max7="); Serial.print(pct(max7, base7)); Serial.print("% max9="); Serial.print(pct(max9, base9));
      Serial.print("%  alarms="); Serial.print(alarmEvents);
      Serial.print("  CO2="); Serial.print(co2);
      Serial.print("  T="); Serial.println(temp, 1);
    }
  }
  delay(1000);
}
