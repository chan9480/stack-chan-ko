# 말할 때 고개 동작 · 볼륨/밝기 음성 · 듣는 중 시선 · 반응 장식 · 서보 가감속 (+ 테스트) (2026-12-08)

사용자 요청: 남은 목록 3·4·5·6·9·11 진행, 테스트 코드로 검증 가능한 것은 테스트 작성.

## 5번(느린 도구 비동기)은 구현하지 않음
- Gemini Live `behavior: NON_BLOCKING` + `scheduling: WHEN_IDLE`은 현재 모델에서 동작함을 실서버로 확인
  (toolCall 0.9 s → "잠깐만" 음성 1.9 s → 결과 보낸 뒤 결과 음성).
- 그러나 날씨·미세먼지·급식·할일·일정 도구는 이미 `data_refresh_loop`가 5분마다 받아 둔 캐시를 즉시 돌려준다.
  비동기로 바꾸면 "알아볼게" 턴이 하나 더 생겨 오히려 느려진다. 실제 네트워크 도구는 MCP뿐이고 연결된 서버가 0개.

## 변경
- 3: `logic/SpeakMotion.h` + servo 태스크. 발화 중·"행동" 켜짐일 때만. 발화 중 토크 해제 안 함.
- 4: 도구 `get_volume`/`set_volume`/`get_brightness`/`set_brightness`(0~100 %, `logic/DeviceLevels.h`).
  `Brightness.*`: `/display.json` 저장, loop에서 적용(내부 I2C). 웹 "볼륨 · 화면 밝기"에 밝기 슬라이더, `/brightness_get|set`.
- 6: 듣는 중 시선(정면 약간 위). 생각 중 > 듣는 중 > 표정 우선순위를 RoboEyesView 한 곳에서 결정.
- 9: `roboeyes_view_decorate()` — 쓰담 홍조(대각선 빗금 ///, 하트는 사용자 요청으로 뺌), 흔들림 빙글빙글, 넘어짐 땀방울, 세워 줌 홍조.
- 11: SCS 120~500 ms 이동을 25 ms smoothstep 조각으로(`logic/Easing.h`). 피치 클램프도 `logic/ServoSafety.h`로 이동.

## 테스트
- `tests/firmware_logic`: 로직 헤더 호스트 테스트, 실제 `json_Functions` 컴파일·JSON 검증, 배선 계약 테스트, 실서버 도구 호출 테스트.
- 테스트가 잡은 결함: `speak_motion_update`가 난수 생성기를 값으로 받아 상태 있는 생성기면 매번 같은 값 → 참조로 수정.
- `tests/realtime_voice`의 화면 탭 테스트가 `head_double_tapped` 코드 덕에 잘못 통과하던 것을 실제 동작(화면 탭은 듣기 토글 안 함)으로 수정.
