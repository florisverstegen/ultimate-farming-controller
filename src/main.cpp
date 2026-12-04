// Ultimate Farming Controller - stap 1: schuifregister-test
//
// Leest een keten van 74HC165-schuifregisters uit en print de stand naar
// de seriele monitor zodra er iets verandert. Nog geen USB-gamecontroller.
//
// Knoppen schakelen naar GND en hebben een pull-up naar 3,3 V:
//   losgelaten = 1, ingedrukt = 0 (in de code omgedraaid naar "pressed").
//
// Debughulp:
//   - De onboard led knippert 1x per seconde zolang het programma draait.
//   - Zodra een seriele monitor verbinding maakt, wordt de kop en de huidige
//     stand geprint (ook na een reset of als de monitor later opent).
//   - Commando's in de seriele monitor: h = help, s = status, r = herstart,
//     b = herstart naar uploadmodus (BOOTSEL).

#include <Arduino.h>

// --- Configuratie --------------------------------------------------------
constexpr uint8_t PIN_LOAD  = 2;  // 74HC165 pin 1 (SH/LD), alle chips
constexpr uint8_t PIN_CLOCK = 3;  // 74HC165 pin 2 (CLK), alle chips
constexpr uint8_t PIN_DATA  = 4;  // 74HC165 pin 9 (QH) van chip 1 (dichtst bij Pico)

// Keten van kant-en-klare borden (elk 3 chips = 24 ingangen).
// Bord 1 = dichtst bij de Pico (OUT-connector naar de Pico),
// bord 2 hangt aan de IN-connector van bord 1, enzovoort.
constexpr uint8_t NUM_BOARDS      = 2;
constexpr uint8_t CHIPS_PER_BOARD = 3;
constexpr uint8_t INPUTS_PER_BOARD = CHIPS_PER_BOARD * 8;
constexpr uint8_t NUM_CHIPS  = NUM_BOARDS * CHIPS_PER_BOARD;
constexpr uint8_t NUM_INPUTS = NUM_CHIPS * 8;

constexpr uint32_t CLOCK_DELAY_US = 2;    // ~250 kHz; verhogen bij lange kabels
constexpr uint32_t SCAN_INTERVAL_MS = 1;  // 1000 scans per seconde
constexpr uint32_t DEBOUNCE_MS = 5;
constexpr uint32_t LED_BLINK_MS = 500;    // led 500 ms aan, 500 ms uit

// --- State ---------------------------------------------------------------
static bool stablePressed[NUM_INPUTS];
static bool lastRaw[NUM_INPUTS];
static uint32_t lastChangeMs[NUM_INPUTS];
static uint32_t scanCount = 0;
static bool monitorConnected = false;

// Leest alle bits van de keten in. Index 0 = eerste bit dat binnenkomt
// (input H van chip 1), zie printLegend() voor de volledige mapping.
static void readChain(bool raw[NUM_INPUTS]) {
  // Parallel load: neem een momentopname van alle ingangen
  digitalWrite(PIN_LOAD, LOW);
  delayMicroseconds(CLOCK_DELAY_US);
  digitalWrite(PIN_LOAD, HIGH);
  delayMicroseconds(CLOCK_DELAY_US);

  for (uint8_t i = 0; i < NUM_INPUTS; i++) {
    raw[i] = (digitalRead(PIN_DATA) == LOW);  // LOW = ingedrukt
    digitalWrite(PIN_CLOCK, HIGH);
    delayMicroseconds(CLOCK_DELAY_US);
    digitalWrite(PIN_CLOCK, LOW);
    delayMicroseconds(CLOCK_DELAY_US);
  }
}

static void printHelp() {
  Serial.println(F("Commando's: h = help, s = status, r = herstart, b = herstart naar uploadmodus"));
}

static void printLegend() {
  Serial.println();
  Serial.println(F("=== Ultimate Farming Controller - schuifregister-test ==="));
  Serial.print(F("Borden: "));
  Serial.print(NUM_BOARDS);
  Serial.print(F(", chips: "));
  Serial.print(NUM_CHIPS);
  Serial.print(F(", ingangen: "));
  Serial.println(NUM_INPUTS);
  Serial.println(F("Bitvolgorde: bord 1 (dichtst bij de Pico) eerst, per chip 8 bits (H..A)"));
  Serial.println(F("Weergave: links bit 0, '|' scheidt borden, '1' = ingedrukt"));
  Serial.println(F("Ingedrukt: globaal bitnummer (bord.bit)"));
  printHelp();
  Serial.println();
}

static void printState() {
  Serial.print(F("["));
  Serial.print(millis());
  Serial.print(F(" ms] "));
  for (uint8_t i = 0; i < NUM_INPUTS; i++) {
    if (i > 0 && i % INPUTS_PER_BOARD == 0) Serial.print(F(" | "));
    else if (i > 0 && i % 8 == 0) Serial.print(' ');
    Serial.print(stablePressed[i] ? '1' : '0');
  }
  Serial.print(F("  ingedrukt:"));
  bool any = false;
  for (uint8_t i = 0; i < NUM_INPUTS; i++) {
    if (stablePressed[i]) {
      Serial.print(' ');
      Serial.print(i);
      Serial.print('(');
      Serial.print(i / INPUTS_PER_BOARD + 1);
      Serial.print('.');
      Serial.print(i % INPUTS_PER_BOARD);
      Serial.print(')');
      any = true;
    }
  }
  if (!any) Serial.print(F(" -"));
  Serial.println();
}

static void printStatus() {
  Serial.print(F("Status: uptime "));
  Serial.print(millis() / 1000);
  Serial.print(F(" s, scans "));
  Serial.print(scanCount);
  Serial.print(F(", CPU "));
  Serial.print(rp2040.f_cpu() / 1000000);
  Serial.println(F(" MHz"));
  printState();
}

// Print de kop en de stand zodra de seriele monitor (opnieuw) verbinding maakt.
static void handleMonitorConnection() {
  bool connected = (bool)Serial;  // true zodra de monitor de poort open heeft
  if (connected && !monitorConnected) {
    delay(50);  // monitor even de tijd geven om klaar te staan
    printLegend();
    printState();
  }
  monitorConnected = connected;
}

static void handleCommands() {
  while (Serial.available() > 0) {
    char c = (char)Serial.read();
    switch (c) {
      case 'h': case 'H': printHelp(); break;
      case 's': case 'S': printStatus(); break;
      case 'r': case 'R':
        Serial.println(F("Herstarten..."));
        Serial.flush();
        delay(100);
        rp2040.reboot();
        break;
      case 'b': case 'B':
        Serial.println(F("Herstarten naar uploadmodus (BOOTSEL)..."));
        Serial.flush();
        delay(100);
        rp2040.rebootToBootloader();
        break;
      default: break;  // negeer enters en onbekende tekens
    }
  }
}

static void blinkLed(uint32_t now) {
  digitalWrite(LED_BUILTIN, (now / LED_BLINK_MS) % 2 ? HIGH : LOW);
}

void setup() {
  pinMode(LED_BUILTIN, OUTPUT);
  pinMode(PIN_LOAD, OUTPUT);
  pinMode(PIN_CLOCK, OUTPUT);
  pinMode(PIN_DATA, INPUT);
  digitalWrite(PIN_LOAD, HIGH);
  digitalWrite(PIN_CLOCK, LOW);

  Serial.begin(115200);  // niet wachten: de kop komt zodra de monitor verbindt

  readChain(lastRaw);
  for (uint8_t i = 0; i < NUM_INPUTS; i++) {
    stablePressed[i] = lastRaw[i];
    lastChangeMs[i] = millis();
  }
}

void loop() {
  uint32_t now = millis();
  blinkLed(now);
  handleMonitorConnection();
  handleCommands();

  static uint32_t lastScan = 0;
  if (now - lastScan < SCAN_INTERVAL_MS) return;
  lastScan = now;

  bool raw[NUM_INPUTS];
  readChain(raw);
  scanCount++;

  bool changed = false;
  for (uint8_t i = 0; i < NUM_INPUTS; i++) {
    if (raw[i] != lastRaw[i]) {
      lastRaw[i] = raw[i];
      lastChangeMs[i] = now;
    }
    if (raw[i] != stablePressed[i] && now - lastChangeMs[i] >= DEBOUNCE_MS) {
      stablePressed[i] = raw[i];
      changed = true;
    }
  }

  if (changed && monitorConnected) printState();
}
