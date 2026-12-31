# Linux에서 빌드하고 USB로 설치하기

[English](Linux.md) · [지원 보드 사진과 단자](../README.ko.md#지원-보드) · [시뮬레이터](../simulator/README.md)

**먼저 보드 뒷면의 모델명을 확인하세요.** ESP32-S3라는 USB 장치 이름으로는 화면 모델을 구별할 수 없습니다. 아래 명령은 저장소 루트에서 Bash로 실행합니다.

## 1. 보드 선택과 빌드

[Docker Engine 설치 안내](https://docs.docker.com/engine/install/)에 따라 설치하고 `docker info`로 엔진에 연결되는지 확인합니다. 권한 오류가 나면 [Linux 권한 안내](https://docs.docker.com/engine/install/linux-postinstall/)를 따르세요. 첫 빌드는 ESP-IDF 6.1 컨테이너와 의존성을 내려받습니다. PC에 ESP-IDF를 따로 설치할 필요는 없습니다.

| 모델 | 하나만 실행 | 결과 폴더 |
|---|---|---|
| Waveshare ESP32-S3-Touch-LCD-4.3B | `./build.sh` | `source/build_ws43b/`, `dist/` |
| Guition JC3248W535 | `./build.sh --board JC3248W535` | `source/build_jc3248w/` |
| Waveshare ESP32-S3-Touch-LCD-3.5B | `./build.sh --board WS35B` | `source/build_ws35b/` |
| [Waveshare ESP32-S3-Touch-LCD-3.49](WS349.ko.md) | `./build.sh --board WS349` | `source/build_ws349/` |

4.3B의 웹 설치 페이지와 ZIP은 4.3B에서만 사용하세요. 3.5인치 두 모델은 서로 핀 배치와 LCD 리셋 처리가 다릅니다. WS35B는 일반 3.5용이 아닙니다. JC3248W535는 화면과 터치를 실기에서 확인했고 WS35B는 실기 확인 전입니다.

## 2. 어떤 파일을 쓸까?

| 목적 | 방법 | 주의할 점 |
|---|---|---|
| 처음 설치 | [보드별 웹 설치](../README.ko.md#지원-보드), 직접 빌드는 아래 USB 명령 | 이전 펌웨어의 데이터가 호환되지 않을 수 있습니다 |
| 통합 파일로 새로 설치 | 4.3B ZIP 또는 각 소형 보드 빌드의 `first_install.bin` | 0번지부터 빈 공간까지 기록해 설정이 지워질 수 있습니다 |
| 앱만 교체 | 기기 웹 화면의 펌웨어/정보에서 같은 보드의 `TonexController.bin` 또는 4.3B ZIP의 `update.bin` 선택 | 설정과 Scenes를 유지합니다. 새 그림은 설치되지 않습니다 |
| 앱과 그림 함께 교체 | 4.3B 웹 **업데이트** 또는 아래 USB 명령 | `source/skin_images/16bit/skins.bin`이 포함됩니다 |

앱만 바꿀 때는 웹 업데이트가 다음 OTA 슬롯을 선택합니다. USB에서 `0x10000`에 앱을 직접 쓰면 다른 슬롯이 활성 상태일 때 이전 버전이 부팅될 수 있습니다.

## 3. 기존 자료 백업

페달의 프리셋은 ToneX Editor로 보관합니다. 컨트롤러 웹 화면의 **백업/초기화 → 저장**은 설정, 순서, 메모, 즐겨찾기, 세트리스트용입니다. **복원**에서 그 파일을 다시 선택합니다. Scenes와 직접 고른 그림까지 보관하려면 아래 원시 백업도 만드세요.

USB 기록 전 페달과 외부 전원을 분리하세요. 4.3B는 BOOT를 누른 채 데이터 케이블로 PC에 연결한 뒤 놓습니다. JC3248W535와 WS35B는 전원을 끈 상태에서 보드 중앙 쪽의 BOOT만 누른 채 USB 데이터 케이블로 PC에 연결하고 버튼을 놓으세요. 4.3B 나사 단자의 9 V를 소형 보드에 연결하지 마세요. USB 호스트로 페달에 전원을 공급하는 방법은 해당 보드의 회로와 리비전에 맞춰 확인하세요.

**WS349 다운로드 모드** — BOOT를 누른 채 RESET을 한 번 눌렀다 뗍니다. 약 2초 뒤 BOOT를 놓으세요. USB 포트가 다시 잡히면 아래에서 포트 이름을 확인하세요. 펌웨어가 시작되면 USB가 페달 연결용으로 바뀌어 PC에서 포트가 사라질 수 있습니다. 백업 예제의 `OUT`은 `source/build_ws349`로 바꾸세요.

```bash
ls -l /dev/serial/by-id/
PORT=/dev/ttyACM0
ls -l "$PORT"
```

`PORT`를 실제 포트로 바꾸세요. 다음 예시는 [현재 16 MB 파티션 표](../source/partitions_16MB_ota.csv)를 쓰는 같은 기기 전용입니다. `OUT`을 선택한 보드의 빌드 폴더로 바꾸세요. 표가 다르면 아래 복원 명령을 사용하지 마세요. 백업에는 네트워크 설정이 들어갈 수 있으므로 저장소 밖에 보관합니다.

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

두 파일이 각각 16,384 B, 131,072 B인지 확인합니다. 실패하면 포트와 파티션을 다시 확인하세요.

## 4. USB로 앱과 스킨 기록

아래에서 보드에 맞는 **한 줄만** 실행합니다. 빌드 후 부트로더, 파티션 표, OTA 초기 데이터, 앱, 그림을 따로 기록합니다. 같은 파티션에서 NVS와 Scenes는 건드리지 않지만 OTA 슬롯 선택은 초기화됩니다.

| Board | USB |
|---|---|
| WS43B | `./build.sh flash "$PORT"` |
| JC3248W535 | `./build.sh --board JC3248W535 flash "$PORT"` |
| WS35B | `./build.sh --board WS35B flash "$PORT"` |
| WS349 | `./build.sh --board WS349 flash "$PORT"` |

**WS349**는 가로 640×172 화면을 사용합니다. [첫 실행과 조작 방법](WS349.ko.md)에서 언어 선택, 프리셋 전환, 노브와 마이크 조절을 확인하세요.

기록 검증과 재부팅이 끝나면 화면, 터치, 기존 Scene과 그림을 확인합니다. 연결이 실패하면 시리얼 모니터를 닫고 데이터 케이블, 포트와 권한을 확인합니다. 화면이 나오지 않으면 모델명과 빌드 대상을 대조한 뒤 다운로드 모드로 같은 보드의 정상 버전을 다시 기록합니다.

### 원시 백업 복원은 필요할 때만

현재 설정과 Scenes를 백업 시점으로 덮어씁니다. 원래 기기와 호환되는 펌웨어에서만 사용하세요. 위 함수와 같은 터미널에서 포트를 다시 확인하고 `BACKUP`은 원래 백업 폴더로 둡니다. 먼저 현재 파티션 표를 다시 읽습니다.

```bash
board_flash_tool read-flash 0x8000 0xc00 current.bin &&
cmp "$BACKUP/table.bin" "$BACKUP/current.bin" &&
test "$(stat -c %s "$BACKUP/nvs.bin")" = 16384 &&
test "$(stat -c %s "$BACKUP/scenes.bin")" = 131072 &&
board_flash_tool write-flash 0x9000 nvs.bin 0xfe0000 scenes.bin
```
