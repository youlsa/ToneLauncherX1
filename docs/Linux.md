# Build and flash on Linux

[한국어](Linux.ko.md) · [Board photos and connectors](../README.md#supported-boards) · [Simulator](../simulator/README.en.md)

**Check the model printed on the PCB.** The ESP32-S3 USB device name alone cannot identify the display. Run these Bash commands at the repository root.

## 1. Choose one board and build

[Install Docker Engine](https://docs.docker.com/engine/install/) and run `docker info` to check access. For permission errors, see [Linux post-installation steps](https://docs.docker.com/engine/install/linux-postinstall/). The first build downloads ESP-IDF 6.1 and dependencies. The container supplies the toolchain.

| Model | Run one command | Output |
|---|---|---|
| Waveshare ESP32-S3-Touch-LCD-4.3B | `./build.sh` | `source/build_ws43b/`, `dist/` |
| Guition JC3248W535 | `./build.sh --board JC3248W535` | `source/build_jc3248w/` |
| Waveshare ESP32-S3-Touch-LCD-3.5B | `./build.sh --board WS35B` | `source/build_ws35b/` |
| [Waveshare ESP32-S3-Touch-LCD-3.49](WS349.md) | `./build.sh --board WS349` | `source/build_ws349/` |

Use the web installer and release ZIP only on 4.3B. The compact boards have different pin assignments and LCD reset handling. WS35B excludes the plain 3.5. Display and touch were checked on JC3248W535 hardware. WS35B hardware testing is pending.

## 2. Choose an update method

| Goal | Method | Effect |
|---|---|---|
| First installation | [Web installer for your board](../README.md#supported-boards) or USB commands below | Old firmware data may be incompatible |
| Fresh merged image | `first_install.bin` from the 4.3B ZIP or a compact build | Writes from offset zero including gaps and can overwrite settings |
| App only | On the device web page, open Firmware and about and choose the matching `TonexController.bin` or the 4.3B ZIP’s `update.bin` | Keeps settings and Scenes. Artwork stays unchanged |
| App and artwork | 4.3B web **Update** or USB commands below | Includes `source/skin_images/16bit/skins.bin` |

For an app-only update, the web updater chooses the next OTA slot. Writing an app directly at `0x10000` over USB can leave the previous version running when the other slot is active.

## 3. Back up existing data

Save pedal presets in ToneX Editor. On the controller web page, **Backup and reset → Save** exports settings, order, notes, favorites and the setlist. Select that file under **Restore**. Make the raw backup below to keep Scenes and manual picture choices too.

Disconnect the pedal and external power before flashing. For 4.3B, hold BOOT while connecting a USB data cable to the PC and release it. For JC3248W535 and WS35B, power off the board, hold only BOOT (toward the center) while connecting a USB data cable to the PC, then release it. Keep the 4.3B screw-terminal 9 V supply away from compact boards. Verify host power for the pedal against the exact board revision before connecting it.

**WS349 download mode** — Hold BOOT, press and release RESET, then release BOOT after about two seconds. Check the port again below. The serial port may disappear when the app takes over USB for the pedal. In the backup example, set `OUT=source/build_ws349`.

```bash
ls -l /dev/serial/by-id/
PORT=/dev/ttyACM0
ls -l "$PORT"
```

Replace `PORT` with your port and `OUT` with the output directory above. This example is for the same device using the [current 16 MB layout](../source/partitions_16MB_ota.csv). If the table differs, skip the restore commands. Keep backups outside the repository because they can include network settings.

```bash
OUT=source/build_jc3248w
BACKUP=$(mktemp -d "$HOME/tonelauncher.XXXXXXXX")
echo "$BACKUP"
board_flash_tool() {
    docker run --rm --user "$(id -u):$(id -g)" --env HOME=/tmp \
        --device "$PORT" --group-add "$(stat -c %g "$PORT")" \
        -v "$BACKUP:/backup" -w /backup espressif/idf:v6.1 \
        python -m esptool --chip esp32s3 -p "$PORT" "$@"
}
board_flash_tool read-flash 0x8000 0xc00 table.bin &&
cmp "$BACKUP/table.bin" "$OUT/partition_table/partition-table.bin" &&
board_flash_tool read-flash 0x9000 0x4000 nvs.bin &&
board_flash_tool read-flash 0xfe0000 0x20000 scenes.bin &&
wc -c "$BACKUP"/{nvs,scenes}.bin
```

Expect 16,384 and 131,072 bytes respectively. If any step fails, check the port and layout before proceeding.

## 4. Flash the app and pictures over USB

Run **one** matching line. The script rebuilds and writes the bootloader, partition table, initial OTA data, app and pictures separately. It resets the OTA selection and leaves NVS and Scenes untouched on the same layout.

| Board | USB |
|---|---|
| WS43B | `./build.sh flash "$PORT"` |
| JC3248W535 | `./build.sh --board JC3248W535 flash "$PORT"` |
| WS35B | `./build.sh --board WS35B flash "$PORT"` |
| WS349 | `./build.sh --board WS349 flash "$PORT"` |

**WS349** runs in landscape at 640×172. See [first boot and controls](WS349.md) for language selection, presets, knobs and microphones.

After verification and reboot, check the screen, touch, a saved Scene and the picture list. For connection errors close serial monitors and check the data cable, port and permissions. For a blank screen recheck the model and build target, enter download mode and reflash a known working build for that board.

### Optional raw restore

This replaces current settings and Scenes with saved data. Use only on the original device with compatible firmware. In the same shell, recheck the port and point `BACKUP` at the original backup directory. Re-read the current table first.

```bash
board_flash_tool read-flash 0x8000 0xc00 current.bin &&
cmp "$BACKUP/table.bin" "$BACKUP/current.bin" &&
test "$(stat -c %s "$BACKUP/nvs.bin")" = 16384 &&
test "$(stat -c %s "$BACKUP/scenes.bin")" = 131072 &&
board_flash_tool write-flash 0x9000 nvs.bin 0xfe0000 scenes.bin
```
