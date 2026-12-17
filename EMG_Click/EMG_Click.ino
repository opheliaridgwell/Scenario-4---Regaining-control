// Arduino Leonardo. Protected TP5 signal on A0. Enable switch: D2 to GND.
// Switch open = preview only. Calibrate with r (rest), then c (contract).
#include <Mouse.h>

const int emgPin = A0;
const int switchPin = 2;
int rest = -1, onLevel = 0, offLevel = 0;
int highCount = 0, lowCount = 0;
bool calibrated = false, ready = false, enabled = false;

// TP5 is already rectified. Average 30 ms of samples to smooth the peaks.
int readEMG() {
  long sum = 0;
  int count = 0;
  unsigned long start = millis();
  while (millis() - start < 30) {
    sum += analogRead(emgPin);
    count++;
  }
  return sum / count;
}

int measureLevel() {
  long sum = 0;
  for (int i = 0; i < 60; i++) sum += readEMG();
  return sum / 60;
}

void setup() {
  pinMode(switchPin, INPUT_PULLUP);
  Serial.begin(9600);
  Mouse.begin();
}

void loop() {
  bool closed = digitalRead(switchPin) == LOW;
  if (closed != enabled) {
    enabled = closed;
    ready = false;
    highCount = lowCount = 0;
    Serial.println(enabled ? "Switch ON" : "Preview only");
  }

  if (Serial.available()) {
    char cmd = Serial.read();
    if (cmd == 'r' || cmd == 'c') {
      calibrated = ready = false;
      highCount = lowCount = 0;
      if (enabled) {
        Serial.println("Open D2 switch first");
      } else if (cmd == 'r') {
        rest = measureLevel();
        Serial.print("Rest = "); Serial.println(rest);
      } else if (rest < 0) {
        Serial.println("Send r first");
      } else {
        int active = measureLevel();
        Serial.print("Contract = "); Serial.println(active);
        int gap = active - rest;
        if (gap < 4 || active >= 1020) {
          Serial.println("Check signal and repeat r, c");
        } else {
          onLevel = rest + gap / 2;
          offLevel = rest + gap / 4;
          calibrated = true;
          Serial.print("Trigger = "); Serial.println(onLevel);
          Serial.print("Release = "); Serial.println(offLevel);
        }
      }
      return;
    }
  }

  int level = readEMG();
  if (!calibrated) return;

  if (!ready) {
    if (level <= offLevel) lowCount++;
    else lowCount = 0;
    if (lowCount >= 6) {  // Relax for about 180 ms before another click.
      ready = true;
      lowCount = 0;
      Serial.println("READY");
    }
  } else {
    if (level >= onLevel) highCount++;
    else highCount = 0;
    if (highCount >= 2) {
      ready = false;
      highCount = 0;
      if (enabled && digitalRead(switchPin) == LOW) {
        Mouse.click(MOUSE_LEFT);
        Serial.println("CLICK");
      } else {
        Serial.println("TEST CLICK");
      }
    }
  }
}
