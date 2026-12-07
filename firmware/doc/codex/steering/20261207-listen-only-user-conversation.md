# 응답 뒤 자동 "듣는 중"은 사용자가 시작한 대화에서만 (사용자 요청 2026-12-07)

## 문제

Gemini 응답이 끝나면(turnComplete) 항상 마이크를 다시 켰다. 그래서 스택짱이 먼저 말한 경우
(쓰담·넘어짐·배터리 멘트, 밤 인사, 예약, 카메라 결과)에도 말이 끝나면 "듣는 중"이 됐다 → 버그로 판단.

## 변경

- `RealtimeLLMBase`: `userConversation` 플래그 + `beginUserConversation()` / `endUserConversation()` /
  `resumeRecordIfUserConversation()`.
  - 시작: 머리 두 번 톡톡으로 듣기 시작(`RealtimeAiMod::toggleRealtimeRecord`).
  - 끝: 두 번 톡톡으로 정지, 30초 듣기 타임아웃, 잠들 때.
- 응답 뒤 재시작 지점(Gemini turnComplete, 말하는 중 연결 끊김, OpenAI 응답 종료, TTS 빌드 response_done)을
  모두 `resumeRecordIfUserConversation()`으로 교체.
- `Sfx`: 효과음 때문에 멈춘 듣기는 사용자 대화 중일 때만 이어서 듣기.
- 사용자 대화 중에 스택짱이 먼저 말하는 이벤트가 끼어들면, 그 대답 뒤에는 대화가 이어지므로 다시 듣는다.
