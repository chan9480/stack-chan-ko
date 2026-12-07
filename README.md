# stack-chan-ko — 한국판 스택짱

**버전 0.1.0** · M5Stack **StackChan 키트(CoreS3)** 위에서 동작하는 **한국어 가족용 AI 로봇** 펌웨어입니다. Google AI Studio **Gemini Live**(또는 OpenAI Realtime)로 한국어 음성 대화를 하고, 도형 기반의 부드러운 눈(RoboEyes)으로 감정을 표현하며, 날씨·미세먼지·급식·할일·일정 같은 생활 정보를 음성으로 알려줍니다.

[Stack-chan](https://github.com/meganetaaan/stack-chan) 프로젝트와 [AI_StackChan_Ex](https://github.com/ronron-gh/AI_StackChan_Ex)(motoh) 펌웨어를 기반으로, 한국어 사용과 가족용 생활 기능에 맞춰 포크·커스터마이즈했습니다.

> 개인용 가족 프로젝트를 일반화해 공개한 것입니다. 가족 이름·학교·지역 등 개인정보는 모두 일반 템플릿(설정값)으로 대체되어 있으니, 아래 안내대로 본인 환경에 맞게 채워 사용하세요.

## 데모

<p align="center">
  <img src="images/demo/roboeyes_faces.png" width="560" alt="RoboEyes 도형 눈 — 기본 / 기쁨 표정">
</p>
<p align="center">
  <em>FluxGarage RoboEyes 기반 도형 눈 — 감정에 따라 표정과 눈 색이 바뀝니다 (기본 · 기쁨 · 슬픔 · 화남 · 의심 · 졸림).</em>
</p>

<p align="center">
  <img src="images/demo/settings_ui.png" width="300" alt="한국어 통합 웹 설정 페이지">
</p>
<p align="center">
  <em>폰/PC 브라우저로 여는 한국어 통합 설정 페이지.</em>
</p>

---

## 주요 기능

### 대화
- **한국어 실시간 음성 대화** — Gemini Live(기본) 또는 OpenAI Realtime을 SD 설정으로 선택. 페르소나가 항상 한국어로 답하도록 고정. [설정 방법](doc/realtime_api.md)
- **대화 시작/끝 = 머리 두 번 톡톡** — 머리 위 터치 센서를 짧게 두 번 두드리면 차임과 함께 "듣는 중..."이 되고, 다시 두 번 두드리면 멈춥니다. 30초 동안 말이 없으면 자동으로 끝납니다.
- **스택짱이 먼저 말한 뒤에는 듣지 않음** — 쓰다듬기·넘어짐·배터리 멘트, 취침 인사, 예약 안내 뒤에는 마이크가 켜지지 않습니다. 사용자가 두 번 톡톡으로 시작한 대화에서만 대답 뒤에 계속 듣습니다.
- **페르소나 프리셋** — 기본/여자친구/친구/비서. 웹 설정에서 즉시 전환·편집.
- **장기 기억** — `update_memory` 도구로 알게 된 사실을 누적 저장, 웹에서 확인·삭제.
- **도구(Function Calling)** — 시각·날짜, 타이머, 날씨, 미세먼지, 학교 급식, 할일·일정, 효과음 재생, 표정 바꾸기, 잠자기. [목록](doc/function_calling.md) · MCP 서버 연동 [설정](doc/mcp.md)
- **카메라 이미지 설명** — `m5stack-cores3-realtime-camera` 빌드에서 OpenAI 또는 Gemini로 사진 설명. [카메라 사용법](doc/gpt4o_cores3camera.md)

### 얼굴·몸
- **RoboEyes 도형 눈** — [FluxGarage RoboEyes](https://github.com/FluxGarage/RoboEyes) 기반. 6가지 감정 표정, 감정별 눈 색, 말할 때 떨리는 눈, 수면 눈, 숨쉬기·미세 움직임.
- **감정 제스처** — 표정에 맞춰 목 서보가 끄덕임·고개 숙임 등 제스처.
- **혼자 움직임** — **표정**(화면만: 표정 변화·눈 두리번·숨쉬기)과 **행동**(모터: 고개 제스처·눈 따라 고개 돌리기)을 따로 켜고 끔. 눈 깜빡임은 별도 설정.
- **서보 힘 빼기** — 고개가 멈춰 있으면 서보 토크를 풀어 웅 소리를 줄이고 손으로도 돌릴 수 있음(SCS/M5_SCS 서보).
- **머리 모션 레코더** — 웹 조이스틱으로 목을 실시간 조작·녹화·재생, 효과음과 함께 재생. 홈(중앙) 위치 보정.

### 센서 반응
- **쓰다듬기** — 머리 3구역 터치 센서로 쓰다듬기 감지 → 기쁜 표정·제스처·효과음(+선택적으로 한마디). 센서 기준값 자동 재보정, 최소 접촉 강도 설정.
- **화면 터치** — 누른 쪽을 바라봄(대화 시작은 하지 않음). 자는 중이면 깨움.
- **흔들림** — 들어 올리거나 흔들면 놀란 표정·고개 동작(말은 하지 않음).
- **넘어짐** — 옆으로 눕거나 뒤집혀 2초 이상 기울어 있으면 슬픈 표정과 도움 요청 멘트, 다시 세우면 고마워함.
- **배터리** — 충전 시작·배터리 부족 반응.
- **밤 모드** — 시간대에 따라 화면을 어둡게 하고 눈을 감음, 취침 인사.

### 기타
- **예약 메시지·알람** — 5개 슬롯(시간·평일만·멘트·효과음), 웹에서 편집. [스케줄러](doc/scheduler.md)
- **효과음 라이브러리** — SD의 mp3를 이름/상황(쓰담·흔들림·부팅·알람·감정 등)에 연결, 음성으로도 재생.
- **통합 웹 설정** — 한 페이지(`settings.html`)에서 상태·페르소나·기억·발화/예약·머리 조작·볼륨·혼자 움직임·쓰다듬기·흔들림·넘어짐·화면 터치·배터리·밤 모드·눈 색·효과음·포토프레임·WiFi 설정.
- **모드 전환** — 화면을 좌우로 길게 밀어 AI 대화 / 상태 모니터 / 포토프레임 / RoboEyes 모드 전환.

## 하드웨어

- **M5Stack StackChan 키트 (K151)** — CoreS3(ESP32-S3) + 몸체. 이 포크는 이 구성에서 검증했습니다.
  - 서보: Feetech SCS0009 2개(좌우 360°, 위아래 90° — 공식 권장 5~85°). SD 설정 `servo_type: "M5_SCS"`.
  - 머리 3구역 정전식 터치(Si12T), IMU(BMI270), 근접·조도 센서(LTR-553), 카메라, 마이크 2개, 스피커, SD 슬롯.
  - 근접 센서는 초기화와 값 읽기 코드만 있고, 반응 기능이나 설정 UI는 없습니다.
- 다른 보드(Core2, AtomS3R)용 빌드 환경도 `platformio.ini`에 남아 있으나 검증하지 않았고, 머리 센서 기반 기능은 StackChan 몸체가 필요합니다.

## 빌드 & 플래시

[PlatformIO](https://platformio.org/) 필요. `firmware/` 디렉토리에서:

```bash
# 빌드 (평소 쓰는 환경)
pio run -e m5stack-cores3-realtime

# 빌드 + 플래시 (포트는 본인 환경에 맞게)
pio run -e m5stack-cores3-realtime -t upload --upload-port /dev/cu.usbmodemXXXX
```

- 카메라 설명 기능이 필요하면 `m5stack-cores3-realtime-camera` 환경을 씁니다.
- 플래시·RAM 사용량과 파티션은 [`firmware/doc/flash_memory.md`](firmware/doc/flash_memory.md)에 기록합니다.
- 알려진 문제: `m5stack-core2-realtime`(M5Unified 0.2.7에 `scanID(addr, freq)` 없음)과 `m5stack-cores3`(비 realtime, `g_inAiMod` 링크 오류) 빌드는 현재 실패합니다.
- Windows에서 앱 영역 쓰기 중 USB 절전으로 플래시가 끊기면 USB 선택적 절전을 끄고 다시 시도하세요.

## SD 카드 설정

`Copy-to-SD/` 폴더 내용을 SD 카드 루트에 복사한 뒤, 아래 파일을 본인 값으로 채웁니다.

- **`yaml/SC_SecConfig.yaml`** — WiFi와 API 키 (실제 키는 SD에만 두고 절대 커밋하지 마세요. 저장소의 파일은 `********` 템플릿입니다.)
  ```yaml
  wifi:
    ssid: "your-wifi"
    password: "your-password"
  apikey:
    aiservice: "..."        # 선택한 음성 provider의 API 키 (Gemini Live 또는 OpenAI Realtime)
    vision: "..."           # (선택) 카메라 설명 provider 키
    airkorea: ""            # (선택) 공공데이터포털 에어코리아 키 — 없으면 공개 프록시 사용
    nexusive: "nex_..."     # (선택) Nexusive 연동용
  ```
- **`yaml/SC_BasicConfig.yaml`** — 서보 종류/핀 등 하드웨어 설정. StackChan 키트는 `servo_type: "M5_SCS"`.
- **`app/AiStackChanEx/SC_ExConfig.yaml`** — 음성 provider(`llm.provider: "gemini"` / `"openai"`), 장기 기억, 카메라 provider 등.

WiFi는 웹 설정 페이지에서도 여러 개 등록할 수 있습니다(SPIFFS `/wifi.json`이 있으면 SD 설정보다 우선).

## 지역·학교 정보 변경 (중요)

날씨·미세먼지·급식은 **예시값**으로 들어 있어, 본인 지역/학교로 바꿔야 정상 동작합니다. `firmware/src/llm/ChatGPT/FunctionCall.cpp`:

- **날씨** — `do_fetch_weather()`의 `wttr.in/Seoul` → 본인 도시명.
- **미세먼지** — 측정소명(URL 인코딩).
- **급식** — `do_fetch_meals_week()`의 NEIS `ATPT_OFCDC_SC_CODE`(시도교육청)·`SD_SCHUL_CODE`(학교) → 본인 학교 코드. 코드는 [NEIS 오픈API](https://open.neis.go.kr)에서 조회.

각 위치에 변경 안내 주석이 달려 있습니다.

## 웹 설정 페이지

기기가 WiFi에 연결되면 같은 네트워크의 폰/PC에서 `http://<기기-IP>/settings.html`에 접속합니다(IP는 부팅 화면이나 공유기에서 확인).

상태 패널에서 펌웨어 버전, 연결 상태, 머리 센서, 서보 종류·토크 해제 여부, 메모리를 볼 수 있습니다. 튜닝용 진단 JSON: `/head_sensor_debug`(쓰다듬기·톡톡), `/shake_debug`(흔들림·기울기).

## 외부 연동

- **날씨** — `wttr.in` (무료, 키 불필요).
- **미세먼지** — 에어코리아 API(키가 있을 때) 또는 공개 프록시.
- **급식** — [NEIS 교육행정정보 오픈 API](https://open.neis.go.kr).
- **할일·일정** — **[Nexusive](https://nexusive.com)**: 제작자가 만든 할일·일정·노트·가계부 플래너 앱. REST API(`/api/v1`, Bearer 인증)로 연동해 "오늘 할일 알려줘" / "이번주 일정 뭐야"에 음성으로 답합니다. `SC_SecConfig.yaml`의 `apikey.nexusive`에 토큰을 넣으면 활성화됩니다.

## 문서

| 문서 | 내용 |
|---|---|
| [doc/realtime_api.md](doc/realtime_api.md) | 실시간 음성 대화 설정·사용법 |
| [doc/function_calling.md](doc/function_calling.md) | AI가 쓰는 도구 목록 |
| [doc/scheduler.md](doc/scheduler.md) | 예약 메시지·스케줄러 |
| [doc/mcp.md](doc/mcp.md) | MCP 서버 연동 |
| [doc/gpt4o_cores3camera.md](doc/gpt4o_cores3camera.md) | 카메라 설명 기능 |
| [firmware/doc/fw_design.md](firmware/doc/fw_design.md) | 펌웨어 설계 메모 |
| [firmware/doc/flash_memory.md](firmware/doc/flash_memory.md) | 플래시·RAM 예산 |
| [firmware/doc/codex/](firmware/doc/codex/README.md) | 작업별 계획서·기록(시간순, 이력용) |
| `doc/basic_usage.md` 등 | 업스트림(AI_StackChan_Ex) 문서 — 다른 빌드(ChatGPT+STT/TTS, Module LLM, AtomS3R 등) 기준 |

## 버전

- **0.1.0** (2026-12-07) — 이 포크의 첫 버전 번호. 업스트림 AI_StackChan_Ex 0.21.0 기반. 버전 정의는 `firmware/src/share/Version.h`의 `FW_VERSION`.

## 라이선스

이 저장소는 GPL-3.0-or-later 구성요소([FluxGarage RoboEyes](https://github.com/FluxGarage/RoboEyes))를 포함하므로 **GPL-3.0-or-later**로 배포됩니다. 루트 `LICENSE` 참조.

기반·서드파티 프로젝트의 저작권과 라이선스는 **`NOTICE.md`** 에 명기되어 있습니다. 업스트림 관계와 동기화 방법은 **`UPSTREAM.md`** 참조.

## 감사

- [Stack-chan](https://github.com/meganetaaan/stack-chan) — Naoki Kosaka (@meganetaaan)
- [AI_StackChan_Ex](https://github.com/ronron-gh/AI_StackChan_Ex) — motoh
- [m5stack-avatar](https://github.com/meganetaaan/m5stack-avatar) — Shinya Ishikawa
- [FluxGarage RoboEyes](https://github.com/FluxGarage/RoboEyes) — Dennis Hoelscher
