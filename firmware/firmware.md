# RP2040 amplifier firmware

[Project overview](../README.md) · [Hardware guide](../CAD/hardware.md) · [Main sketch](Main/stereo_amp.ino) · [Build from source](#build-from-source)

The RP2040-Zero runs two cooperating Arduino loops. Core 0 handles user input, the OLED, audio settings and relays. Core 1 turns seven analogue levels from the MSGEQ7 into LED frames. The microcontroller never needs to sample a stereo waveform or run an FFT.

## Controls

| Control | Action |
| --- | --- |
| Turn the encoder on the home screen | Set volume from 0 to 48 |
| Press the encoder for 50–499 ms | Toggle the speaker relay on the home or volume screen. Inside the menu, select or confirm. |
| Hold for at least 500 ms on the home screen | Open the main menu on release. Turn to browse and press to enter. |
| Top button IDs 1–4 | Toggle standby, cycle source, cycle EQ preset, cycle RGB mode, respectively |
| Leave a menu idle for 3.5 s | Return to the home display. The timeout saves the value in the active editor. |

For a quick sound check, choose the source with button 2 and select **6. Natural** for a flat preset. Use **Input gain** to match that source to the others. If clipping persists at low volume, reduce input gain or Sub first. Both act earlier than the volume control.

The [button board](../images/build/button-board.jpg) uses one analogue input for four switches. The IDs above describe the decoded resistor values, independent of how the board is mounted.

## Architecture

The [digital control diagram](../CAD/hardware.md#digital-control-architecture) shows the physical connections. The flowchart below shows how the two cores use them.

```mermaid
flowchart TD
    ENC["Encoder interrupts"] --> APP
    KEY["Buttons and IR polling"] --> APP
    MON["Temperature and clipping ADCs"] --> APP
    APP["Core 0 · loop and MenuState"] --> REL["Power, speakers, fan and Bluetooth"]
    APP --> WIRE["Wire bus"]
    WIRE --> AUDIO["TDA7439 and MCP4651 pair"]
    WIRE --> VIEW["OLED and external EEPROM"]
    APP --> CFG["Run flags, brightness and mode settings"]
    CFG --> LED["Core 1 · loop1"]
    MSG["MSGEQ7 levels"] --> LED
    LED --> RGB["WS2812B data on GP3"]
```

| Source | Responsibility |
| --- | --- |
| [Main/stereo_amp.ino](Main/stereo_amp.ino) | GPIO setup, startup and standby, 17 menu states, input handling, settings layout, monitoring and both loops |
| [UI_design/Menu.cpp](UI_design/Menu.cpp) | U8g2 full-frame SSD1306 display, 128 × 64 pixels. Menu labels, icons, sliders and status screen live here. The [PNG artwork](../images/ui/) is reference material. |
| [TDA7439/TDA7439.cpp](TDA7439/TDA7439.cpp) | Encodes source, gain, volume, tone and separate speaker attenuation registers |
| [BassBooster/MCP4651.cpp](BassBooster/MCP4651.cpp) | Converts Sub and Extra Bass into four wiper settings for the two analogue channels |
| [AudioAnalyzer/AudioAnalyzer.cpp](AudioAnalyzer/AudioAnalyzer.cpp) | Scans the MSGEQ7, smooths levels, tracks peaks and draws six NeoPixel effects |
| [EEPROM/EEPROM_24LC64.h](EEPROM/EEPROM_24LC64.h) and [driver](EEPROM/EEPROM_24LC64.cpp) | Reads and writes the byte representation of settings on an external EEPROM |

### Startup and standby

1. [`setup()`](Main/stereo_amp.ino#L169) attaches encoder interrupts, starts IR reception and I²C, and selects 12-bit ADC readings. The initial state is standby. The loop continues to poll buttons and IR.
2. On wake, [`resume()`](Main/stereo_amp.ino#L564) asserts GP12 and waits 750 ms. It starts the display, filter and analyzer, then restores the settings from EEPROM.
3. Core 0 applies source, input gain, balance, tone and volume. After another 650 ms it sets `startLEDs` and drives GP13 high to connect the speakers.
4. On return to standby, the sketch clears the strip, releases the analyzer control and LED pins to input mode, and drives the speaker, main power, fan and Bluetooth outputs low.

[`loop1()`](Main/stereo_amp.ino#L1007) calls `analyzer.update()` only when both `startLEDs` and `rgbOn` are true. It handles a pending brightness change while the start flag is set. Core 0 also calls analyzer configuration methods directly. The shared flags are volatile and the source has no queue or lock around the analyzer object.

## GPIO map

Numbers refer to RP2040 GPIOs, not module pad numbers. See [control U12](../CAD/schematics/control-board.pdf) and [the harness table](../CAD/hardware.md#board-connections).

| GPIO | Signal | How the sketch uses it |
| --- | --- | --- |
| GP2 | IR receiver | Raw remote commands through IRremote |
| GP3 | RGB data | GRB pixel order, 800 kHz |
| GP4 / GP5 | SDA / SCL | PCB routing through U11 TXS0102. The sketch calls `Wire.begin()` and relies on the selected board’s defaults. |
| GP6 / GP7 / GP8 | Encoder CLK / DT / switch | CHANGE interrupts and a pull-up on the switch |
| GP9 | Bluetooth MFB | Asserted for source index 0 |
| GP11 / GP12 / GP13 | Fan / main power / speakers | Outputs to the power board |
| GP14 / GP15 | MSGEQ7 reset / strobe | Initialize the analyzer and step across the bands |
| GP26 | Spectrum ADC | Multiplexed band level |
| GP27 | Temperature ADC | MCP9701A conversion in the active code |
| GP28 | Clipping ADC | Combined input from the two detector circuits |
| GP29 | Button ADC | Four switches on a resistor ladder |

The 7-bit I²C addresses in the local drivers are `0x44` for the TDA7439, `0x28` and `0x2A` for the MCP4651 pair, and `0x50` for the 24LC64. The display uses the U8g2 driver default.

### Buttons and remote

[`read_buttons()`](Main/stereo_amp.ino#L616) accepts a change after more than 50 ms of stability. The 12-bit windows are **0–99**, **627–849**, **1177–1590** and **1738–2357** for IDs 1 to 4. All other readings decode as idle.

[`read_ir()`](Main/stereo_amp.ino#L703) compares the low 16 bits of `decodedRawData` with the hexadecimal definitions at the top of the sketch. For another handset, capture its codes and update those definitions. The original mapping uses a Bose Wave Music System IV replacement remote.

| Remote keys | Action |
| --- | --- |
| Power / Mute | Standby / speaker relay |
| Sleep / AUX / CD / Radio | Bluetooth / AUX / RCA / USB |
| 1–6 | Recall an EQ preset |
| Volume + / − | Adjust volume. Repeat starts after 350 ms with at least 50 ms between steps. |
| Previous / Next / Play Mode | Toggle RGB / edit brightness / cycle mode |
| Alarm 1 / Alarm 2 / Alarm Setup | Edit color / mixing / speed |
| + / − | Move the encoder position in the active adjustment screen |

## Sound settings

The TDA7439 driver maps volume 0 to chip mute and 1–48 to attenuation codes 47–0. The encoder’s mute button separately controls the speaker relay. The gain editor stores one value from 0 to 15 for each input. It displays the raw number with a dB label, while the [driver header](TDA7439/TDA7439.h) describes 2 dB per code.

[`loadDefaultEQPresets()`](Main/stereo_amp.ino#L965) defines the **Reset EQ val** menu values. These are reset values, not an automatic first-boot profile. The table shows nominal dB values after doubling the stored bass, mid and treble steps.

| Preset | Sub | Bass | Mid | Treble |
| --- | ---: | ---: | ---: | ---: |
| 1. Loudness | +8 | +6 | −2 | +4 |
| 2. Depth | +12 | +10 | −2 | +2 |
| 3. Punchy | +5 | +8 | +2 | +6 |
| 4. Vivid | +5 | +4 | 0 | +8 |
| 5. Movie | +8 | +2 | +6 | +8 |
| 6. Natural | 0 | 0 | 0 | 0 |

For **Sub 0–12**, `setBoost()` varies the first resistance from 10 to 85 kΩ and selects the second from the 13-entry `gain_map`. For **13–23**, `setExtraBass(value - 13)` moves the first resistance from 85 to 100 kΩ and keeps the second at 23.5 kΩ. The OLED changes to a percentage. Both chips receive matching settings.

One detail matters when comparing presets. Button 3 and the IR number keys use [`setTone()`](Main/stereo_amp.ino#L893), which also updates the sub-bass stage. The encoder’s `STATE_SET_EQ` branch writes only bass, mid and treble while browsing. Use button 3 or the remote to recall all four settings together.

## Seven-band analyzer

The [full demo with audio](../images/build/amp-demo.mp4?raw=true) shows the mode selector at **0:11** and the color editor at **0:30**.

![The seven curved WS2812B strips during a front-panel test](../images/build/front-panel-lit.jpg)

```mermaid
flowchart LR
    A["Scan 7 bands"] --> B["Smooth each band"]
    B --> C["Scale all bands to a shared maximum"]
    C --> D["Track levels and held peaks"]
    D --> E["Render selected effect"]
    E --> F["Show one GRB frame"]
```

**Check strip length first.** The current sketch sets `LEDS_PER_BAR = 32`. The enclosure illustration assumes 33. Pixel index is `band × LEDS_PER_BAR + position`, so a one-pixel difference shifts every subsequent bar. The renderer assumes the same physical direction for every strip.

| Stage | What happens in [AudioAnalyzer.cpp](AudioAnalyzer/AudioAnalyzer.cpp) |
| --- | --- |
| Every update | Strobe each band low, wait 100 µs, sample GP26, return high and wait 100 µs. Smooth each reading with 88% previous value and 12% new sample. |
| More than 20 ms since processing | Track the highest raw band and decay the reference by 0.01 per processing step. Smooth that reference with 97% previous and 3% new value, with a floor of 300 ADC counts. |
| Level and peak | Scale each band independently against the common reference. A rising bar jumps to its target. Otherwise it falls by 0.4 pixels per step. A peak holds for 640 ms before falling by 0.17 pixels per step. |
| More than 40 ms since rendering | Clear the frame, draw the selected mode and call `show()`. These are elapsed-time checks, so the frame rate depends on loop timing. |

| ID | OLED name | Effect |
| --- | --- | --- |
| 0 | Music Pulse | Bars fade toward white with a colored peak |
| 1 | Sunrise | Hue changes along the height of each bar, with a white peak |
| 2 | Thunder | Hue changes across the seven bands, with a white peak |
| 3 | Waterfall | Up to eight falling dots per bar disappear at the current level |
| 4 | Wavy | Symmetrical fill from the centre with a dim background beyond the peak |
| 5 | Fireworks | Bar hue follows the instantaneous level, with a white peak |

Each mode stores **Color, Speed, Mixing/Fade** in that order, each from 0 to 50. Color and mixing wrap at the ends. Speed clamps and zero stops hue rotation. The brightness editor maps 1–25 to NeoPixel brightness 25–250.

## Settings and first start

> **Check the EEPROM before first use.** [`resume()`](Main/stereo_amp.ino#L564) reads raw data immediately and uses the restored preset, input and mode as array indices. There is no signature, range check or automatic initialization for a blank chip. Initialize a new EEPROM with a valid layout or add validation and defaults before using the restored values. The EQ reset menu alone does not initialize the other fields.

The offsets below follow the sketch’s `sizeof` expressions with 4-byte integers, 1-byte booleans and 16-byte `EQSettings`. Changing types or array lengths changes the layout.

| Byte range | Contents | Expected values |
| --- | --- | --- |
| 0–95 | Six records of Sub, Bass, Mid, Treble | Sub 0–23, other fields −7 to +7 |
| 96–99 | Active preset | 0–5 |
| 100–103 | Selected input | 0–3 |
| 104–119 | Four gain codes | 0–15 each |
| 120 | RGB enabled | 0 or 1 |
| 121–124 | Brightness | 1–25 in the editor |
| 125–196 | Six sets of three effect parameters | 0–50 each |
| 197–200 | Active mode | 0–5 |
| 201–204 | Balance | −15 to +15 |

The driver waits 5 ms after each byte write. Saving all six EQ records therefore spends about 480 ms in write delays alone. Volume and mute are held in RAM. A cold boot initializes the volume variable to 15.

## Monitoring and relays

| Condition | Current behavior |
| --- | --- |
| GP28 above 2700 / below 1500 | Set / clear clipping indication. Values in between preserve its previous state. |
| GP28 above 3225 | [`checkClipping()`](Main/stereo_amp.ino#L605) drives GP13 low, sets `isMuted` and requests a display refresh. |
| Temperature at least 55 °C | Home screen shows the temperature warning icon. |
| Above 60 °C / below 50 °C | Fan on / off. Between thresholds its previous state is retained. |
| Above 75 °C | [`getTemperature()`](Main/stereo_amp.ino#L926) drives GP13 low to open K1 and sets `isMuted`. Cooling alone does not automatically unmute the speakers. |

The active code samples temperature every four seconds using `T = (ADC × 3.3 / 4095 − 0.400) / 0.0195` in °C. Endpoint readings 0 and 4095 leave the last temperature unchanged. Verify the [sensor variant on the power board](../CAD/hardware.md#before-building) before relying on the reading.

## Build from source

The repository keeps the main sketch and drivers in sibling folders. The following layout lets the Arduino build system see all five local modules without changing the source tree.

1. Choose an RP2040-Zero board profile with [Arduino-Pico multicore support](https://arduino-pico.readthedocs.io/en/latest/multicore.html). Check that its default `Wire` pins match GP4 and GP5.
2. Install **RotaryEncoder** by Matthias Hertel, **IRremote** (the `IRremote.hpp` API), **U8g2** and **Adafruit NeoPixel**. The core supplies `Wire`. The DS18B20 alternative is commented out.
3. Create a separate [Arduino sketch folder](https://docs.arduino.cc/arduino-cli/sketch-specification/) named `stereo_amp`. Copy [stereo_amp.ino](Main/stereo_amp.ino) and the `.h` and `.cpp` files from [AudioAnalyzer](AudioAnalyzer/), [BassBooster](BassBooster/), [EEPROM](EEPROM/), [TDA7439](TDA7439/) and [UI_design](UI_design/) directly into it. Use the included TDA7439 driver.
4. Open `stereo_amp/stereo_amp.ino`, review the strip length and EEPROM assumptions, and compile for the selected board. The repository does not pin core or library versions.

The bundled UF2 can be flashed directly to the RP2040.
