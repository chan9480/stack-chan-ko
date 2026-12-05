# Realtime Voice Providers

## 목적

Google AI Studio Gemini API 키를 CoreS3 실시간 음성 대화에서 쓸 수 있도록 provider 선택과 키 경로를 분명하게 한다. 기존 OpenAI Realtime 설정과 `llm.type` 기반 설정은 계속 지원하고, 향후 Grok Live 구현을 별도 provider로 추가할 수 있게 한다.

## 범위

- `llm.provider` 문자열 설정과 realtime LLM factory를 추가한다.
- `apikey.aiservice`를 선택된 음성 provider의 키로 사용한다. `apikey.vision`은 음성 인증에 사용하지 않는다.
- Gemini Live와 OpenAI Realtime 설정 문서 및 별도 voice 테스트를 추가한다.

## 검증

- `tests/realtime_voice` 오프라인 provider 선택 계약 테스트를 실행한다.
- Gemini API 키가 있는 경우 Live WebSocket 설정 핸드셰이크 테스트를 실행한다.
- CoreS3 realtime-camera PlatformIO 빌드와 USB 업로드를 확인한다.
