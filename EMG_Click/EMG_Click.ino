// Leonardo, protected TP5 on A0. Leave D2 unused. No timer. Send off to stop clicks.
// Serial Plotter: 9600 baud, New Line. Send r, c, on, off or x.
// State 0 = need rest, 1 = need contraction, 2 = preview, 3 = live,
// 5 = calibration failed, 6 = recording rest, 7 = recording contraction.
#include <Mouse.h>

int state = 0, trigger = 0, releaseLevel = 0;
int highFrames = 0, lowFrames = 0;
bool ready = false;
unsigned int hits = 0;

// One level is the average of about 30 ms of rectified EMG.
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

void stopMouse() {
  if (state == 3) state = 2;
  resetDetector();
}

long total = 0, squares = 0;
int frames = 0, above = 0, runLength = 0, longest = 0;

void command(const char *cmd) {
  // Only an exact "on" after successful calibration can enable clicks.
  stopMouse();
  if (strcmp(cmd, "on") == 0 && state == 2) {
    state = 3;
  } else if (strcmp(cmd, "x") == 0 || strcmp(cmd, "r") == 0) {
    trigger = releaseLevel = hits = 0;
    frames = total = squares = 0;
    state = cmd[0] == 'r' ? 6 : 0;
  } else if (strcmp(cmd, "c") == 0 && trigger > 0 && state != 7) {
    hits = frames = above = runLength = longest = 0;
    state = 7;
  }
  // "off" keeps the calibration. "x" also clears it.
}

void readCommands() {
  static char line[4];
  static int used = 0;
  while (Serial.available()) {
    char ch = Serial.read();
    if (ch == '\n' || ch == '\r') {
      if (used > 0 && used <= 3) {
        line[used] = 0;
        command(line);
      }
      used = 0;
    } else {
      stopMouse();  // Disable immediately, even on a partial command.
      if (used < 3 && ch >= 'a' && ch <= 'z') line[used++] = ch;
      else used = 4;  // Ignore malformed lines until the next newline.
    }
  }
}

void calibrate(int v) {
  if (v >= 1020) {
    state = 5;
    return;
  }
  frames++;
  if (state == 6) {
    total += v;
    squares += (long)v * v;
    if (frames == 100) {
      float mean = total / 100.0;
      float variance = (squares - mean * total) / 99.0;
      float sd = sqrt(max(0.0f, variance));
      trigger = ceil(mean + max(4.0f, 2.5f * sd));
      releaseLevel = ceil(mean + max(1.0f, sd));
      state = 1;
    }
  } else {
    if (v >= trigger) {
      above++;
      runLength++;
      if (runLength > longest) longest = runLength;
    } else runLength = 0;
    if (frames == 50) state = (above >= 13 && longest >= 2) ? 2 : 5;
  }
}

void detectClick(int v) {
  if (!ready) {
    if (v <= releaseLevel) lowFrames++;
    else lowFrames = 0;
    if (lowFrames >= 6) ready = true;
  } else {
    if (v >= trigger) highFrames++;
    else highFrames = 0;
    if (highFrames >= 2) {
      hits++;
      if (state == 3 && Serial && !Serial.available()) Mouse.click(MOUSE_LEFT);
      resetDetector();
    }
  }
}

void setup() {
  Serial.begin(9600);
  Mouse.begin();
}

void loop() {
  int level = readLevel();
  readCommands();
  if (state == 3 && !Serial) stopMouse();
  if (state == 6 || state == 7) calibrate(level);
  else if (state == 2 || state == 3) detectClick(level);

  if (Serial && Serial.availableForWrite() >= 60) {
    Serial.print("EMG:"); Serial.print(level);
    Serial.print(",Trigger:"); Serial.print(trigger);
    Serial.print(",Off:"); Serial.print(releaseLevel);
    Serial.print(",State:"); Serial.print(state);
    Serial.print(",Ready:"); Serial.print(ready);
    Serial.print(",Hits:"); Serial.println(hits);
  }
}
