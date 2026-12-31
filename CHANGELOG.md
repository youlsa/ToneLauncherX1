# 바뀐 점

버전은 `source/CMakeLists.txt`의 `PROJECT_VER` 한 곳에서 정합니다.

| 바꾸는 자리 | 언제 | 예 |
|---|---|---|
| 맨 뒤 | 오류나 문구를 고치거나 작은 기능을 넣었을 때 | 0.1.0 → 0.1.1 |
| 가운데 | 화면이나 사용법이 크게 바뀔 때 | 0.1.1 → 0.2.0 |
| 맨 앞 | 실제 보드와 페달에서 확인을 마친 첫 정식 버전 | 0.x → 1.0.0 |

맨 앞이 0이면 베타입니다.

## 0.2.1 (2026-12-31)

톤
- 초기화와 되돌리기를 **톤 되돌리기** 하나로 통합. 변경 전 톤, 기준 톤(이펙트 하나 또는 프리셋 전체) 중 선택
- A/B 비교: 변경 전후 톤을 버튼 하나로 전환
- 이펙트 설정을 다른 프리셋으로 복사
- Boost 크기(+3, +6, +9 dB)와 켜짐/꺼짐을 프리셋별로 저장
- 웹에서 톤을 파일로 저장, 복원

세트리스트
- 세트리스트 4개, 곡마다 제목, Scene, BPM 지정
- 웹에서 편집 가능
- 공연 모드에서 현재 BPM 표시

화면
- 앰프 그림 목록을 미리 읽어 스크롤 끊김 감소
- 한국어 버튼과 안내 문구를 짧게 정리
- 메모리가 부족할 때 Mics의 스피커 그림이 나오지 않던 문제 수정
- 폰 웹 화면에서 메모리 여유 글자가 세로로 눌리던 문제 수정

보드
- Waveshare ESP32-S3-Touch-LCD-3.49 실험용 빌드와 Linux 시뮬레이터를 추가했습니다. [설치와 조작 안내](docs/WS349.ko.md)
- 640×172 화면에서 프리셋과 그림 선택, 노브, VIR 마이크, 공연 모드, 설정과 메모를 사용할 수 있습니다.

In English:

- **Undo** is one button for the tone before the changes and the reference tone, of one effect or the whole preset
- A/B compares the tone before and after the changes, effects can be copied to another preset
- Every preset remembers its own amount of Boost (+3, +6, +9 dB), and if it was on
- The web page saves the tones and scenes of all presets in a file and restores them
- Four setlists, with a title, scene and BPM for each song, also edited on the web page. The performance mode shows the BPM
- Smoother scrolling of the amp pictures, and more free memory. The picture of the speaker in Mics no longer goes missing
- Experimental build for the Waveshare ESP32-S3-Touch-LCD-3.49, and a simulator for Linux. [Guide](docs/WS349.md)

## 0.2.0 (2026-12-30)
앰프 그림
- 그림이 85장으로 늘어남. 베이스 앰프를 많이 넣고, 실제 앰프의 모양에 더 가깝게 다시 그림
- 그림 고르는 화면을 클린, 크런치, 하이게인, 베이스, 페달 탭으로 나눔. 지금 쓰는 그림이 있는 탭으로 열리고, 스크롤이 부드러워짐
- 프리셋 이름과 ToneNET 톤 제목에 맞는 그림을 더 정확히 고름
- 새 그림은 USB로 설치해야 들어감. WiFi로 업데이트하면 비슷한 그림이 나옴

화면
- 설정이나 목록을 보는 중에 풋스위치나 MIDI로 프리셋이 바뀌면 번호와 이름을 위쪽에 잠깐 보여 줌
- 버튼을 누르면 살짝 눌리고, 공연 모드와 저장 창의 Scene 칸이 커짐

페달과 주고받기
- 페달이 받지 못한 값은 세 번까지 다시 보냄. 그래도 안 되면 알리고, 화면에는 페달의 실제 값을 보여 줌
- 노브를 빠르게 돌릴 때 마지막 값을 놓칠 수 있던 오류 수정
- 프리셋을 바꾼 직후 설정을 만지면 이전 프리셋으로 돌아갈 수 있던 오류 수정
- 템포를 바꿀 때 바이패스가 함께 바뀔 수 있던 오류 수정 (같은 프리셋을 다시 고르면 바이패스하는 설정을 켰을 때)
- 캐비닛을 껐다 켜면 VIR 설정이 풀리던 오류 수정
- 톤을 읽기 전에 돌린 노브가 페달의 톤을 바꾸던 오류 수정

문제 찾기
- 웹의 "펌웨어/정보"에 마지막 프로그램 오류의 위치와 메모리 여유를 보여 주고, 기록을 40개에서 200개로 늘림
- 블루투스 연결에 실패한 이유와 장치를 찾는 데 오래 걸린 시간을 기록에 남김
- 1번 스위치를 오래 눌러 설정이 초기화되기 전에 화면에 알림

3.5인치 보드 (실험 단계)
- JC3248W535와 Waveshare ESP32-S3-Touch-LCD-3.5B를 직접 빌드해서 쓸 수 있음. Waveshare 3.5B는 실물에서 확인하지 못함

알아둘 것
- 화면이 지글거리거나 울렁거리면 설정 > Global > 기기에서 LCD 픽셀 클록을 170~180으로 올리면 됨
- 초콜릿이 안 붙으면 폰에 먼저 연결되었는지 확인

설명서
- 보드별 리눅스 빌드와 설치, 백업 안내, 그림 85장을 찾아볼 수 있는 목록, 설명서의 3.5인치 부록 추가 (youlsa 님, #12)

그림, 이름 찾기, 부드러운 스크롤, 3.5인치 보드는 youlsa 님의 기여가 큽니다.

In English:

- 85 pictures, many more of them for bass, drawn closer to the real amps. The list has the tabs Clean, Crunch, High Gain, Bass Amps and Pedals, opens at the picture in use and scrolls more smoothly
- The picture fits the name of the preset and titles from ToneNET more often. The new pictures need an installation over USB, after an update over WiFi a similar picture is shown
- When a footswitch or MIDI changes the preset while the settings or a list are open, its number and name appear at the top for a moment
- Buttons move while they are touched, the scene cards on stage and in the save box are larger
- What the pedal didn't take is sent again, up to three times. If that fails, you are told, and the screen shows the real value of the pedal
- Fixed: the last value of a knob could be lost when it was turned quickly
- Fixed: a setting that was changed right after a preset could bring back the old preset
- Fixed: a change of the tempo could switch the bypass (only if choosing the same preset again is set to bypass)
- Fixed: VIR was lost when the cabinet was switched off and on
- Fixed: knobs that were turned before the first tone was read changed the tone of the pedal
- The web page shows where the program crashed last and how much memory is free. The log has room for 200 entries instead of 40, and tells why a Bluetooth connection failed and when a device was found late
- A warning appears before holding switch 1 resets the settings
- Experimental: the 3.5-inch boards JC3248W535 and Waveshare ESP32-S3-Touch-LCD-3.5B, if you build the firmware yourself. The Waveshare 3.5B was not tried on real hardware
- If the screen shimmers or wobbles, raise LCD Pixel Clock to 170-180 in Settings, Global, Device
- If a Chocolate doesn't connect, check whether a phone is connected to it
- Guides for building, installing and backing up on Linux for each board, a searchable gallery of the 85 pictures, and an appendix for the 3.5-inch boards in the manual (by youlsa, #12)

Many of the pictures, the search by name, the smooth scrolling and the 3.5-inch boards are the work of youlsa.

## 0.1.3 (2026-12-29)
- 프리셋 이름에 맞는 앰프 그림을 훨씬 잘 찾음. ToneNET에서 많이 쓰는 줄임말(TRCK, MRSH, FMAN 등), 오타 한 글자, 붙여 쓴 이름도 알아봄
- 비슷한 그림을 브랜드마다 대표 한두 장으로 줄이고, 새 앰프 그림 7장(베이스 앰프 3장 포함)을 넣음. 못 알아본 이름에는 "Tone Launcher X1" 앰프나 페달이 나옴. 직접 골라 둔 그림이 없어졌으면 비슷한 대표 그림이 나옴
- 그림의 색과 모양, 이름을 실제 앰프와 페달에 더 가깝게 고침
- 그림 고르는 화면을 클린, 크런치, 하이게인, 베이스, 페달 순으로 정리하고 같은 제조사는 이어서 보이게 함
- 마이크 화면(VIR)에서 마이크를 놓는 격자를 크게 넓힘
- 목록을 스크롤할 때 화면이 울렁거리지 않게, 다 그린 뒤 한 번에 보여 줌
- 새 그림은 USB로 설치해야 들어감. WiFi로 업데이트하면 새 앰프 대신 비슷한 그림이 나옴

In English:

- The picture fits the name of the preset much more often. Short names that are common on ToneNET (TRCK, MRSH, FMAN and others), one wrong letter and names without spaces are understood too
- Similar pictures were reduced to one or two for each brand, and seven new amps, three of them for bass, were added. Names that aren't recognized get a "Tone Launcher X1" amp or pedal. If a picture that you chose is gone, a similar one is shown
- Colors, shapes and names of the pictures are closer to the real amps and pedals
- The list of pictures goes from clean to high gain, bass and pedals, with the same maker side by side
- The grid for the microphones (VIR) is much larger
- Lists don't wobble while they scroll, each frame is shown when it is complete
- The new pictures need an installation over USB. After an update over WiFi a similar picture is shown for the new amps

## 0.1.2 (2026-12-29)
- 페달을 빨리 뽑았다 꽂으면 컨트롤러가 다시 시작할 수 있던 오류 수정
- WiFi에 연결했던 폰이 켜고 1분 안에 나가면 컨트롤러가 다시 시작하거나 멈출 수 있던 오류 수정. 이 수정은 PC에서만 시험했고 보드에서는 아직 확인하지 않음
- 폰 두 대 중 한 대만 나가도 WiFi가 꺼지던 오류 수정
- 페달과 톤이 다를 때 할 일의 저장된 값이 망가졌으면 "물어보기"로 되돌림
- 톤 데이터를 다시 불러올 때 전에 쓰던 메모리를 돌려줌
- 리눅스와 Docker에서 펌웨어와 시뮬레이터 빌드

In English:

- Fixed: the controller could restart when the pedal was quickly unplugged and plugged in again
- Fixed: the controller could restart or stop when a phone left the WiFi within the first minute. This was tested on a computer only, not on the board yet
- Fixed: the WiFi went off for both phones when one of two left
- A damaged setting for what to do when the tones differ goes back to "Ask"
- Memory is given back before the tones are loaded again
- The firmware and the simulator can be built on Linux and with Docker

## 0.1.1 (2026-12-29)
- 웹에서 설정 백업을 복원하면 세트리스트나 즐겨찾기가 저장되지 않아, 전원을 껐다 켜면 사라질 수 있던 오류 수정
- 저장된 프리셋 순서에 같은 프리셋이 두 번 있으면 기본 순서로 되돌림
- README에서 연 설치 페이지가 README와 같은 언어로 열림

In English:

- Fixed: after a backup of the settings was restored on the web page, the setlist or the favorites could be missing after the next power off
- A stored preset order that has the same preset twice goes back to the normal order
- The install page opens in the language of the README it was opened from

## 0.1.0 (2026-12-28)
첫 베타입니다. Tonex Controller 개발 버전(a9c669b)에서 포크했습니다.

- 새 화면: 신호 체인, 노브, 그래프(EQ, Gate, Comp, Delay, Reverb), Mics, 공연 모드, 화면 잠금, 도움말
- Scenes, Boost, Tap tempo, 즐겨찾기, 세트리스트, 되돌리기, 톤 저장과 초기화(이펙트만, 프리셋 전체), 톤 백업
- 페달과 컨트롤러의 톤이 다르면 알리고 고르기, 갑자기 꺼져도 Boost와 톤 기억, 문제 기록
- 메인과 설정 화면에서 Scene 고르기와 저장, 공연 모드에서는 고르기만. 톤 백업과 복원은 Global의 "기기"
- 프리셋 메모를 화면 한글 자판이나 웹에서 적기(한글 21자, 영문 63자)
- 공연 모드에서 초콜릿 A+B, C+D로 이전, 다음 프리셋
- 초콜릿 버튼에 Boost, Scene, 이펙트 같은 기능 지정, 끊긴 블루투스 다시 연결
- 새 웹 설정 화면, 설정 백업, WiFi 펌웨어 업데이트
- 브라우저에서 버튼으로 굽는 설치 페이지
- 프리셋 이름으로 앰프 그림 고르기, 토글스위치와 모델 버튼, 노브를 두 번 누르면 처음 값
- 한국어와 영어 (LCD, 웹, 설치 페이지, 설명서)
- 설명서에 누를 곳을 표시한 "따라 하기" 8가지, 초콜릿 연동 설정 방법
- 페달 통신, WiFi 설정, 프리셋 순서, 프리셋을 바꾸자마자 누른 Scene, 쓰던 메모가 지워지는 오류 수정
- ToneX One과 Waveshare 4.3B만 남기고 다른 페달과 다른 보드용 코드를 정리

In English: the first beta, forked from the development version a9c669b of Tonex Controller.

- New screens: signal chain, knobs, graphs (EQ, Gate, Comp, Delay, Reverb), Mics, performance mode, screen lock, help
- Scenes, Boost, tap tempo, favorites, setlist, undo, backup of the tones, reset
- Asks which tone to use if pedal and controller differ, remembers Boost and tones after a sudden loss of power, log of problems
- Scenes can be used and saved on the main screen and in the settings, performance mode only uses them. Backup of the tones is in "Device" on the Global page
- A+B and C+D of a Chocolate are the previous and the next preset in performance mode
- Functions such as Boost, scenes and effects for the buttons of a Chocolate, lost Bluetooth connections come back
- New web settings page, backup of the settings, firmware update by WiFi
- Install page that flashes the board from the browser
- Pictures that fit the amp in the name of a preset, toggle switches and model buttons, two taps on a knob bring its first value back
- Korean and English (LCD, web, install page, manual)
- Eight step by step pages in the manual that show where to tap and how to set up a Chocolate
- Fixes in the communication with the pedal, the WiFi settings, the preset order, scenes tapped right after changing the preset, and notes that were replaced while typing
- Only the ToneX One and the Waveshare 4.3B are left, code for other pedals and boards was removed
