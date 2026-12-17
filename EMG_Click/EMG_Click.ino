// Leonardo: protected TP5 on A0. D2 switch to GND, open for calibration.
// Plotter: r = rest, c = contract, x = disable and reset.
#include <Mouse.h>

const int button = 2;
int trigger = 0, releaseLevel = 0;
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

// Baseline SD method: https://pmc.ncbi.nlm.nih.gov/articles/PMC10594734/
// Demo settings below are starting points for this circuit, not universal.
const float sensitivitySD = 2.5;
int candidate = 0;

void calibrate(char cmd) {
  resetDetector();
  trigger = hits = state = 0;
  if (cmd != 'c') candidate = releaseLevel = 0;
  if (cmd == 'x') return;
  if (digitalRead(button) == LOW) {
    state = 4;
    return;
  }
  if (cmd == 'c' && candidate == 0) return;

  int n = (cmd == 'r') ? 100 : 50; // 3 s rest or 1.5 s contraction
  long sum = 0, squares = 0;
  int above = 0, run = 0, longest = 0;
  for (int i = 0; i < n; i++) {
    int v = readLevel();
    if (digitalRead(button) == LOW) {
      state = 4;
      return;
    }
    if (v >= 1020) {
      state = 5;
      return;
    }
    sum += v;
    squares += (long)v * v;
    if (v >= candidate) {
      above++;
      run++;
      if (run > longest) longest = run;
    } else run = 0;
  }

  if (cmd == 'r') {
    float mean = (float)sum / n;
    float variance = (squares - mean * sum) / (n - 1);
    float sd = sqrt(max(0.0f, variance));
    candidate = ceil(mean + max(4.0f, sensitivitySD * sd));
    releaseLevel = ceil(mean + max(1.0f, sd));
    state = 1;
  } else if (longest < 2 || above < 13) {
    state = 5;  // Too little time above threshold. Retry c or repeat r.
  } else {
    trigger = candidate;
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
  if (Serial && Serial.availableForWrite() >= 60) {
    Serial.print("EMG:"); Serial.print(level);
    Serial.print(",Trigger:"); Serial.print(candidate);
    Serial.print(",Off:"); Serial.print(releaseLevel);
    Serial.print(",State:"); Serial.print(state);
    Serial.print(",Ready:"); Serial.print(ready);
    Serial.print(",Hits:"); Serial.println(hits);
  }
}

