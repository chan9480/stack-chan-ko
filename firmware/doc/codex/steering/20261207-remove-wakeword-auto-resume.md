# 호출어 삭제 + 자동 듣기 재시작 두 가지 제거 (사용자 요청 2026-12-07)

## 이유

- 호출어: 마이크 음성인식 품질이 낮아 실사용 불가 → 기능과 웹 UI 모두 삭제.
- 자고 일어났을 때 / 효과음 뒤 자동 "듣는 중" 재시작: 불필요.

## 변경

- `src/WakeWordRt.*` 삭제. `main.cpp`의 init/tick, `WebAPI`의 `/wakeword_*` 4개와 `/status`의 `wakeword`, `RealtimeAiMod`의 등록 안내 문구 제거.
- 웹: "호출어" 섹션, 상태 패널 "호출어" 줄 제거.
- `platformio.ini`: `m5stack-core2`·`m5stack-cores3` env의 `-DENABLE_WAKEWORD` 주석 처리
  → 업스트림의 `driver/WakeWord*`(SimpleVox)와 함수 호출 `register_wakeword`/`wakeword_enable`/`delete_wakeword`가 빌드에서 빠짐(소스는 업스트림 코드라 유지).
  플래시 약 276 KB 감소(2,769,457 → 2,493,649 B).
- `RealtimeAiMod::nightListenGuard`: 잠들 때 녹음 정지는 유지, 깨어날 때 재시작 제거.
- `Sfx`: 효과음 재생 전 녹음 정지는 유지(마이크·스피커 공유), 재생 후 재시작 제거.

## 남는 것

- 기기 SPIFFS의 `/wakeword_rt.json`, 호출어 인덱스 파일은 더 이상 읽지 않음(무해).
- 듣기 시작 경로: 머리 두 번 톡톡, 그리고 스택짱 응답이 끝난 뒤 자동 재시작(Gemini turnComplete).
