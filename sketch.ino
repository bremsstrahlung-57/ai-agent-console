// Agent console, steps 1-3: UI + input + fake agents. ESP32-S3-DevKitC-1.
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ILI9341.h>

#define TFT_CS 10
#define TFT_DC 8
#define TFT_RST 9
#define ENC_CLK 4
#define ENC_DT 5
#define ENC_SW 6
#define BTN_TALK 7
#define BTN_BACK 15
#define LED_PIN 21

#define C_BG 0x0884
#define C_FG 0xDF3E
#define C_MUT 0x7C75
#define C_RUN 0x4E9F
#define C_BLK 0xFD84
#define C_DONE 0x6F34
#define C_SEL 0x1107
#define C_BAR 0x0A4C

Adafruit_ILI9341 tft(&SPI, TFT_DC, TFT_CS, TFT_RST);

enum State { RUN, BLK, DONE };
enum View { LANES, DETAIL, ASK };

struct Agent {
  const char* name; const char* task; const char* ask;
  int total, askAt, state, p, el; bool asked;
  char log[6][34]; int n;
};

Agent ag[3] = {
  {"refactor", "Refactor auth module", "Delete 14 unused files in /auth/legacy?", 22, 8, RUN, 0, 0, false, {}, 0},
  {"ci-fix", "Fix flaky CI tests", "Re-run the full suite on main? About 12 min.", 26, 13, RUN, 0, 0, false, {}, 0},
  {"papers", "Summarize 40 papers", "", 34, -1, RUN, 0, 0, false, {}, 0}
};

View view = LANES;
int focus = 0, sel = 0;
bool dirty = true, full = true, listening = false, ledOn = false;
unsigned long lastTick = 0, lastLed = 0;
char toastMsg[40] = ""; unsigned long toastUntil = 0;

struct Btn { uint8_t pin; bool last; unsigned long t; };
Btn bClick = {ENC_SW, HIGH, 0}, bTalk = {BTN_TALK, HIGH, 0}, bBack = {BTN_BACK, HIGH, 0};

void setToast(const char* m) { strncpy(toastMsg, m, 39); toastMsg[39] = 0; toastUntil = millis() + 1800; }

// returns 1 on press, 2 on release, 0 otherwise
int edge(Btn& b) {
  bool v = digitalRead(b.pin);
  if (v != b.last && millis() - b.t > 25) { b.t = millis(); b.last = v; return v ? 2 : 1; }
  return 0;
}

uint8_t encLast = 0; int8_t encAcc = 0;
int readEnc() {
  static const int8_t tbl[16] = {0,-1,1,0, 1,0,0,-1, -1,0,0,1, 0,1,-1,0};
  uint8_t s = (digitalRead(ENC_CLK) << 1) | digitalRead(ENC_DT);
  encAcc += tbl[(encLast << 2) | s];
  encLast = s;
  if (encAcc >= 4) { encAcc = 0; return 1; }
  if (encAcc <= -4) { encAcc = 0; return -1; }
  return 0;
}

void pushLog(Agent& a, const char* t) {
  if (a.n == 6) { for (int i = 1; i < 6; i++) strcpy(a.log[i - 1], a.log[i]); a.n = 5; }
  strncpy(a.log[a.n], t, 33); a.log[a.n][33] = 0; a.n++;
  Serial.printf("{\"t\":\"agent.log\",\"agent\":\"%s\",\"text\":\"%s\"}\n", a.name, t);
}

uint16_t stateColor(int s) { return s == RUN ? C_RUN : s == BLK ? C_BLK : C_DONE; }
const char* stateName(int s) { return s == RUN ? "running" : s == BLK ? "blocked" : "done"; }

void footer(const char* t) {
  tft.fillRect(0, 300, 240, 20, C_BG);
  tft.setTextSize(1); tft.setTextColor(C_MUT); tft.setCursor(8, 306); tft.print(t);
}

void drawLanes() {
  tft.setTextWrap(false);
  int waiting = 0;
  for (auto& a : ag) if (a.state == BLK) waiting++;
  tft.fillRect(0, 0, 240, 26, C_BG);
  tft.setTextSize(1); tft.setTextColor(C_MUT);
  tft.setCursor(8, 9); tft.print("agents");
  tft.setCursor(150, 9); tft.printf("%d waiting", waiting);
  for (int i = 0; i < 3; i++) {
    Agent& a = ag[i]; int y = 30 + i * 68;
    tft.fillRect(0, y, 240, 64, i == focus ? C_SEL : C_BG);
    if (i == focus) tft.fillRect(0, y, 3, 64, C_RUN);
    tft.fillCircle(18, y + 20, 5, stateColor(a.state));
    tft.setTextColor(C_FG); tft.setTextSize(2); tft.setCursor(32, y + 10); tft.print(a.name);
    tft.setTextSize(1); tft.setTextColor(C_MUT); tft.setCursor(32, y + 38);
    tft.print(a.state == BLK ? "needs your answer" : a.state == DONE ? "done" : a.task);
    tft.setCursor(190, y + 14); tft.printf("%02d:%02d", a.el / 60, a.el % 60);
  }
  footer("wheel: focus   click: open");
}

void drawDetail() {
  Agent& a = ag[focus];
  tft.setTextWrap(false);
  tft.fillRect(0, 0, 240, 296, C_BG);
  tft.setTextColor(C_FG); tft.setTextSize(2); tft.setCursor(8, 10); tft.print(a.name);
  tft.setTextSize(1); tft.setTextColor(stateColor(a.state)); tft.setCursor(8, 36);
  tft.printf("%s  %02d:%02d", stateName(a.state), a.el / 60, a.el % 60);
  tft.setTextColor(C_MUT); tft.setCursor(8, 50); tft.print(a.task);
  for (int i = 0; i < a.n; i++) {
    tft.setTextColor(i == a.n - 1 ? C_FG : C_MUT);
    tft.setCursor(8, 80 + i * 18); tft.print("> "); tft.print(a.log[i]);
  }
  footer(a.state == BLK ? "click: answer   back: lanes" : "back: lanes");
}

void drawAsk() {
  Agent& a = ag[focus];
  tft.fillRect(0, 0, 240, 296, C_BG);
  tft.setTextWrap(true);
  tft.setTextColor(C_MUT); tft.setTextSize(1); tft.setCursor(8, 12); tft.printf("%s asks", a.name);
  tft.setTextColor(C_FG); tft.setTextSize(2); tft.setCursor(8, 40); tft.print(a.ask);
  const char* lbl[2] = {"yes", "no"};
  for (int i = 0; i < 2; i++) {
    int x = 16 + i * 108;
    if (i == sel) tft.fillRoundRect(x, 200, 100, 50, 6, C_FG);
    else tft.drawRoundRect(x, 200, 100, 50, 6, C_MUT);
    tft.setTextColor(i == sel ? C_BG : C_MUT); tft.setTextSize(2);
    tft.setCursor(x + 50 - strlen(lbl[i]) * 6, 217); tft.print(lbl[i]);
  }
  footer("wheel: pick   click: send");
}

void redraw() {
  if (full) { tft.fillScreen(C_BG); full = false; }
  if (view == LANES) drawLanes(); else if (view == DETAIL) drawDetail(); else drawAsk();
  if (listening) {
    tft.fillRect(0, 262, 240, 34, C_BAR);
    tft.setTextWrap(false); tft.setTextSize(1); tft.setTextColor(C_RUN);
    tft.setCursor(10, 276); tft.printf("listening -> %s", ag[focus].name);
  }
  if (toastUntil) {
    tft.fillRect(0, 262, 240, 34, C_BAR);
    tft.setTextWrap(false); tft.setTextSize(1); tft.setTextColor(C_DONE);
    tft.setCursor(10, 276); tft.print(toastMsg);
  }
  dirty = false;
}

void tick() {
  for (auto& a : ag) {
    if (a.state == BLK) { a.el++; continue; }
    if (a.state != RUN) continue;
    a.p++; a.el++;
    if (a.p % 4 == 0) { char b[34]; snprintf(b, sizeof b, "step %d/%d", a.p, a.total); pushLog(a, b); }
    if (a.askAt > 0 && !a.asked && a.p >= a.askAt) {
      a.asked = true; a.state = BLK;
      Serial.printf("{\"t\":\"ask.request\",\"agent\":\"%s\",\"q\":\"%s\"}\n", a.name, a.ask);
    } else if (a.p >= a.total) {
      a.state = DONE; pushLog(a, "finished");
      Serial.printf("{\"t\":\"agent.state\",\"agent\":\"%s\",\"state\":\"done\"}\n", a.name);
    }
  }
  dirty = true;
}

void onClick() {
  Agent& a = ag[focus];
  if (view == LANES) { view = a.state == BLK ? ASK : DETAIL; sel = 0; }
  else if (view == DETAIL) { if (a.state == BLK) { view = ASK; sel = 0; } }
  else {
    bool ok = sel == 0;
    a.state = RUN; pushLog(a, ok ? "approved by you" : "declined by you");
    Serial.printf("{\"t\":\"ask.answer\",\"agent\":\"%s\",\"approve\":%s}\n", a.name, ok ? "true" : "false");
    view = LANES;
    setToast(ok ? "sent: approved" : "sent: declined");
  }
  full = true; dirty = true;
}

void setup() {
  Serial.begin(115200);
  pinMode(ENC_CLK, INPUT_PULLUP); pinMode(ENC_DT, INPUT_PULLUP); pinMode(ENC_SW, INPUT_PULLUP);
  pinMode(BTN_TALK, INPUT_PULLUP); pinMode(BTN_BACK, INPUT_PULLUP);
  pinMode(LED_PIN, OUTPUT);
  encLast = (digitalRead(ENC_CLK) << 1) | digitalRead(ENC_DT);
  SPI.begin(12, 13, 11, 10);
  tft.begin(); tft.setRotation(0);
  Serial.println("{\"t\":\"hello\"}");
  for (auto& a : ag) pushLog(a, "started");
}

void loop() {
  int d = readEnc();
  if (d) {
    if (view == LANES) { focus = (focus + d + 3) % 3; Serial.printf("{\"t\":\"focus\",\"agent\":\"%s\"}\n", ag[focus].name); }
    else if (view == ASK) sel ^= 1;
    dirty = true;
  }
  if (edge(bClick) == 1) onClick();
  if (edge(bBack) == 1) { view = LANES; full = true; dirty = true; }
  int t = edge(bTalk);
  if (t == 1) { listening = true; Serial.printf("{\"t\":\"audio.start\",\"agent\":\"%s\"}\n", ag[focus].name); dirty = true; }
  if (t == 2) {
    listening = false; pushLog(ag[focus], "voice command sent");
    setToast("voice sent");
    Serial.printf("{\"t\":\"audio.end\",\"agent\":\"%s\"}\n", ag[focus].name);
    full = true; dirty = true;
  }
  if (millis() - lastTick >= 1000) { lastTick = millis(); tick(); }
  bool anyBlk = false;
  for (auto& a : ag) if (a.state == BLK) anyBlk = true;
  if (anyBlk) { if (millis() - lastLed > 500) { lastLed = millis(); ledOn = !ledOn; digitalWrite(LED_PIN, ledOn); } }
  else if (ledOn) { ledOn = false; digitalWrite(LED_PIN, LOW); }
  if (toastUntil && millis() > toastUntil) { toastUntil = 0; full = true; dirty = true; }
  if (dirty) redraw();
}
