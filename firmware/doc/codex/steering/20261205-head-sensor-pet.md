# Head Sensor Petting

## 목적

M5Stack StackChan 몸체의 머리 센서(Si12T, 3구역)로 쓰다듬기를 감지하고, 화면 터치와 이름을 분명히 구분한다.

## 범위

- `HeadSensor.*` 추가: 내부 I2C 0x68 Si12T를 원본 StackChan 펌웨어와 같은 순서·값으로 초기화(전 채널 활성, CTRL2 0x0F→0x07, CTRL1 0x22, 감도 0x33), 50 ms마다 출력 레지스터를 읽는다. 접촉 위치가 100 ms 뒤 40 이상 움직이거나(쓸기) 1.2초 넘게 접촉하면 `pet_reaction_fire()`.
- 이름 구분: 화면 터치는 `ScreenTouch`(`screen_touch_*`, `/screen_touch_get|set`), 머리 센서는 `HeadSensor`(`head_sensor_*`, 상태 `headSensor`). 화면 터치 설정 파일 `/touch.json`은 호환을 위해 유지.
- 쓰다듬기 반응(`PetReaction`)은 머리 센서 전용. 켜기·민감도·말하기·멘트가 모두 머리 센서에 연동되며, 민감도 1~10은 Si12T 감도 레벨 7~0에 대응(데이터시트: 레벨 0이 가장 민감, 6 → 레벨 3 = 원본). 저장 즉시 센서에 반영. 화면 문지르기로 쓰다듬기가 실행되던 기능은 제거.
- 몸체 흔들림 반응(`BodyShake`)을 별도 기능으로 분리: 가속도 jerk 연속 횟수로 들어 올리기·흔들기 감지, 놀란 표정(Doubt), 자체 켜기(기본 꺼짐)·민감도·말하기·멘트, `/shake_get|set|debug`, 효과음 이벤트 `shake`.
- (이전 IMU 쓰다듬기 판정 근거) 실측: 로봇 자체 고개 움직임 자이로 최대 ~96°/s > 부드러운 쓰다듬기 중앙값 ~37°/s, jerk는 대기 ~0.006 g vs 쓰다듬기 ~0.30 g.
- 모드 전환 플릭은 화면 폭 40% 이상일 때만.
- 진단: `/pet_debug`, `/head_sensor_debug`, `/status`에 모드·밤 모드·머리 센서.

## 검증

- 머리 센서 3구역 모두 접촉 레벨 확인, 쓸기/올려두기로 반응 6회 발생, IMU 오발동 0회.
