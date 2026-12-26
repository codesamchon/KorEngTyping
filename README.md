# 한영 바로쓰기 (KorEngTyping)

[![GitHub Repo](https://img.shields.io/badge/GitHub-codesamchon%2FKorEngTyping-181717?logo=github)](https://github.com/codesamchon/KorEngTyping)
![Platform](https://img.shields.io/badge/Platform-Windows%2010%20%2F%2011-0078D6?logo=windows)
![Language](https://img.shields.io/badge/C%2B%2B-17-00599C?logo=cplusplus)
![Memory](https://img.shields.io/badge/RAM-~1.5--2.5%20MB-success)
![Dependency](https://img.shields.io/badge/Dependencies-Pure%20Win32%20API-lightgrey)

**한/영 전환 키를 누르지 않고 타이핑해도 알아서 고쳐 주는 초경량 Windows 시스템 트레이 한↔영 자동·수동·블럭 교정기**입니다.

외부 프레임워크나 런타임(.NET, Electron 등), 별도 리소스(`.ico`) 파일 없이 **순수 Win32 API(C++17) 단일 소스 파일(`main.cpp`)**로 작성되어, 백그라운드 상주 시 메모리 점유율을 보통 **약 1.5~2.5MB 수준**으로 유지하며 정적 링크된 단일 실행 파일(`hanyoung.exe`) 하나로 동작합니다.

---

## 주요 기능

### 1. 스페이스 입력 시 전역 한↔영 자동 교정
메모장, 브라우저, 메신저, IDE 등 Windows 입력창에서 단어를 입력하고 **스페이스바(`Space`)**를 누르면 한/영 오타 여부를 판별해 즉시 교정합니다.
- **영문 → 한글 오타 교정**: `dkssud ` → `안녕 `, `gksrmf ` → `한글 `, `xptmxm. ` → `테스트. `
- **한글 → 영문 오타 교정**: `ㅗ디ㅣㅐ ` → `hello `, `"ㅅㄷㄴㅅ" ` → `"test" `, `햣 ` → `git `, `ㅁ ` → `a `, `ㅑ ` → `I `
- **입력기(IME) 한/영 상태 자동 전환**: 단어 교정 직후 다음 단어부터 올바른 언어로 바로 이어 쓸 수 있도록 한/영 상태를 자동 전환합니다(트레이 메뉴에서 ON/OFF 선택 가능, `ENG` 레이아웃 상태일 경우 한국어 레이아웃 전환 포함).

### 2. 단축키 기반 이전 단어 & 선택 블럭 수동 교정
자동 수정을 꺼 두었거나 이미 입력을 마친 문장도 단축키 한 번으로 교정할 수 있습니다(기본값: **`Ctrl + Alt + Space`**).
- **선택 영역이 없을 때 (이전 단어 교정)**: 커서 바로 앞의 단어 1개를 선택해 사전 등록 여부와 관계없이 한↔영 양방향으로 즉시 변환합니다.
- **선택 영역이 있을 때 (블럭 교정)**:
  - **여러 단어 블럭 선택**: 줄바꿈, 문장부호, 정상 한국어·영어 단어와 복합 토큰은 그대로 보존하고 **한/영이 뒤바뀐 오타 단어만 선별 교정**합니다.
  - **단일 단어 선택**: 선택한 단어 1개를 한↔영 양방향으로 강제 변환합니다.
- **안전한 클립보드 보호**: 기존 클립보드 텍스트를 백업한 뒤 작업 완료 후 자동 복원하며, VS Code 및 Visual Studio의 빈 줄 복사 메타데이터를 감지해 오작동을 방지합니다.
- **한국어 키보드 및 메뉴 포커스 보호**: 한국어 키보드 우측 `한/영` 키를 활용한 `Ctrl + 한/영 + Space` 입력을 보조 인식하며, `Alt` 조합 단축키 해제 시 앱 상단 메뉴바로 포커스가 튀지 않도록 처리합니다.

### 3. 보수적 원문 보호 (오변환 방지)
코드 작성이나 기술 문서 타이핑 중 정상적인 영문·기호 조합이 한글로 깨지지 않도록 다단계 필터를 적용했습니다.
- **영어 약어·CLI 명령어·확장자 자동 보호 (v6)**: 영문 키 상태에서 소문자로 입력한 `gif`, `gpt`, `sudo`, `sns`, `dns`, `alt`, `cmd`, `ssh`, `wsl`, `llm`, `mcp`, `rag`, `otp` 등 1,121종의 주요 약어(복수형 `-s` 포함)는 한글 음절(`헷`, `녀애`, `눈`, `운`, `밋` 등)과 조합이 겹치더라도 변환하지 않고 원문을 유지합니다.
- **대문자 및 고유명사 보존**: 전체 대문자 약어(`API`, `HTML`, `JSON`) 및 첫 글자 대문자 고유명사(`React`, `Google`, `Windows` — 단, 두벌식 쌍자음 `Q/W/E/R/T` 시작 영타는 교정 허용) 보존
- **복합 토큰 보존**: 숫자·중간 기호가 결합된 파일명·버전·식별자(`main.cpp`, `v1.2`, `test123`, `foo_bar`, `don't`) 자동 제외
- **문장부호 인접 단어 지원**: 앞뒤 따옴표·괄호·마침표·물음표·느낌표(`"ㅅㄷㄴㅅ"`, `(dkssud)`, `xptmxm!`)가 붙은 단어도 부호를 유지한 채 정확히 교정

---

## 단축키 및 트레이 메뉴

실행 시 작업 표시줄 오른쪽 아래 시스템 트레이에 동적 생성된 파란색 **`[한]`**(자동 수정 ON) 또는 회색 **`[정]`**(자동 수정 OFF) 아이콘으로 상주합니다.

| 조작 / 단축키 | 동작 설명 |
| :--- | :--- |
| **`Space`** | (자동 수정 ON 시) 커서 앞 단어 한↔영 오타 자동 교정 |
| **`Ctrl + Alt + H`** (또는 트레이 더블클릭) | 스페이스 자동 수정 켜기(ON) / 끄기(OFF) 즉시 전환 |
| **`Ctrl + Alt + Space`** *(기본값)* | 이전 단어(무선택 시) 또는 선택 블럭(선택 시) 수동 교정 |

**트레이 아이콘 우클릭 메뉴:**
- `자동 수정: 켜기 (ON)` / `자동 수정: 끄기 (OFF — 단축키 교정만)` *(OFF 상태에서도 단축키 수동·블럭 교정은 작동)*
- `수동·블럭 교정 단축키 선택`: `Ctrl + Alt + Space` / `Ctrl + Shift + Space` / `Pause / Break` / `F8 (단독 키)` 중 선택
- `교정 후 한/영 자동 전환` 토글
- `방금 교정 단어 예외 등록 ("...")`: 현재 실행 세션 동안 해당 단어를 자동 교정 대상에서 제외
- `윈도우 시작 시 자동 실행`: 레지스트리(`HKCU\...\Run`) 등록/해제
- `종료`

---

## 설치 및 빌드 방법

배포된 실행 파일을 바로 내려받아 쓰고 싶다면 [Releases](https://github.com/codesamchon/KorEngTyping/releases) 페이지에서 `hanyoung.exe`를 다운로드해 실행하거나, 아래 순서로 직접 소스에서 빌드할 수 있습니다.

### 1. 저장소 클론 및 원클릭 빌드 (`build.bat`)
```bash
git clone [https://github.com/codesamchon/KorEngTyping.git](https://github.com/codesamchon/KorEngTyping.git)
cd KorEngTyping
build.bat
```
`build.bat`을 실행하면 실행 중인 기존 `hanyoung.exe`를 자동 종료하고, 시스템에 설치된 `g++`(MinGW-w64) 또는 `cl.exe`(MSVC)를 감지해 단일 정적 실행 파일 `hanyoung.exe`를 생성합니다.

> PC에 C++ 컴파일러가 없다면 PowerShell에서 아래 명령어로 경량 MinGW-w64 컴파일러를 설치한 뒤 터미널을 재시작하세요.
> ```powershell
> winget install BrechtSanders.WinLibs.POSIX.UCRT
> ```

### 2. 직접 명령어로 빌드하기
- **MinGW-w64 (`g++`)** — 또는 VS Code에서 폴더를 열고 `Ctrl + Shift + B`
  ```bash
  g++ -std=c++17 -Os -s -flto -static -municode -mwindows main.cpp -limm32 -lshell32 -lgdi32 -ladvapi32 -o hanyoung.exe
  ```
- **MSVC (`x64 Native Tools Command Prompt`)**
  ```bat
  cl /nologo /std:c++17 /utf-8 /O1 /Os /GL /EHsc /MT main.cpp /link /LTCG /SUBSYSTEM:WINDOWS /OUT:hanyoung.exe
  ```

### 3. 관리자 권한 앱에서 사용할 때
Windows 보안 정책(UIPI)상 관리자 권한으로 실행된 프로그램(관리자 터미널, 작업 관리자, 관리자 모드 IDE 등) 내부에서도 키 입력 감지 및 자동·수동 교정이 동작하게 하려면 **`hanyoung.exe`도 관리자 권한으로 실행**해 주세요.

---

## 기술 설계 요약

- **제로 힙 사전 아키텍처**: 2,585개 상용 영단어 사전(`COMMON_ENG`, 굴절형 `-s/-es/-ed/-ing/-ly` 지원)과 1,121개 영문 약어 사전(`COMMON_ENG_ABBR`)을 실행 파일의 읽기 전용 `.rdata` 섹션에 정렬된 정적 배열로 배치하고 `std::lower_bound` 이진 탐색으로 조회하여 런타임 힙 할당을 최소화했습니다.
- **무사전 자연 한국어 음절 판별**: 별도의 대용량 국어사전 파일을 탑재하지 않고 Windows 내장 CP949(KS X 1001 상용 완성형 2,350자 영역 `0xB0A1~0xC8FE` + 필수 확장 음절) 매핑을 활용해 자연스러운 한국어 조합 여부를 즉시 판별합니다.
- **Win10/11 다중 스레드 입력창 대응**: Windows 11 탭 메모장(`RichEditD2DPT`) 및 UWP(`CoreWindow`)처럼 최상위 창과 실제 포커스 입력창 스레드가 분리된 앱에서도 자식 스레드 포커스와 `IMC_GETOPENSTATUS` / `IMC_GETCONVERSIONMODE`(`IME_CMODE_NATIVE`)를 정밀 조회합니다.
- **비동기 워커 스레드 수동 교정**: 로우레벨 키보드 훅(`WH_KEYBOARD_LL`) 콜백 지연을 막기 위해 수동·블럭 교정 시 전용 경량 워커 스레드를 분리해 클립보드 시퀀스(`GetClipboardSequenceNumber`) 감지와 붙여넣기를 비동기로 처리합니다.

---

## 프로젝트 파일 구조

```text
KorEngTyping/
├── main.cpp             # 두벌식 양방향 엔진 + 정적 사전 + 전역 훅 + 트레이 UI 단일 소스
├── build.bat            # 기존 프로세스 종료 및 g++ / cl.exe 자동 감지 원클릭 빌드 스크립트
├── .vscode/
│   └── tasks.json       # VS Code 빌드 태스크 설정 (Ctrl + Shift + B)
└── README.md            # 프로젝트 문서
```

---

## 버그 제보 및 기여

오교정·미교정 사례나 특정 앱에서의 동작 이슈는 [Issues](https://github.com/codesamchon/KorEngTyping/issues)에 등록해 주세요.

## 라이선스

MIT License
