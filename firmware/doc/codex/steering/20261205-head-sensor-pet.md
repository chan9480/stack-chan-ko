# Head Sensor Petting

## 목적

M5Stack StackChan 몸체의 머리 센서(Si12T, 3구역)로 쓰다듬기를 감지하고, 화면 터치와 이름을 분명히 구분한다.

## 범위

- `HeadSensor.*` 추가: 내부 I2C 0x68 Si12T를 원본 StackChan 펌웨어와 같은 순서·값으로 초기화(전 채널 활성, CTRL2 0x0F→0x07, CTRL1 0x22, 감도 0x33), 50 ms마다 출력 레지스터를 읽는다. 접촉 위치가 100 ms 뒤 40 이상 움직이거나(쓸기) 1.2초 넘게 접촉하면 `pet_reaction_fire()`.
- 이름 구분: 화면 터치는 `ScreenTouch`(`screen_touch_*`, `/screen_touch_get|set`), 머리 센서는 `HeadSensor`(`head_sensor_*`, 상태 `headSensor`). 화면 터치 설정 파일 `/touch.json`은 호환을 위해 유지.
- IMU 쓰다듬기는 자이로 회전 대신 가속도 변화량(jerk) 연속 횟수로 판정. 실측: 로봇 자체 고개 움직임 자이로 최대 ~96°/s > 부드러운 쓰다듬기 중앙값 ~37°/s, jerk는 대기 ~0.006 g vs 쓰다듬기 ~0.30 g.
- 모드 전환 플릭은 화면 폭 40% 이상일 때만.
- 진단: `/pet_debug`, `/head_sensor_debug`, `/status`에 모드·밤 모드·머리 센서.

## 검증

- 머리 센서 3구역 모두 접촉 레벨 확인, 쓸기/올려두기로 반응 6회 발생, IMU 오발동 0회.
