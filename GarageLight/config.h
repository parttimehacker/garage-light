// config.h - tunable settings for the garage light.
// This file is safe to commit. WiFi credentials go in secrets.h (not committed).
#pragma once

// ---------------------------------------------------------------------------
// Pins. The right set is picked automatically from the board you select in
// the IDE. Change them to match your wiring.
// ---------------------------------------------------------------------------
#if defined(ESP8266)
  // Wemos / LOLIN D1 mini (ESP8266). Use GPIO numbers (or the D1..D8 names).
  // Avoid D3, D4 and D8 for the relay or PIR: they're boot-mode pins.
  #define PIN_PIR          14   // D5 - HC-SR501 OUT (3.3 V logic)
  #define PIN_RELAY         5   // D1 - relay "+" trigger input (stays low during boot)
  #define PIN_STATUS_LED    2   // D4 - on-board blue LED, wired active-low
  #define STATUS_LED_ACTIVE_LEVEL  LOW
#elif defined(ARDUINO_NANO_ESP32)
  // Arduino Nano ESP32 (ESP32-S3). D2/D3 names work with either pin-numbering
  // option in Tools > Pin Numbering. 3.3 V logic: never feed 5 V into a pin.
  #define PIN_PIR          D2           // HC-SR501 OUT (3.3 V logic)
  #define PIN_RELAY        D3           // relay "+" trigger input
  #define PIN_STATUS_LED   LED_BUILTIN  // orange on-board LED (D13), active-high
  #define STATUS_LED_ACTIVE_LEVEL  HIGH
#else
  // Wemos D1 mini32 / generic ESP32. Avoid strapping pins 0, 2, 5, 12, 15 for
  // the relay or PIR, and 6-11 (flash).
  #define PIN_PIR          27   // HC-SR501 OUT (3.3 V logic)
  #define PIN_RELAY        26   // relay "+" trigger input
  #define PIN_STATUS_LED    2   // on-board blue LED, active-high. -1 = none.
  #define STATUS_LED_ACTIVE_LEVEL  HIGH
#endif

// ---------------------------------------------------------------------------
// Timing (milliseconds)
// ---------------------------------------------------------------------------
// How long the lights stay on after the LAST motion was seen.
#define LIGHT_ON_MS            (5UL * 60UL * 1000UL)   // 5 minutes

// After "Alexa, turn off <lights>", motion is ignored for this long so that the
// person who just spoke (and is still moving) doesn't turn the lights right back on.
#define MOTION_HOLDOFF_MS      (2UL * 60UL * 1000UL)   // 2 minutes

// "Alexa, turn on <lights>" keeps the lights on (motion can't turn them off).
// 0 = stay on until "Alexa, turn off". Any other value = auto-off after that long.
#define ALEXA_ON_TIMEOUT_MS    0UL

// The HC-SR501 needs ~30-60 s after power-up to settle; its output is
// unreliable during that time, so motion is ignored at boot for this long.
#define PIR_WARMUP_MS          (60UL * 1000UL)

// ---------------------------------------------------------------------------
// Alexa device names (what you say to Alexa). Changing these after discovery
// means you must "forget" the old devices in the Alexa app and re-discover.
// ---------------------------------------------------------------------------
// Keep the two names clearly different (one shouldn't start with the other) and
// different from any device, group or room already in your Alexa app.
// Avoid "Night Light": Alexa seems to treat it as a built-in phrase, and in
// testing it was never discovered and was heard as "NightLight".
#define ALEXA_NAME_LIGHTS   "Garage Light"
#define ALEXA_NAME_SENSOR   "Motion Sensor"

// ---------------------------------------------------------------------------
// Network
// ---------------------------------------------------------------------------
// Name the board gives your router (DHCP), so it shows up as e.g. "garage-light"
// in the router's client list. Alexa doesn't use it. Letters, digits and '-' only.
#define DEVICE_HOSTNAME     "garage-light"
#define WIFI_RETRY_MS       (30UL * 1000UL)  // force a reconnect attempt this often while offline

// Relay polarity. The Digital Loggers relay turns its "normally OFF" outlets ON
// when the trigger input is driven HIGH. Leave as HIGH unless you add an inverting stage.
#define RELAY_ACTIVE_LEVEL  HIGH

#define SERIAL_BAUD         115200

// 1 = print every request Alexa makes (discovery and commands) to the Serial
// Monitor. Useful when a device isn't discovered; set back to 0 afterwards.
#define ALEXA_DEBUG         1
