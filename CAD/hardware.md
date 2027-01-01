# Amplifier hardware

[Project overview](../README.md) · [Firmware and GPIO map](../firmware/firmware.md) · [Control schematic](schematics/control-board.pdf) · [Power schematic](schematics/power-board.pdf)

The smaller control board selects and shapes the stereo signal. Its narrow button section breaks away and fits under the top front rail. The raised power board carries the two fixed-gain amplifier channels, the power supplies and the relays. Its output devices meet the rear heatsink.

![Actual chassis from above with control board at left, raised power board in the middle and transformer at right](../images/build/interior.jpg)

## Before building

> **Mains voltage.** The power board switches between two supplies. Standby still powers the controller and does not isolate the unit from the mains. Have a qualified person review the mains circuitry, isolation, fusing and enclosure before use. See [HSE electrical safety guidance](https://www.hse.gov.uk/electricity/faq.htm).

| Check | What to verify |
| --- | --- |
| Temperature sensor | Power-board U6 is labeled **MCP9700x** in the schematic and BOM. The prototype notes and active firmware use **MCP9701A**. Check the fitted marking and conversion together. The two sensors have different offsets and slopes. See Microchip’s [MCP9700](https://www.microchip.com/en-us/product/mcp9700) and [MCP9701A](https://www.microchip.com/en-us/product/mcp9701a) data. |
| LED count | The enclosure illustrates **7 × 33 = 231** positions. The [sketch](../firmware/Main/stereo_amp.ino) sets `LEDS_PER_BAR` to **32**, or **224** pixels. Count the installed pixels and match the constant to the strip before compiling. |
| First start | The sketch loads settings from the external 24LC64 without validating the saved array indices. A blank chip needs valid settings. Read the [EEPROM notes](../firmware/firmware.md#settings-and-first-start) first. |
| Mechanical fit | Confirm connector spacing, mounting holes and lead clearance on the real parts. The [enclosure drawings](../enclosure%20build/Stereo-Amp-Enclosure.pdf) use the revised PCB positions. The model omits the harness and uses a simplified player housing. |

## Signal path

```mermaid
flowchart TD
    BT["CSR8635 Bluetooth and TL072"] --> SEL
    AUX["AUX jack J2"] --> SEL
    RCA["RCA pair J1"] --> SEL
    USB["USB / SD decoder J10"] --> SEL
    SEL["TDA7439 source and input gain"] --> TAP["MUXO-L and MUXO-R"]
    TAP --> LOW["TL072 sub-bass stage and two MCP4651s"]
    LOW --> TONE["TDA7439 tone, volume and balance"]
    TONE --> AMP["Two TDA2050 channels"]
    AMP --> RELAY["K1 speaker relay"]
    RELAY --> OUT["Speaker terminals"]
    TAP --> SUM["Resistive sum and RV2"]
    SUM --> EQ["MSGEQ7"]
    EQ --> MCU["RP2040-Zero"]
    MCU --> LED["Seven RGB bars"]
```

The audio branch stays stereo. Only the analyzer branch sums left and right through R37 and R38. The analyzer sees changes to source level and input gain, while downstream EQ and volume changes leave its input level alone. This is also why the sub-bass stage can clip at low listening volume.

### Control board

| Input selected on screen | TDA7439 input | Physical source |
| --- | --- | --- |
| Bluetooth | IN1 | U5 CSR8635 through U6 TL072. GP9 drives the module’s MFB line. |
| AUX | IN2 | J2, the 3.5 mm input jack |
| RCA | IN3 | J1, the isolated left/right RCA pair |
| USB | IN4 | J10, analogue output from the separate 5 V USB/SD decoder without an onboard power amplifier |

J4 is the other 3.5 mm jack. It takes the processed output signal through C23 and C24, it could be used for headphones or external subwoofer. J3 carries the stereo signal to the power board. The RP2040 selects the player as a source. The player module handles USB, SD and MP3 decoding.

**Sub-bass control.** The TDA7439 bass adjustment was most noticeable around 100 Hz in this build. The extra stage between its multiplexer outputs and tone inputs uses U4, a TL072, with U2 and U3, two dual MCP4651 digital potentiometers. It blends a second-order low-pass response into the full-range path. The normal control covers nominal 0 to +12 dB in 1 dB steps. Beyond that, *Extra Bass* progressively reduces the rest of the signal relative to the lows. This mode still uses the two stereo outputs.

**Tone and balance.** Bass, mid and treble each span −14 to +14 dB in 2 dB steps. The TDA7439 adjusts left and right attenuation separately for balance. The [firmware guide](../firmware/firmware.md#sound-settings) lists the six presets and the digital potentiometer mapping.

## Power and standby

The toroid has a 13.5–0–13.5 V AC centre-tapped secondary and separate 8 V and 10 V auxiliary windings. In playback, the transformer supplies the amplifier and both linear regulators. K2 changes over between the transformer and the small PS1 standby supply. D10 and D11 feed the common standby rail from whichever 5 V source is active. The switching supply runs only in standby to keep its noise out of playback.

| Path on the power schematic | Function |
| --- | --- |
| J2 → D1 → C9 and C10 | Nominal ±18 V rails for U1 and U2. Each reservoir capacitor is 10,000 µF. |
| J4 → D3 → U3 LM7805 | Regulated +5 V for the control electronics and display. The rectified rail ahead of U3 is labeled VDD. |
| J3 → D2 → U4 LM7809 | Regulated +9 V for the analogue circuitry |
| PS1 or main +5 V → +5VSB | Keeps the RP2040-Zero powered. Its 3.3 V rail supports the front receiver and controls. |
| K1 | Connects both amplifier outputs to the speakers after the startup delay. It is separate from the K2 supply relay. |

Each TDA2050 uses a 22 kΩ / 1 kΩ feedback network, giving a nominal midband voltage gain of **23×**. The build notes report up to **30 W per channel into 4 Ω**. They do not specify distortion, bandwidth, test duration or whether both channels were driven simultaneously. Treat that figure as a prototype observation.

| Control and button PCB | Power amplifier PCB |
| --- | --- |
| ![KiCad view of the control PCB with its detachable button strip](PCB%203D%20models/control%20board.png) | ![KiCad view of the power board with both power packages along the heatsink edge](PCB%203D%20models/power%20board.png) |

## Digital control architecture

![RP2040 connections to the I²C devices, panel controls, analyzer, LEDs, sensors, relays and fan](../images/build/digital%20control%20architecture.png)

The RP2040 reads the controls and sensors directly. The TXS0102 level shifter connects its I²C bus to the EEPROM, display, TDA7439 and digital potentiometers. The MSGEQ7 and LED strip have their own timing and data lines. See the [firmware architecture](../firmware/firmware.md#architecture) for the division of work between the two cores.

## Board connections

Connector numbers restart on each board. Read the pin numbers in the schematics, since the mating headers can look reversed when viewed from opposite sides.

| Control board | Power board | Pin order starting at pin 1 |
| --- | --- | --- |
| J3 | J1 | Right audio, ground, left audio |
| J8 | J7 | Fan control, power relay, speaker relay, clipping indication, temperature |
| J11 | J8 | Ground, +5VSB, +5 V, +9 V |

Power-board **J5** goes to the speakers in **left, common, right** order. **J9** is the fan connection, with VDD on pin 1 and the transistor-switched return on pin 2. Check the fitted fan against VDD.

| Control-board connector | Panel function | Pins in order |
| --- | --- | --- |
| J5 | LED strip | Ground, data, +5 V. See the separate supply modification below. |
| J6 | Push encoder | Ground, 3.3 V, switch, DT, CLK |
| J7 | Button ladder | Ground, button ADC. J12 is on the detached switch board. |
| J9 | I²C OLED | Ground, +5 V, SCL, SDA |
| J10 | Player and remote | Ground, +5 V, 3.3 V, IR signal, left audio, right audio |

The player’s receiver faced the rear. The prototype uses a [front-facing receiver](../images/build/ir-receiver.jpg) on J10 pins 3, 1 and 4 for 3.3 V, ground and signal. The remote is a replacement for the Bose Wave Music System IV. Its key codes are defined in the [main sketch](../firmware/Main/stereo_amp.ino).

## Display noise and LED wiring

The prototype picked up switching noise from the OLED converter and current pulses from the LEDs through shared supply and return paths. Two changes reduced the audible interference.

1. **OLED.** A local π filter sits on the rear of the display. It uses 100 nF and 100 µF on each side of a 10 Ω series resistor and 360 µH inductor.
2. **LED strip.** The builder disconnected the positive supply at control J5 and fed the strip separately from the power board’s 5 V output. The strip filter uses about ten times the capacitance, a tenth of the inductance and less than 1 Ω series resistance. These are prototype changes outside the original PCB layout.

The build uses narrow 2.7 mm WS2812B tape with 2020 packages at 160 pixels per metre. The model rounds the tape width to 3 mm. All seven bars follow the same direction in software. A reversed physical strip needs a corresponding change to the pixel mapping.

| Display installation | Detachable button PCB | Rear of the front panel |
| --- | --- | --- |
| ![OLED in its wood surround](../images/build/oled-mount.jpg) | ![Button board fitted into the top edge of the front panel](../images/build/button-board.jpg) | ![Strip wiring on the reverse of the pine panel](../images/build/led-wiring.jpg) |

## Calibration and monitoring

- **RV1, 2 kΩ, sub-bass bias.** The prototype target at the +2V5 node was 2.5–2.6 V. The check was symmetrical clipping of the two waveform peaks on an oscilloscope. Set each source’s gain with the loudest expected input in mind. Reducing the master volume cannot correct overload upstream.
- **RV2, 50 kΩ, analyzer sensitivity.** Adjust the analyzer feed so quieter passages still move the bars and louder passages leave some peak movement. This adjustment is independent of listening volume.
- **Clipping.** The control board monitors the bass-stage outputs and the power board monitors the amplifier outputs. Both contribute to one ADC reading on GP28. The OLED warning cannot identify which stage clipped.
- **Temperature.** Power U6 feeds GP27. The code controls a fan and shows a temperature icon. When the reported temperature exceeds 75 °C, the firmware drives GP13 low to open speaker relay K1. The amplifier stays powered. Cooling alone does not reconnect the speakers. See [the exact thresholds](../firmware/firmware.md#monitoring-and-relays).

## Design files

| Board | Schematic | KiCad project | Parts | Fabrication | 3D model |
| --- | --- | --- | --- | --- | --- |
| Control | [PDF](schematics/control-board.pdf) | [Source](Kicad/control%20board/) | [CSV](bill%20of%20materials/stereo%20control%20board%20BOM.csv) | [Gerbers and drills](gerbers/gerbers%20control%20board.zip) | [STEP](PCB%203D%20models/stereo%20control%20board.zip) |
| Power | [PDF](schematics/power-board.pdf) | [Source](Kicad/power%20board/) | [CSV](bill%20of%20materials/stereo%20power%20board%20BOM.csv) | [Gerbers and drills](gerbers/gerber%20power%20board.zip) | [STEP](PCB%203D%20models/stereo%20power%20board.zip) |

The projects were saved in KiCad 9. The [custom library folder](Kicad/footprints/) contains additional footprints, symbols and component models. Check local library paths before replacing footprints or regenerating fabrication files.
