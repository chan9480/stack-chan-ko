# 밤 모드 삭제 + 말 끊기 · 생각 중 표정 · LED 상태 · 고개 안전 (2026-12-08)

사용자 요청: 추천 순서 1·2·7·10·8 진행, 그리고 밤 모드 전체 삭제.

## 0. 밤 모드 삭제
- `src/NightMode.*` 삭제: 시간대 화면 어둡게, 졸린 표정 편향, 취침 인사, 수면 눈 감기, "잘 자" 음성(`set_sleep_mode`) 모두 제거.
- 사용처 정리: servo 태스크(자는 중 정면), IdleMotion(밤 편향·간격 2배), Gesture(Sleepy 복귀 규칙 → 항상 Neutral), RoboEyesView(수면 눈·sleep/wake 효과음), RealtimeAiMod(깨우기·잠들 때 듣기 정지), WebAPI(`/night_*`, status `nightSleeping`), 웹 섹션, 효과음 이벤트 sleep/wake.
- 화면 밝기: 밤 모드가 낮 밝기 180을 넣고 있었으므로 부팅 시 `M5.Display.setBrightness(180)` 고정.

## 1. 말하는 중 두 번 톡톡 = 말 끊기 (+ 화면 멈춤 수정)
- 원인: 발화 중엔 WS 태스크가 `mutexAudio`를 쥠 → loop의 `sw_tone()`이 발화 끝까지 대기(화면·센서 정지).
- `RealtimeLLMBase`: `requestInterrupt()`, `dropTurnAudio`, `supportsInterrupt()`(Gemini만 true).
- Gemini `onWebSocketTick`: 요청 시 스피커 정지·마이크 복귀·mutex 해제, `dropTurnAudio`로 남은 오디오 버림(turnComplete/interrupted에서 해제), 사용자 대화 시작(듣기).
- `head_double_tapped`: 말하는 중이면 끊기 요청 후 차임. 끊기를 지원하지 않는 provider면 무시(멈춤 방지).

## 2. 생각 중 표정
- 도구 호출(toolCall) 시 `thinking=true`, 오디오 시작·turnComplete·끊기·끊김에서 false.
- RoboEyes: 생각 중엔 눈 배회 끄고 위쪽을 봄, 끝나면 표정 재적용. 소리 없음.

## 3. LED 링 상태 표시 (신규 `StatusLed.*`)
- PY32 IO 익스팬더(0x6F, 내부 I2C) — `ServoCustom::ioExpander()`로 접근(M5_SCS일 때만). 공식 펌웨어처럼 핀13 출력·LED 12개.
- loop에서 100 ms마다 상태 계산, 바뀔 때만 씀: 생각 중 보라, 듣는 중 파랑, 말하는 중 초록, 그 외 끔. 밝기 낮게(최대 40/255). 카메라 사용 중엔 건너뜀.
- 설정: `/idlemotion.json`의 `ledStatus`(기본 켜짐), 웹 "혼자 움직임"에 체크박스.

## 4. 고개 각도 안전 범위
- 공식 펌웨어 pitch 한계: 0.1° 단위 30~870(3°~87°), 영점 raw 620, 0.32 raw/0.1° → raw 630~898.
- 이 라이브러리 변환 raw = map(deg, 0, 300, 1023, 0) → 절대 각도 약 37°~115°. 여유를 두고 Y 절대각을 **38°~113°**로 제한(SCS/M5_SCS만).
- 현재 설정(center y 90) 기준 degY −52~+23. 조이스틱 위로 +30은 공식 한계 밖→ +23에서 멈춤.

## 5. 걸림 보호
- 이동이 끝난 뒤(다른 이동이 없을 때, 서보 뮤텍스 안에서) X·Y 현재 위치를 읽어 목표와 25 raw(약 7°) 넘게 다르면 150 ms 뒤 재확인.
  계속 다르면 막힌 것으로 보고 현재 위치로 목표를 바꿔 더 밀지 않게 함. 횟수를 `/status`에 표시.
- 공식 펌웨어는 이동 중 전류·부하로 감지하지만, 여기선 이동 중 UART 동시 접근을 피하려고 이동 후 위치 비교로 단순화. 정지 후 300 ms 토크 해제와 함께 동작.
