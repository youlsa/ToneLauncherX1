# WS35B 커뮤니티 배포

[웹 설치](https://youlsa.github.io/ToneLauncherX1/ws35b/) · [릴리즈](https://github.com/youlsa/ToneLauncherX1/releases) · [원본 프로젝트](https://github.com/pepper-holic/ToneLauncherX1)

youlsa가 관리하는 Waveshare ESP32-S3-Touch-LCD-3.5B 시험판입니다. 피드백은 배포 관리자에게 먼저 전달해 주세요. 이번 시험판의 실기 검증은 남아 있습니다. 각 빌드의 실제 검증 범위는 릴리즈 노트를 확인하세요.

## 브랜치 구분

- `main`은 원저자 main과 동기화합니다. 공통 기능은 원저자 main에서 별도 브랜치를 만들어 PR을 보냅니다.
- `release/ws35b`는 이 포크의 WS35B 전용 배포 소스입니다. 이 브랜치의 PROJECT_VER는 WS35B 전용이므로 다른 보드는 main에서 빌드하세요.
- `ws349-pages`의 ws35b 하위 폴더에 웹 설치기를 게시합니다. 예전 gh-pages 브랜치는 사용하지 않습니다.
- 태그는 `v0.2.0-ws35b.1` 형식입니다. 새 배포마다 마지막 번호를 올립니다. 기존 태그와 바이너리는 유지합니다.

## 다음 버전 만들기

일반 클론의 깨끗한 작업 디렉터리에서 진행합니다. 원저자 변경 중 필요한 커밋을 반영하고 source/CMakeLists.txt의 버전을 바꿉니다. 설치 프로그램의 원본은 ws35b 폴더입니다. 루트 release.py는 4.3B용입니다.

```bash
git switch release/ws35b
git fetch upstream main
git log --oneline HEAD..upstream/main
# 반영할 변경 검토, 병합 및 버전 수정 후 커밋
./build.sh --board WS35B
python3 ws35b/package.py
cmake -S simulator -B simulator/build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build simulator/build --parallel 6
ctest --test-dir simulator/build --output-on-failure
```

생성된 dist/태그/site를 localhost에서 열어 한영 설치 화면, 다운로드 경로, 백업 안내를 확인합니다. USB 업데이트와 초기 설치는 테스트 보드에서 각각 확인하고 결과와 미검증 항목을 릴리즈 노트에 적습니다. 초기 설치는 보드 전체를 삭제합니다.

```bash
TAG="v$(sed -n 's/^set(PROJECT_VER "\(.*\)")/\1/p' source/CMakeLists.txt)"
OUT="$PWD/dist/$TAG"
(cd "$OUT/assets" && sha256sum -c SHA256SUMS.txt)
git tag -a "$TAG" -m "WS35B $TAG"
git push --atomic origin release/ws35b "refs/tags/$TAG"
gh release create "$TAG" "$OUT"/assets/* --repo youlsa/ToneLauncherX1 --verify-tag --prerelease --title "WS35B $TAG" --notes-file "$OUT/notes.md"
```

위 명령 전 `$OUT/notes.md`에 노트를 준비하세요. 공개 파일을 확인한 뒤 별도 클론에 설치 페이지를 게시합니다.

```bash
SITE=$(mktemp -d)
git clone --single-branch --branch ws349-pages https://github.com/youlsa/ToneLauncherX1.git "$SITE"
mkdir -p "$SITE/ws35b"
cp -a "$OUT/site/." "$SITE/ws35b/"
git -C "$SITE" add .
git -C "$SITE" diff --cached --stat
git -C "$SITE" commit -m "Publish WS35B $TAG"
git -C "$SITE" push origin ws349-pages
```

Pages 배포가 끝나면 실제 주소에서 버전과 firmware.json의 각 파일 SHA-256을 확인합니다. 설치기 문제는 ws349-pages에서 해당 배포 커밋을 revert하여 이전 페이지로 복구합니다. 기기 펌웨어는 자동으로 되돌아가지 않습니다.
