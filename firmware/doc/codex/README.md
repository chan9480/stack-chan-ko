# doc/codex — 작업 계획서·기록 (이력)

이 폴더는 `AGENTS.md`의 작업 절차에 따라 남긴 **시간순 이력**입니다. 현재 동작의 기준 문서가 아닙니다.
현재 동작은 루트 [README](../../../README.md)와 [fw_design.md](../fw_design.md)를 보세요.

- `steering/YYYYMMDD-*.md`: 작업 전 계획서(목적·범위·확인 방법). 나중 계획서가 앞의 내용을 바꾸거나 없앨 수 있습니다.
- `log/`: 작업 로그.

## 나중에 바뀌거나 없어진 내용 (2026-12-08 기준)

| 이전 기록에 나오는 것 | 현재 |
|---|---|
| 실시간 호출어(웨이크워드), SimpleVox (`20261205-pet-wakeword-status.md` 등) | 삭제. `-DENABLE_WAKEWORD` 해제 (`20261207-remove-wakeword-auto-resume.md`) |
| 근접센서 반응(눈 커짐·깜짝·다가오면 인사) (`log20260529-lifelike-settings.md` 등) | 삭제, 센서 접근 코드만 유지 (`20261207-remove-proximity-reaction.md`) |
| 먼저 말 걸기·농담(IdleTalk) | 삭제 (`20261207-remove-idle-talk.md`) |
| 화면 탭으로 듣기 시작/정지, "터치하면 시작" 문구 | 머리 두 번 톡톡, 대기 문구 없음 (`20261207-head-double-tap-listen.md`) |
| 단일 "자동 움직임" 스위치 | 표정(화면)/행동(모터) 분리 (`20261207-idle-face-motion-split.md`) |
| 흔들림 반응의 말하기·멘트, 뒤집힘 별도 상태 | 흔들림은 말 없음, 뒤집힘은 넘어짐에 합침 (`20261207-split-shake-fall-ui.md`) |
| 응답이 끝나면 항상 다시 듣기, 자고 일어나면·효과음 뒤 다시 듣기 | 사용자가 시작한 대화에서만 다시 듣기 (`20261207-listen-only-user-conversation.md`) |
| 반응 후 항상 Neutral 복귀 (`5e00d64`) | 반응 전 표정으로 복귀 (`20261207-liveliness-sensors.md`) |
| 1000 Hz 비프음 | 두 음 차임, 볼륨 절반 |
| 밤 모드(화면 어둡게·졸린 표정·취침 인사·수면 눈·"잘 자" 잠자기) | 삭제, 밝기 180 고정 (`20261208-night-removal-interrupt-led-servo-safety.md`) |
