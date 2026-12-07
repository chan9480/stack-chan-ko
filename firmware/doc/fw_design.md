# FW Design Information
Notes on FW design, etc. (stack-chan-ko 0.1.0 기준)

- [Task](#task)
- [stack-chan-ko 동작 설계](#stack-chan-ko-동작-설계)
- [ESP-NOW Remote Control Mod](#esp-now-remote-control-mod)
- [Camera Vision API Providers](#camera-vision-api-providers)
- [Realtime Voice Providers](#realtime-voice-providers)
  - [Avatar Expression](#avatar-expression)
- [Web App](#web-app)
- Flash / RAM budget: see [flash_memory.md](flash_memory.md)


## Task

| Task name | function | Stack size [bytes] | Priority |
| --- | --- | --- | --- |
| loopTask | Arduino loop task (센서 tick: 머리 센서·IMU·화면 터치·배터리 등, 내부 I2C 직렬화) | 8192 | 1 |
| drawLoop | Avatar control | 4 * 1024 | 2 |
| facialLoop | Avatar control | 1024 | 2 |
| lipSync | Lip Sync for avatar| 2048 | 2 |
| servo | 시선 추종 서보, 토크 자동 해제 | 2048 | 1 |
| battery_check | Battery level check | 2048 | 1 |
| idle_motion | 혼자 움직임(표정/행동) | 4096 | 1 |
| gesture | 표정 제스처 시퀀스 재생 | 4096 | 1 |
| motplay | 녹화 모션 재생(재생 중에만 존재) | 3072 | 1 |
| diag_hb | 진단 로그 heartbeat | 3072 | 1 |
| asyncTtsStreamTask | TTS streaming play | 5 * 1024 | 2 |
| webSocketLoopTask | WebSocket processing for LLM Realtime API | 6 * 1024 | 3 |

## stack-chan-ko 동작 설계

### 입력
- **머리 센서** (`HeadSensor.*`, Si12T 3구역, loop에서 20 Hz): 접촉은 어느 구역이든 레벨 ≥ `minLevel`(쓰담 설정, 기본 2).
  - 쓰다듬기: 접촉 후 100 ms 뒤 위치가 40 넘게 이동하거나 1.2 s 유지 → `pet_reaction_fire()`.
  - 탭: ≤ 350 ms, 이동 ≤ 30, 쓰다듬기 아님. 600 ms 안에 두 번 → `ModBase::head_double_tapped()` (AI 모드: 듣기 시작/정지, 자는 중이면 깨우기).
  - 재보정: 부팅 홈 복귀 후, 발화 종료 후(3 s 무접촉, 최소 30 s 간격), 15 s 넘는 연속 접촉 시 강제. 직후 1.5 s 무시.
- **화면 터치** (`ScreenTouch.*`): 누른 쪽 바라보기. AI 모드의 `display_touched`는 밤 모드 깨우기만 하고 듣기를 시작하지 않는다. 좌우 긴 플릭 = 모드 전환.
- **IMU** (`BodyShake.*`, 25 Hz): 흔들림(jerk 점수, 자기 움직임·발화 중 억제)과 넘어짐(학습한 직립 중력 방향 대비 > 70° 2 s = 넘어짐, < 30° 2 s = 복귀, 말하는 중에도 판정).
- **근접 센서** (`Proximity.*`): 초기화와 `proximity_read_raw()`만. 반응·UI 없음(2026-12-07 제거).

### 듣기(마이크) 정책
- 시작 경로: 머리 두 번 톡톡(`RealtimeLLMBase::beginUserConversation`), 그리고 응답 뒤 재개.
- 응답 뒤 재개는 `userConversation`이 참일 때만(`resumeRecordIfUserConversation`). 사용자 대화는 두 번 톡톡 정지, 30 s 무음 타임아웃, 잠들 때 끝난다.
- 스택짱이 먼저 말하는 경로(쓰담·넘어짐·배터리 멘트, 밤 인사, 예약, 카메라 결과, `/speak_now`)는 `pushUserText`로 넣고, 사용자 대화 중이 아니면 응답 뒤 마이크를 켜지 않는다.
- 효과음 재생 전에는 녹음을 멈추고(마이크·스피커 공유), 사용자 대화 중일 때만 재생 뒤 이어서 듣는다.
- 확인음: `sw_tone()` 올라가는 두 음, `sw_tone_off()` 내려가는 두 음, 가상 채널 7·채널 볼륨 128.

### 출력·움직임
- **얼굴**: AI 모드는 `face/RoboEyesView.cpp`(RoboEyes). 표정은 `avatar.getExpression()`을 단일 진실원으로 삼아 반영. 숨쉬기(±4 px, 6.6 s)·미세 단속운동(±1 px)은 그리기 오프셋으로만 적용해 서보 시선에 영향 없음. 깜빡임은 RoboEyes autoblinker가 "눈 깜빡임" 설정을 따름.
- **혼자 움직임** (`IdleMotion.*`): `faceEnabled`(표정: 화면) / `motionEnabled`(행동: 모터). 행동이 꺼지면 대기 중 고개는 정면(`main.cpp` servo 태스크). 발화 후 `quietAfterSec` 동안 표정·제스처를 쉰다.
- **반응 표정** (`reaction_expression`): 반응 전 표정으로 복귀(표정 꺼짐이면 Neutral, 밤이 아닐 때 Sleepy는 Neutral).
- **서보** (`ServoCustom.*`): 이동은 뮤텍스+진행 중 카운터로 감싸고, 정지 300 ms 후 토크 해제(SCS/M5_SCS만, `torqueRelease`). 제스처 후 안정 대기 `GESTURE_SETTLE_MS` 500 ms.

### 설정 저장(SPIFFS)
`/idlemotion.json`, `/petreaction.json`, `/bodyshake.json`, `/touch.json`, `/battery.json`, `/nightmode.json`, `/eyecolor.json`, `/schedules.json`, `/sfx.json`, `/servotrim.json`, `/personas.json`, `/photoframe.json`, `/wifi.json`. 더 이상 읽지 않는 옛 파일: `/proximity.json`, `/idletalk.json`, `/wakeword_rt.json`.

## ESP-NOW Remote Control Mod

> 현재 `init_mod()`에서 `EspNowRemoteMod`는 등록하지 않는다(주석 처리). 아래는 업스트림 구현 메모.

初期実装では `src/mod/EspNowRemote` に Receiver 固定の Mod を追加する。

- Wi-Fi channel は `1` 固定。
- ESP-NOW 受信コールバックでは payload を固定バッファへコピーするだけにし、Serial 出力は Mod の `idle()` で行う。
- 標準 firmware の Sender から受けた場合は Arduino `esp_now` の受信 data でアプリ payload が offset `20` から始まるため、offset `20` を優先して標準 8 byte 形式として decode 表示する。8 byte だけ届く場合は offset `0` から decode する。
- ESP-NOW Remote Mod 実行中は `main.cpp` の Avatar gaze 連動 servo task を抑止し、受信した yaw/pitch を `ServoCustom::moveTo()` に渡す。
- yaw `-1280..1280` は servo x `45..-45` 度へ、pitch `0..900` は servo y `0..-30` 度へ変換する。
- payload の speed は `ServoCustom::moveTo()` の移動時間 ms として渡す。
- laser にはまだ反映しない。
- ESP-NOW Mod 実行中は Wi-Fi channel 変更により Web/FTP/Realtime API と干渉する可能性がある。
- ESP-NOW Mod 離脱時は ESP-NOW を停止し、offline mode でなければ Wi-Fi STA の再接続を最大 5 秒待つ。

## Camera Vision API Providers

- `CameraVision.cpp` owns capture, provider selection, and injection of the returned description into the active Realtime conversation.
- `src/vision/VisionProvider.h` defines the provider boundary; each provider owns its authentication header, request shape, and response parser. OpenAI and Gemini are separate implementations so additional providers can be added without changing camera capture or conversation injection.
- The provider and model are non-secret `vision` settings in `SC_ExConfig.yaml`. The selected provider's API key is `apikey.vision` in `SC_SecConfig.yaml`; an empty key falls back to `apikey.aiservice` only for the legacy OpenAI path.
- Each provider supplies its own root CA to the shared HTTPS helper, which validates TLS before sending the API key.
- Realtime voice API selection remains independent. Gemini camera analysis uses the Gemini Developer API `generateContent` endpoint and does not change Gemini Live voice behavior.

## Realtime Voice Providers

- `llm.provider` selects the realtime voice implementation (`openai` or `gemini`). If absent, legacy `llm.type` values 0 and 3 continue selecting OpenAI Realtime and Gemini Live.
- Both implementations receive the voice API key through `apikey.aiservice`; Gemini Live does not read `apikey.vision`.
- `RealtimeLLMFactory` owns provider construction. A future Grok Live implementation can be added without changing `Robot::initRtLLM` or the shared audio lifecycle.

### Avatar Expression

Realtime API ビルドでは、Function Calling により AI が会話中の感情に合わせて Avatar の表情を変更できる。

- 対象ビルド
  - `REALTIME_API` が定義される PlatformIO 環境。
- 関数名
  - `set_avatar_expression`
- 引数
  - `expression`: `neutral`, `happy`, `angry`, `sad`, `doubt`, `sleepy`
- 実装
  - `src/llm/ChatGPT/FunctionCall.cpp`
  - `m5avatar::Expression` に変換して `Avatar::setExpression()` を呼び出す。
  - `LLMBase.cpp` の `systemRole_realtimeAvatarExpression` で Realtime API の system instructions に利用方針を明示する。
- スコープ
  - `json_Functions` は通常 ChatGPT や Gemini Live からも参照されるため、この関数の schema と実行処理は `#if defined(REALTIME_API)` で限定する。
  - `systemRole_realtimeAvatarExpression` は Realtime 系 LLM の `load_role()` で `systemRole_memory` または `systemRole_noMemory` に追加する。

## Web App
WebAPI.cpp のインラインアセンブラ(マクロ：IMPORT_FILE)で incbinフォルダ内のhtmlファイルやjsファイルをプログラム領域に埋め込む。

- 통합 설정 페이지: `incbin/settings.html` + `settings.js`. `/`, `/settings.html`, `/personalize.html`, `/schedules.html`은 모두 이 페이지를 연다(옛 personalize/schedules 페이지는 통합됨).
- 섹션: 상태, 페르소나(Role·기억), 발화·예약, 머리 조작, 볼륨, 혼자 움직임(표정/행동), 쓰다듬기, 흔들림, 넘어짐, 화면 터치, 배터리, 밤 모드, 눈 색, 효과음, 포토프레임, WiFi.
- 각 섹션은 `/xxx_get`(JSON) · `/xxx_set`(POST JSON) 쌍을 쓴다. 흔들림·넘어짐은 같은 `/shake_get`·`/shake_set`을 부분 키로 나눠 저장.
- 진단: `/status`(버전·세션·센서·서보·메모리), `/head_sensor_debug`, `/shake_debug`.
- 기억: `/memory_get`, `/memory_set`, `/memory_clear`.
