# Tone Launcher X1

[한국어](README.ko.md)

A touch screen controller for the **ToneX One** pedal. See your presets by name, shape the tone with knobs and graphs, and switch sounds on stage. The pedal keeps its original firmware.

![Main screen](manual/images_english/main.png)

> **Beta 0.1.0.** It is being tested on a real board and pedal, and may still have problems. Back up your presets with ToneX Editor before you use it.

**[Install](#install)** · **[First steps](#first-steps)** · **[Manual (PDF)](manual/ToneLauncherX1_Manual.pdf)** · **[Troubleshooting](#troubleshooting)**

## What it does

| | |
|---|---|
| ![Amp knobs](manual/images_english/amp.png)<br>**All effects.** Touch a knob and slide up or down. | ![EQ graph](manual/images_english/eq_graph.png)<br>**Graphs.** Drag the points of EQ, Gate, Comp, Delay and Reverb. |
| ![Scenes](manual/images_english/scenes_boost.png)<br>**Scenes.** Three tones for each preset, and a volume boost. | ![Performance mode](manual/images_english/performance_setlist.png)<br>**Performance mode.** Large text, setlist and screen lock. |
| ![Cabinet mics](manual/images_english/mics.png)<br>**Cabinet mics.** Drag them in front of the speaker. | ![List of presets](manual/images_english/list.png)<br>**Presets.** All 20 by name, with favorites. |

Also: undo, backup of all tones, tap tempo, footswitches, Bluetooth and wired MIDI, updates by WiFi, English and Korean.

It can't add tone models (use ToneX Editor), and it doesn't process sound.

## What you need

- **IK Multimedia ToneX One**
- **Waveshare ESP32-S3-Touch-LCD-4.3B**. Check the **B** at the end, no other board works.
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

## Install

You need a computer with Chrome or Edge, and no other program.

1. Disconnect the pedal and the 9 V supply from the board.
2. Hold the **BOOT** button of the board while you connect it to the computer by USB, then let go.
3. Open the **[install page](https://pepper-holic.github.io/ToneLauncherX1/?lang=en)** and press **Install**. Choose the board in the list.
4. When it is done, unplug it and connect the pedal and the 9 V supply. **Check + and -.**
5. Choose the language on the screen. When the USB sign turns green, it is ready.

Later, **Update** on the same page keeps your settings and scenes. To update by WiFi instead, unpack the [zip file](https://pepper-holic.github.io/ToneLauncherX1/ToneLauncherX1.zip) and choose `update.bin` in **Firmware and about** on the web page of the controller.

## First steps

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

Two momentary footswitches need no other parts:

| Switch | Terminal | What it does |
|---|---|---|
| 1 | DI0 | Previous preset. **Holding it for more than 8 seconds resets the controller settings** |
| 2 | DI1 | Next preset |
| Common wire | GND | |

Bluetooth MIDI footswitches such as the M-Vave Chocolate connect by themselves. Set a Chocolate to **Program change A** in the CubeSuite app, "Step by step 5" in the manual shows how. For up to 16 switches and for wired MIDI, see the [manual](manual/ToneLauncherX1_Manual.pdf).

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
| `TonexConfig` isn't there | It switches off after 60 seconds. Restart the controller |
| `tonex.local` doesn't open | Switch off mobile data, or open `http://192.168.4.1` |
| Moving the mics changes nothing | Set Cab to VIR in Amp |

More is in the [manual](manual/ToneLauncherX1_Manual.pdf). If it still doesn't work, open an issue with your version (Settings, Global, Device, About), what you did and what happened. A photo helps.

## Build it yourself

### Linux (Docker)

For UI development, follow the [Linux simulator guide](simulator/README.en.md). It works without Docker or a board.

For a new checkout of this fork, select the branch with Linux support. Skip this step if you are already on it.

```bash
git clone --branch linux-dev https://github.com/youlsa/ToneLauncherX1.git
cd ToneLauncherX1
```

#### Build the firmware and release files

Run from the repository root with access to a local Docker daemon. The first build needs internet access to download the ESP-IDF 6.1 image and dependencies. The WS43B build runs inside the container, so you can leave ESP-IDF off the host.

```bash
docker info
./build.sh
```

| Purpose | Output |
|---|---|
| WiFi update | `source/build_ws43b/TonexController.bin` or `update.bin` inside the ZIP |
| First USB install | `first_install.bin` and `INSTALL.txt` inside `dist/ToneLauncherX1-<version>.zip` |
| Local web installer | `dist/installer/` |

Each build replaces `dist/installer/`. To preview it, run the following command and open the [local installer](http://127.0.0.1:8124/). Stop with Ctrl+C.

```bash
python3 -m http.server 8124 --bind 127.0.0.1 --directory dist/installer
```

If port 8124 is busy, change it in both the command and the URL.

#### Flash over USB

**For Waveshare 4.3B only.** Back up your settings. Disconnect the pedal and 9 V supply. Hold **BOOT** while connecting a USB data cable to the PC, then release the button.

```bash
ls -l /dev/serial/by-id/
```

Identify the board and replace the example path below with its port. The script accepts numbered `/dev/ttyACM` and `/dev/ttyUSB` devices and symlinks to those devices.

```bash
./build.sh flash /dev/ttyACM0
```

This rebuilds and writes the bootloader, partition table, initial OTA data, app and skins. It skips a full erase, but the writes can overwrite data from a different partition layout. Wait for verification to finish before disconnecting USB and reconnecting the pedal and power.

- If `docker info` fails, check that the local daemon is running and your account can access it.
- If the port is missing, check the USB data cable and repeat the BOOT sequence. Compare `ls /dev/ttyACM* /dev/ttyUSB*` before and after connecting.
- If the port is busy, disconnect any serial monitor or web installer. Check the port number again after reconnecting.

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

- [Linux simulator and tests](simulator/README.en.md) · [Windows instructions in Korean](simulator/README.md)
- `python manual/build.py`: makes the manuals
- [CHANGELOG.md](CHANGELOG.md): what changed. [KnownIssues.md](KnownIssues.md): open points, [in English](KnownIssues.md#in-english) at the end

## License

An unofficial version, forked from [Tonex Controller](https://github.com/Builty/TonexOneController) by Greg Smith, under the [Apache License 2.0](LICENSE). The communication with the ToneX One is based on the analysis of [vit3k/tonex_controller](https://github.com/vit3k/tonex_controller) (MIT). The changes are in [NOTICE](NOTICE), other software in [THIRD_PARTY_LICENSES.txt](THIRD_PARTY_LICENSES.txt).

TONEX is a registered trademark of IK Multimedia Production Srl. This project is not related to IK Multimedia. The amps and pedals on the screen are drawn for this project and don't exist.
