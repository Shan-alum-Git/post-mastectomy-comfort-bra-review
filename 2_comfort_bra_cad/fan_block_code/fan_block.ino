// Post-mastectomy comfort bra fan block, Seeed XIAO ESP32C3. NOT yet compiled or run on hardware.
// The XIAO charges the cell from its own USB-C socket. Keep the cell unplugged while soldering.
//
// Wiring
//   cell + / -        -> BAT + / - pads under the XIAO (check polarity with a meter first)
//   cell + / -        -> MT3608 IN + / -   (set its output to 5.0 V BEFORE fitting the fan)
//   MT3608 OUT +      -> fan +  ;  fan -  -> BC337 collector ; BC337 emitter -> GND
//   D10 -> 330 ohm    -> BC337 base ; 10 k from base to GND ; 1N4148 across the fan, stripe to +
//   D1                -> button -> GND ; 100 k from D1 to 3V3 (keeps it high while asleep)
//   D2                -> middle of two 200 k resistors, cell + to GND  (cell voltage / 2)
//   5V pin            -> 100 k -> D3 -> 100 k -> GND                   (USB present = 2.5 V)
//   D7 -> 1 k         -> light -> GND
//
// Use: hold 1 s = on / off. Short press = low, medium, high. Light blinks 1, 2 or 3 times for the level.
// On charge: the fan is locked off; light blinks slowly, then stays on when full. 5 quick blinks = battery low.
#include "esp_sleep.h"
#include "driver/gpio.h"
const int FAN = D10, BTN = D1, VBAT = D2, USB = D3, LED = D7;
const uint32_t CYCLE = 60000, RUN[3] = {15000, 30000, 60000};
const int LOW_MV = 3400, FULL_MV = 4150;
int level = 0; bool on = false; uint32_t t0 = 0;

int cellMv() { uint32_t s = 0; for (int i = 0; i < 16; i++) s += analogReadMilliVolts(VBAT); return s / 8; }   // sum/16 x 2
void blink(int n, int ms) { while (n--) { digitalWrite(LED, HIGH); delay(ms); digitalWrite(LED, LOW); delay(ms); } }
void off() {
  on = false; digitalWrite(FAN, LOW); digitalWrite(LED, LOW);
  if (digitalRead(USB)) return;                           // stay awake on charge
  while (digitalRead(BTN) == LOW) delay(10);              // wait for release, or it wakes at once
  delay(50);
  esp_deep_sleep_enable_gpio_wakeup(1ULL << GPIO_NUM_3, ESP_GPIO_WAKEUP_GPIO_LOW);   // D1 is GPIO3
  esp_deep_sleep_start();
}
void start() {
  if (cellMv() < LOW_MV) { blink(5, 80); off(); return; }
  on = true; t0 = millis(); blink(level + 1, 150);
}
void setup() {
  pinMode(FAN, OUTPUT); digitalWrite(FAN, LOW); pinMode(LED, OUTPUT); pinMode(BTN, INPUT_PULLUP); pinMode(USB, INPUT);
}
void loop() {
  static uint32_t down = 0, idle = millis(), check = 0; static bool held = false;
  if (digitalRead(USB)) {                                 // on charge: never run the fan
    on = false; digitalWrite(FAN, LOW); idle = millis();
    digitalWrite(LED, cellMv() >= FULL_MV || (millis() / 1000) % 2); delay(50); return;
  }
  if (digitalRead(BTN) == LOW) {
    idle = millis();
    if (!down) { down = millis(); held = false; }
    if (!held && millis() - down >= 1000) { held = true; if (on) { blink(1, 500); off(); } else start(); }
  } else if (down) {
    if (!held && millis() - down > 30 && on) { level = (level + 1) % 3; t0 = millis(); blink(level + 1, 150); }
    down = 0;
  }
  if (on) {
    uint32_t t = (millis() - t0) % CYCLE; digitalWrite(FAN, t < RUN[level]);
    if (millis() - check > 10000) { check = millis(); if (cellMv() < LOW_MV) { blink(5, 80); off(); } }
    idle = millis();
  } else if (!down && millis() - idle > 3000) off();      // nothing happening: sleep
  delay(10);
}
