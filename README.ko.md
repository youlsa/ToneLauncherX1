# 톤발사대X1 (Tone Launcher X1)

[English](README.md)

**ToneX One** 페달을 터치 화면으로 조종하는 컨트롤러입니다. 프리셋을 이름으로 선택하고, 노브와 그래프로 톤을 조절하고, 공연 중에 바로 변경합니다. 페달의 펌웨어는 순정 그대로 사용합니다.

![메인 화면](manual/images/main.png)

> **베타 0.2.1입니다.** 실제 보드와 페달로 시험하는 중이라 문제가 남아 있을 수 있습니다. 쓰기 전에 ToneX Editor로 프리셋을 백업하세요.
>
> [바뀐 점](CHANGELOG.md)

**[영상으로 보기 (7분)](https://youtu.be/HggDGjjRPxY)** · **[설치](#설치)** · **[기본 사용법](#기본-사용법)** · **[설명서 (PDF)](manual/톤발사대X1_사용설명서.pdf)** · **[문제 해결](#문제-해결)**

## 주요 기능

| | |
|---|---|
| ![Amp 노브](manual/images/amp.png)<br>**모든 이펙트.** 노브를 누르고 상하로 밉니다. | ![EQ 그래프](manual/images/eq_graph.png)<br>**그래프.** EQ, Gate, Comp, Delay, Reverb의 점을 끕니다. |
| ![Scenes](manual/images/scenes_boost.png)<br>**Scenes.** 프리셋마다 톤 3개와 볼륨 Boost(+3, +6, +9 dB). | ![공연 모드](manual/images/performance_setlist.png)<br>**공연 모드.** 큰 글씨, 화면 잠금, 세트리스트 4개(곡마다 제목, Scene, BPM). |
| ![마이크](manual/images/mics.png)<br>**Cabinet Mics.** 스피커 앞 마이크를 끌어서 옮깁니다. | ![프리셋 목록](manual/images/list.png)<br>**프리셋.** 20개를 이름으로 보고 즐겨찾기도 합니다. |

그 밖에 톤 되돌리기, 변경 전후 비교(A/B), 이펙트 복사, 전체 톤 백업과 파일 저장, Tap tempo, 풋스위치, Bluetooth와 유선 MIDI, WiFi 업데이트, 한국어와 영어가 있습니다.

Tone Model 추가(ToneX Editor 사용)와 소리 처리는 지원하지 않습니다.

## 지원 보드

해상도는 가로로 사용할 때 기준입니다.

| 보드 | 화면 | 설치와 확인 범위 |
|---|---|---|
| [Waveshare ESP32-S3-Touch-LCD-4.3B](https://docs.waveshare.com/ESP32-S3-Touch-LCD-4.3B) | 800×480 | 기본 모델 · 웹 설치 · 실기 확인 |
| [Guition JC3248W535](https://done.land/components/microcontroller/families/esp/esp32/developmentboards/esp32-s3/guitionjc3248w535/) | 480×320 | 실험용 · [웹 설치](https://youlsa.github.io/ToneLauncherX1/jc3248w535/) (youlsa님 제공) · 화면·터치·GPIO 풋스위치 실기 확인 |
| [Waveshare ESP32-S3-Touch-LCD-3.5B](https://docs.waveshare.com/ESP32-S3-Touch-LCD-3.5B) | 480×320 | 실험용 · [웹 설치](https://youlsa.github.io/ToneLauncherX1/ws35b/) (youlsa님 제공) · 빌드와 시뮬레이터 확인 · 실기 확인 전 |
| [Waveshare ESP32-S3-Touch-LCD-3.49](docs/WS349.ko.md) | 640×172 | 실험용 · [웹 설치](https://youlsa.github.io/ToneLauncherX1/) (youlsa님 제공) · V1 화면과 터치 확인 · V2 실기 확인 전 |

**3.5인치와 3.49인치**는 위 표의 웹 설치를 사용하거나 [보드별 Linux 설치 안내](docs/Linux.ko.md)를 따라 직접 빌드합니다. 웹 설치의 버전은 이 저장소보다 늦을 수 있습니다. 아래 전원 연결도, 설치 페이지와 배포 ZIP은 **4.3B용**입니다. 소형 보드에 4.3B의 9 V 배선을 적용하지 마세요.

## 준비물 (4.3B)

- **IK Multimedia ToneX One**
- **Waveshare ESP32-S3-Touch-LCD-4.3B**. 끝에 **B**가 있는지 반드시 확인하세요. 설치 페이지의 펌웨어는 이 보드에서만 됩니다. B가 없는 4.3 모델은 지원하지 않습니다.
- **9 V DC, 1 A 이상 전원**. 보드의 나사 단자에 연결합니다.
- **데이터 전송용 USB-C 케이블**. 보드와 페달을 연결합니다.

```mermaid
flowchart LR
    P["9 V DC 전원<br>1 A 이상"] -->|"나사 단자"| B["톤발사대X1<br>Waveshare 4.3B"]
    F["풋스위치 2개<br>선택"] -.->|"DI0, DI1, GND"| B
    B -->|"USB-C, 전원도 공급"| T["ToneX One"]
    G["기타"] --> T
    T --> A["앰프나 스피커"]
```

페달은 보드에서 전원을 받으므로 따로 전원이 필요 없습니다. 소리는 보드를 지나가지 않습니다.

**사진으로 보는 조립**: 보드 구매부터 전원선, 페달 연결까지는 뮬의 [5분만에 톤엑스원 컨트롤러를 만들어보자!](https://www.mule.co.kr/m/guide/65313101)(Jinpop 님), 단자와 풋스위치 배선도는 원본 프로젝트의 [4.3B 배선 안내](https://github.com/Builty/TonexOneController/blob/main/HardwarePlatform_Waveshare4.3B.md)를 참고하세요. 펌웨어는 그 글의 것 대신 아래 [설치](#설치)를 따르세요.

## 설치

**4.3B 전용입니다.** 3.5인치와 3.49인치는 [지원 보드](#지원-보드) 표의 웹 설치나 [Linux 안내](docs/Linux.ko.md)를 따르세요.

PC의 크롬이나 엣지만 있으면 됩니다. 별도 프로그램은 필요 없습니다.

1. 보드에서 페달과 9 V 전원을 분리합니다.
2. 보드의 **BOOT** 버튼을 누른 채 PC에 USB로 연결하고 손을 뗍니다.
3. [설치 페이지](https://pepper-holic.github.io/ToneLauncherX1/?lang=ko)를 열고 **설치**를 누른 뒤 목록에서 보드를 선택합니다.
4. 완료되면 USB를 분리하고 페달과 9 V 전원을 연결합니다. **+와 -를 반드시 확인하세요.**
5. 화면에서 언어를 선택합니다. USB 표시가 초록색이 되면 준비 완료입니다.

다음부터는 같은 페이지의 **업데이트**를 누르면 설정과 Scenes가 남습니다. USB 없이 WiFi로 하려면 [zip 파일](https://pepper-holic.github.io/ToneLauncherX1/ToneLauncherX1.zip)을 받아 풀고, 웹 화면의 **펌웨어/정보**에서 `update.bin`을 선택하세요.

## 기본 사용법

**3.49인치**는 [WS349 사용법](docs/WS349.ko.md)을 먼저 읽어 보세요. 아래 예시는 4.3B 기준입니다.

| 기능 | 방법 |
|---|---|
| 프리셋 변경 | 메인 화면을 좌우로 밀거나 **목록** 누르기 |
| 이펙트 켜기/끄기 | 신호 체인에서 짧게 누르기 |
| 이펙트 설정 | 신호 체인에서 길게 누르기 |
| 변경 전 톤으로 복구 | 설정 화면의 **톤 되돌리기** |
| Scene 저장 | 메인 화면에서 Rhythm, Lead, Solo를 길게 누르거나 **저장** 누르기 |
| 공연 | **공연 모드**. 종료할 때는 가운데 버튼을 길게 누르기 |
| 템포 설정 | **BPM**을 박자대로 누르기 |
| 도움말 | 화면마다 있는 **?** 누르기 |

**Scene을 불러오면 페달에 있던 프리셋의 톤도 변경됩니다.** ToneX One이 변경된 값을 바로 저장하기 때문입니다. 원래 톤을 먼저 Scene 하나에 저장해 두세요.

### 세트리스트 작성

1. **공연 모드**를 열고 왼쪽 위의 **세트리스트**를 누릅니다.
2. 오른쪽의 프리셋을 연주할 순서대로 누릅니다. 30개까지 넣을 수 있고, 화살표로 순서를 변경합니다.
3. **시작**을 누르면 이전과 다음이 이 순서대로 작동합니다. 풋스위치와 MIDI도 같습니다.

오른쪽 위의 **화면 잠금**을 누르면 땀이나 옷에 스쳐도 작동하지 않습니다. 아래의 문구를 길게 누르면 해제됩니다.

### 폰에서 설정

MIDI, 블루투스, 풋스위치, WiFi는 웹 화면에서 설정합니다.

1. 전원을 켜고 60초 안에 폰을 WiFi `TonexConfig`에 연결합니다. 비밀번호는 `12345678`입니다.
2. 브라우저에서 `http://tonex.local`을 엽니다.
3. **WiFi 비밀번호를 변경하세요.** 웹 화면에는 로그인이 없습니다.

### 풋스위치와 MIDI

**Waveshare 4.3B**에는 누르는 동안만 연결되는 모멘터리 풋스위치 두 개를 연결할 수 있습니다.

| 스위치 | 단자 | 기능 |
|---|---|---|
| 1번 | DI0 | 이전 프리셋. **8초 넘게 누르면 컨트롤러 설정이 초기화됩니다** |
| 2번 | DI1 | 다음 프리셋 |
| 공통선 | GND | |

**3.5인치 보드**는 아래 핀에 최대 4개를 연결합니다. 전원을 끄고 각 스위치의 한쪽을 해당 GPIO에, 반대쪽을 공통 GND에 연결하세요. 평소에는 열려 있고 밟을 때만 닫히는 모멘터리 스위치를 사용하세요. 외부 전압을 넣지 마세요. 보드 이름을 누르면 TonexOneController 배선도가 열립니다.

| 보드 | 1번 | 2번 | 3번 | 4번 |
|---|---|---|---|---|
| [JC3248W535](https://github.com/Builty/TonexOneController/blob/main/HardwarePlatform_JC3248W535.md#footswitches) | GPIO5 | GPIO6 | GPIO7 | GPIO15 |
| [Waveshare 3.5B](https://github.com/Builty/TonexOneController/blob/main/HardwarePlatform_Waveshare3.5B.md#footswitches) | GPIO38 | GPIO39 | GPIO40 | GPIO41 |

기기 웹 화면에서 **풋스위치 → 프리셋 스위치 배치**를 고르고 **저장 후 재시작**을 누르세요. SX1509 확장 보드는 별도의 **외부 풋스위치** 메뉴를 사용합니다.

- 기본 **1x2**는 1번 이전, 2번 다음입니다. 3번과 4번에는 이펙트를 지정할 수 있습니다.
- **1x3**과 **1x4**는 밟았다 뗀 번호로 현재 뱅크 안의 프리셋을 선택합니다. 1+2번을 함께 밟으면 이전 뱅크, 마지막 두 개(2+3 또는 3+4)를 함께 밟으면 다음 뱅크입니다.
- **사용 안 함**을 선택하면 4개 모두 이펙트에 쓸 수 있습니다. 같은 번호에 프리셋과 이펙트를 지정하면 프리셋이 우선합니다.

부팅할 때 밟고 있던 스위치는 뗐다 다시 밟아야 합니다. 3.5인치에서는 1번을 길게 밟아도 설정이 초기화되지 않습니다. GPIO 풋스위치는 JC3248W535에서 실기 동작을 확인했습니다. Waveshare 3.5B는 실기 검증 전입니다.

M-Vave 초콜릿 같은 블루투스 MIDI 풋스위치는 자동으로 연결됩니다. 초콜릿은 CubeSuite 앱에서 모드를 **Program change A**로 두세요. 순서는 설명서의 "따라 하기 7"에 있습니다. 스위치를 16개까지 달거나 유선 MIDI를 쓰는 방법은 [설명서](manual/톤발사대X1_사용설명서.pdf)에 있습니다.

자주 쓰는 MIDI 명령입니다. 나머지는 [MidiCommands.md](MidiCommands.md)에 있습니다.

| 기능 | 전송 명령 | 값 |
|---|---|---|
| 프리셋 선택 | PC | 0~19 |
| 이전 / 다음 프리셋 | CC 86 / 87 | 아무 값 |
| Scene 불러오기 | CC 97 | 0 Rhythm, 1 Lead, 2 Solo |
| Boost | CC 96 | 127 켜기, 0 끄기 |
| Tap tempo | CC 10 | 박자에 맞춰 아무 값 |
| Gate / Comp | CC 14 / 18 | 127 켜기, 0 끄기 |
| Mod / Delay / Reverb | CC 32 / 2 / 75 | 127 켜기, 0 끄기 |

블루투스로 CC를 보내려면 웹에서 "블루투스 MIDI CC 수신"을 먼저 켜세요.

## 문제 해결

| 증상 | 확인 사항 |
|---|---|
| 설치 페이지의 목록에 보드가 없음 | USB를 분리한 뒤 BOOT를 누른 채 다시 연결합니다. 데이터 전송용 케이블을 사용하세요 |
| 프리셋 이름이 안 나오고 USB 표시가 회색 | 데이터 전송용 케이블인지 확인하고, 전원을 재시작합니다 |
| 화면이 깜박이거나 재시작됨 | 전원이 9 V, 1 A 이상인지 확인하고 접지를 모두 연결합니다 |
| 화면이 지글거리거나 울렁거림 | 설정 → Global → 기기에서 LCD 픽셀 클록을 170~180으로 높입니다 |
| 초콜릿 연결 안 됨 | 폰에서 초콜릿 연결을 끊거나 폰의 블루투스를 끕니다 |
| `TonexConfig`표시 안 됨 | 60초가 지나면 꺼집니다. 컨트롤러를 재시작하세요 |
| `tonex.local`접속 안 됨 | 모바일 데이터를 끄거나 `http://192.168.4.1`을 엽니다 |
| 마이크를 옮겨도 소리가 같음 | Amp의 Cab을 VIR로 변경합니다 |

더 자세한 것은 [설명서](manual/톤발사대X1_사용설명서.pdf)에 있습니다. 그래도 안 되면 버전(설정 → Global → 기기 → 정보), 한 일, 생긴 일을 Issues에 적어 주세요. 사진이 있으면 좋습니다.

## 앰프 그림이 다르게 보일 때

그림은 소리에 영향을 주지 않습니다. 프리셋 이름에서 앰프나 페달을 찾고, 일부 이름은 기기에 저장한 ToneNET 제목 표로 보정합니다. 인터넷 연결은 필요 없습니다. 예를 들어 `Friedman® BE-100 Deluxe HBE`는 Friedman 계열을, `Plattinos MASA 2C+ 808`은 부스터 대신 Mesa Mark Wood를 표시합니다.

그림을 눌러 직접 선택하면 같은 이름에 그 선택을 우선합니다. 이름을 변경하면 다른 항목으로 취급합니다. **자동**을 누르면 자동 선택으로 전환됩니다.

[그림 85장 보기](docs/skins.md) · [이름 판정과 스킨 제작](source/skin_images/ToneNET.md)

## 직접 빌드

### Linux (Docker)

[보드 선택, 백업, USB 기록과 복구](docs/Linux.ko.md) · [Linux 시뮬레이터](simulator/README.md)

Docker를 실행할 수 있는 계정으로 저장소 루트에서 실행합니다. 첫 실행에는 ESP-IDF 6.1 이미지와 의존성을 내려받습니다.

```bash
./build.sh
```

WS43B 펌웨어와 배포 ZIP, 설치 페이지가 각각 `source/build_ws43b/`, `dist/`, `dist/installer/`에 생성됩니다.

보드에 기록할 때는 페달과 9 V 전원을 분리하고 **BOOT**를 누른 채 USB로 연결한 뒤 버튼을 놓습니다. `ls -l /dev/serial/by-id/`에서 보드의 포트를 확인하고 아래 예시의 포트를 변경합니다.

```bash
./build.sh flash /dev/ttyACM0
```

다시 빌드한 뒤 부트로더, 파티션 표, OTA 초기 데이터, 앱, 스킨을 기록합니다. 전체 삭제는 하지 않습니다. 다른 파티션 구성을 쓰던 보드는 먼저 백업하세요.

#### 3.49인치 보드 실험용 빌드

`./build.sh --board WS349`를 실행하면 `source/build_ws349/`에 설치용 `first_install.bin`과 앱 전용 `TonexController.bin`이 생성됩니다. [WS349 설치와 사용법](docs/WS349.ko.md)에서 백업, USB 기록, 시뮬레이터 실행 방법을 확인하세요.

#### 3.5인치 보드 실험용 빌드

Waveshare **ESP32-S3-Touch-LCD-3.5B**는 `./build.sh --board WS35B`로 빌드합니다. 일반 3.5 모델에는 사용하지 마세요. JC3248W535는 `./build.sh --board JC3248W535`를 사용합니다.

각각 `source/build_ws35b/`, `source/build_jc3248w/`에 스킨을 포함한 최초 설치용 `first_install.bin`과 앱 전용 `TonexController.bin`이 생성됩니다. 최초 설치용 파일은 설정 영역도 덮어씁니다. 같은 보드의 기존 설정을 보존하려면 호환되는 파티션 구성을 확인하고 앱만 업데이트하세요. WS35B 실기 동작은 아직 검증하지 않았습니다.

### Windows

ESP-IDF 6.1이 필요합니다. ESP-IDF의 PowerShell 터미널에서 실행합니다.

```powershell
cd source
$env:IDF_PRESET='WS43B'
idf.py build
cd ..
python release.py serve
```

PC에서 설치 페이지가 열리고, 배포 파일은 `dist`에 생깁니다.

- [simulator/README.md](simulator/README.md): 화면을 PC에서 보고 시험하기
- `python manual/build.py`: 설명서 만들기
- [CHANGELOG.md](CHANGELOG.md): 변경 사항, [KnownIssues.md](KnownIssues.md): 알려진 문제

## 라이선스

Greg Smith의 [Tonex Controller](https://github.com/Builty/TonexOneController)에서 포크한 비공식 버전이며 [Apache License 2.0](LICENSE)을 따릅니다. ToneX One과의 통신은 [vit3k/tonex_controller](https://github.com/vit3k/tonex_controller)(MIT)의 분석을 바탕으로 합니다. 변경한 내용은 [NOTICE](NOTICE), 사용한 소프트웨어는 [THIRD_PARTY_LICENSES.txt](THIRD_PARTY_LICENSES.txt)에 있습니다.

TONEX는 IK Multimedia Production Srl의 등록 상표입니다. 이 프로젝트는 IK Multimedia와 관계가 없습니다. 화면의 앰프와 페달 그림은 새로 그린 가상의 제품입니다.
