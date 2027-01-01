# Stereo RGB amplifier

A two-channel TDA2050 amplifier with a hand-routed pine front panel. Seven curved strips of light follow seven frequency bands in the music. An RP2040-Zero handles the controls and display while the stereo signal stays analogue from the input selector to the speakers.

![Exploded CAD model assembling into the finished amplifier, followed by a simulated seven-band spectrum and OLED display](images/renders/Stereo-Amp-OLED.gif)

*FreeCAD assembly sequence and simulated spectrum. [See the working amplifier in action](#live-demo).*

[Hardware guide](CAD/hardware.md) · [Firmware guide](firmware/firmware.md) · [Enclosure drawings and cut list](enclosure%20build/Stereo-Amp-Enclosure.pdf)

## Why build it this way?

I wanted the sound path and power supply of a traditional linear amplifier, with the controls of a modern stereo. The TDA7439 selects a source and sets its gain. A separate analogue stage adds adjustable boost below 100 Hz, where I wanted more control than the built-in bass adjustment offered.

The visualizer takes its signal before the tone and volume controls. Turning the speakers down leaves the display moving with the music. The MSGEQ7 measures the seven bands in hardware, leaving one RP2040 core to animate the LEDs while the other handles the menu, remote and amplifier controls.

| Front panel during an LED test | Control board, power board and toroid |
| --- | --- |
| ![Seven illuminated channels beside the OLED opening](images/build/led-test.jpg) | ![Two populated purple boards and toroidal transformer mounted on the base](images/build/interior.jpg) |

## What it does

| Feature | Implementation |
| --- | --- |
| Stereo output | Two TDA2050 channels on a shared heatsink. The prototype was reported to reach about 30 W per channel into 4 Ω. See the [power notes](CAD/hardware.md#power-and-standby) for context. |
| Four sources | Bluetooth, 3.5 mm AUX, RCA and a separate USB/SD player, each with a stored input gain |
| Sound controls | Sub, bass, mid, treble, balance and six editable EQ presets |
| Front panel | 128 × 64 OLED, push encoder, four buttons and an IR receiver |
| Spectrum | Seven WS2812B bars, six animation modes and separate color, speed and mixing settings for each mode |
| Power | Toroidal transformer for playback and a separate supply for standby |

## Live demo

[![Turning the encoder to cycle through the six RGB modes on the working amplifier](images/build/rgb-modes.gif)](images/build/amp-demo.mp4?raw=true)

[Download the full menu and RGB demo with sound](images/build/amp-demo.mp4?raw=true) · 36 seconds · 720p · 9.2 MB

The full demo starts with the OLED menu, cycles through the six RGB modes at **0:11** and shows the color adjustment at **0:30**.

## Enclosure renders

| Front panel | Rear panel and acrylic lid |
| --- | --- |
| ![Pine front panel with seven curved channels, OLED and volume knob](images/renders/Stereo-Amp-Front.png) | ![Assembled amplifier from behind showing the heatsink, connectors and transparent lid](images/renders/Stereo-Amp-Assembled.png) |
| **Internal layout** | **Exploded assembly** |
| ![Control board, raised power board and transformer with the front panel and lid removed](images/renders/Stereo-Amp-Open.png) | ![Separated enclosure panels, electronics, transformer and mounting hardware](images/renders/Stereo-Amp-Exploded.png) |

## Find the design files

| Area | Start here | Related files |
| --- | --- | --- |
| Electronics | [Hardware and calibration](CAD/hardware.md) | [Control schematic](CAD/schematics/control-board.pdf) · [Power schematic](CAD/schematics/power-board.pdf) · [KiCad](CAD/Kicad/) · [BOMs](CAD/bill%20of%20materials/) · [Gerbers](CAD/gerbers/) |
| Software | [Architecture and build notes](firmware/firmware.md) | [Main sketch](firmware/Main/stereo_amp.ino) · [Analyzer](firmware/AudioAnalyzer/) · [OLED menu](firmware/UI_design/) |
| Enclosure | [13 dimensioned sheets](enclosure%20build/Stereo-Amp-Enclosure.pdf) | [FreeCAD assembly](enclosure%20build/Stereo-Amp-Assembled.FCStd) · [Colored STEP in ZIP](enclosure%20build/Stereo-Amp.zip) · [PCB models](CAD/PCB%203D%20models/) |
| Build gallery | [Workshop photos and demo](images/build/) | [CAD renders and animation](images/renders/) · [Digital control diagram](CAD/hardware.md#digital-control-architecture) · [OLED artwork](images/ui/) |

## From a pencil line to a spectrum

| Lay out the curves | Fit the strips to the sidewalls | Fill the channels |
| --- | --- | --- |
| ![Curves marked on the pine blank](images/build/front-panel-layout.jpg) | ![Narrow LED tape fitted against the side of a routed channel](images/build/led-strip-detail.jpg) | ![Illuminated channels with textured fill](images/build/channel-fill.jpg) |

The enclosure model omits wiring. Use it to understand how the parts fit, then check the [hardware differences](CAD/hardware.md#before-building) against the actual components before ordering or cutting. In particular, the drawing shows 33 pixels per bar and the sketch currently addresses 32.

> **Mains voltage** is present on the power board, including in standby. The files document a prototype. Mains construction and inspection require a qualified person. See the [electrical safety guidance](https://www.hse.gov.uk/electricity/faq.htm).

## License

This project is released under the [MIT License](LICENSE). Third-party libraries and CAD assets retain their original licenses.
