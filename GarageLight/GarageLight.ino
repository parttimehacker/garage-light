// GarageLight.ino - motion-activated garage light with local Alexa control.
// Builds for Arduino Nano ESP32, ESP32 boards (Wemos D1 mini32 etc.) and ESP8266 (Wemos D1 mini).
//
// Hardware: ESP8266/ESP32 + HC-SR501 PIR sensor + Digital Loggers IoT AC/DC control relay.
// Alexa:    Espalexa (emulates a Philips Hue bridge on the local network, no cloud
//           account, skill or hub needed).
//
// Behavior summary (see README.md for details):
//   - Motion turns the lights on for LIGHT_ON_MS (5 min). Any new motion restarts the timer.
//   - "Alexa, turn on Garage Light"  -> lights on and held on (motion can't turn them off).
//   - "Alexa, turn off Garage Light" -> lights off, timer cancelled, motion ignored for
//                                      MOTION_HOLDOFF_MS (2 min).
//   - "Alexa, turn off/on Motion Sensor" -> disable/enable motion detection.
//   - Motion detection works even when WiFi is down.

#if defined(ESP8266)
  #include <ESP8266WiFi.h>
#elif defined(ESP32)
  #include <WiFi.h>
#else
  #error "This sketch supports ESP8266 and ESP32 boards only."
#endif
#include "config.h"

#if ALEXA_DEBUG
  #define ESPALEXA_DEBUG   // Espalexa prints every Alexa request to Serial
#endif
// Bundled copy of Espalexa (GitHub master). The Library Manager release (2.7.0)
// gives all devices uniqueids that Alexa treats as one device. See src/Espalexa/README.md.
#include "src/Espalexa/Espalexa.h"

#if __has_include("secrets.h")
  #include "secrets.h"
#else
  #error "Missing secrets.h: copy secrets.example.h to secrets.h and enter your WiFi details."
#endif

// ---------------------------------------------------------------------------
// State
// ---------------------------------------------------------------------------
// Why the lights are on (or that they are off).
const uint8_t MODE_OFF    = 0;  // lights off
const uint8_t MODE_MOTION = 1;  // on because of motion; times out LIGHT_ON_MS after last motion
const uint8_t MODE_MANUAL = 2;  // on because Alexa said so; motion is ignored

uint8_t  mode               = MODE_OFF;
bool     lightsOn           = false;
bool     motionEnabled      = true;     // toggled by the "Motion Sensor" Alexa device
bool     pirWasHigh         = false;    // for logging motion start/stop edges only
uint32_t lastMotionMs       = 0;        // last time the PIR output was seen HIGH
uint32_t manualOnMs         = 0;        // when Alexa turned the lights on
bool     holdoffActive      = false;    // ignoring motion after an Alexa "off"
uint32_t holdoffStartMs     = 0;
bool     simulatedMotion    = false;    // set by the serial "m" command for bench testing

Espalexa        espalexa;
EspalexaDevice* alexaLights = nullptr;
EspalexaDevice* alexaSensor = nullptr;
bool            alexaStarted = false;

bool     wifiWasConnected    = false;
uint32_t wifiLastAttemptMs   = 0;
bool     restartWhenIdle     = false;   // see handleWifi()

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------
const char* modeName() {
  switch (mode) {
    case MODE_MOTION: return "MOTION";
    case MODE_MANUAL: return "MANUAL";
    default:          return "OFF";
  }
}

// Uptime as "Nd hh:mm:ss", so log lines show when something happened
// (e.g. which hour an Alexa "off" arrived). Uses a static buffer: print it before calling again.
const char* uptime() {
  static char buf[20];
  uint32_t s = millis() / 1000UL;
  snprintf(buf, sizeof(buf), "%lud %02lu:%02lu:%02lu",
           s / 86400UL, (s / 3600UL) % 24UL, (s / 60UL) % 60UL, s % 60UL);
  return buf;
}

// Drive the relay + status LED, and keep Alexa's view of the device in sync
// so the Alexa app shows the lights as on when motion turned them on.
void setLights(bool on) {
  if (on == lightsOn) return;
  lightsOn = on;
  digitalWrite(PIN_RELAY, on ? RELAY_ACTIVE_LEVEL : !RELAY_ACTIVE_LEVEL);
  if (PIN_STATUS_LED >= 0) digitalWrite(PIN_STATUS_LED, on ? STATUS_LED_ACTIVE_LEVEL : !STATUS_LED_ACTIVE_LEVEL);
  if (alexaLights) alexaLights->setValue(on ? 255 : 0);
  Serial.printf("[lights] %s (mode %s)\n", on ? "ON" : "OFF", modeName());
}

void turnOnManual() {
  mode = MODE_MANUAL;
  manualOnMs = millis();
  holdoffActive = false;
  setLights(true);
}

void turnOffManual() {
  mode = MODE_OFF;
  holdoffActive = true;
  holdoffStartMs = millis();
  setLights(false);
  Serial.printf("[motion] ignored for the next %lu s\n", MOTION_HOLDOFF_MS / 1000UL);
}

void setMotionEnabled(bool enabled) {
  motionEnabled = enabled;
  if (alexaSensor) alexaSensor->setValue(enabled ? 255 : 0);
  Serial.printf("[motion] sensor %s\n", enabled ? "ENABLED" : "DISABLED");
  // Disabling the sensor doesn't switch the lights off; a running motion
  // timer simply runs out because nothing restarts it.
}

// ---------------------------------------------------------------------------
// Alexa callbacks (called from espalexa.loop(), so on the main loop task)
// ---------------------------------------------------------------------------
void onAlexaLights(EspalexaDevice* d) {
  bool on = d->getValue() > 0;  // relay is on/off only; any brightness > 0 means on
  Serial.printf("[alexa] lights -> %s  (uptime %s)\n", on ? "on" : "off", uptime());
  if (on) turnOnManual();
  else    turnOffManual();
}

void onAlexaSensor(EspalexaDevice* d) {
  bool on = d->getValue() > 0;
  // Only Alexa (or the serial "sensor off" command) can disable motion detection.
  // If this line appears when nobody asked, an Alexa routine, Hunch or group
  // command sent it. See "Troubleshooting" in README.md.
  Serial.printf("[alexa] sensor -> %s  (uptime %s)\n", on ? "on" : "off", uptime());
  setMotionEnabled(on);
}

// ---------------------------------------------------------------------------
// Motion + timers
// ---------------------------------------------------------------------------
void handleMotion(uint32_t now) {
  // HC-SR501 in repeat-trigger ("H" jumper) mode holds OUT high while motion
  // continues, so treat "high" as "motion right now" and restart the timer.
  bool pirHigh = (digitalRead(PIN_PIR) == HIGH) || simulatedMotion;
  simulatedMotion = false;

  if (pirHigh != pirWasHigh) {
    Serial.printf("[pir] %s\n", pirHigh ? "motion" : "clear");
    pirWasHigh = pirHigh;
  }

  if (holdoffActive && (now - holdoffStartMs >= MOTION_HOLDOFF_MS)) {
    holdoffActive = false;
    Serial.println("[motion] hold-off over, motion active again");
  }

  bool warmedUp = now >= PIR_WARMUP_MS;
  if (pirHigh && motionEnabled && !holdoffActive && warmedUp) {
    lastMotionMs = now;
    if (mode == MODE_OFF) {
      mode = MODE_MOTION;
      setLights(true);
    }
    // MODE_MOTION: timer restarted by updating lastMotionMs.
    // MODE_MANUAL: Alexa is in charge; motion has no effect.
  }

  // Unsigned subtraction keeps these comparisons correct across the
  // ~49-day millis() rollover.
  if (mode == MODE_MOTION && (now - lastMotionMs >= LIGHT_ON_MS)) {
    mode = MODE_OFF;
    setLights(false);
  }
  if (mode == MODE_MANUAL && ALEXA_ON_TIMEOUT_MS > 0 && (now - manualOnMs >= ALEXA_ON_TIMEOUT_MS)) {
    mode = MODE_OFF;
    setLights(false);
  }
}

// ---------------------------------------------------------------------------
// WiFi + Alexa startup. Never blocks, so motion keeps working offline.
// ---------------------------------------------------------------------------
void handleWifi(uint32_t now) {
  bool connected = WiFi.status() == WL_CONNECTED;

  if (connected && !wifiWasConnected) {
    Serial.printf("[wifi] connected, IP %s\n", WiFi.localIP().toString().c_str());
    if (!alexaStarted) {
      alexaStarted = espalexa.begin();
      Serial.printf("[alexa] %s\n", alexaStarted ? "listening for discovery"
                                                   : "FAILED to start (will retry on reconnect)");
      if (alexaStarted) {
        Serial.printf("[alexa] devices: \"%s\", \"%s\"  (check http://%s/espalexa)\n",
                      ALEXA_NAME_LIGHTS, ALEXA_NAME_SENSOR, WiFi.localIP().toString().c_str());
      }
    } else {
      // After a WiFi drop the SSDP multicast membership may not survive, which
      // makes Alexa lose the device. A reboot is the reliable fix, but we only
      // do it while the lights are off so nobody is plunged into darkness.
      restartWhenIdle = true;
      Serial.println("[wifi] reconnected; will reboot once lights are off to refresh Alexa");
    }
  }
  if (!connected && wifiWasConnected) {
    Serial.println("[wifi] lost connection");
    wifiLastAttemptMs = now;
  }
  wifiWasConnected = connected;

  // Auto-reconnect usually handles drops; this is a belt-and-braces retry.
  if (!connected && (now - wifiLastAttemptMs >= WIFI_RETRY_MS)) {
    wifiLastAttemptMs = now;
    Serial.println("[wifi] retrying...");
    WiFi.disconnect();
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  }

  if (restartWhenIdle && !lightsOn) {
    Serial.println("[wifi] rebooting to refresh Alexa discovery");
    delay(100);
    ESP.restart();
  }
}

// ---------------------------------------------------------------------------
// Serial commands for bench testing (Serial Monitor at 115200, "Newline")
//   m = simulate motion, on / off = act like Alexa, s = status,
//   sensor on / sensor off = enable/disable motion detection
// ---------------------------------------------------------------------------
void handleSerial() {
  if (!Serial.available()) return;
  String cmd = Serial.readStringUntil('\n');
  cmd.trim();
  cmd.toLowerCase();
  if (cmd.length() == 0) return;

  if (cmd == "m")               { simulatedMotion = true; Serial.println("[serial] simulated motion"); }
  else if (cmd == "on")         turnOnManual();
  else if (cmd == "off")        turnOffManual();
  else if (cmd == "sensor on")  setMotionEnabled(true);
  else if (cmd == "sensor off") setMotionEnabled(false);
  else if (cmd == "s") {
    uint32_t now = millis();
    Serial.printf("mode=%s lights=%s sensor=%s holdoff=%s pir=%d wifi=%s alexa=%s\n",
                  modeName(), lightsOn ? "on" : "off", motionEnabled ? "on" : "off",
                  holdoffActive ? "yes" : "no", digitalRead(PIN_PIR),
                  WiFi.status() == WL_CONNECTED ? WiFi.localIP().toString().c_str() : "down",
                  alexaStarted ? "up" : "down");
    if (mode == MODE_MOTION) {
      Serial.printf("lights off in %lu s\n", (LIGHT_ON_MS - (now - lastMotionMs)) / 1000UL);
    }
    if (now < PIR_WARMUP_MS) {
      Serial.printf("PIR warming up, %lu s left\n", (PIR_WARMUP_MS - now) / 1000UL);
    }
  }
  else Serial.println("commands: m | on | off | s | sensor on | sensor off");
}

// ---------------------------------------------------------------------------
void setup() {
  // Drive the relay low first so the lights don't flash at boot.
  pinMode(PIN_RELAY, OUTPUT);
  digitalWrite(PIN_RELAY, !RELAY_ACTIVE_LEVEL);
  if (PIN_STATUS_LED >= 0) {
    pinMode(PIN_STATUS_LED, OUTPUT);
    digitalWrite(PIN_STATUS_LED, !STATUS_LED_ACTIVE_LEVEL);
  }
#if defined(ESP32)
  pinMode(PIN_PIR, INPUT_PULLDOWN);  // keeps the input low if the PIR is unplugged
#else
  pinMode(PIN_PIR, INPUT);           // ESP8266 has no pull-downs; the HC-SR501 drives the line itself
#endif

  Serial.begin(SERIAL_BAUD);
  Serial.setTimeout(50);
  delay(200);
  Serial.println();
  Serial.println("=== Garage Light ===");
  Serial.printf("lights on for %lu s after motion, PIR warm-up %lu s\n",
                LIGHT_ON_MS / 1000UL, PIR_WARMUP_MS / 1000UL);

  // Register Alexa devices before begin(). Both use Espalexa's default
  // "dimmable" type: it emulates a real Hue bulb model (LWB010) and is the most
  // widely used and tested with Echo discovery. The "onoff" type reports a
  // non-Hue model id ("HASS321"). Any brightness > 0 counts as "on".
  alexaLights = new EspalexaDevice(ALEXA_NAME_LIGHTS, onAlexaLights, EspalexaDeviceType::dimmable, 0);
  alexaSensor = new EspalexaDevice(ALEXA_NAME_SENSOR, onAlexaSensor, EspalexaDeviceType::dimmable, 255);
  espalexa.addDevice(alexaLights);
  espalexa.addDevice(alexaSensor);

#if defined(ESP32)
  WiFi.setHostname(DEVICE_HOSTNAME);  // ESP32: must come before mode()/begin() to take effect
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);               // modem sleep makes the board miss Alexa's discovery multicasts
#else
  WiFi.mode(WIFI_STA);
  WiFi.hostname(DEVICE_HOSTNAME);     // ESP8266: set after mode(), before begin()
  WiFi.setSleepMode(WIFI_NONE_SLEEP); // same reason as above
#endif
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  wifiLastAttemptMs = millis();
  Serial.printf("[wifi] connecting to \"%s\"...\n", WIFI_SSID);
}

void loop() {
  uint32_t now = millis();
  handleWifi(now);
  if (alexaStarted) espalexa.loop();
  handleSerial();
  handleMotion(now);
  delay(10);  // be nice to the WiFi stack; 10 ms is far below anything that matters here
}
