/*
 * Teletype Turbo HID bridge (Teensy)
 *
 * USB Type: Keyboard + Serial
 *
 * Protocol:
 *  1) Send Ctrl+Alt+F12 (enter Turbo RX mode)
 *  2) Type scene text payload
 *  3) Send Ctrl+Alt+F12 (finish + deserialize in RAM)
 *
 * Host side usage:
 *   cat tt00.txt > /dev/tty.usbmodemXXXX
 */

#include <Arduino.h>
#include <usb_keyboard.h>

static void send_combo_ctrl_alt_f12() {
  Keyboard.set_modifier(MODIFIERKEY_CTRL | MODIFIERKEY_ALT);
  Keyboard.set_key1(KEY_F12);
  Keyboard.send_now();
  delay(12);

  Keyboard.set_modifier(0);
  Keyboard.set_key1(0);
  Keyboard.send_now();
  delay(30);
}

static void send_payload_byte(uint8_t c) {
  if (c == '\r') {
    return; // normalize CRLF to LF
  }

  if (c == '\n') {
    Keyboard.set_key1(KEY_ENTER);
    Keyboard.send_now();
    delay(2);
    Keyboard.set_key1(0);
    Keyboard.send_now();
    delay(1);
    return;
  }

  char out = (char)c;
  if (out >= 'a' && out <= 'z') {
    out = (char)(out - 'a' + 'A'); // TT deserializer uppercases anyway
  }

  Keyboard.print(out);
  delayMicroseconds(1200);
}

void setup() {
  Serial.begin(115200);
  while (!Serial && millis() < 4000) {
    ;
  }
}

void loop() {
  if (!Serial.available()) {
    delay(1);
    return;
  }

  send_combo_ctrl_alt_f12();

  uint32_t last_rx = millis();
  while (true) {
    while (Serial.available()) {
      uint8_t c = (uint8_t)Serial.read();
      send_payload_byte(c);
      last_rx = millis();
    }

    if ((millis() - last_rx) > 80) {
      break; // short idle marks end-of-stream
    }

    delay(1);
  }

  send_combo_ctrl_alt_f12();
}
