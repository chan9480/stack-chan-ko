# 업스트림 (Upstream) 관계

`stack-chan-ko`는 아래 업스트림 펌웨어를 베이스로 포크·커스터마이즈한 저장소입니다.

## 출처

- **베이스 펌웨어**: [ronron-gh/AI_StackChan_Ex](https://github.com/ronron-gh/AI_StackChan_Ex) (MIT, Copyright 2024 motoh)
- **포크 기준 커밋**: `74da93e` ("Add ESP-NOW remote mod Codex log", 2026-05-25, 업스트림 버전 0.21.0)
- **이 포크 버전**: 0.1.1 (업스트림 번호와 별개)
- 베이스를 평탄화(flatten)해 가져온 뒤 한국어/가족용 기능을 추가했습니다.

상위 개념 프로젝트: [meganetaaan/stack-chan](https://github.com/meganetaaan/stack-chan).

## 우리가 추가/변경한 것

- 한국어 전용 페르소나 시스템 + 프리셋(기본/여자친구/친구/비서), 장기 기억(update_memory)
- Gemini Live 실시간 음성(안정화: 세션 재개·재연결·워치독), provider 선택(OpenAI/Gemini), 카메라 설명 provider 선택
- [FluxGarage RoboEyes](https://github.com/FluxGarage/RoboEyes) 기반 도형 눈 얼굴 (GPL-3.0), 감정별 눈 색, 숨쉬기·미세 움직임
- 감정 표정 + 서보 제스처, 혼자 움직임(표정/행동 분리), 정지 시 서보 토크 해제
- StackChan 몸체 센서: 머리 터치(쓰다듬기·두 번 톡톡으로 대화 시작/끝, 자동 재보정), IMU(흔들림·넘어짐), 배터리 반응
- 대화 정책: 사용자가 시작한 대화에서만 대답 뒤 계속 듣기
- 외부 데이터 도구(날씨·미세먼지·NEIS 급식·Nexusive 할일/일정)
- 머리 모션 레코더(웹 조이스틱 녹화/재생) + 효과음 연동, 예약 메시지·알람
- 통합 한국어 웹 설정 페이지(`settings.html`)
- CoreS3 SD+LCD 공유 SPI 버스 충돌 수정, 효과음 노이즈 수정 등
- 업스트림 이후 변경 중 반영: #48 USB 시리얼 로그 정지 수정(`Serial.setTxTimeoutMs(0)`)

제거한 업스트림 기능(이 포크의 CoreS3 실시간 빌드 기준): SimpleVox 호출어(`-DENABLE_WAKEWORD` 해제).
이 포크에서 넣었다가 뺀 기능: 근접 반응(센서 접근 코드만 유지), 먼저 말 걸기, 실시간 호출어, 밤 모드("잘 자" 잠자기 포함).

상세 구현 기록은 `firmware/doc/codex/` 에 있습니다(시간순 이력 — [안내](firmware/doc/codex/README.md)).

## 업스트림 변경 동기화 방법

1. 업스트림을 별도로 클론: `git clone https://github.com/ronron-gh/AI_StackChan_Ex.git`
2. 기준 커밋 이후 변경 확인: `git diff 74da93e..origin/main`
3. 필요한 변경을 이 트리에 hand-merge / cherry-pick.

라이선스: 베이스는 MIT이나, RoboEyes(GPL-3.0) 포함으로 이 저장소 전체는 GPL-3.0-or-later. `NOTICE.md`·`LICENSE` 참조.
