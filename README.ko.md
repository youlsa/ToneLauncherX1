# 톤발사대X1 (Tone Launcher X1)

[English](README.md)

**ToneX One** 페달을 4.3인치 터치 화면으로 조종하는 컨트롤러입니다. 프리셋을 이름으로 고르고, 노브와 그래프로 톤을 만지고, 공연 중에 바로 바꿉니다. 페달의 펌웨어는 순정 그대로 씁니다.

![메인 화면](manual/images/main.png)

> **베타 0.1.0입니다.** 실제 보드와 페달로 시험하는 중이라 문제가 남아 있을 수 있습니다. 쓰기 전에 ToneX Editor로 프리셋을 백업하세요.

**[설치](#설치)** · **[처음 쓰기](#처음-쓰기)** · **[설명서 (PDF)](manual/톤발사대X1_사용설명서.pdf)** · **[안 될 때](#안-될-때)**

## 할 수 있는 것

| | |
|---|---|
| ![Amp 노브](manual/images/amp.png)<br>**모든 이펙트.** 노브를 누르고 위아래로 밉니다. | ![EQ 그래프](manual/images/eq_graph.png)<br>**그래프.** EQ, Gate, Comp, Delay, Reverb의 점을 끕니다. |
| ![Scenes](manual/images/scenes_boost.png)<br>**Scenes.** 프리셋마다 톤 세 개와 볼륨 Boost. | ![공연 모드](manual/images/performance_setlist.png)<br>**공연 모드.** 큰 글씨, 세트리스트, 화면 잠금. |
| ![마이크](manual/images/mics.png)<br>**Cabinet Mics.** 스피커 앞 마이크를 끌어서 옮깁니다. | ![프리셋 목록](manual/images/list.png)<br>**프리셋.** 20개를 이름으로 보고 즐겨찾기도 합니다. |

그 밖에 되돌리기, 전체 톤 백업, Tap tempo, 풋스위치, Bluetooth와 유선 MIDI, WiFi 업데이트, 한국어와 영어가 있습니다.

Tone Model은 넣을 수 없고(ToneX Editor를 쓰세요), 소리를 직접 처리하지는 않습니다.

## 준비물

- **IK Multimedia ToneX One**
- **Waveshare ESP32-S3-Touch-LCD-4.3B**. 끝에 **B**가 있는지 꼭 확인하세요. 다른 보드는 안 됩니다.
- **9 V DC, 1 A 이상 전원**. 보드의 나사 단자에 연결합니다.
- **데이터가 되는 USB-C 케이블**. 보드와 페달을 연결합니다.

```mermaid
flowchart LR
    P["9 V DC 전원<br>1 A 이상"] -->|"나사 단자"| B["톤발사대X1<br>Waveshare 4.3B"]
    F["풋스위치 2개<br>선택"] -.->|"DI0, DI1, GND"| B
    B -->|"USB-C, 전원도 공급"| T["ToneX One"]
    G["기타"] --> T
    T --> A["앰프나 스피커"]
```

페달은 보드에서 전원을 받으므로 따로 전원이 필요 없습니다. 소리는 보드를 지나가지 않습니다.

## 설치

PC의 크롬이나 엣지만 있으면 됩니다. 따로 받을 프로그램은 없습니다.

1. 보드에서 페달과 9 V 전원을 뺍니다.
2. 보드의 **BOOT** 버튼을 누른 채 PC에 USB로 연결하고 손을 뗍니다.
3. [설치 페이지](https://pepper-holic.github.io/ToneLauncherX1/?lang=ko)를 열고 **설치**를 누른 뒤 목록에서 보드를 고릅니다.
4. 끝나면 USB를 빼고 페달과 9 V 전원을 연결합니다. **+와 -를 꼭 확인하세요.**
5. 화면에서 언어를 고릅니다. USB 표시가 초록색이 되면 준비가 끝난 것입니다.

다음부터는 같은 페이지의 **업데이트**를 누르면 설정과 Scenes가 남습니다. USB 없이 WiFi로 하려면 [zip 파일](https://pepper-holic.github.io/ToneLauncherX1/ToneLauncherX1.zip)을 받아 풀고, 웹 화면의 **펌웨어/정보**에서 `update.bin`을 고르세요.

## 처음 쓰기

| 하려는 것 | 방법 |
|---|---|
| 프리셋 바꾸기 | 메인 화면을 좌우로 밀거나 **목록** 누르기 |
| 이펙트 켜고 끄기 | 신호 체인에서 짧게 누르기 |
| 이펙트 설정 열기 | 신호 체인에서 길게 누르기 |
| 처음 톤으로 돌아가기 | 설정 화면의 **되돌리기** |
| Scene으로 저장하기 | 메인 화면에서 Rhythm, Lead, Solo를 길게 누르거나 **저장** 누르기 |
| 공연하기 | **공연 모드**. 나갈 때는 가운데 버튼을 길게 누르기 |
| 템포 맞추기 | **BPM**을 박자에 맞춰 두드리기 |
| 도움말 보기 | 화면마다 있는 **?** 누르기 |

**Scene을 불러오면 페달에 있던 프리셋의 톤도 바뀝니다.** ToneX One이 바뀐 값을 바로 저장하기 때문입니다. 원래 톤을 먼저 Scene 하나에 저장해 두세요.

### 세트리스트 만들기

1. **공연 모드**를 열고 왼쪽 위의 **세트리스트**를 누릅니다.
2. 오른쪽의 프리셋을 연주할 순서대로 누릅니다. 30개까지 넣을 수 있고, 화살표로 순서를 바꿉니다.
3. **시작**을 누르면 이전과 다음이 이 순서를 따릅니다. 풋스위치와 MIDI도 같습니다.

오른쪽 위의 **화면 잠금**을 누르면 땀이나 옷에 스쳐도 눌리지 않습니다. 아래의 글씨를 길게 누르면 풀립니다.

### 폰에서 설정하기

MIDI, 블루투스, 풋스위치, WiFi는 웹 화면에서 설정합니다.

1. 전원을 켜고 60초 안에 폰을 WiFi `TonexConfig`에 연결합니다. 비밀번호는 `12345678`입니다.
2. 브라우저에서 `http://tonex.local`을 엽니다.
3. **WiFi 비밀번호를 바꾸세요.** 웹 화면에는 로그인이 없습니다.

### 풋스위치와 MIDI

누르는 동안만 붙는 모멘터리 풋스위치 두 개는 추가 부품 없이 연결됩니다.

| 스위치 | 단자 | 하는 일 |
|---|---|---|
| 1번 | DI0 | 이전 프리셋. **8초 넘게 누르면 컨트롤러 설정이 초기화됩니다** |
| 2번 | DI1 | 다음 프리셋 |
| 공통선 | GND | |

M-Vave 초콜릿 같은 블루투스 MIDI 풋스위치는 저절로 연결됩니다. 초콜릿은 CubeSuite 앱에서 모드를 **Program change A**로 두세요. 순서는 설명서의 "따라 하기 5"에 있습니다. 스위치를 16개까지 달거나 유선 MIDI를 쓰는 방법은 [설명서](manual/톤발사대X1_사용설명서.pdf)에 있습니다.

자주 쓰는 MIDI 명령입니다. 나머지는 [MidiCommands.md](MidiCommands.md)에 있습니다.

| 하려는 것 | 보낼 것 | 값 |
|---|---|---|
| 프리셋 고르기 | PC | 0~19 |
| 이전 / 다음 프리셋 | CC 86 / 87 | 아무 값 |
| Scene 불러오기 | CC 97 | 0 Rhythm, 1 Lead, 2 Solo |
| Boost | CC 96 | 127 켜기, 0 끄기 |
| Tap tempo | CC 10 | 박자에 맞춰 아무 값 |
| Gate / Comp | CC 14 / 18 | 127 켜기, 0 끄기 |
| Mod / Delay / Reverb | CC 32 / 2 / 75 | 127 켜기, 0 끄기 |

블루투스로 CC를 보내려면 웹에서 "블루투스로 MIDI CC 받기"를 먼저 켜세요.

## 안 될 때

| 증상 | 확인할 것 |
|---|---|
| 설치 페이지의 목록에 보드가 없음 | USB를 뺐다가 BOOT를 누른 채 다시 꽂습니다. 데이터가 되는 케이블을 쓰세요 |
| 프리셋 이름이 안 나오고 USB 표시가 회색 | 데이터가 되는 케이블인지 보고, 전원을 껐다 켭니다 |
| 화면이 깜박이거나 다시 켜짐 | 전원이 9 V, 1 A 이상인지 확인하고 접지를 모두 연결합니다 |
| `TonexConfig`가 안 보임 | 60초가 지나면 꺼집니다. 컨트롤러를 다시 켜세요 |
| `tonex.local`이 안 열림 | 모바일 데이터를 끄거나 `http://192.168.4.1`을 엽니다 |
| 마이크를 옮겨도 소리가 같음 | Amp의 Cab을 VIR로 바꿉니다 |

더 자세한 것은 [설명서](manual/톤발사대X1_사용설명서.pdf)에 있습니다. 그래도 안 되면 버전(설정 → Global → 기기 → 정보), 한 일, 생긴 일을 Issues에 적어 주세요. 사진이 있으면 좋습니다.

## 직접 빌드

### Linux (Docker)

화면만 시험하려면 [Linux 시뮬레이터 안내](simulator/README.md)를 따르세요. Docker나 보드 없이 실행할 수 있습니다.

이 Fork에서 처음 시작한다면 Linux 지원이 들어 있는 브랜치를 받습니다. 이미 해당 브랜치에 있다면 이 단계를 건너뜁니다.

```bash
git clone --branch linux-dev https://github.com/youlsa/ToneLauncherX1.git
cd ToneLauncherX1
```

#### 펌웨어와 배포 파일 만들기

로컬 Docker 데몬을 사용할 수 있는 계정으로 저장소 루트에서 실행합니다. 첫 실행에는 인터넷 연결이 필요합니다. 스크립트가 ESP-IDF 6.1 이미지와 의존성을 내려받고 컨테이너 안에서 WS43B용 펌웨어를 빌드합니다. 호스트에 ESP-IDF를 설치할 필요는 없습니다.

```bash
docker info
./build.sh
```

| 목적 | 결과물 |
|---|---|
| WiFi 업데이트 | `source/build_ws43b/TonexController.bin` 또는 ZIP 안의 `update.bin` |
| 최초 USB 설치 | `dist/ToneLauncherX1-<버전>.zip` 안의 `first_install.bin`과 `INSTALL.txt` |
| 로컬 웹 설치 페이지 | `dist/installer/` |

빌드할 때마다 `dist/installer/`를 다시 만듭니다. 설치 페이지를 확인하려면 아래 명령을 실행하고 [로컬 설치 페이지](http://127.0.0.1:8124/)를 엽니다. 종료는 Ctrl+C입니다.

```bash
python3 -m http.server 8124 --bind 127.0.0.1 --directory dist/installer
```

8124 포트가 사용 중이면 명령과 주소의 포트 번호를 함께 바꾸세요.

#### USB로 직접 기록하기

**Waveshare 4.3B 전용입니다.** 필요한 설정을 백업하고 페달과 9 V 전원을 분리합니다. **BOOT**를 누른 채 데이터 USB 케이블로 PC에 연결한 뒤 버튼을 놓습니다.

```bash
ls -l /dev/serial/by-id/
```

보드에 해당하는 포트를 확인한 뒤 아래 예시의 경로를 바꿉니다. `/dev/ttyACM숫자`, `/dev/ttyUSB숫자` 또는 해당 포트를 가리키는 심볼릭 링크를 사용할 수 있습니다.

```bash
./build.sh flash /dev/ttyACM0
```

다시 빌드한 뒤 부트로더, 파티션 표, OTA 초기 데이터, 앱, 스킨을 기록합니다. 전체 삭제는 하지 않지만 이전 파티션 배치가 다르면 데이터가 덮일 수 있습니다. 기록과 검증이 끝난 후 PC에서 USB를 분리하고 페달과 전원을 연결합니다.

- `docker info`가 실패하면 로컬 데몬 실행 상태와 현재 계정의 Docker 접근 권한을 확인하세요.
- 포트가 없으면 데이터 케이블과 BOOT 연결 순서를 확인하세요. 연결 전후에 `ls /dev/ttyACM* /dev/ttyUSB*`로 새 장치를 찾을 수 있습니다.
- 포트가 사용 중이면 시리얼 모니터나 웹 설치 페이지의 연결을 닫으세요. 다시 꽂은 후에는 포트 번호를 다시 확인하세요.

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
- [시험순서.md](시험순서.md): 실제 보드와 페달에서 확인하는 순서
- `python manual/build.py`: 설명서 만들기
- [CHANGELOG.md](CHANGELOG.md): 바뀐 점, [KnownIssues.md](KnownIssues.md): 알려진 문제

## 라이선스

Greg Smith의 [Tonex Controller](https://github.com/Builty/TonexOneController)에서 포크한 비공식 버전이며 [Apache License 2.0](LICENSE)을 따릅니다. ToneX One과의 통신은 [vit3k/tonex_controller](https://github.com/vit3k/tonex_controller)(MIT)의 분석을 바탕으로 합니다. 바꾼 내용은 [NOTICE](NOTICE), 함께 쓴 소프트웨어는 [THIRD_PARTY_LICENSES.txt](THIRD_PARTY_LICENSES.txt)에 있습니다.

TONEX는 IK Multimedia Production Srl의 등록 상표입니다. 이 프로젝트는 IK Multimedia와 관계가 없습니다. 화면의 앰프와 페달 그림은 새로 그린 가상의 제품입니다.
