# 생동감·센서 신뢰도 개선 (4단계)

## 목적

커뮤니티/공식 펌웨어 조사 결과 중 우선순위 1~4를 반영한다.
마이크 잡음은 줄이고(서보 정지·토크 해제), 화면 표현으로 생동감을 더하며, 센서 오작동을 줄인다.
단계마다 빌드가 되는 상태를 유지하고, 빌드 후 `doc/flash_memory.md` 기록 표에 Flash/RAM을 남긴다.

참고:
- 공식 펌웨어 m5stack/StackChan: `main/stackchan/motion/servo.cpp`(정지 200 ms 후 토크 해제, 두 축 모두), `hal/drivers/Si12T`
- 머리 센서 유령 터치 사례: https://lilting.ch/en/articles/m5stack-cores3-stackchan-voice-chat
- 업스트림 ronron-gh/AI_StackChan_Ex 4d863ee (#48)

## 1단계 — 머리 센서 재보정 + 강도 필터 (`HeadSensor.*`, `PetReaction.*`)

- 재보정 함수 `head_sensor_recalibrate()`: 초기화와 같은 시퀀스(CTRL2 0x0F→0x07, CTRL1, 감도)를 다시 써서 기준값을 새로 잡는다.
  (공식 펌웨어에는 런타임 재보정이 없음. REF_RST 비트 펄스 방식은 데이터시트 확인이 안 돼 쓰지 않는다.)
  init의 `delay(200)`은 loop() 경로에 넣지 않고, 아래 1.5초 무시 구간이 안정 시간을 대신한다.
- 재보정 시점(제스처·시선 이동마다 하지 않음 — 몇 초마다 일어나서 쓰다듬기가 거의 항상 막히게 됨):
  ① 발화가 끝난 뒤 ② 부팅 후 홈 복귀가 끝난 뒤 — 둘 다 "3초 연속 무접촉"일 때만, 최소 간격 30초.
  ③ 접촉이 15초 넘게 계속되면 막힌 것으로 보고 강제 재보정.
- 재보정 직후 1.5초는 쓰다듬기 판정 무시.
- 강도 필터: 접촉 정의 자체를 "어느 구역이든 레벨 ≥ minLevel"로 바꾼다(시작 조건뿐 아니라 1.2초 유지 판정에도 적용).
  `minLevel` 기본 2(설정 `/petreaction.json`, 1~3).
  유령 터치는 대부분 레벨 1, 가끔 2라는 보고가 있으므로, `/head_sensor_debug`의 peak로 실제 손 레벨을 본 뒤 3으로 올릴지 정한다.
- 진단: debug JSON에 `recals`(재보정 횟수), `lastRecalAgoMs` 추가.

## 2단계 — 서보 토크 해제 + 화면 눈 숨쉬기/미세 움직임

### 2-1 토크 자동 해제 (`ServoCustom.*`, `main.cpp` servo 태스크)
- `moveXY`는 servo(시선) 태스크·gesture 태스크·motion_play 태스크에서 호출된다(직접 base 호출은 없음, grep 확인).
  `ServoCustom`에 뮤텍스 + 진행 중 이동 카운터를 두고, 이동 시작 시(뮤텍스 안에서) 카운터 증가·토크가 꺼져 있으면 `setTorque(true)`,
  이동 끝나면 카운터 감소·종료 시각 기록. 이동 자체는 뮤텍스 밖에서 실행(긴 이동이 다른 태스크를 막지 않게).
- servo 태스크에서 뮤텍스 안에서 "진행 중 이동 0 + 마지막 이동 후 300 ms 이상 + gesture_suppress 아님 + 수동 조작 아님"일 때만 `setTorque(false)`.
  → 제스처 도중 해제되는 경쟁 상태 방지.
- 라이브러리 `setTorque`는 서보 타입이 `SCS`/`M5_SCS`일 때만 동작(그 외엔 로그만 남기고 무시) → PWM 서보에서는 영향 없음.
- 설정은 `/idlemotion.json`의 `torqueRelease`(기본 켜짐) — 웹 "자동 움직임" 섹션에 체크박스. (servotrim.json은 저장 시 x/y만 써서 덮어쓰므로 옮김)
- `/status`에 `servoType`·`torqueReleased`를 추가해 웹 상태 패널에서 서보 타입과 해제 여부를 볼 수 있게 한다.
- 위험: 숙인 자세(Sad −40°)에서 토크를 끄면 고개가 처질 수 있음 → 실기 확인. 처지면 Y축만 유지하는 옵션으로 바꾼다.

### 2-2 화면 눈 숨쉬기 + 미세 단속운동 (`face/RoboEyesView.cpp`)
- RoboEyes 어댑터(`M5RoboDisplay`)의 모든 그리기 좌표에 오프셋(ox, oy)을 더한다.
  - 숨쉬기: oy = ±4 px, 6.6초 주기 사인. 미세 단속운동은 1~3초마다 ±1 px. (실기 조정: ±10 px는 너무 큼. 처음 "안 보임"은 표정 설정 꺼짐 때문)
  - 미세 단속운동: 순간 점프(최종값은 아래 숨쉬기 항목 참고).
- 오프셋은 그리기에만 적용하고 `avatar.setGaze()` 계산(eyeLxNext/eyeLyNext)에는 넣지 않는다 → 머리 서보는 움직이지 않음(소음 0).
- 수면 중·QR 표시 중에는 끈다.
- 발견(구현 중): AI 모드 얼굴(RoboEyes)은 자체 autoblinker로 항상 깜빡였고, IdleMotion의 깜빡임(`avatar.setEyeOpenRatio`)은
  RoboEyes 화면에 반영되지 않았다. → RoboEyes autoblinker가 웹 "눈 깜빡임" 설정·간격을 따르게 하고, IdleMotion의 깜빡임 코드는 제거.
  깜빡임은 "자동 움직임"과 무관하게 "눈 깜빡임" 설정만 따른다(소리 없고 살아 있는 느낌 유지). 간격은 웹 기본값 3~9초(기존 RoboEyes 고정 3~5초보다 드묾).
- "자동 움직임" 꺼짐일 때: 숨쉬기·미세 움직임도 끈다(5e00d64의 "꺼짐 = 가만히" 의도 유지). 시선 흔들기 설정과 별개로 `breath` 옵션(기본 켜짐)을 idlemotion 설정에 추가.

## 3단계 — 반응 후 원래 표정 복귀 + 넘어짐/뒤집힘 반응

### 3-1 원래 표정 복귀 (`Gesture.cpp` reaction_expression)
- 반응이 시작될 때(이미 반응 중이 아닐 때만) 직전 표정을 저장하고, 끝나면 Neutral 대신 저장한 표정으로 되돌린다.
- 직전 표정이 Sleepy이고 밤 모드가 아니면, 또는 자동 움직임이 꺼져 있으면 Neutral로 (지난 커밋 5e00d64의 의도 유지).
- 고개 자세는 반응 후 시선 추종이 다시 맞추므로 별도 저장하지 않는다.

### 3-2 넘어짐/뒤집힘 (`BodyShake.*`)
- 같은 IMU 샘플(25 Hz)로 중력 방향을 본다. IMU(CoreS3)는 고개(피치 서보)와 함께 움직이므로
  기준 중력 벡터는 "고개가 홈 위치 + 제스처 없음 + 정지(jerk 작음)"일 때만 천천히 학습(EMA, 기준과 30° 이내일 때만 갱신).
  부팅 후 홈 복귀가 끝난 뒤 첫 2초 평균으로 초기화.
- 고개 숙임(Sad −40°, Sleepy −30°)과 겹치지 않도록 판정 각도를 넉넉히: 기준 대비 70° 넘게 2초 유지 → "넘어짐", 135° 넘게 → "뒤집힘".
  다시 30° 이내로 2초 유지 → "일으켜 줌". 실기에서 숙인 자세 최대 각도를 debug로 확인해 조정.
- 기울기 판정은 흔들기 억제(발화 중·제스처 중 early return)보다 앞에서 실행 → 말하는 중에도 넘어짐/세움을 감지.
- 반응: 넘어짐 = Sad + (온라인·AI 모드면) "넘어졌어, 일으켜 줘" 류 멘트, 뒤집힘 = Doubt + "어지러워", 복귀 = Happy + "고마워". 멘트는 설정에서 수정 가능, 쿨다운 20초.
- 넘어짐/뒤집힘 상태에서는 흔들기 반응과 자동 움직임을 막는다.
- 멘트 쿨다운은 상태별(넘어짐/뒤집힘/복귀 각각 20초). 말하는 중이면 멘트를 바로 넣지 않고 대기시켰다가 발화가 끝나면 넣고, 10초 지나면 버린다(대답 끊김 방지). 표정은 즉시 바뀐다.
- 설정 `/bodyshake.json`에 `fallEnabled`(기본 켜짐), `fallPrompts`, `upsideDownPrompts`, `uprightPrompts` 추가. 웹 설정 페이지(`incbin/settings.js`)에 켜기 체크박스.
- 진단: `/shake_debug`에 현재 기울기 각도·상태 추가.
- 위험: 축 방향을 모르므로 방향(앞/뒤/좌/우) 구분은 이번엔 하지 않는다.

## 4단계 — 업스트림 소규모 수정 (카메라 움직임 추적은 제외)

### 4-1 카메라 움직임 추적 — 사용자 결정으로 제외 (2026-12-07)

### 4-2 업스트림 소규모 수정
- #48: `Serial.setTxTimeoutMs(0)` — USB 시리얼을 읽지 않을 때 로그 출력이 음성 처리를 멈추지 않게 한다(`ARDUINO_USB_CDC_ON_BOOT && ARDUINO_USB_MODE`일 때만).
  `pio run -t envdump`로 m5stack-cores3 환경에서 두 값이 모두 1임을 확인함 → CoreS3에서 실제로 적용된다.
- **이번 범위에서 제외(명시)**: 말하면서 듣기(전이중)는 업스트림에서 GPT-Live(OpenAI) 전용으로 구현돼 있어
  Gemini Live에는 그대로 가져올 수 없다 → 별도 작업으로 검토. SanoTTS(일본어·대용량), M5GFX 버전 고정(현재 표시 문제 없음)도 제외.
  SPIFFS 미포맷 수정(#44)은 이미 `SPIFFS.begin(true)`를 쓰고 있어 불필요.

## 빌드 확인 결과 (2026-12-07)

- `m5stack-cores3-realtime`, `m5stack-cores3-realtime-camera`: 성공.
- `m5stack-core2-realtime`: 실패 — `HeadSensor.cpp`의 `M5.In_I2C.scanID(addr, freq)`가 Core2 환경의 M5Unified 0.2.7에 없음. **HEAD(5e00d64)에서도 같은 오류**(이번 변경과 무관).
- `m5stack-cores3`(비 realtime): 링크 실패 — `BodyShake.cpp`의 `g_inAiMod` 미정의(RealtimeAiMod는 realtime 빌드에만 있음). **HEAD에서도 같은 오류**.
- 두 기존 오류는 이번 범위 밖. 별도 작업으로 고칠지 결정 필요.

## 설계상 주의

- 새 FreeRTOS 태스크를 만들지 않는다. 기존 loop()/servo 태스크/idle 태스크에 tick으로 붙인다.
- 내부 I2C(머리 센서·IMU·근접·카메라 SCCB) 접근은 loop()에서 직렬화된 기존 흐름을 따른다.
- 서보 SCS 버스는 지금도 여러 태스크가 접근한다. 토크 쓰기는 정지 상태에서만 해 충돌 여지를 줄인다.

## 확인 방법

- 단계마다 `pio run -e m5stack-cores3-realtime` 빌드, Flash/RAM 기록.
- 마지막에 `m5stack-core2-realtime`(default_envs)과 `m5stack-cores3`도 빌드해 보드별 ifdef 깨짐 확인(ServoCustom 변경은 모든 보드에 영향).
- 실기: 1) 발화 후·고개 이동 후 유령 쓰다듬기 없음, 실제 쓰다듬기는 반응 2) 정지 시 서보 소리 없음, 손으로 고개 돌려짐, 숙인 자세 유지 3) 넘어뜨리기/뒤집기/세우기 반응

## 되돌리기

- 기능별 설정 끄기: `torqueRelease`, `fallEnabled`, `breath`, `minLevel` 1.
- 커밋은 사용자가 직접 한다(2026-12-07 결정). 단계별로 나눠 커밋하면 단계 단위 revert 가능.
