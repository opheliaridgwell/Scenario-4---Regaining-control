// Leonardo: protected TP5 on A0. D2 switch to GND, open for calibration.
// Plotter: r = rest, c = contract, x = disable and reset.
#include <Mouse.h>

const int button = 2;
int rest = -1, trigger = 0, releaseLevel = 0;
int highFrames = 0, lowFrames = 0, hits = 0;
bool ready = false, closed = false;
// State: 0 need r, 1 need c, 2 preview, 3 live, 4 open switch, 5 retry.
int state = 0;

int readLevel() {
  long sum = 0;
  for (int i = 0; i < 60; i++) {
    sum += analogRead(A0);
    delayMicroseconds(400);
  }
  return sum / 60;
}

void resetDetector() {
  ready = false;
  highFrames = lowFrames = 0;
}

void calibrate(char cmd) {
  resetDetector();
  trigger = releaseLevel = hits = 0;
  state = 0;
  if (cmd == 'x' || cmd == 'r') rest = -1;
  if (cmd == 'x') return;
  if (digitalRead(button) == LOW) {
    state = 4;
    return;
  }
  if (cmd == 'c' && rest < 0) return;
  long sum = 0;
  for (int i = 0; i < 50; i++) {  // About 1.5 s
    sum += readLevel();
    if (digitalRead(button) == LOW) {
      state = 4;
      return;
    }
  }
  int mean = sum / 50;
  if (cmd == 'r') {
    rest = mean;
    state = 1;
  } else if (mean < rest + 4 || mean >= 1020) {
    state = 5;
  } else {
    trigger = rest + (mean - rest) / 2;
    releaseLevel = rest + (mean - rest) / 4;
    state = 2;
  }
}

void setup() {
  pinMode(button, INPUT_PULLUP);
  Serial.begin(9600);
  Mouse.begin();
}

void loop() {
  if (Serial.available()) {
    char cmd = Serial.read();
    if (cmd == 'r' || cmd == 'c' || cmd == 'x') calibrate(cmd);
  }
  int level = readLevel();
  bool nowClosed = digitalRead(button) == LOW;
  if (nowClosed != closed) {
    closed = nowClosed;
    resetDetector();
  }
  if (trigger > 0) {
    state = closed ? 3 : 2;
    if (!ready) {
      if (level <= releaseLevel) lowFrames++;
      else lowFrames = 0;
      if (lowFrames >= 6) ready = true;
    } else {
      if (level >= trigger) highFrames++;
      else highFrames = 0;
      if (highFrames >= 2) {
        hits++;
        if (closed && digitalRead(button) == LOW) Mouse.click(MOUSE_LEFT);
        resetDetector();
      }
    }
  }
  // Numeric output even before calibration. No mouse movement commands.
  if (Serial && Serial.availableForWrite() >= 55) {
    Serial.print("EMG:"); Serial.print(level);
    Serial.print(",Trigger:"); Serial.print(trigger);
    Serial.print(",State:"); Serial.print(state);
    Serial.print(",Ready:"); Serial.print(ready);
    Serial.print(",Hits:"); Serial.println(hits);
  }
}
