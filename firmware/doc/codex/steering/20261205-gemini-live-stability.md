# Gemini Live Stability

## 목적

Gemini Live provider에서 먼저 말 걸기·쓰다듬기·충전 반응 같은 생명감 기능이 오래 켜 두어도 안정적으로 동작하게 한다. 로봇 로그에서 확인한 SD 읽기 크래시도 함께 고친다.

## 범위

1. `FunctionCall.cpp`의 `nexusive_key()`가 CoreS3 LCD/SD 공유 SPI 버스 잠금 없이 SD를 읽어 `ff_sd_status` 실패 → 빈 YAML 파싱 → YAMLDuino LoadProhibited 크래시가 난다. `sd_bus_lock()`으로 감싸고, 빈 내용이면 파싱하지 않으며, 실패 시 다음 갱신 때 다시 읽는다.
2. `GeminiLive`에 OpenAI Realtime과 같은 응답 watchdog(먼저 말하기 후 `turnComplete`가 오지 않으면 재연결)과 `requestReconnect()`(웹 페르소나 전환 즉시 반영)를 추가한다.
3. Gemini setup에 `thinkingConfig.thinkingBudget: 0`을 넣어 응답 지연을 줄이고, 모델이 말하지 않은 턴의 `turnComplete`에서는 마이크/스피커 전환과 audio mutex 해제를 하지 않는다.
4. Live API 연결 수명 제한에 대비해 `sessionResumption`(handle 저장 후 재연결 시 전달), `contextWindowCompression.slidingWindow`, `goAway` 처리(발화 중이 아닐 때 재연결)를 추가한다.

## 설계상 주의

- 모든 webSocket 접근은 WebSocket 태스크(`onWebSocketTick` / 이벤트 콜백)에서만 한다.
- 재연결 시 진행 중 발화가 있으면 기존 DISCONNECTED 처리로 스피커→마이크 복구를 한다.
- OpenAI provider 코드는 변경하지 않는다.

## 검증

- `tests/realtime_voice` 오프라인 테스트.
- Gemini API 키로 thinkingConfig/sessionResumption/contextWindowCompression 포함 setup이 `setupComplete`를 받는지 확인.
- `m5stack-cores3-realtime` PlatformIO 빌드, USB 업로드, 로봇에서 `/speak_now` 및 부팅 로그 확인.
