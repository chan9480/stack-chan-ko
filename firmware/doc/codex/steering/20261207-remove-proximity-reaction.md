# 근접 반응 제거 (센서 접근 코드만 유지) + 대기 안내 문구 제거

## 목적 (사용자 요청 2026-12-07)

- "가까이 가면 반응" 기능을 웹 UI와 실제 동작 모두에서 없앤다. LTR-553 근접 센서에 접근하는 코드만 남긴다.
  나중에 코드로 쓸 수는 있어도 UI로 다시 추가하지 않는다.
- 대기 중 안내 문구("머리를 두 번 톡톡하면 시작")를 없앤다. "듣는 중..."만 표시.

## 변경

- `Proximity.*`: 설정/JSON/SPIFFS(`/proximity.json`)/tick/눈 커짐/깜짝 반응 제거.
  남긴 API: `proximity_init()`, `proximity_is_detected()`, `proximity_read_raw()`(카메라 사용 중이면 -1).
  `loop()`의 `proximity_tick()` 호출 제거(센서는 초기화만, 폴링 없음).
- `WebAPI`: `/prox_get`, `/prox_set` 제거.
- `IdleTalk`: "다가오면 인사하기"(approachEnabled/QuietSec/Prompts, `idle_talk_on_approach`) 제거.
- 웹: 근접센서 섹션, 먼저 말 걸기의 "다가오면 인사하기" 항목, 효과음 이벤트 "다가옴"·"깜짝" 제거.
- `Sfx` 기본 사운드 "다가옴(hello.mp3, approach)" → "인사(hello.mp3, 이벤트 없음)". 기존 SPIFFS 설정의 approach 이벤트는 더 이상 발생하지 않음.
- 대기 문구: `RealtimeAiMod` 상태 문구 "" (듣는 중일 때만 "듣는 중..."), `RealtimeLLMBase` 아바타 말풍선도 "".

## 남는 파일

- 기기 SPIFFS의 `/proximity.json`은 읽지 않으므로 무해(남아 있어도 됨).
