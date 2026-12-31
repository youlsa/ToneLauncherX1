# 알려진 문제와 시험할 것

코드를 읽거나 보드에서 써 보며 찾은 것입니다. 화면, 노브, 그래프, Scene, Boost, 톤 되돌리기와 비교, 복사, 톤 파일, 마이크, 세트리스트, 화면 잠금, 초콜릿은 4.3B 보드에서 확인했고, 나머지는 아래 "실제 보드와 페달에서 확인할 것"에 있습니다.

## Waveshare 3.49인치 실험용 빌드

- V1 보드에서 화면과 터치를 확인했습니다. V2의 LCD 리셋 및 백라이트 자동 감지는 실기 검증이 남았습니다.
- VIR 마이크 조절, 세트리스트 편집과 메모 키보드의 최신 배치는 시뮬레이터에서 확인했습니다. 실제 페달의 반응과 터치 정밀도는 추가 확인이 필요합니다.
- [WS349 설치와 문제 해결](docs/WS349.ko.md)

## 고친 것 (PC 시험과 ESP-IDF 6.1.0 빌드로 확인, 보드에서 하나씩 재현하지는 않음)

1. **프리셋 변경이 무시될 수 있던 문제** - `usb_tonex_one.c`
   대기 중인 명령은 같은 종류끼리만 합칩니다. 뒤따르는 프리셋 변경 때문에 저장이나 슬롯 명령이 버려지던 것도 함께 고쳤습니다.
2. **긴 WiFi 이름이 메모리를 덮어쓰던 문제** - `wifi_config.c`
   칸 크기만큼만 복사합니다. 이름 1~32바이트, 비밀번호 8~63바이트가 아니면 웹과 펌웨어 양쪽에서 저장을 거부합니다.
3. **프리셋 순서 값 검사 부족** - `control.c`
   범위를 벗어난 번호는 무시합니다.
4. **웹 데이터가 깨졌을 때 엉뚱한 값을 저장하던 문제** - `wifi_config.c`
   프리셋 순서와 PC 맵은 모든 값이 올바를 때만 저장합니다.
5. **웹에서 페이저 MIDI 항목이 트레몰로로 묶이던 문제** - `web/midi_functions.js`
6. **나뉘어 도착한 페달 응답을 버리던 문제** - `message_reassembler.c`
   도착한 순서대로 읽고, 잘린 메시지는 이어 붙입니다. 동기화가 가끔 멈추던 원인일 수 있지만 실제 페달로 확인해야 합니다.
7. **WiFi 비밀번호가 웹에 그대로 전달되던 문제** - `wifi_config.c`
   비밀번호를 더 이상 보내지 않습니다. 웹에서 비워 두면 쓰던 비밀번호가 유지됩니다.
8. **초기화해도 블루투스 페어링이 남던 문제** - `control.c`
   전체 초기화와 블루투스 초기화가 페어링도 지웁니다. 블루투스가 꺼져 있을 때는 지우지 못합니다.
9. **LCD와 페달 통신이 같은 코어를 쓰던 문제** - `platform_ws43.c`
   LCD를 코어 1에서 시작합니다. 원본이 7B에서 고친 방식이며, 프리셋을 빨리 바꿀 때 페달 메시지를 놓치는 것을 막습니다.
10. **특정 값에서 노브가 잘못 표시될 수 있던 문제** - `usb_tonex_one.c`
    페달 응답의 이스케이프 문자(0x7D)를 풀지 않은 데이터에서 값을 읽었습니다. 그런 바이트가 있으면 그 뒤 값이 모두 어긋났습니다.
11. **페달을 뺀 동안 누른 것이 다시 꽂을 때 톤을 바꾸던 문제** - `usb_tonex_one.c`
    다시 연결하면 밀린 명령을 버립니다. 동기화 중 5초 동안 응답이 없으면 처음부터 다시 하고, USB 정리에 실패하면 보드를 다시 시작합니다.
12. **순서를 바꾸면 이전/다음이 엉뚱한 프리셋으로 가던 문제** - `control.c`
    페달의 번호를 순서표의 자리로 잘못 썼습니다. 이제 지금 프리셋이 있는 자리의 앞뒤로 갑니다.
13. **페달에서 노브를 돌리면 예전 값으로 되돌아갈 수 있던 문제** - `usb_tonex_one.c`
    6번과 10번을 고치면서 생긴 우리 쪽 오류입니다. 노브 알림을 직전의 프리셋 데이터로 잘못 읽었습니다.
14. **페달이 이상한 데이터를 보내면 메모리 밖을 읽던 문제** - `usb_tonex_one.c`
    너무 짧거나 긴 상태 메시지, 없는 프리셋 번호, 숫자가 아닌 값을 거부합니다.
15. **MIDI 클록이 섞이면 값이 틀리던 문제** - `midi_parser.c`
    유선, 블루투스, USB가 같은 해석기를 씁니다. 잘린 메시지와 범위를 벗어난 번호에도 안전합니다.
16. **깨진 글자가 있는 프리셋 이름 때문에 웹 연결이 끊길 수 있던 문제** - `utf8_text.c`
17. **공유기가 보드보다 늦게 켜지면 WiFi에 연결하지 못하던 문제** - `wifi_config.c`
    처음 5번 뒤에도 30초마다 다시 시도합니다.
18. **웹에서 쓸 수 없는 이름을 저장하던 문제** - `web/script.js`
    띄어쓰기나 한글이 든 mDNS 이름과 너무 긴 블루투스 이름을 저장 전에 알려 줍니다. 페달이 늦게 준비돼도 적던 내용이 지워지지 않습니다.

## 3.5인치와 앰프 그림

- JC3248W535에서는 공연 모드에서 길게 눌러도 나가지 않거나 바로 다시 열리는 사례가 있습니다. 짧게 여러 번 누르는 대신 아래 가운데를 움직이지 않고 누르고 메인 화면이 보이면 손을 떼세요. 재현할 때는 보드와 펌웨어 버전, 화면이 잠깐이라도 전환됐는지 알려 주세요.
- Waveshare 3.5B는 빌드와 PC 시험까지 확인했습니다. 실기 화면 방향, 터치 위치, 전원을 다시 켠 뒤의 동작과 페달 연결은 확인이 필요합니다. [설치 안내](docs/Linux.ko.md)
- 프리셋 이름이 모호하면 원하는 그림과 다를 수 있습니다. 직접 고른 그림은 같은 이름에 적용됩니다. 새 그림이 목록에 없으면 앱만 업데이트했는지 확인하세요. [그림 목록](docs/skins.md)

## 남은 것

1. **웹 설정 화면에 로그인이 없음**
   같은 WiFi에 접속한 사람은 누구나 설정을 바꿀 수 있고, 기본 비밀번호는 `12345678`로 고정입니다. 공연장에서는 비밀번호를 바꿔 쓰세요.

## 나중에 할 것
- **입력/출력 레벨미터 (메인 화면 위쪽에 항상 표시)**: 페달의 제어 통신에는 레벨 값이 없어 USB 오디오를 받아서 재야 합니다. 먼저 페달을 꽂으면 USB 오디오 정보를 기록하는 진단 기능을 넣고, Full Speed에서 오디오가 나오는지와 제어 통신과 함께 쓸 수 있는지 확인합니다. Espressif 공식 드라이버는 UAC1만 지원합니다.
- **EQ, Comp, Gate 그래프의 추정값을 실측값으로**: 페달을 PC에 연결해 시험음으로 잽니다.

## 실제 보드와 페달에서 확인할 것

- 3.5인치 보드(실험 단계): Waveshare 3.5B는 실물에서 확인하지 못했습니다
- 복원한 톤의 소리가 백업할 때와 같은지
- WiFi 업데이트가 끝까지 되는지, 그동안 화면이 떨려도 끝나면 정상인지
- Tap tempo가 박자와 맞는지
- 페달을 뺐다 꽂으면 다시 연결되는지
- 설치 페이지의 업데이트가 끝까지 되는지, 그 뒤에도 설정과 Scenes가 남는지
- 초콜릿이 멀리 갔다 오면 다시 연결되는지, 버튼이 실제로 어떤 PC 번호를 보내는지
- 노브를 놓고 2초 뒤 톤을 저장할 때 화면이 튀지 않는지
- 세트리스트를 시작한 뒤 풋스위치의 이전/다음이 순서를 따르는지
- 상단의 켜진 칸과 꺼진 칸이 LCD에서 잘 구분되는지

## 알아둘 것

- 초콜릿이 폰에 연결되어 있으면 컨트롤러는 찾을 수 없습니다. 폰에서 연결을 끊어야 합니다.
- LCD 픽셀 클록의 기본값 145에서 화면이 울렁거려 보이는 보드가 있습니다. 170~180으로 올리면 됩니다. 더 높이면 깜빡이는 보드도 있어 기본값은 그대로 둡니다.
- Scene을 불러오면 페달의 프리셋 톤도 바뀝니다. ToneX One이 바뀐 값을 바로 저장하기 때문입니다.
- Scene 저장 공간과 WiFi 업데이트 때문에 파티션 표가 바뀌어, 처음에는 USB로 전체를 구워야 합니다.
- 4.3B에서 유선 MIDI를 켜면 디버그 로그가 꺼집니다. 같은 포트를 쓰기 때문이며 의도된 동작입니다.
- 톤 되돌리기는 프리셋을 선택한 시점으로 돌아갑니다. 다른 프리셋으로 넘어가거나 전원을 끄면 되돌릴 수 없습니다.
- 톤 비교는 노브와 이펙트 값만 봅니다. 이름이 같은 채로 Tone Model만 바뀌면 알 수 없습니다.
- 메모에는 자주 쓰는 한글 2350자를 쓸 수 있습니다. 그 밖의 드문 글자는 LCD에 네모로 보입니다.

## In English

### Compact boards and pictures

- On JC3248W535 a long press may fail to leave performance mode or the screen may reopen immediately. Hold the bottom center button still and lift when the main screen appears. Report the board, firmware version and whether the main screen appeared briefly.
- Waveshare 3.5B has build and simulator coverage. Check orientation, touch alignment, power cycling and pedal connectivity on hardware. [Installation guide](docs/Linux.md)
- Ambiguous names can select unexpected pictures. Manual choices apply to the exact name. If artwork is missing after an app-only update, check the installed skin pack. [Gallery](docs/skins.md)

**Open points**
- The web page of the controller has no login, and the first WiFi password is always `12345678`. Change it.
- The curves of EQ, Comp and Gate are estimates, because the real values aren't published.

**Still to be checked on a real board and pedal**
- Whether a Chocolate connects again after it was out of reach
- The 3.5-inch boards are experimental, the Waveshare 3.5B was not tried on real hardware
- Whether it runs for hours without a problem

**Good to know**
- A Chocolate that is connected to a phone can't be found by the controller. Disconnect it on the phone.
- On some boards the screen wobbles with the default LCD pixel clock of 145. Raise it to 170-180. Other boards flicker above the default, so it stays as it is.
- Loading a scene also changes the preset in the pedal, because the ToneX One stores each change right away.
- The first install erases the board by USB. Later updates keep the settings.
- Wired MIDI and the debug log use the same port of the 4.3B, so the log is off while wired MIDI is on.
- Undo goes back to the moment you selected the preset. It is lost when you change the preset or switch off the power.
- Tones are compared by their knobs and effects. A new tone model under the same name isn't noticed.
- Notes can have the 2350 most common Korean syllables. Others appear as boxes on the LCD.
