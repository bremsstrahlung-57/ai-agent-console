// Agent console, demo version: host sends agent events over USB serial,
// device shows lanes and sends ALLOW / DENY back. No WiFi, no audio.
// btn1 (GPIO7) = ALLOW, btn2 (GPIO15) = DENY, wheel = change focus.
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ILI9341.h>

#define TFT_CS 10
#define TFT_DC 8
#define TFT_RST 9
#define ENC_CLK 4
#define ENC_DT 5
#define ENC_SW 6
#define BTN_ALLOW 7
#define BTN_DENY 15
#define LED_PIN 21

#define C_BG 0x0884
#define C_FG 0xDF3E
#define C_MUT 0x7C75
#define C_RUN 0x4E9F
#define C_BLK 0xFD84
#define C_DONE 0x6F34
#define C_SEL 0x1107

#define S_RUN 0
#define S_BLK 1
#define S_DONE 2
#define MAXA 4

Adafruit_ILI9341 tft(&SPI, TFT_DC, TFT_CS, TFT_RST);

struct Agent {
  char id[16]; char task[36]; char last[40]; char q[72];
  int state; unsigned long t0, t1;
};
Agent ag[MAXA];
int nag = 0, focus = 0;
bool dirty = true, full = true, ledOn = false;
unsigned long lastDraw = 0, lastLed = 0;
char line[256];
int lineLen = 0;

// 0 = wheel click (unused), 1 = ALLOW, 2 = DENY
uint8_t btnPin[3] = {ENC_SW, BTN_ALLOW, BTN_DENY};
bool btnLast[3] = {HIGH, HIGH, HIGH};
unsigned long btnT[3] = {0, 0, 0};
uint8_t encLast = 0;
int8_t encAcc = 0;

// 1 = pressed, 2 = released, 0 = nothing
int edge(int i) {
  bool v = digitalRead(btnPin[i]);
  if (v != btnLast[i] && millis() - btnT[i] > 25) { btnT[i] = millis(); btnLast[i] = v; return v ? 2 : 1; }
  return 0;
}

int readEnc() {
  static const int8_t tbl[16] = {0,-1,1,0, 1,0,0,-1, -1,0,0,1, 0,1,-1,0};
  uint8_t s = (digitalRead(ENC_CLK) << 1) | digitalRead(ENC_DT);
  encAcc += tbl[(encLast << 2) | s];
  encLast = s;
  if (encAcc >= 4) { encAcc = 0; return 1; }
  if (encAcc <= -4) { encAcc = 0; return -1; }
  return 0;
}

// Pull "key":"value" out of a flat JSON line.
bool getStr(const char* s, const char* key, char* out, size_t n) {
  char pat[24];
  snprintf(pat, sizeof pat, "\"%s\":\"", key);
  const char* p = strstr(s, pat);
  if (!p) return false;
  p += strlen(pat);
  size_t i = 0;
  while (*p && *p != '"' && i < n - 1) { if (*p == '\\' && p[1]) p++; out[i++] = *p++; }
  out[i] = 0;
  return true;
}

int findAgent(const char* id, bool create) {
  for (int i = 0; i < nag; i++) if (!strcmp(ag[i].id, id)) return i;
  if (!create || nag >= MAXA) return -1;
  memset(&ag[nag], 0, sizeof(Agent));
  strncpy(ag[nag].id, id, 15);
  ag[nag].t0 = millis();
  return nag++;
}

void handleLine(const char* s) {
  char t[12], id[16], v[16];
  if (!getStr(s, "t", t, sizeof t) || !getStr(s, "id", id, sizeof id)) return;
  int i = findAgent(id, !strcmp(t, "reg"));
  if (i < 0) return;
  if (!strcmp(t, "reg")) {
    getStr(s, "task", ag[i].task, sizeof ag[i].task);
    ag[i].state = S_RUN; ag[i].t0 = millis(); ag[i].t1 = 0;
  } else if (!strcmp(t, "log")) {
    getStr(s, "text", ag[i].last, sizeof ag[i].last);
  } else if (!strcmp(t, "ask")) {
    getStr(s, "q", ag[i].q, sizeof ag[i].q);
    ag[i].state = S_BLK;
  } else if (!strcmp(t, "state") && getStr(s, "s", v, sizeof v)) {
    if (!strcmp(v, "done")) { ag[i].state = S_DONE; ag[i].t1 = millis(); }
    else if (!strcmp(v, "blocked")) ag[i].state = S_BLK;
    else { ag[i].state = S_RUN; ag[i].t1 = 0; }
  }
  dirty = true;
}

void readSerial() {
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\n') { line[lineLen] = 0; if (lineLen && line[0] == '{') handleLine(line); lineLen = 0; }
    else if (c != '\r' && lineLen < (int)sizeof(line) - 1) line[lineLen++] = c;
  }
}

void answer(bool ok) {
  if (!nag || ag[focus].state != S_BLK) return;
  Serial.printf("{\"t\":\"answer\",\"id\":\"%s\",\"approve\":%s}\n", ag[focus].id, ok ? "true" : "false");
  ag[focus].state = S_RUN;
  ag[focus].q[0] = 0;
  strncpy(ag[focus].last, ok ? "allowed by you" : "denied by you", 39);
  dirty = true;
}

uint16_t stateColor(int s) { return s == S_RUN ? C_RUN : s == S_BLK ? C_BLK : C_DONE; }

void draw() {
  if (full) { tft.fillScreen(C_BG); full = false; }
  tft.setTextWrap(false);
  int waiting = 0;
  for (int i = 0; i < nag; i++) if (ag[i].state == S_BLK) waiting++;
  tft.fillRect(0, 0, 240, 26, C_BG);
  tft.setTextSize(1); tft.setTextColor(C_MUT);
  tft.setCursor(8, 9); tft.print("agent console");
  tft.setCursor(150, 9); tft.printf("%d waiting", waiting);
  for (int i = 0; i < MAXA; i++) {
    int y = 30 + i * 52;
    tft.fillRect(0, y, 240, 50, (i == focus && i < nag) ? C_SEL : C_BG);
    if (i >= nag) continue;
    if (i == focus) tft.fillRect(0, y, 3, 50, C_RUN);
    tft.fillCircle(16, y + 16, 5, stateColor(ag[i].state));
    tft.setTextColor(C_FG); tft.setTextSize(2); tft.setCursor(30, y + 6); tft.print(ag[i].id);
    unsigned long e = ((ag[i].t1 ? ag[i].t1 : millis()) - ag[i].t0) / 1000;
    tft.setTextSize(1); tft.setTextColor(C_MUT);
    tft.setCursor(190, y + 10); tft.printf("%02lu:%02lu", e / 60, e % 60);
    tft.setCursor(30, y + 30); tft.print(ag[i].last[0] ? ag[i].last : ag[i].task);
  }
  tft.fillRect(0, 242, 240, 54, C_BG);
  if (nag && ag[focus].state == S_BLK) {
    tft.drawRect(2, 244, 236, 50, C_BLK);
    tft.setTextSize(1); tft.setTextColor(C_BLK); tft.setCursor(8, 250); tft.print("ALLOW?");
    tft.setTextWrap(true); tft.setTextColor(C_FG); tft.setCursor(8, 264); tft.print(ag[focus].q);
    tft.setTextWrap(false);
  }
  tft.fillRect(0, 300, 240, 20, C_BG);
  tft.setTextSize(1); tft.setTextColor(C_MUT); tft.setCursor(8, 306);
  tft.print("wheel: focus  btn1: ALLOW  btn2: DENY");
}

void setup() {
  Serial.begin(115200);
  pinMode(ENC_CLK, INPUT_PULLUP); pinMode(ENC_DT, INPUT_PULLUP); pinMode(ENC_SW, INPUT_PULLUP);
  pinMode(BTN_ALLOW, INPUT_PULLUP); pinMode(BTN_DENY, INPUT_PULLUP);
  pinMode(LED_PIN, OUTPUT);
  encLast = (digitalRead(ENC_CLK) << 1) | digitalRead(ENC_DT);
  SPI.begin(12, 13, 11, 10);
  tft.begin(); tft.setRotation(0);
  Serial.println("{\"t\":\"hello\"}");
}

void loop() {
  readSerial();
  int d = readEnc();
  if (d && nag) { focus = (focus + d + nag) % nag; dirty = true; }
  edge(0);
  if (edge(1) == 1) answer(true);
  if (edge(2) == 1) answer(false);
  if (dirty || millis() - lastDraw > 1000) { draw(); dirty = false; lastDraw = millis(); }
  bool anyBlk = false;
  for (int i = 0; i < nag; i++) if (ag[i].state == S_BLK) anyBlk = true;
  if (anyBlk) { if (millis() - lastLed > 500) { lastLed = millis(); ledOn = !ledOn; digitalWrite(LED_PIN, ledOn); } }
  else if (ledOn) { ledOn = false; digitalWrite(LED_PIN, LOW); }
}
