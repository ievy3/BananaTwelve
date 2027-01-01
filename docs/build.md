# 빌드와 시험

WSL의 Ubuntu 24.04에서 해요. 컴파일러와 ARM 패키지 목록을 준비하는 방법은 Twinana의 [docs/build.md](https://github.com/ievy3/Twinana/blob/main/docs/build.md)와 같아요(FFmpeg 부분은 필요 없어요).

```bash
bash tools/setup-build.sh                      # 처음 한 번. ~/.cache/banana-twelve에만 받음
bash tools/wsl-build.sh                        # PC용 빌드. WSL 안의 복사본에서 해서 빠름
bash tools/wsl-run.sh                          # PC 창 두 개. APP_PANEL=1024x768을 붙이면 Plus 크기
bash tools/wsl-build.sh amd64 test             # 규칙, AI, 저장의 시험
bash tests/shots.sh <폴더> ko pages two computer  # 두 해상도에서 화면 그림 저장 (tests/scripts의 이름들)
python3 -I tests/update.py                     # 업데이트를 찾고 받고 다음에 켤 때 넣기까지 (흉내 GitHub)
python3 -I tests/put_update.py <폴더>          # 업데이트를 넣다가 전원이 꺼지는 모든 때
python3 -I tests/monkeys.py 6 40               # 아무렇게나 누르는 원숭이 여섯. 먼저 메모리 검사를 켠 빌드가 있어야 함(파일 첫머리)
bash tests/fits.sh                             # 언어마다 모든 화면을 돌려, 자리에 안 들어가 잘리는 글과 한 번도 안 나온 글 찾기
python3 -I tests/system.py                     # 바나나OS의 언어와 메뉴 소리 설정을 따르는지 (소리는 파일로 받아 들어 봄)
python3 -I tests/store.py <BananaLinux> <ROCKNIXDS> <zip>   # 스토어의 설치 프로그램으로 설치, 업데이트, 삭제
python3 -I tools/check-lang.py                 # 번역이 빠짐없는지
python tools/make-fonts.py <NotoSansCJK-Bold.ttc>  # 번역에 새 글자가 생겼을 때 굵은 글꼴 다시 만들기
bash tools/balance.sh                          # 시작 껍질 수에 따른 선공과 후공의 승률
bash packaging/build-bundle.sh                 # 기기용 묶음: dist/<앱>-<버전>-aarch64.zip
```

그림은 전부 코드로 그려요. Windows에서 `python tools/make-art.py`(말과 원숭이), `python tools/make-logo.py`(로고), `python tools/make-icons.py`(아이콘)예요. 문제는 `tools/make-puzzles.cpp`가 찾고 증명해요. README와 스토어의 그림은 `tests/shots.sh`로 찍은 것을 `python tools/make-pictures.py <폴더>`로 모아요.

앱 이름과 저장소 주소는 `packaging/names.sh` 한 곳에만 있어요.

## 릴리스

`VERSION`을 올려 커밋하고 `v<버전>` 태그를 단 다음 묶음을 만들어요(그래야 앱 정보에 그 커밋이 적혀요). `dist/BananaTwelve-<버전>-aarch64.zip`을 그 이름 그대로 붙여 GitHub 릴리스로 올려요. 앱은 사전 릴리스(pre-release)를 보지 않아요. 스토어 등록은 `packaging/store`의 `catalog-entry.json`과 그림을 BananaLinux 저장소에 넣는 PR이에요.

## PC에서 쓰는 키

방향키, Enter(A), Esc(B), x, y, q(L), e(R), s(Start), Tab(Select), f(F). 아래 창의 마우스가 손가락이에요. F를 누른 채 Start를 누르면 꺼져요.

## 기기에서 확인할 것

RG DS와 RG DS Plus 양쪽에서 해요. 2027-01-02에 RG DS(BananaOS 0.8.3)에서 터치와 버튼 신호를 입력 장치에 직접 넣어 확인한 것: 메뉴에서 열기, 두 화면, 탭과 끌기(끄는 동안 초당 59.5번 그림), X, L, Start, B, F + Start, 이어서 하기, 한국어, 단계마다 걸리는 시간(5단계가 가장 길어 1.3초), 문제의 판정(가장 길어 0.02초)과 힌트(0.12초), 메모리 최대 92 MB.

- [ ] 두 화면이 모두 나오고 위아래가 맞음. 글과 말 그림이 선명함
- [ ] 탭, 끌기, 십자키로 한 판씩 끝까지 둠. 끌 때 끊겨 보이지 않음
- [ ] 바나나 박사가 한 수에 2초 안에 둠. 네 수 문제의 판정이 오래 걸리지 않음
- [ ] 두는 도중 F + Start로 껐다 켜면 "이어서 하기"로 이어짐
- [ ] 시간 제한을 켜고 두는 중 덮개를 닫으면 시간이 멈추고, 열면 이어짐
- [ ] 기기의 언어를 바꾸면 앱도 그 언어로 나오고, 글자가 잘리지 않음
- [ ] 소리가 알맞은 크기로 나고, 기기의 소리 설정과 설정 → 소리를 따름
- [ ] 한 시간쯤 두어도 느려지거나 꺼지지 않음

README의 배너는 `python tools/make-banner.py`(`packaging/banner/`), 링크를 붙여넣은 곳에 나오는 그림은 `python tools/make-social.py`(`packaging/social.png`)로 만들어요. 뒤의 것은 GitHub 저장소의 Settings > General > Social preview에 직접 올려야 바뀌어요.
