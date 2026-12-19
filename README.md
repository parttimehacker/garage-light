# Garage Light

A motion-activated light for two mains-powered lamps, built from an Arduino Nano ESP32
(or another ESP32 / ESP8266 board), an
HC-SR501 PIR motion sensor and a Digital Loggers IoT AC/DC control relay. Alexa can turn
the lights on and off locally. You don't need a cloud account, an Alexa skill or a hub.

- Motion turns the lights on for **5 minutes**. Any new motion restarts the 5 minutes.
- "Alexa, turn on Garage Light" turns the lights on and keeps them on.
- "Alexa, turn off Garage Light" turns them off right away.
- "Alexa, turn off Motion Sensor" stops motion from turning the lights on (for
  example at bedtime). "Turn on Motion Sensor" brings it back.
- Motion detection keeps working when WiFi or Alexa is down.

No mains wiring is involved. The lamps plug into the relay's outlets, and the board only
drives the relay's low-voltage, optically isolated trigger input.

## Hardware

| Part | Notes |
|---|---|
| Microcontroller | Arduino Nano ESP32. Also works on other ESP32 boards (e.g. Wemos D1 mini32) and the ESP8266 Wemos D1 mini. The sketch picks the right pins for whichever board you select. |
| HC-SR501 PIR sensor | Runs on 5 V (4.5 to 20 V). Its output is 3.3 V, which is safe for both boards. |
| Digital Loggers IoT Relay (II) | Trigger input takes 3 to 48 V DC at a few mA, so a 3.3 V GPIO drives it directly. |
| USB power supply | 5 V, at least 1 A. Powers the board and the PIR. |

### Wiring

| From | To |
|---|---|
| PIR **VCC** | 5 V from USB: **VBUS** (Nano ESP32), **5V** (D1 mini) or **VCC** (D1 mini32) |
| PIR **GND** | **GND** |
| PIR **OUT** | Nano ESP32 **D2** / D1 mini **D5** / D1 mini32 **IO27** |
| Relay trigger **+** | Nano ESP32 **D3** / D1 mini **D1** / D1 mini32 **IO26** |
| Relay trigger **−** | **GND** |

Plug both lamps into the relay's **"normally OFF"** outlets. Those switch on when the
board drives the trigger high. The "normally ON" outlet does the opposite, and the
"always ON" outlet is a good place for the board's USB power supply.

The pin numbers are defaults. Change them in `GarageLight/config.h`. On the D1 mini, avoid
D3, D4 and D8 (boot-mode pins). On an ESP32, avoid GPIO 0, 2, 5, 12 and 15 (strapping pins)
and GPIO 6 to 11 (flash).

**About the relay input:** Digital Loggers says the input works directly from 3.3 V or 5 V
logic and draws about 0.2 to 3 mA through a constant-current circuit. That is far inside
what a GPIO pin can supply, so you don't need a transistor or a level shifter. The input
cares about polarity: + goes to the GPIO and − goes to ground. Sources:
[spec sheet](https://www.digital-loggers.com/iot2Spec.pdf),
[FAQ](https://www.digital-loggers.com/iot2faqs.html).

### HC-SR501 setup

- **Trigger jumper: H (repeat trigger).** In this mode the output stays high while motion
  continues, which the firmware relies on to restart the timer.
- **Time-delay pot (Tx): fully counter-clockwise** (about 3 s). The firmware handles the
  5-minute timer, so the sensor's own delay should be as short as possible.
- **Sensitivity pot (Sx):** adjust to taste. Fully clockwise reaches about 7 m.
- After power-up the sensor needs up to a minute to settle. The firmware ignores motion
  for the first 60 s.
- Keep the PIR a few centimetres away from the board's antenna. WiFi bursts can cause
  false triggers on some HC-SR501 boards.

## Behavior in detail

| Situation | Result |
|---|---|
| Lights off, motion seen | Lights on. They turn off 5 min after the **last** motion. |
| Lights on from motion, more motion | 5-minute timer restarts. |
| "Alexa, turn on Garage Light" | Lights on and **held on**. Motion can't turn them off and no timer runs. (Set `ALEXA_ON_TIMEOUT_MS` to add an auto-off.) |
| "Alexa, turn off Garage Light" | Lights off, timer cancelled. Motion is **ignored for 2 minutes**, so you can walk away without the lights coming straight back on. After that, motion works as usual. |
| "Alexa, turn off Motion Sensor" | Motion is ignored until you turn the sensor back on. A running timer still finishes. |
| Power cut or reboot | Lights stay off until motion or Alexa turns them on. |

All of the times are in `GarageLight/config.h`.

## Building with the Arduino IDE

1. Install the board package for your board:
   - **Arduino Nano ESP32:** in **Tools > Board > Boards Manager**, search for
     `nano esp32` and install **Arduino ESP32 Boards** (by Arduino).
   - **D1 mini (ESP8266):** in **File > Preferences > Additional boards manager URLs**,
     add `https://arduino.esp8266.com/stable/package_esp8266com_index.json`. Then in
     **Tools > Board > Boards Manager**, search for `esp8266` and install
     **esp8266 by ESP8266 Community**.
   - **ESP32:** in **Tools > Board > Boards Manager**, search for `esp32` and install
     **esp32 by Espressif Systems**.
2. No library to install. A fixed copy of Espalexa is bundled in `GarageLight/src/Espalexa`
   (see below for why). If you installed Espalexa from the Library Manager, you can leave
   it installed or remove it. The sketch uses the bundled copy either way.
3. Open `GarageLight/GarageLight.ino` with **File > Open**. The IDE opens all the files in the
   folder as tabs.
4. Copy `secrets.example.h` to `secrets.h` in the same folder, then enter your WiFi name
   and password. The board only supports **2.4 GHz** WiFi.
5. Pick your board under **Tools > Board**. For the Nano ESP32, choose **Arduino ESP32
   Boards > Arduino Nano ESP32**. For the D1 mini, choose **esp8266 >
   LOLIN(WEMOS) D1 R2 & mini**. For the D1 mini32, choose **esp32 > WEMOS D1 MINI ESP32**.
   Pick the port under **Tools > Port**. The blue onboard LED lights whenever the lamps
   are on.
6. Click **Upload**, then open **Tools > Serial Monitor** at **115200** baud with
   **Newline** line endings.

### Bench test without the relay

Type these commands into the Serial Monitor:

| Command | Effect |
|---|---|
| `m` | Simulate motion |
| `on` / `off` | Act as if Alexa sent on or off |
| `sensor on` / `sensor off` | Turn motion detection on or off |
| `s` | Show status, including the time left on the timer |

For a faster test, set `LIGHT_ON_MS` to `(20UL * 1000UL)` while you experiment.

## Building with PlatformIO (optional)

`platformio.ini` points `src_dir` at `GarageLight/`, so both tools build the same files.
Set `board =` to match your board, create `GarageLight/secrets.h`, then run
`pio run -t upload && pio device monitor`.

## Setting up Alexa

1. Make sure the board and your Echo are on the **same network and subnet**. Guest
   networks and some mesh "IoT" networks block the discovery traffic.
2. Say **"Alexa, discover devices"**, or in the Alexa app tap **Devices > + > Add Device >
   Other > Discover**.
3. Two devices should appear: **Garage Light** and **Motion Sensor**. Change either name
   in `config.h`. Avoid "Night Light", which Alexa seems to treat as a built-in phrase. You can add them
   to rooms or routines like any other light.

If you rename the devices in `config.h`, delete the old ones in the Alexa app before you
discover again.

### Why Espalexa?

[Espalexa](https://github.com/Aircoookie/Espalexa) emulates a Philips Hue bridge on port 80.
Echo devices discover and control it entirely on your local network, with no account,
skill, cloud service or extra hub. It is small, synchronous (no AsyncTCP dependency), is
in the Arduino Library Manager, and is the same approach the popular WLED project uses.

The alternative, [FauxmoESP](https://github.com/vintlabs/fauxmoESP), uses the same Hue
emulation but depends on AsyncTCP/ESPAsyncWebServer, which adds more libraries to install
and more version clashes with the ESP32 core.

**Why a bundled copy:** the Espalexa 2.7.0 release in the Library Manager gives every
device a Hue `uniqueid` of the form `<MAC>:00:11-<n>`. Alexa treats devices that share that
prefix as the same device, so only one of them is discovered. The GitHub `master` branch
fixes this with `<MAC>-<n>-00:11`, so this repo bundles that version (MIT license).

The trade-off with either library is that Hue emulation is not an official Amazon API.
Some newer Echo models and firmware have been reported to stop discovering emulated
devices. If that happens to you, a cloud bridge such as Sinric Pro is the fallback, at the
cost of an account and an internet dependency.

## Troubleshooting

- **Alexa finds only one of the two devices:** look in the Alexa app for an existing
  device, group or room with the same name, and rename one of them. Then delete the
  half-discovered device in the app and run discovery again. Running discovery a second
  time sometimes picks up the missing device.
- **Alexa can't find the devices:** confirm that the Serial Monitor shows
  `[alexa] listening for discovery` and an IP address. Open `http://<that IP>/espalexa`
  in a browser, which should list both devices. Check that the Echo and the board are on
  the same subnet, and try discovery again.
- **Lights flash at power-up:** add a 10 kΩ resistor from the relay pin (D1 or GPIO 26) to GND so the trigger
  stays low while the board boots.
- **Random triggers:** lower the PIR sensitivity, move the PIR away from the board and
  from heat sources and vents, and check that the PIR has a solid 5 V supply.
- **Motion Sensor (or Garage Light) turns off by itself, often at night:** the firmware
  never disables motion detection on its own; a reboot actually turns it back on. The
  "off" comes from Alexa. Espalexa can only present devices to Alexa as Hue light bulbs,
  so Alexa treats "Motion Sensor" as a light, and anything that turns off lights turns it
  off too:
  - **Hunches.** Alexa can turn off lights it thinks were left on, usually at bedtime or
    when you're away. In the Alexa app, open *More > Settings > Hunches* and turn off
    automatic actions (or exclude these devices).
  - **Routines** such as "Good night" or a scheduled "turn off all lights".
  - **"Alexa, turn off the lights"** or "...all lights", and room or group commands when the
    device is in that room or group. Move "Motion Sensor" out of light groups and rooms.

  To see what sent it, check the device's history in the Alexa app (*More > Activity >
  Smart Home*). The Serial Monitor also logs `[alexa] sensor -> off (uptime ...)`
  whenever Alexa turns motion detection off.
- **WiFi drops:** after a reconnect, the firmware reboots itself the next time the lights
  are off. This makes sure Alexa discovery keeps working.

## Possible next steps

- Over-the-air updates (ArduinoOTA), so the board can be updated in place
- Only turn on by motion when it's dark (add an LDR or use NTP time)
- Home Assistant / MQTT integration

## License

MIT, see [LICENSE](LICENSE). The bundled copy of Espalexa in `GarageLight/src/Espalexa` is
also MIT, copyright Christian Schwinne, with its own license file in that folder.
