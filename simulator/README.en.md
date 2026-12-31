# Linux simulator and tests

[한국어 및 Windows 안내](README.md) · [Firmware build](../README.md#build-it-yourself)

Run all commands from the **repository root**. The simulator runs the LVGL interface with a simulated controller. It models pedal communication, settings storage and restarts. Use a real board and pedal to check sound, USB timing and persistence across power cycles.

## Build and run

On Ubuntu 22.04 or later, install the development tools and SDL2. The build requires CMake 3.20 or later and glibc 2.33 or later. Docker and ESP-IDF are optional for simulator work.

```bash
sudo apt install build-essential cmake ninja-build libsdl2-dev
cmake -S simulator -B simulator/build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build simulator/build --parallel 8
```

On a desktop, start the 800×480 window and use the mouse as a finger. Choose a language on first launch. Run from the repository root so the simulator can read `source/skin_images/16bit/skins.bin`.

```bash
./simulator/build/simulator
```

Preview either 3.5-inch board on Linux with the matching command below. The simulator scales the 800×480 UI to fill a 480×320 window and maps mouse input back to LVGL coordinates. The horizontal and vertical scale factors differ. Panel rotation and QSPI timing are outside this preview.

```bash
./simulator/build/simulator --board JC3248W535
./simulator/build/simulator --board WS35B
```

### Waveshare 3.49-inch preview

The [WS349 controls](../docs/WS349.md) use a 640×172 landscape window. Drag the picture or preset name sideways, hold an effect to edit it, drag knobs vertically and move microphone sliders horizontally.

```bash
./simulator/build/simulator --board WS349
```

Run the Korean and English tests separately. Saved BMPs use the 800×480 LVGL framebuffer. Resize them to exactly 640×172 to see the panel proportions. Check LCD startup, V1/V2 detection and physical touch on hardware.

```bash
ctest --test-dir simulator/build -R '^ui_ws349$' --output-on-failure
mkdir -p simulator/build/ws349-en
./simulator/build/simulator --test-ws349 simulator/build/ws349-en --english
```

After editing C files, repeat the build command. Run the configure command again after adding files to the generated UI. Reduce the parallel job count on machines with limited RAM.

## Test without a display

CTest sets the working directory and runs the default suites without opening a window. After a firmware build has fetched the JSON parser, generator and jsmn under `source/managed_components/`, repeat the CMake configure and build commands to include the optional `control_tests` and `gpio_tests_*` suites.

```bash
ctest --test-dir simulator/build --output-on-failure -j 6
```

| Suite | Coverage |
|---|---|
| `module_tests` | Tone data, backups, MIDI, text and other firmware logic |
| `update_tests` | OTA validation, interrupted writes and rollback confirmation |
| `io_tests` | The input and output chips, and failed transfers |
| `feedback_tests` | What MIDI controllers hear back |
| `usb_tests` | Simulated pedal messages, damaged data and reconnection |
| `connection_tests` | Plugging the pedal out and in, and when the WiFi stops |
| `flush_tests` | LCD dirty areas and frame transfers |
| `control_tests` (optional) | Settings, presets, setlists, web backup restore, footswitches and MIDI |
| `gpio_tests_JC3248W535`, `gpio_tests_WS35B` (Linux, optional) | Pin mapping, held inputs at startup, previous and next, bank chords and effect assignments |
| `ui` | Ordered touch interactions, layout and screenshots in `simulator/build/pictures/` |
| `ui_stale_skin_rows` | Compact list caching when the stored artwork has an older row count |
| `ui_compact` | Numeric knob feedback, graph drags and interrupted touches across screen changes |
| `ui_ws349` | Landscape controls, swipes, knobs, VIR mics, performance mode, dialogs, About and notes |
| `personas` | Five simulated users with reproducible input sequences |

### Before opening a pull request

Start with the affected suites and finish with the full CTest run. `module_tests` checks manual picture choices, normalization, Friedman and 808 matches. `ui_compact` simulates brief touch interruptions across screen changes.

```bash
ctest --test-dir simulator/build -R '^(module_tests|ui_compact|ui_ws349|ui)$' --output-on-failure
```

Compare the [standard](../manual/images_english/knob-wide.png) and [compact](../manual/images_english/knob-compact.png) views in LVGL coordinates. On hardware, drag a knob down across another button and check that it stays inactive. Drag a graph point, release, then switch screens. Report the board and hardware checks in the PR.

To run only USB tests, use `ctest --test-dir simulator/build --output-on-failure -R '^usb_tests$'`. To repeat failed tests, append `--rerun-failed` to the full command. See `simulator/build/Testing/Temporary/LastTest.log` for details.

For AddressSanitizer and leak checks, use a separate build directory.

```bash
cmake -S simulator -B simulator/build_check -G Ninja -DSANITIZE=ON -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build simulator/build_check --parallel 8
ctest --test-dir simulator/build_check --output-on-failure -j 6
```

## Screenshots and repeatable inputs

Create the output directories first. Use separate folders for each language because filenames match. The default is Korean. Keep `--english` last. The number after `--personas` is the random seed.

```bash
mkdir -p simulator/build/{manual-ko,manual-en}
./simulator/build/simulator --manual simulator/build/manual-ko
./simulator/build/simulator --manual simulator/build/manual-en --english
./simulator/build/simulator --personas 1
```

Use `--test` instead of `--manual` for the automated UI sequence and its screenshots. Keep the steps within this suite in order because later checks use state left by earlier steps.

## Refresh manual screenshots

The Linux commands above capture the picture list in `pictures.bmp`. Convert each to PNG and put it in `manual/images/` or `manual/images_english/`. For the knob comparison use `zoom_turned.bmp` from `--test` and `--test-compact` respectively. Append `--english` for English. With Chrome, Pretendard, Node.js and Playwright installed, run `python3 manual/build.py` to replace both PDFs. Check for two occurrences of `All pages fit`.

## Web settings and installer

These tests run separately from CTest. With Node.js (tested on 22), run `node simulator/web/server.js`, open [the simulated settings page](http://127.0.0.1:8123/) and stop with Ctrl+C. The tests below start their own fixtures.

```bash
node --test simulator/web/{backup,events,settings,update,fonts}.test.js
```

The real firmware check skips if `source/build_ws43b/TonexController.bin` is missing. Build the firmware first to include it.

The browser tests also require Google Chrome and Playwright. These Bash commands install Playwright inside the ignored build directory.

```bash
npm install --prefix simulator/build/web-tools --ignore-scripts --no-audit --no-fund playwright
NODE_PATH="$PWD/simulator/build/web-tools/node_modules" node --test simulator/web/{installer,language,monkey}.test.js
```
