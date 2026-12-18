#include <Mouse.h>

const int slowStep = 4, fastStep = 10;
const int pins[2] = {A0, A1};
int emg[2], threshold[2], releaseAt[2];
float rest[2], noise[2], leftTest[2], rightTest[2];
long total[2], squares[2];
int state = 0, frames = 0;
int direction = 0, lastRequest = 0, held = 0, quiet = 0;
bool ready = false;

// Average both channels over the same ~30 ms window. Discard the
// first reading after changing ADC channels.
void sampleBoth() {
  long sum[2] = {0, 0};
  for (int k = 0; k < 30; k++) {
    for (int i = 0; i < 2; i++) {
      analogRead(pins[i]);
      sum[i] += analogRead(pins[i]);
    }
    delayMicroseconds(550);
  }
  for (int i = 0; i < 2; i++) emg[i] = sum[i] / 30;
}

void stopMotion() {
  ready = false;
  direction = lastRequest = held = quiet = 0;
}

void command(const char *cmd) {
  stopMotion();
  if (state == 3) state = 2;
  if (!strcmp(cmd, "off")) return;  // keep calibration
  if (!strcmp(cmd, "on") && state == 2) {
    state = 3;  // no time limit
    return;
  }
  if (!strcmp(cmd, "x") || !strcmp(cmd, "r")) {
    threshold[0] = threshold[1] = 0;
    state = cmd[0] == 'r' ? 6 : 0;
  } else if (!strcmp(cmd, "left") && state == 1) {
    state = 7;
  } else if (!strcmp(cmd, "right") && state == 4) {
    state = 8;
  } else return;
  frames = 0;
  for (int i = 0; i < 2; i++) total[i] = squares[i] = 0;
}

void readCommands() {
  static char line[6];
  static int n = 0;
  while (Serial.available()) {
    char ch = Serial.read();
    if (ch == '\n' || ch == '\r') {
      if (n > 0 && n <= 5) {
        line[n] = 0;
        command(line);
      }
      n = 0;
    } else {
      if (state == 3) command("off"); // stop on the first incoming byte
      if (n < 5 && ch >= 'a' && ch <= 'z') line[n++] = ch;
      else n = 6;
    }
  }
}

// For each muscle, compare its intended contraction with both rest
// and the activity measured while the other muscle was contracting.
void setThresholds() {
  for (int i = 0; i < 2; i++) {
    float active = (i == 0) ? leftTest[i] : rightTest[i];
    float other  = (i == 0) ? rightTest[i] : leftTest[i];
    float base = max(rest[i], other);
    float floorLevel = rest[i] + max(4.0f, 2.5f * noise[i]);
    if (active < floorLevel || active - base < 4) {
      state = 5;
      threshold[0] = threshold[1] = 0;
      return;
    }
    threshold[i] = ceil(max(floorLevel, (base + active) / 2));
    releaseAt[i] = ceil(rest[i] + max(1.0f, noise[i]));
  }
  state = 2;
}

void calibrate() {
  int target = state == 6 ? 100 : 50;
  for (int i = 0; i < 2; i++) {
    total[i] += emg[i];
    squares[i] += (long)emg[i] * emg[i];
  }
  if (++frames < target) return;
  for (int i = 0; i < 2; i++) {
    float mean = (float)total[i] / frames;
    if (state == 6) {
      rest[i] = mean;
      float variance = (squares[i] - mean * total[i]) / (frames - 1);
      noise[i] = sqrt(max(0.0f, variance));
    } else if (state == 7) leftTest[i] = mean;
    else rightTest[i] = mean;
  }
  if (state == 6) state = 1;
  else if (state == 7) state = 4;
  else setThresholds();
}

void moveCursor() {
  bool left = emg[0] >= threshold[0];
  bool right = emg[1] >= threshold[1];
  if (left && right) {
    stopMotion(); // require both muscles to relax before restarting
    return;
  }
  if (!ready) {
    if (emg[0] <= releaseAt[0] && emg[1] <= releaseAt[1]) quiet++;
    else quiet = 0;
    if (quiet >= 6) ready = true;
    return;
  }
  int request = left ? -1 : (right ? 1 : 0);
  if (request != lastRequest) held = 0;
  lastRequest = request;
  direction = 0;
  if (request == 0) return;
  if (held < 12) held++;
  if (held < 2) return;  // ignore single spikes
  direction = request;
  int stepSize = held < 12 ? slowStep : fastStep;
  if (state == 3 && Serial && !Serial.available())
    Mouse.move(direction * stepSize, 0, 0);
}

void setup() {
  Serial.begin(9600);
  Mouse.begin();
}

void loop() {
  sampleBoth();
  readCommands();
  if (state == 3 && !Serial) command("off");
  if (emg[0] >= 1020 || emg[1] >= 1020) {
    stopMotion();
    state = 5;
  } else if (state >= 6) calibrate();
  else if (state == 2 || state == 3) moveCursor();

  if (Serial && Serial.availableForWrite() >= 60) {
    Serial.print("L:"); Serial.print(emg[0]);
    Serial.print(",R:"); Serial.print(emg[1]);
    Serial.print(",LT:"); Serial.print(threshold[0]);
    Serial.print(",RT:"); Serial.print(threshold[1]);
    Serial.print(",State:"); Serial.print(state);
    Serial.print(",Ready:"); Serial.print(ready);
    Serial.print(",Dir:"); Serial.println(direction);
  }
}
