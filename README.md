# Tone Launcher X1

[한국어](README.ko.md)

A touch screen controller for the **ToneX One** pedal. See your presets by name, shape the tone with knobs and graphs, and switch sounds on stage. The pedal keeps its original firmware.

![Main screen](manual/images_english/main.png)

> **Beta 0.2.1.** It is being tested on a real board and pedal, and may still have problems. Back up your presets with ToneX Editor before you use it.
>
> [Changes](CHANGELOG.md)

**[Video (7 min)](https://youtu.be/FILFPkGRyAI)** · **[Install](#install)** · **[First steps](#first-steps)** · **[Manual (PDF)](manual/ToneLauncherX1_Manual.pdf)** · **[Troubleshooting](#troubleshooting)**

## What it does

| | |
|---|---|
| ![Amp knobs](manual/images_english/amp.png)<br>**All effects.** Touch a knob and slide up or down. | ![EQ graph](manual/images_english/eq_graph.png)<br>**Graphs.** Drag the points of EQ, Gate, Comp, Delay and Reverb. |
| ![Scenes](manual/images_english/scenes_boost.png)<br>**Scenes.** Three tones for each preset, and a volume boost (+3, +6 or +9 dB). | ![Performance mode](manual/images_english/performance_setlist.png)<br>**Performance mode.** Large text, screen lock and four setlists with a title, scene and BPM for each song. |
| ![Cabinet mics](manual/images_english/mics.png)<br>**Cabinet mics.** Drag them in front of the speaker. | ![List of presets](manual/images_english/list.png)<br>**Presets.** All 20 by name, with favorites. |

Also: undo, comparing before and after (A/B), copying effects, backup of all tones, also as a file, tap tempo, footswitches, Bluetooth and wired MIDI, updates by WiFi, English and Korean.

It can't add tone models (use ToneX Editor), and it doesn't process sound.

## Supported boards

Resolutions are in landscape orientation.

| Board | Screen | Installation and checks |
|---|---|---|
| [Waveshare ESP32-S3-Touch-LCD-4.3B](https://docs.waveshare.com/ESP32-S3-Touch-LCD-4.3B) | 800×480 | Default · web installer · tested on hardware |
| [Guition JC3248W535](https://done.land/components/microcontroller/families/esp/esp32/developmentboards/esp32-s3/guitionjc3248w535/) | 480×320 | Experimental · [web installer](https://youlsa.github.io/ToneLauncherX1/jc3248w535/) by youlsa · display, touch and GPIO footswitches tested on hardware |
| [Waveshare ESP32-S3-Touch-LCD-3.5B](https://docs.waveshare.com/ESP32-S3-Touch-LCD-3.5B) | 480×320 | Experimental · [web installer](https://youlsa.github.io/ToneLauncherX1/ws35b/) by youlsa · build and simulator checked · hardware pending |
| [Waveshare ESP32-S3-Touch-LCD-3.49](docs/WS349.md) | 640×172 | Experimental · [web installer](https://youlsa.github.io/ToneLauncherX1/) by youlsa · V1 display and touch checked · V2 hardware pending |

For **3.5-inch and 3.49-inch boards**, use the web installers in the table, or build with the [Linux board guide](docs/Linux.md). Those installers may be a version behind this repository. The wiring diagram, install page and release ZIP below are for **4.3B**. Keep the 4.3B 9 V wiring away from the compact boards.

## What you need (4.3B)

- **IK Multimedia ToneX One**
- **Waveshare ESP32-S3-Touch-LCD-4.3B**. Check the **B** suffix. The firmware of the install page works on this board only, the plain 4.3 model is unsupported.
- **9 V DC supply with 1 A or more**, connected to the screw terminals of the board
- **USB-C cable that carries data**, from the board to the pedal

```mermaid
flowchart LR
    P["9 V DC supply<br>1 A or more"] -->|"screw terminals"| B["Tone Launcher X1<br>Waveshare 4.3B"]
    F["2 footswitches<br>optional"] -.->|"DI0, DI1, GND"| B
    B -->|"USB-C, also power"| T["ToneX One"]
    G["Guitar"] --> T
    T --> A["Amp or speaker"]
```

The board powers the pedal, so the pedal needs no supply of its own. The sound never passes through the board.

**Photos and wiring**: the [4.3B wiring guide](https://github.com/Builty/TonexOneController/blob/main/HardwarePlatform_Waveshare4.3B.md) of the original project shows the board, its terminals and the footswitches. For the firmware, follow [Install](#install) below instead.

## Install

**4.3B only.** For a compact model, use its web installer under [Supported boards](#supported-boards) or the [Linux guide](docs/Linux.md).

You need a computer with Chrome or Edge, and no other program.

1. Disconnect the pedal and the 9 V supply from the board.
2. Hold the **BOOT** button of the board while you connect it to the computer by USB, then let go.
3. Open the **[install page](https://pepper-holic.github.io/ToneLauncherX1/?lang=en)** and press **Install**. Choose the board in the list.
4. When it is done, unplug it and connect the pedal and the 9 V supply. **Check + and -.**
5. Choose the language on the screen. When the USB sign turns green, it is ready.

Later, **Update** on the same page keeps your settings and scenes. To update by WiFi instead, unpack the [zip file](https://pepper-holic.github.io/ToneLauncherX1/ToneLauncherX1.zip) and choose `update.bin` in **Firmware and about** on the web page of the controller.

## First steps

**3.49-inch owners** can start with the [WS349 controls](docs/WS349.md). The examples below show the 4.3B.

| To do this | Do that |
|---|---|
| Change the preset | Swipe the main screen, or tap **List** |
| Switch an effect on or off | Tap it in the signal chain |
| Change its settings | Hold it in the signal chain |
| Go back to the tone you started with | **Undo** in the settings |
| Save a tone as a scene | Hold Rhythm, Lead or Solo on the main screen, or tap **Save** |
| Play live | **Perform**. Hold the button in the middle to leave |
| Set the tempo | Tap **BPM** in time |
| Get help | **?** on any screen |

**Loading a scene changes the preset in the pedal**, because the ToneX One stores every change right away. Save your original tone as a scene first.

### Making a setlist

1. Tap **Perform**, then **Setlist** at the top left.
2. Tap the presets on the right in the order you play them, up to 30. Change the order with the arrows.
3. Tap **Start**. Previous and Next now follow the setlist, also with footswitches and MIDI.

**Lock** at the top right keeps sweat and sleeves from pressing anything. Hold the text at the bottom to unlock.

### Settings on your phone

MIDI, Bluetooth, footswitches and WiFi are set on a web page.

1. Within 60 seconds after power on, connect your phone to the WiFi `TonexConfig`. The password is `12345678`.
2. Open `http://tonex.local` in the browser.
3. **Change the WiFi password.** The page has no login.

### Footswitches and MIDI

**Waveshare 4.3B** accepts two normally open momentary footswitches.

| Switch | Terminal | What it does |
|---|---|---|
| 1 | DI0 | Previous preset. **Holding it for more than 8 seconds resets the controller settings** |
| 2 | DI1 | Next preset |
| Common wire | GND | |

**3.5-inch boards** accept up to four normally open momentary switches. Power off before wiring. Connect each switch between its GPIO and common GND. Do not apply external voltage. The board links open the TonexOneController wiring diagrams.

| Board | Switch 1 | Switch 2 | Switch 3 | Switch 4 |
|---|---|---|---|---|
| [JC3248W535](https://github.com/Builty/TonexOneController/blob/main/HardwarePlatform_JC3248W535.md#footswitches) | GPIO5 | GPIO6 | GPIO7 | GPIO15 |
| [Waveshare 3.5B](https://github.com/Builty/TonexOneController/blob/main/HardwarePlatform_Waveshare3.5B.md#footswitches) | GPIO38 | GPIO39 | GPIO40 | GPIO41 |

On the device web page, choose a preset layout under **Footswitches**, then save and restart. **External footswitches** configures the separate SX1509 expander.

- **1x2** (default) uses 1 for previous and 2 for next. Assign 3 and 4 to effects.
- **1x3** and **1x4** select a slot in the current bank when you release a switch. Press 1+2 together for the previous bank or the last two switches (2+3 or 3+4) for the next bank.
- Disable the preset layout to use all four for effects. Preset assignments take priority over effects.

Release any switch held at startup before pressing it again. Holding switch 1 on these boards does not reset settings. Direct GPIO footswitches have been tested on JC3248W535 hardware and in simulation for Waveshare 3.5B.

Bluetooth MIDI footswitches such as the M-Vave Chocolate connect by themselves. Set a Chocolate to **Program change A** in the CubeSuite app, "Step by step 7" in the manual shows how. For up to 16 switches and for wired MIDI, see the [manual](manual/ToneLauncherX1_Manual.pdf).

The most useful MIDI commands, all others are in [MidiCommands.md](MidiCommands.md):

| To do this | Send | Value |
|---|---|---|
| Select a preset | PC | 0 to 19 |
| Previous / next preset | CC 86 / 87 | Any |
| Load a scene | CC 97 | 0 Rhythm, 1 Lead, 2 Solo |
| Boost | CC 96 | 127 on, 0 off |
| Tap tempo | CC 10 | Any, in time |
| Gate / Comp | CC 14 / 18 | 127 on, 0 off |
| Mod / Delay / Reverb | CC 32 / 2 / 75 | 127 on, 0 off |

For CCs over Bluetooth, first switch on "Receive MIDI CC over Bluetooth" on the web page.

## Troubleshooting

| Problem | What to check |
|---|---|
| The install page doesn't list the board | Unplug it, and hold BOOT while you plug it in again. Use a USB cable that carries data |
| No preset names, gray USB sign | Use a USB cable that carries data, then switch the power off and on |
| The screen flickers or restarts | The supply needs 9 V and 1 A or more. Connect all grounds |
| The screen shimmers or wobbles | Settings, Global, Device: raise LCD Pixel Clock to 170-180 |
| The Chocolate doesn't connect | Disconnect it from your phone, or switch off Bluetooth on the phone |
| `TonexConfig` isn't there | It switches off after 60 seconds. Restart the controller |
| `tonex.local` doesn't open | Switch off mobile data, or open `http://192.168.4.1` |
| Moving the mics changes nothing | Set Cab to VIR in Amp |

More is in the [manual](manual/ToneLauncherX1_Manual.pdf). If it still doesn't work, open an issue with your version (Settings, Global, Device, About), what you did and what happened. A photo helps.

## When the picture looks wrong

The picture has no effect on sound. The controller reads the preset name and uses a built-in table of ToneNET titles to refine some matches offline. For example, `Friedman® BE-100 Deluxe HBE` selects a Friedman picture. `Plattinos MASA 2C+ 808` shows Mesa Mark Wood even though the name mentions a boost.

Tap the picture to override the choice for that exact name. Renaming a preset gives it a different key. Tap **By name** to restore automatic selection.

[Browse 85 pictures](docs/skins.md) · [Matching and packing skins](source/skin_images/ToneNET.en.md)

## Build it yourself

### Linux (Docker)

[Board selection, backups, flashing and recovery](docs/Linux.md) · [Linux simulator](simulator/README.en.md)

Run from the repository root with access to Docker. The first build downloads the ESP-IDF 6.1 image and dependencies.

```bash
./build.sh
```

This builds the WS43B firmware in `source/build_ws43b/`, the release ZIP in `dist/` and the installer in `dist/installer/`.

To flash, disconnect the pedal and 9 V supply. Hold **BOOT** while connecting USB, then release it. Check the board with `ls -l /dev/serial/by-id/` and substitute its port below.

```bash
./build.sh flash /dev/ttyACM0
```

This rebuilds and writes the bootloader, partition table, initial OTA data, app and skins without a full erase. Back up first if the previous firmware used a different partition layout.

#### Experimental 3.49-inch build

Run `./build.sh --board WS349` to create `first_install.bin` and the app-only `TonexController.bin` in `source/build_ws349/`. The [WS349 guide](docs/WS349.md) covers backup, USB flashing, the simulator and controls.

#### Experimental 3.5-inch builds

Use `./build.sh --board WS35B` for **Waveshare ESP32-S3-Touch-LCD-3.5B**. Do not use this image on the plain 3.5 model. Use `./build.sh --board JC3248W535` for the JC3248W535.

The respective output directories are `source/build_ws35b/` and `source/build_jc3248w/`. Each contains `first_install.bin` with skins and the app alone in `TonexController.bin`. The first-install image overwrites settings. To retain settings, verify the board and partition layout match and update only the app. WS35B hardware testing is pending.

### Windows

You need ESP-IDF 6.1. In its PowerShell terminal:

```powershell
cd source
$env:IDF_PRESET='WS43B'
idf.py build
cd ..
python release.py serve
```

This opens the install page on your computer. It also writes the release files to `dist`.

- [Linux simulator and tests](simulator/README.en.md) · [Windows and Linux instructions in Korean](simulator/README.md)
- `python manual/build.py`: makes the manuals
- [CHANGELOG.md](CHANGELOG.md): what changed. [KnownIssues.md](KnownIssues.md): open points, [in English](KnownIssues.md#in-english) at the end

## License

An unofficial version, forked from [Tonex Controller](https://github.com/Builty/TonexOneController) by Greg Smith, under the [Apache License 2.0](LICENSE). The communication with the ToneX One is based on the analysis of [vit3k/tonex_controller](https://github.com/vit3k/tonex_controller) (MIT). The changes are in [NOTICE](NOTICE), other software in [THIRD_PARTY_LICENSES.txt](THIRD_PARTY_LICENSES.txt).

TONEX is a registered trademark of IK Multimedia Production Srl. This project is not related to IK Multimedia. The amps and pedals on the screen are drawn for this project and don't exist.
