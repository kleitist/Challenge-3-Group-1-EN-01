// Sensor and alarm program, Arduino MKR WAN 1300. Learns its own clean-air baseline, then alarms
// when MQ-7 and MQ-9 are both 15 percent above it. See ../../docs (Realisation, Appendix B).
#include <Wire.h>
#include <Adafruit_BME280.h>

Adafruit_BME280 bme;
bool bmeOk = false;

const int MQ_PINS[4] = {A0, A1, A2, A3};   // MQ-2, MQ-7, MQ-9, MQ-135
const int FLAME_PIN = 0;

// Timing (seconds since the board was reset)
const unsigned long WARMUP_S   = 300;   // no alarm, the sensors settle
const unsigned long BASELINE_S = 60;    // learn the clean-air level

// Alarm: both gases this far above their own clean-air level
const float MQ7_RISE = 0.15;
const float MQ9_RISE = 0.15;
const int CONFIRM_COUNT = 3;   // readings in a row above to raise the alarm
const int CLEAR_COUNT = 5;     // readings in a row below to clear it

const int N = 5;
int hist7[N], hist9[N];
int idx = 0, filled = 0;
int highCount = 0, lowCount = 0;
bool alarmOn = false;

long sum7 = 0, sum9 = 0;
int nBase = 0;
bool baseReady = false;
int base7 = 0, base9 = 0;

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

void setup() {
  Serial.begin(115200);
  Serial1.begin(9600);
  analogReadResolution(12);
  pinMode(FLAME_PIN, INPUT);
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
}

void loop() {
  int r2 = analogRead(MQ_PINS[0]);
  int r7 = analogRead(MQ_PINS[1]);
  int r9 = analogRead(MQ_PINS[2]);
  int r135 = analogRead(MQ_PINS[3]);

  hist7[idx] = r7;
  hist9[idx] = r9;
  idx = (idx + 1) % N;
  if (filled < N) filled++;

  int m7 = median5(hist7);
  int m9 = median5(hist9);

  unsigned long t = millis() / 1000;
  const char *state = "WARMUP";

  if (t >= WARMUP_S && t < WARMUP_S + BASELINE_S) {
    state = "BASELINE";
    if (filled >= N) { sum7 += m7; sum9 += m9; nBase++; }
  } else if (t >= WARMUP_S + BASELINE_S) {
    if (!baseReady && nBase > 0) {
      base7 = sum7 / nBase;
      base9 = sum9 / nBase;
      baseReady = true;
    }
    if (!baseReady) {
      state = "BASELINE";
    } else {
      bool high = (m7 > base7 * (1.0 + MQ7_RISE)) && (m9 > base9 * (1.0 + MQ9_RISE));
      if (high) { highCount++; lowCount = 0; }
      else      { lowCount++; highCount = 0; }
      if (!alarmOn && highCount >= CONFIRM_COUNT) alarmOn = true;
      if (alarmOn && lowCount >= CLEAR_COUNT) alarmOn = false;
      state = alarmOn ? "ALARM" : "OK";
    }
  }

  if (bmeOk) {
    Serial.print("T=");  Serial.print(bme.readTemperature());
    Serial.print(" C  RH="); Serial.print(bme.readHumidity());
    Serial.print(" %  ");
  }
  Serial.print("CO2="); Serial.print(readCO2());
  Serial.print("  MQ2="); Serial.print(r2);
  Serial.print(" MQ7="); Serial.print(r7);
  Serial.print(" MQ9="); Serial.print(r9);
  Serial.print(" MQ135="); Serial.print(r135);
  Serial.print("  med7="); Serial.print(m7);
  Serial.print(" med9="); Serial.print(m9);
  Serial.print("  base7="); Serial.print(base7);
  Serial.print(" base9="); Serial.print(base9);
  Serial.print("  flame="); Serial.print(digitalRead(FLAME_PIN));
  Serial.print("  state=");
  Serial.println(state);
  delay(1000);
}
