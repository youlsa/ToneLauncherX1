# 화면 시뮬레이터 (Windows, Linux)

보드 없이 PC에서 화면을 확인하는 도구입니다. 페달 통신, 설정 저장, 재시작은 흉내만 냅니다.

## Linux에서 빌드와 테스트

Ubuntu 22.04 이상에서 다음 명령을 **저장소 루트**에서 실행합니다. CMake 3.20 이상, SDL2 개발 패키지, glibc 2.33 이상이 필요합니다. ESP-IDF나 실제 보드는 필요 없습니다.

```bash
sudo apt install build-essential cmake ninja-build libsdl2-dev
cmake -S simulator -B simulator/build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build simulator/build --parallel
ctest --test-dir simulator/build --output-on-failure -j 5
```

CTest는 모듈, 펌웨어 업데이트, USB, 화면 자동 조작, 다섯 사용자 행동 패턴을 시험합니다. 디스플레이 없이 실행할 수 있습니다. 화면 사진은 `simulator/build/pictures/`에 저장합니다. 실패한 시험만 다시 실행하려면 CTest 명령 끝에 `--rerun-failed`를 붙입니다.

데스크톱에서 아래 명령으로 800×480 창을 열고 마우스로 조작합니다. 스킨 파일을 읽을 수 있도록 저장소 루트에서 실행합니다.

```bash
./simulator/build/simulator
```

Windows와 같은 `--test`, `--personas`, `--manual` 옵션을 지원합니다. 사진을 저장할 폴더는 미리 만듭니다.

메모리 오류와 누수 검사는 별도 빌드에서 실행합니다.

```bash
cmake -S simulator -B simulator/build_check -G Ninja -DSANITIZE=ON -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build simulator/build_check --parallel
ctest --test-dir simulator/build_check --output-on-failure -j 5
```

## Windows에서 4.3B LCD 화면
Visual Studio Build Tools(C++ 워크로드)가 필요합니다.

- `build.bat`: 빌드
- `build\simulator.exe`: 창으로 실행 (마우스 = 터치)
- `build\simulator.exe --test 폴더`: 자동 클릭 테스트, 지정한 폴더에 화면 저장

- `build\module_tests.exe`: 페달 메시지 조립, 톤 되돌리기, 백업, Scenes, Boost, 깨진 데이터 시험
- `build\update_tests.exe`: WiFi 펌웨어 업데이트 시험 (끊김, 다른 보드 파일, 손상된 파일 등)
- `build\usb_tests.exe`: 가짜 페달로 통신 시험 (동기화, 페달에서 돌린 노브, 잘리거나 망가진 메시지)
- `build\simulator.exe --personas 1`: 습관이 다른 다섯 사람이 화면을 마구 만지는 시험. 숫자를 바꾸면 다르게 누름
- `build.bat check`: 잘못된 메모리 접근에서 멈추는 빌드를 따로 만들어 위의 시험을 모두 실행 (몇 분)

메인 화면(신호 체인, Scene, Tap tempo 포함), 프리셋 목록과 즐겨찾기, 공연 모드, 설정 화면 이동, 톤 되돌리기와 초기화 확인 창이 동작합니다. 노브, EQ Freq, Mics, Scenes, Boost도 동작하며 보낸 값은 콘솔에 표시됩니다. 스킨 편집은 모양만 보입니다.

자동 테스트는 `test_presets.c`(목록, 공연 모드), `test_settings.c`(설정 화면, 되돌리기, 초기화), `test_knobs.c`(노브), `test_features.c`(Mics, Scenes), `test_robust.c`(무작위 터치, 메모리 누수, 글자 깨짐과 넘침)에 있습니다. 앞 시험이 남긴 상태를 이어 쓰므로 순서를 바꾸면 안 됩니다.

## 웹 설정 화면
`node web\server.js` 실행 후 http://localhost:8123 을 엽니다.

`node --test web\backup.test.js web\update.test.js web\settings.test.js`는 설정 백업/복원, 펌웨어 파일 검사, 설정 화면을 시험합니다. `web\language.test.js`(웹의 영문), `web\installer.test.js`(설치 페이지, 가짜 보드), `web\monkey.test.js`(마구 누르기, 끊기는 연결, 망가진 백업)는 Chrome과 playwright가 있어야 합니다.

## 한글 글꼴
`source/main/display_korean.c`에 문구를 추가하면 `source/main/fonts/generate.py`로 글꼴을 다시 만들어야 합니다. Pretendard(OFL)를 사용합니다.

`build\simulator.exe --manual 폴더`는 설명서에 넣을 화면 사진을 저장합니다. 폴더는 미리 만들어 두세요. `--test`와 `--manual`의 맨 끝에 `--english`를 붙이면 영문 화면이 됩니다.
