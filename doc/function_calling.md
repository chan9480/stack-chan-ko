# Function Calling (AI가 쓰는 도구)

Function Calling은 LLM이 미리 정의된 함수(도구)의 이름과 인자를 골라 주면, 로봇(M5Stack)이 그 함수를 실행하고 결과를 다시 LLM에게 돌려주는 방식입니다.
도구 정의와 구현은 `firmware/src/llm/ChatGPT/FunctionCall.cpp`에 있습니다(Gemini Live·OpenAI Realtime 공통).

## 실시간 빌드(`m5stack-cores3-realtime`)에서 쓸 수 있는 도구

| 도구 | 하는 일 | 말 예시 |
|---|---|---|
| `get_time` / `get_date` / `get_week` | 지금 시각·날짜·요일 | "지금 몇 시야?" |
| `timer` / `timer_change` | 타이머(알람·전원 끄기) 설정, 취소 | "3분 타이머 맞춰줘" |
| `get_weather` | 날씨 (wttr.in) | "오늘 날씨 어때?" |
| `get_air_quality` | 미세먼지 (에어코리아 또는 공개 프록시) | "미세먼지 어때?" |
| `get_school_meal` | 학교 급식 (NEIS) | "오늘 급식 뭐야?" |
| `get_todos` / `get_schedules` | 할일·일정 (Nexusive, 키가 있을 때) | "오늘 할일 알려줘" |
| `play_sound` | SD 효과음 재생 | "생일 축하 노래 틀어줘" |
| `get_volume` / `set_volume` | 스피커 볼륨 0~100% 확인·설정 | "소리 좀 줄여줘" |
| `get_brightness` / `set_brightness` | 화면 밝기 0~100% 확인·설정(0%도 눈은 보임) | "화면 조금 어둡게" |
| `set_avatar_expression` | 대화 감정에 맞춰 표정 바꾸기 | (AI가 스스로 호출) |
| `update_memory` | 장기 기억 저장 (기억 기능이 켜져 있을 때) | (AI가 스스로 호출) |

- 지역·학교 값은 README의 *지역·학교 정보 변경*을 참고해 바꿔야 합니다.
- MCP 서버의 도구도 추가로 쓸 수 있습니다. [MCP 설정](mcp.md)
- 날씨·미세먼지·급식·할일·일정은 백그라운드에서 5분마다 받아 둔 값을 돌려주므로 도구 실행은 즉시 끝납니다.
- 도구 목록 JSON은 `tests/firmware_logic`에서 실제 빌드 설정으로 컴파일해 검증합니다.

## 이 포크에서 쓰지 않는 업스트림 도구

- 호출어(웨이크워드) 등록·켜기·삭제: 호출어 기능을 빌드에서 뺐습니다(`-DENABLE_WAKEWORD` 해제).
- 잠자기(`set_sleep_mode`, "잘 자"): 밤 모드와 함께 삭제(2026-12-08).
- 리마인더(`reminder`)·`ask` 등 확장 도구: `USE_EXTENSION_FUNCTIONS`가 꺼져 있어 빌드되지 않습니다. 대신 웹 설정의 예약 메시지를 씁니다.
