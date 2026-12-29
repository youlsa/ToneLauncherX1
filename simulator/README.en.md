# Linux simulator and tests

[한국어 및 Windows 안내](README.md) · [Firmware build and USB flashing](../README.md#linux-docker)

Run all commands from the **repository root** on the `linux-dev` branch. The simulator runs the LVGL interface with a simulated controller. It models pedal communication, settings storage and restarts. Use a real board and pedal to check sound, USB timing and persistence across power cycles.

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

After editing C files, repeat the build command. Run the configure command again after adding files to the generated UI. Reduce the parallel job count on machines with limited RAM.

## Test without a display

CTest sets the working directory and runs all five suites without opening a window.

```bash
ctest --test-dir simulator/build --output-on-failure -j 5
```

| Suite | Coverage |
|---|---|
| `module_tests` | Tone data, backups, MIDI, text and other firmware logic |
| `update_tests` | OTA validation, interrupted writes and rollback confirmation |
| `usb_tests` | Simulated pedal messages, damaged data and reconnection |
| `ui` | Ordered touch interactions, layout and screenshots in `simulator/build/pictures/` |
| `personas` | Five simulated users with reproducible input sequences |

To run only USB tests, use `ctest --test-dir simulator/build --output-on-failure -R '^usb_tests$'`. To repeat failed tests, append `--rerun-failed` to the full command. See `simulator/build/Testing/Temporary/LastTest.log` for details.

For AddressSanitizer and leak checks, use a separate build directory.

```bash
cmake -S simulator -B simulator/build_check -G Ninja -DSANITIZE=ON -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build simulator/build_check --parallel 8
ctest --test-dir simulator/build_check --output-on-failure -j 5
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

## Web settings and installer

These tests run separately from CTest. With Node.js (tested on 22), run `node simulator/web/server.js`, open [the simulated settings page](http://127.0.0.1:8123/) and stop with Ctrl+C. The tests below start their own fixtures.

```bash
node --test simulator/web/{backup,events,settings,update}.test.js
```

The real firmware check skips if `source/build_ws43b/TonexController.bin` is missing. Run `./build.sh` first to include it.

The browser tests also require Google Chrome and Playwright. These Bash commands install Playwright inside the ignored build directory.

```bash
npm install --prefix simulator/build/web-tools --ignore-scripts --no-audit --no-fund playwright
NODE_PATH="$PWD/simulator/build/web-tools/node_modules" node --test simulator/web/{installer,language,monkey}.test.js
```
