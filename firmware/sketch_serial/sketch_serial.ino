#include <TFT_eSPI.h>
#include <miniz.h>
#include "idle_media.h"

constexpr uint8_t ENC_CLK = 4;
constexpr uint8_t ENC_DT = 5;
constexpr uint8_t ENC_SW = 14;
constexpr uint8_t ACTION_PIN = 16;
constexpr uint8_t BACK_PIN = 15;
constexpr uint8_t LED_PIN = 21;
constexpr uint32_t BUTTON_DEBOUNCE_MS = 25;
constexpr uint32_t HELLO_MS = 1000;
constexpr uint32_t HOST_TIMEOUT_MS = 3500;
constexpr uint32_t ANSWER_TIMEOUT_MS = 2000;
constexpr uint32_t LED_TOGGLE_MS = 500;
constexpr uint32_t IDLE_AFTER_MS = 15000;

constexpr int SCREEN_WIDTH = 320;
constexpr int SCREEN_HEIGHT = 240;
constexpr int LEFT = 16;
constexpr int RIGHT = SCREEN_WIDTH - LEFT;
constexpr int CONTENT_WIDTH = RIGHT - LEFT;
constexpr int TEXT_CELL_WIDTH = 12;
constexpr int FOOTER_TOP = 208;
constexpr int MAX_TASKS = 3;

constexpr uint16_t GROUND = 0x10A2;
constexpr uint16_t PANEL = 0x1943;
constexpr uint16_t INK = 0xE77B;
constexpr uint16_t MUTED = 0xA593;
constexpr uint16_t RULE = 0x4288;
constexpr uint16_t ACCENT = 0xBEB4;
constexpr uint16_t AMBER = 0xEDCD;

enum TaskState : uint8_t { Running, Waiting, Approved, Denied };
enum Choice : uint8_t { NoChoice, ChooseDeny, ChooseApprove };
enum HostMode : uint8_t { Demo, OpenCodeReady, OpenCodeOffline, OpenCodeDesktop };

struct Task {
  char id[16];
  char title[25];
  char activity[49];
  char question[73];
  TaskState state;
};

struct Button {
  uint8_t pin;
  bool sample = false;
  bool pressed = false;
  uint32_t changedAt = 0;

  void begin() {
    pinMode(pin, INPUT_PULLUP);
    pressed = sample = digitalRead(pin) == LOW;
  }

  bool readPress(uint32_t now) {
    const bool down = digitalRead(pin) == LOW;
    if (down != sample) {
      sample = down;
      changedAt = now;
    }
    if (sample == pressed || now - changedAt < BUTTON_DEBOUNCE_MS) return false;
    pressed = sample;
    return pressed;
  }
};

TFT_eSPI tft;
TFT_eSprite frame(&tft);
TFT_eSPI* screen = &tft;
Button knob{ENC_SW};
Button action{ACTION_PIN};
Button back{BACK_PIN};

portMUX_TYPE encoderLock = portMUX_INITIALIZER_UNLOCKED;
DRAM_ATTR const int8_t encoderTable[16] = {
   0, -1,  1,  0,
   1,  0,  0, -1,
  -1,  0,  0,  1,
   0,  1, -1,  0
};
uint8_t encoderState = 0;
int8_t encoderTransitions = 0;
int encoderSteps = 0;

Task tasks[MAX_TASKS] = {};
int taskCount = 0;
int focus = 0;
bool details = false;
Choice choice = NoChoice;
bool sending = false;
bool answerTimedOut = false;
uint32_t answerSentAt = 0;
bool dirty = true;
bool idleVisible = false;
uint32_t idleItem = idle_media::ITEM_COUNT - 1;
uint32_t lastActivityAt = 0;
uint32_t idleStartedAt = 0;
uint32_t lastIdleFrame = 0;
uint8_t idlePixels[idle_media::MAX_FRAME_PIXELS];
// Keep the decoder's work buffer off the Arduino loop stack.
tinfl_decompressor idleDecoder;

char session[17] = "";
bool online = false;
HostMode hostMode = Demo;
uint32_t lastHelloAt = 0;
uint32_t hostSeenAt = 0;
char serialLine[256];
size_t serialLength = 0;
bool droppingLine = false;
bool ledOn = false;
bool ledBlinking = false;
uint32_t ledChangedAt = 0;

uint8_t ARDUINO_ISR_ATTR readEncoderPins() {
  return (digitalRead(ENC_CLK) << 1) | digitalRead(ENC_DT);
}

void ARDUINO_ISR_ATTR trackEncoder() {
  portENTER_CRITICAL_ISR(&encoderLock);
  const uint8_t state = readEncoderPins();
  if ((encoderState ^ state) == 3) {
    encoderTransitions = 0;
  } else {
    encoderTransitions += encoderTable[(encoderState << 2) | state];
  }
  encoderState = state;
  if (encoderTransitions == 4 || encoderTransitions == -4) {
    encoderSteps += encoderTransitions / 4;
    encoderTransitions = 0;
  }
  portEXIT_CRITICAL_ISR(&encoderLock);
}

int takeEncoderSteps() {
  portENTER_CRITICAL(&encoderLock);
  const int steps = encoderSteps;
  encoderSteps = 0;
  portEXIT_CRITICAL(&encoderLock);
  return steps;
}

bool readField(const char* line, const char* key, char* value, size_t size) {
  char pattern[20];
  snprintf(pattern, sizeof pattern, "\"%s\":\"", key);
  const char* cursor = strstr(line, pattern);
  if (!cursor) return false;
  cursor += strlen(pattern);
  size_t length = 0;
  while (*cursor && *cursor != '"') {
    if (*cursor == '\\' && cursor[1]) cursor++;
    if (length == size - 1) return false;
    value[length++] = *cursor++;
  }
  value[length] = '\0';
  return *cursor == '"';
}

bool isIdentifier(const char* value) {
  return value[0] && strspn(value, "abcdefghijklmnopqrstuvwxyz0123456789-") == strlen(value);
}

void clearChoice() {
  choice = NoChoice;
  sending = false;
  answerTimedOut = false;
}

void noteActivity(uint32_t now) {
  lastActivityAt = now;
  if (idleVisible) {
    idleVisible = false;
    dirty = true;
  }
}

void handleLine(const char* line) {
  char type[24];
  if (!readField(line, "t", type, sizeof type)) return;

  if (!strcmp(type, "demo")) {
    char incoming[sizeof session];
    if (!readField(line, "session", incoming, sizeof incoming) || !isIdentifier(incoming)) return;
    HostMode mode = Demo;
    char field[10];
    if (readField(line, "mode", field, sizeof field) && !strcmp(field, "opencode")) {
      mode = OpenCodeReady;
      if (readField(line, "status", field, sizeof field)) {
        if (!strcmp(field, "offline")) mode = OpenCodeOffline;
        else if (!strcmp(field, "desktop")) mode = OpenCodeDesktop;
      }
    }
    if (hostMode != mode) {
      hostMode = mode;
      dirty = true;
    }
    if (strcmp(session, incoming)) {
      strcpy(session, incoming);
      taskCount = 0;
      focus = 0;
      details = false;
      clearChoice();
      dirty = true;
    }
    hostSeenAt = millis();
    if (!online) {
      online = true;
      dirty = true;
    }
    return;
  }

  if (strcmp(type, "task")) {
    noteActivity(millis());
    return;
  }
  if (!online) return;
  Task incoming = {};
  char state[12];
  if (!readField(line, "id", incoming.id, sizeof incoming.id) || !isIdentifier(incoming.id)
      || !readField(line, "title", incoming.title, sizeof incoming.title)
      || !readField(line, "s", state, sizeof state)
      || !readField(line, "text", incoming.activity, sizeof incoming.activity)
      || !readField(line, "q", incoming.question, sizeof incoming.question)) return;
  if (!strcmp(state, "running")) incoming.state = Running;
  else if (!strcmp(state, "waiting") && incoming.question[0]) incoming.state = Waiting;
  else if (!strcmp(state, "approved")) incoming.state = Approved;
  else if (!strcmp(state, "denied")) incoming.state = Denied;
  else return;

  for (int i = 0; i < taskCount; i++) {
    Task& task = tasks[i];
    if (strcmp(task.id, incoming.id)) continue;
    if (task.state != incoming.state || strcmp(task.title, incoming.title)
        || strcmp(task.activity, incoming.activity) || strcmp(task.question, incoming.question)) {
      if (i == focus && task.state != incoming.state) clearChoice();
      task = incoming;
      dirty = true;
    }
    return;
  }
  if (taskCount < MAX_TASKS) {
    tasks[taskCount++] = incoming;
    dirty = true;
  }
}

void readSerial() {
  while (Serial.available()) {
    const char c = Serial.read();
    if (c == '\n') {
      if (!droppingLine && serialLength && serialLine[0] == '{') {
        serialLine[serialLength] = '\0';
        handleLine(serialLine);
      }
      serialLength = 0;
      droppingLine = false;
    } else if (c != '\r' && !droppingLine) {
      if (serialLength < sizeof serialLine - 1) serialLine[serialLength++] = c;
      else droppingLine = true;
    }
  }
}

int waitingCount() {
  int count = 0;
  for (int i = 0; i < taskCount; i++) {
    if (tasks[i].state == Waiting) count++;
  }
  return count;
}

bool demoComplete() {
  if (taskCount < MAX_TASKS) return false;
  for (int i = 0; i < taskCount; i++) {
    if (tasks[i].state == Running || tasks[i].state == Waiting) return false;
  }
  return true;
}

bool hasActiveTask() {
  if (!online) return false;
  if (hostMode == OpenCodeDesktop) return true;
  for (int i = 0; i < taskCount; i++) {
    if (tasks[i].state == Running || tasks[i].state == Waiting) return true;
  }
  return false;
}

void sendAnswer(uint32_t now) {
  Serial.printf("{\"t\":\"answer\",\"session\":\"%s\",\"id\":\"%s\",\"approve\":%s}\n",
                session, tasks[focus].id, choice == ChooseApprove ? "true" : "false");
  sending = true;
  answerSentAt = now;
  dirty = true;
}

const char* statusLabel(TaskState state) {
  switch (state) {
    case Running: return "Running";
    case Waiting: return "Review";
    case Approved: return "Approved";
    case Denied: return "Denied";
  }
  return "";
}

void label(const char* text, int x, int y, uint16_t color, uint8_t datum) {
  if (!*text) return;
  screen->setTextDatum(datum);
  screen->setTextColor(color);
  screen->drawString(text, x, y, 1);
}

void wrappedLabel(const char* text, int y) {
  constexpr size_t LINE_CHARS = CONTENT_WIDTH / TEXT_CELL_WIDTH;
  for (int row = 0; row < 4 && *text; row++, y += 18) {
    size_t length = strlen(text);
    if (length > LINE_CHARS) {
      length = LINE_CHARS;
      while (length && text[length] != ' ') length--;
      if (!length) length = LINE_CHARS;
    }
    char line[LINE_CHARS + 1];
    memcpy(line, text, length);
    line[length] = '\0';
    label(line, LEFT, y, INK, TL_DATUM);
    text += length;
    while (*text == ' ') text++;
  }
}

void header(const char* title) {
  label(title, LEFT, 14, ACCENT, TL_DATUM);
  label(hostMode == Demo ? "USB demo" : "OpenCode", RIGHT, 14, MUTED, TR_DATUM);
  for (int x = LEFT; x < RIGHT; x += TEXT_CELL_WIDTH) {
    screen->fillRect(x, 39, TEXT_CELL_WIDTH / 2, 1, RULE);
  }
}

void footer(const char* left, const char* right) {
  screen->fillRect(0, FOOTER_TOP, SCREEN_WIDTH, SCREEN_HEIGHT - FOOTER_TOP, PANEL);
  label(left, LEFT, FOOTER_TOP + 8, MUTED, TL_DATUM);
  label(right, RIGHT, FOOTER_TOP + 8, MUTED, TR_DATUM);
}

void drawTaskRow(const Task& task, int y, bool selected) {
  constexpr int TITLE_COLUMNS = CONTENT_WIDTH / TEXT_CELL_WIDTH - 10;
  char title[TITLE_COLUMNS + 1];
  if (snprintf(title, sizeof title, "%s", task.title) > TITLE_COLUMNS) {
    memcpy(title + TITLE_COLUMNS - 3, "...", 3);
  }
  if (selected) screen->fillRect(0, y, SCREEN_WIDTH, 30, ACCENT);
  const uint16_t statusColor = online && task.state == Waiting ? AMBER : MUTED;
  label(title, LEFT, y + 7, selected ? GROUND : INK, TL_DATUM);
  label(statusLabel(task.state), RIGHT, y + 7, selected ? GROUND : statusColor, TR_DATUM);
}

void drawOverview() {
  header("Agent console");
  const int count = waitingCount();
  char summary[24];
  if (!online) {
    strcpy(summary, taskCount ? "Host offline" : "Waiting for host");
  } else if (count) {
    snprintf(summary, sizeof summary, "%d request%s waiting", count, count == 1 ? "" : "s");
  } else if (hostMode == OpenCodeOffline) {
    strcpy(summary, "OpenCode offline");
  } else if (hostMode == OpenCodeDesktop) {
    strcpy(summary, "Review on laptop");
  } else {
    strcpy(summary, demoComplete() ? "Demo complete" : "No requests waiting");
  }

  label(summary, LEFT, 53, online && (count || hostMode == OpenCodeDesktop) ? AMBER : INK, TL_DATUM);
  if (!taskCount) {
    if (!online || hostMode == Demo) {
      label("Connect USB and run", LEFT, 101, MUTED, TL_DATUM);
      label("host_serial.py", LEFT, 121, MUTED, TL_DATUM);
    }
    return;
  }

  label("Task", LEFT, 82, MUTED, TL_DATUM);
  label("Status", RIGHT, 82, MUTED, TR_DATUM);
  screen->fillRect(LEFT, 100, CONTENT_WIDTH, 1, RULE);
  for (int i = 0; i < taskCount; i++) {
    drawTaskRow(tasks[i], 105 + i * 30, i == focus);
  }
  footer("Turn: pick", "Action: open");
}

void drawChoice(const char* text, int x, bool selected) {
  constexpr int WIDTH = (CONTENT_WIDTH - 8) / 2;
  screen->fillRect(x, 160, WIDTH, 36, selected ? ACCENT : PANEL);
  label(text, x + WIDTH / 2, 170, selected ? GROUND : INK, TC_DATUM);
}

void drawDetails() {
  const Task& task = tasks[focus];
  const bool review = task.state == Waiting;
  header(review ? "Review request" : "Task details");
  label(task.title, LEFT, 54, review && online ? AMBER : INK, TL_DATUM);
  screen->fillRect(LEFT, 76, CONTENT_WIDTH, 1, RULE);
  wrappedLabel(review ? task.question : task.activity, 85);
  if (!online) {
    label("Host offline", LEFT, 171, MUTED, TL_DATUM);
  } else if (sending) {
    label("Sending decision...", LEFT, 171, MUTED, TL_DATUM);
    footer("", "");
    return;
  } else if (review) {
    drawChoice("Deny", LEFT, choice == ChooseDeny);
    drawChoice(hostMode == Demo ? "Approve" : "Allow once", LEFT + (CONTENT_WIDTH + 8) / 2,
               choice == ChooseApprove);
  } else {
    label(statusLabel(task.state), LEFT, 171, ACCENT, TL_DATUM);
  }

  const char* hint = "";
  if (online && review) {
    if (answerTimedOut) hint = "Turn to retry";
    else hint = choice == NoChoice ? "Turn: choose" : "Action: send";
  }
  footer(hint, "Back: list");
}

void draw() {
  // fixed: clear all 320 columns of the landscape sprite.
  screen->fillRect(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, GROUND);
  if (details) drawDetails();
  else drawOverview();
  if (screen == &frame) frame.pushSprite(0, 0);
}

void pushIdleFrame(const uint8_t* encoded, size_t size, int width, int height) {
  const size_t expected = width * height;
  size_t decoded = expected;
  tinfl_init(&idleDecoder);
  const auto result = tinfl_decompress(&idleDecoder, encoded, &size, idlePixels, idlePixels, &decoded,
                                      TINFL_FLAG_PARSE_ZLIB_HEADER | TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF);
  if (result != TINFL_STATUS_DONE || decoded != expected) return;
  tft.pushImage((SCREEN_WIDTH - width) / 2, (SCREEN_HEIGHT - height) / 2,
                width, height, idlePixels, true);
}

void updateIdleScreen(uint32_t now) {
  if (!idleVisible) {
    idleVisible = true;
    idleItem = (idleItem + 1) % idle_media::ITEM_COUNT;
    lastIdleFrame = UINT32_MAX;
    tft.fillRect(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, TFT_BLACK);
    now = idleStartedAt = millis();
  }
  const auto& media = idle_media::ITEMS[idleItem];
  const uint32_t frameNumber = media.firstFrame
                              + ((now - idleStartedAt) / idle_media::FRAME_MS) % media.frameCount;
  if (frameNumber == lastIdleFrame) return;
  const uint32_t start = idle_media::FRAME_OFFSETS[frameNumber];
  const uint32_t end = idle_media::FRAME_OFFSETS[frameNumber + 1];
  pushIdleFrame(idle_media::FRAMES + start, end - start, media.width, media.height);
  lastIdleFrame = frameNumber;
}

void updateControls(uint32_t now) {
  const int steps = takeEncoderSteps();
  const bool backPressed = back.readPress(now);
  const bool actionPressed = action.readPress(now);
  const bool knobPressed = knob.readPress(now);
  if (steps || back.pressed || action.pressed || knob.pressed) {
    const bool wasIdle = idleVisible;
    noteActivity(now);
    if (wasIdle) return;
  }
  if (!taskCount) return;

  if (details) {
    if (sending) return;
    if (backPressed) {
      details = false;
      clearChoice();
      dirty = true;
    } else if (online && tasks[focus].state == Waiting) {
      if (steps) {
        choice = steps > 0 ? ChooseApprove : ChooseDeny;
        answerTimedOut = false;
        dirty = true;
      } else if (actionPressed && choice != NoChoice) {
        sendAnswer(now);
      }
    }
    return;
  }

  if (steps) {
    focus = ((focus + steps) % taskCount + taskCount) % taskCount;
    dirty = true;
  }
  if (!backPressed && !steps && (actionPressed || knobPressed)) {
    details = true;
    dirty = true;
  }
}

void updateLed(uint32_t now) {
  const bool blinking = online && (waitingCount() > 0 || hostMode == OpenCodeDesktop);
  if (blinking != ledBlinking || (blinking && now - ledChangedAt >= LED_TOGGLE_MS)) {
    ledOn = blinking && !ledOn;
    ledBlinking = blinking;
    ledChangedAt = now;
    digitalWrite(LED_PIN, ledOn ? HIGH : LOW);
  }
}

void setup() {
  // fixed: keep a full host update while the TFT is transferring a frame.
  Serial.setRxBufferSize(1024);
  Serial.begin(115200);
  pinMode(ENC_CLK, INPUT_PULLUP);
  pinMode(ENC_DT, INPUT_PULLUP);
  knob.begin();
  action.begin();
  back.begin();
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW);
  encoderState = readEncoderPins();
  // fixed: capture knob turns while the TFT is transferring a frame.
  attachInterrupt(ENC_CLK, trackEncoder, CHANGE);
  attachInterrupt(ENC_DT, trackEncoder, CHANGE);

  tft.init();
  tft.setRotation(1);
  if (frame.createSprite(SCREEN_WIDTH, SCREEN_HEIGHT)) screen = &frame;
  screen->setTextWrap(false);
  screen->setTextSize(2);
  Serial.println("{\"t\":\"hello\"}");
  lastHelloAt = millis();
  lastActivityAt = lastHelloAt;
}

void loop() {
  readSerial();
  const uint32_t now = millis();
  if (now - lastHelloAt >= HELLO_MS) {
    Serial.println("{\"t\":\"hello\"}");
    lastHelloAt = now;
  }
  if (online && now - hostSeenAt >= HOST_TIMEOUT_MS) {
    online = false;
    clearChoice();
    dirty = true;
  }
  if (sending && now - answerSentAt >= ANSWER_TIMEOUT_MS) {
    clearChoice();
    answerTimedOut = true;
    dirty = true;
  }
  updateControls(now);
  updateLed(now);
  // fixed: unchanged USB snapshots keep the host connected without waking the idle screen.
  if (dirty || hasActiveTask()) noteActivity(now);
  if (dirty) {
    draw();
    dirty = false;
  } else if (idleVisible || now - lastActivityAt >= IDLE_AFTER_MS) {
    updateIdleScreen(now);
  }
}
