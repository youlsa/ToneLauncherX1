# 화면 시뮬레이터 (Windows, Linux)

[English](README.en.md)

보드 없이 PC에서 화면을 확인하는 도구입니다. 페달 통신, 설정 저장, 재시작은 흉내만 냅니다. 소리와 실제 USB 통신 타이밍, 전원 재연결 후 설정 유지는 보드와 페달로 확인하세요.

## Linux에서 빌드와 테스트

Ubuntu 22.04 이상에서 다음 명령을 **저장소 루트**에서 실행합니다. CMake 3.20 이상, SDL2 개발 패키지, glibc 2.33 이상이 필요합니다. ESP-IDF나 실제 보드는 필요 없습니다.

```bash
sudo apt install build-essential cmake ninja-build libsdl2-dev
cmake -S simulator -B simulator/build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build simulator/build --parallel 8
ctest --test-dir simulator/build --output-on-failure -j 6
```

C 파일 수정 후에는 빌드와 CTest 명령을 다시 실행합니다. 자동 생성 UI 파일을 추가했다면 CMake 설정부터 다시 실행하세요. 메모리가 부족하면 `--parallel 8`의 숫자를 줄입니다.

### 디스플레이 없이 테스트하기

CTest는 기본 시험을 창 없이 실행합니다. [펌웨어 빌드](../README.ko.md#직접-빌드) 후 `source/managed_components/`에 JSON 파서, 생성기와 jsmn이 있으면 CMake 설정과 빌드를 다시 실행하세요. 선택 시험인 `control_tests`와 두 기종의 `gpio_tests_*`가 추가됩니다.

| 시험 이름 | 확인하는 내용 |
|---|---|
| `module_tests` | 톤 데이터, 백업, MIDI, 한글 등 펌웨어 로직 |
| `update_tests` | OTA 파일 검사, 전송 중단, 롤백 확정 |
| `io_tests` | 입출력 칩과 전송 실패 |
| `feedback_tests` | MIDI 컨트롤러로 되돌려 보내는 값 |
| `usb_tests` | 가상 페달 메시지, 손상된 데이터, 재연결 |
| `connection_tests` | 페달을 뽑았다 꽂기, 와이파이가 꺼지는 때 |
| `flush_tests` | LCD 갱신 영역과 프레임 전송 |
| `control_tests` (선택) | 설정, 프리셋 이동, 세트리스트, 웹 백업 복원, 풋스위치, MIDI |
| `gpio_tests_JC3248W535`, `gpio_tests_WS35B` (Linux, 선택) | 직접 연결 핀, 부팅 시 눌린 입력, 이전·다음, 뱅크 조합, 이펙트 우선순위 |
| `ui` | 순서대로 화면 조작, 글자 표시, `simulator/build/pictures/`에 화면 저장 |
| `ui_stale_skin_rows` | 이전 그림 데이터의 행 수가 달라도 3.5인치 목록 캐시를 구성하는지 확인 |
| `ui_compact` | 3.5인치 노브 숫자 표시, 그래프 조작, 화면 전환 중 터치 끊김 |
| `ui_ws349` | 640×172 전용 화면, 스와이프, 노브, VIR 마이크, 공연 모드, 정보·확인창과 메모 |
| `personas` | 조작 습관이 다른 다섯 사용자의 반복 입력 |

### PR을 보내기 전에

변경한 기능부터 확인하고 전체 CTest를 한 번 더 실행합니다. `module_tests`는 수동 그림 선택, 제목 정규화, Friedman과 808 보정 사례를 검사합니다. `ui_compact`는 화면 전환 중 터치가 잠깐 끊기는 입력도 재현합니다.

```bash
ctest --test-dir simulator/build -R '^(module_tests|ui_compact|ui_ws349|ui)$' --output-on-failure
```

[일반 화면](../manual/images/knob-wide.png)과 [3.5인치 화면](../manual/images/knob-compact.png)을 비교하세요. 두 캡처는 모두 LVGL 좌표 기준입니다. 실제 보드에서는 노브에서 아래로 끌어도 다른 버튼이 눌리지 않는지, 그래프의 점을 움직인 뒤 손을 떼고 화면을 바꿀 수 있는지 확인하세요. PR에는 보드명과 실기에서 확인한 범위를 적습니다.

USB만 시험하려면 `ctest --test-dir simulator/build --output-on-failure -R '^usb_tests$'`를 실행합니다. 실패한 시험만 재실행하려면 전체 CTest 명령 끝에 `--rerun-failed`를 붙입니다. 자세한 로그는 `simulator/build/Testing/Temporary/LastTest.log`에 있습니다.

### 화면 조작과 캡처

데스크톱에서 아래 명령으로 800×480 창을 열고 마우스로 조작합니다. 스킨 파일을 읽을 수 있도록 저장소 루트에서 실행합니다.

```bash
./simulator/build/simulator
```

Linux에서 3.5인치 화면을 미리 보려면 보드에 맞는 명령을 실행합니다. 기존 800×480 UI를 480×320으로 축소해 창을 채우고 마우스 좌표를 원래 화면으로 변환합니다. 가로와 세로 축소 비율이 다릅니다. 패널 회전과 QSPI 전송 속도는 시뮬레이션하지 않습니다.

```bash
./simulator/build/simulator --board JC3248W535
./simulator/build/simulator --board WS35B
```

### Waveshare 3.49인치

[WS349 조작 안내](../docs/WS349.ko.md)와 같은 640×172 가로 창입니다. 마우스로 앰프 그림이나 이름을 좌우로 밀고, 이펙트를 길게 눌러 편집합니다. 노브는 위아래로, 마이크 슬라이더는 좌우로 끕니다.

```bash
./simulator/build/simulator --board WS349
```

한글 테스트와 영문 테스트를 별도로 실행합니다. 캡처는 800×480 LVGL 프레임버퍼입니다. 실제 화면 비율로 보려면 640×172로 변환하세요. 패널 초기화, V1/V2 감지와 실제 터치는 보드에서 확인합니다.

```bash
ctest --test-dir simulator/build -R '^ui_ws349$' --output-on-failure
mkdir -p simulator/build/ws349-en
./simulator/build/simulator --test-ws349 simulator/build/ws349-en --english
```

화면이 비어 있거나 스킨을 찾지 못하면 현재 폴더에서 `source/skin_images/16bit/skins.bin`을 읽을 수 있는지 확인하세요. 그래픽 세션이 없는 서버에서는 위의 CTest를 사용합니다.

직접 캡처할 때는 폴더를 먼저 만듭니다. 한글과 영문은 파일명이 같아 별도 폴더를 씁니다. `--english`는 마지막에 붙입니다. `--personas` 뒤의 숫자는 무작위 입력을 재현하는 시드입니다.

```bash
mkdir -p simulator/build/{manual-ko,manual-en}
./simulator/build/simulator --manual simulator/build/manual-ko
./simulator/build/simulator --manual simulator/build/manual-en --english
./simulator/build/simulator --personas 1
```

`--manual`을 `--test`로 바꾸면 화면 자동 조작 시험을 실행하면서 사진을 저장합니다.

### AddressSanitizer 검사

메모리 오류와 누수 검사는 별도 빌드에서 실행합니다.

```bash
cmake -S simulator -B simulator/build_check -G Ninja -DSANITIZE=ON -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build simulator/build_check --parallel 8
ctest --test-dir simulator/build_check --output-on-failure -j 6
```

## Windows에서 4.3B LCD 화면
Visual Studio Build Tools(C++ 워크로드)가 필요합니다. 아래 명령은 `simulator` 폴더에서 실행합니다. 스킨을 사용하려면 저장소 루트에서 `simulator\build\simulator.exe`를 실행하세요.

- `build.bat`: 빌드
- `build\simulator.exe`: 창으로 실행 (마우스 = 터치)
- `build\simulator.exe --test 폴더`: 자동 클릭 테스트, 지정한 폴더에 화면 저장

- `build\module_tests.exe`: 페달 메시지 조립, 톤 되돌리기, 백업, Scenes, Boost, 깨진 데이터 시험
- `build\update_tests.exe`: WiFi 펌웨어 업데이트 시험 (끊김, 다른 보드 파일, 손상된 파일 등)
- `build\usb_tests.exe`: 가짜 페달로 통신 시험 (동기화, 페달에서 돌린 노브, 잘리거나 망가진 메시지)
- `build\connection_tests.exe`: 페달을 뽑았다 꽂기와 와이파이가 꺼지는 때 시험
- `build\simulator.exe --personas 1`: 습관이 다른 다섯 사람이 화면을 마구 만지는 시험. 숫자를 바꾸면 다르게 누름
- `build\control_tests.exe`: 설정 저장과 초기화, 프리셋 이동, 세트리스트, 웹 백업 복원, 풋스위치, MIDI 시험 (망가진 데이터 포함)
- `build.bat check`: 잘못된 메모리 접근에서 멈추는 빌드를 따로 만들어 위의 시험을 모두 실행 (몇 분)

`build\simulator.exe --manual 폴더`는 설명서에 넣을 화면 사진을 저장합니다. 폴더는 미리 만들어 두세요. `--test`와 `--manual`의 맨 끝에 `--english`를 붙이면 영문 화면이 됩니다.

## 화면 기능과 테스트 순서

메인 화면(신호 체인, Scene, Tap tempo 포함), 프리셋 목록과 즐겨찾기, 공연 모드, 설정 화면 이동, 톤 되돌리기와 초기화 확인 창이 동작합니다. 노브, EQ Freq, Mics, Scenes, Boost도 동작하며 보낸 값은 콘솔에 표시됩니다. 스킨 편집은 모양만 보입니다.

자동 테스트는 `test_presets.c`(목록, 공연 모드), `test_settings.c`(설정 화면, 되돌리기, 초기화), `test_knobs.c`(노브), `test_features.c`(Mics, Scenes), `test_robust.c`(무작위 터치, 메모리 누수, 글자 깨짐과 넘침)에 있습니다. 앞 시험이 남긴 상태를 이어 쓰므로 순서를 바꾸면 안 됩니다.

## 설명서 화면 다시 만들기

그림 목록은 `pictures.bmp`, 노브 비교는 `zoom_turned.bmp`를 사용합니다. 앞의 Linux 캡처 명령으로 별도 폴더에 화면을 저장합니다. 두 언어의 `pictures.bmp`를 PNG로 변환해 각각 `manual/images/`와 `manual/images_english/`에 넣습니다. 노브는 `--test`와 `--test-compact`로 각각 캡처하세요. 영문은 명령 끝에 `--english`를 붙입니다. PDF를 만들려면 Chrome, Pretendard, Node.js와 Playwright가 필요합니다. `python3 manual/build.py`를 실행한 후 두 언어 모두 `All pages fit`이 나오는지 확인합니다. 이 명령은 PDF 두 개를 다시 씁니다.

## 웹 설정 화면과 설치 페이지

저장소 루트에서 Node.js(22에서 확인)로 `node simulator/web/server.js`를 실행하고 [가상 설정 화면](http://127.0.0.1:8123/)을 엽니다. Ctrl+C로 종료합니다. 다음 테스트는 CTest와 별개이며 웹 서버를 미리 실행할 필요가 없습니다.

Linux Bash에서 백업, 이벤트, 설정, 업데이트를 확인합니다. `source/build_ws43b/TonexController.bin`이 없으면 실제 펌웨어 검사 한 건을 건너뜁니다. 이 검사까지 하려면 펌웨어를 먼저 빌드하세요.

```bash
node --test simulator/web/{backup,events,settings,update,fonts}.test.js
```

설치 페이지, 영문 표시, 무작위 입력 시험은 Google Chrome과 Playwright가 필요합니다. 아래 명령은 Git에서 제외된 빌드 폴더에 Playwright를 설치합니다.

```bash
npm install --prefix simulator/build/web-tools --ignore-scripts --no-audit --no-fund playwright
NODE_PATH="$PWD/simulator/build/web-tools/node_modules" node --test simulator/web/{installer,language,monkey}.test.js
```

Windows PowerShell에서는 저장소 루트에서 다음과 같이 기본 웹 테스트를 실행합니다.

```powershell
node --test simulator/web/backup.test.js simulator/web/events.test.js simulator/web/settings.test.js simulator/web/update.test.js simulator/web/fonts.test.js
```

## 한글 글꼴
`source/main/display_korean.c`에 문구를 추가하면 `source/main/fonts/generate.py`로 글꼴을 다시 만들어야 합니다. Pretendard(OFL)를 사용합니다.
