# 플래시 / 메모리 예산

기능을 추가할 때 플래시(앱 파티션)와 RAM 사용량을 확인하기 위한 메모.
빌드 로그의 `RAM:` / `Flash:` 줄을 아래 기록 표에 남겨 증감을 추적한다.

## 파티션 (`my_cores3_16MB.csv`, CoreS3 16MB)

| 이름 | 종류 | 오프셋 | 크기 | 용도 |
|---|---|---|---|---|
| nvs | data/nvs | 0x9000 | 20KB | NVS |
| otadata | data/ota | 0xE000 | 8KB | OTA 상태 |
| app0 | app/ota_0 | 0x10000 | 6.4MB (0x640000) | 실행 펌웨어 |
| app1 | app/ota_1 | 0x650000 | 6.4MB (0x640000) | OTA 예비 영역 |
| spiffs | data/spiffs | 0xC90000 | 3.3MB (0x340000) | 설정 JSON 등 |
| fr | data | 0xFD0000 | 128KB | |
| coredump | data/coredump | 0xFF0000 | 64KB | 코어덤프 |

## 현재 기준값

| 날짜 | 환경 | Flash (app) | RAM (내부) | 비고 |
|---|---|---|---|---|
| 2026-12-07 | m5stack-cores3-realtime | 2,769,233 B / 6,553,600 B (42.3%) | 76,220 B / 327,680 B (23.3%) | idle/gesture 대기시간 조정 후 |
| 2026-12-07 | m5stack-cores3-realtime | 2,770,681 B (42.3%) | 76,292 B (23.3%) | +머리 센서 재보정·강도 필터 (+1.4 KB) |
| 2026-12-07 | m5stack-cores3-realtime | 2,773,277 B (42.3%) | 76,316 B (23.3%) | +토크 해제·눈 숨쉬기/미세 움직임·깜빡임 설정 (+2.6 KB) |
| 2026-12-07 | m5stack-cores3-realtime | 2,778,129 B (42.4%) | 76,412 B (23.3%) | +표정 복귀·넘어짐/뒤집힘 (+4.9 KB) |
| 2026-12-07 | m5stack-cores3-realtime | 2,778,169 B (42.4%) | 76,412 B (23.3%) | +업스트림 #48 Serial TX timeout |
| 2026-12-07 | m5stack-cores3-realtime | 2,778,481 B (42.4%) | 76,436 B (23.3%) | 검토 반영(넘어짐 멘트 대기·깜빡임 독립) — 이번 작업 최종 |
| 2026-12-07 | m5stack-cores3-realtime | 2,769,457 B (42.3%) | 76,380 B (23.3%) | 근접 반응 제거·두 번 톡톡·차임 |
| 2026-12-07 | m5stack-cores3-realtime | 2,493,649 B (38.1%) | 70,160 B (21.4%) | 호출어 삭제(-DENABLE_WAKEWORD 해제, SimpleVox 제외) −276 KB |
| 2026-12-07 | m5stack-cores3-realtime | 2,484,581 B (37.9%) | 70,048 B (21.4%) | **0.1.0** — 먼저 말 걸기 삭제, 흔들림/넘어짐 분리, 사용자 대화에서만 다시 듣기 |
| 2026-12-07 | m5stack-cores3-realtime-camera | 2,849,913 B (43.5%) | 89,060 B (27.2%) | 같은 시점, 카메라 빌드 참고값 |

새 기능을 넣으면 이 표에 한 줄씩 추가한다.

## 주의 사항

- **OTA 코드 없음.** 2026-12-07 기준 `src`에 `Update.begin` / `ArduinoOTA` / `esp_ota_begin`이 없다.
  따라서 app1(6.4MB)은 현재 쓰이지 않는다. 앱이 6.4MB를 넘어야 하면 app1을 없애고 app0을 늘릴 수 있다.
  단, 나중에 무선 업데이트(OTA)를 넣을 계획이면 app1은 유지해야 한다.
- **파티션 테이블을 바꾸면 SPIFFS가 지워진다.** `/wifi.json`, `/personas.json`, `/schedules.json`,
  `/idlemotion.json` 등 설정이 모두 사라지므로 반드시 백업 후 변경한다. 정말 필요할 때만 바꾼다.
- **플래시보다 RAM/태스크 스택이 먼저 빠듯해진다.** 기능마다 새 FreeRTOS 태스크를 만들면 내부 RAM이
  빠르게 줄어든다. 가능하면 기존 태스크(idle_motion, 메인 loop 등)에 붙인다. 큰 버퍼는 PSRAM에 둔다.

## 앞으로 넣을 기능의 예상 플래시 영향 (추정치 — 실제 빌드로 확인할 것)

| 규모 | 기능 |
|---|---|
| 거의 없음 (수~수십 KB) | LED 링 상태 표시, 말할 때 고개 미세 동작, 서보 가감속, 볼륨·밝기 도구, 호감도, 프라이버시 수면, 고개 움직이기 function call, 프레임 차분 움직임 추적(카메라 드라이버는 이미 포함) |
| 조금 (수십 KB) | 모음별 입모양 립싱크(FFT) |
| 큼 (MB 단위 가능) | esp-dl 얼굴 추적(라이브러리+모델), 기기 내 TTS(음성 모델) |
| 플래시보다 RAM/CPU 부담 | 전이중(full-duplex) 대화 |

## 확인 방법

```sh
~/.platformio/penv/bin/pio run -e m5stack-cores3-realtime 2>&1 | grep -E "^(RAM|Flash):"
```
