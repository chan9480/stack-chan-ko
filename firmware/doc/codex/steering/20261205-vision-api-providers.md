# 카메라 이미지 분석 API provider 확장

## 목적

카메라 이미지 분석이 Google AI Studio의 Gemini Developer API 키로 동작하도록 확장한다. 기존 OpenAI 경로도 유지하고, 이후 Grok 같은 provider를 같은 경계에 추가할 수 있도록 요청 형식과 인증/응답 처리를 분리한다.

## 현재 동작

- `CameraVision.cpp`가 `gpt-4o-mini` Chat Completions 요청을 직접 만들고 OpenAI endpoint로 전송한다.
- 키는 `robot->llm->param.api_key`를 공유한다. Realtime 음성 대화와 카메라 분석은 별도 provider를 선택할 수 없다.
- `camera_vision_look()` 결과는 설명 텍스트를 현재 realtime 대화에 주입한다.

## 범위

- 카메라 분석 provider 경계와 OpenAI/Gemini 구현을 둔다.
- provider 선택과 모델 설정은 비밀 정보가 아닌 일반 설정으로 둔다.
- provider API 키는 `SC_SecConfig.yaml`의 비밀 설정에서 읽으며, Realtime 대화 키와 분리한다. 기존 설정을 쓰는 사용자에 대해서는 카메라 provider의 기본값과 필요한 fallback을 호환되게 정한다.
- HTTPS 요청은 provider별 root CA로 인증서를 검증한다.
- Gemini 요청은 이미지와 지시문을 함께 보내고, 응답에서 텍스트 설명을 추출해 기존 realtime 대화 흐름으로 전달한다.
- 테스트 코드는 펌웨어와 분리된 저장소 루트 `tests/vision_api/`에 둔다. 일반 테스트는 네트워크와 키 없이 요청 구성/응답 파싱을 검증하고, 별도 통합 테스트는 환경변수로 제공한 API 키와 이미지 fixture로 실제 provider endpoint를 호출한다.
- 사용법과 필요한 설정을 카메라 기능 문서 및 설정 예제에 반영한다.

## 이번 범위에서 제외

- Grok API 구현은 추가하지 않는다. 이후 새 provider 클래스를 추가하고 설정에 연결할 수 있도록 구조만 준비한다.
- Realtime 음성 대화의 provider/model 선택은 변경하지 않는다.
- API 키를 저장소, 테스트 fixture, 로그에 기록하지 않는다.

## 대상 파일

- `firmware/src/CameraVision.cpp` 및 새 provider 인터페이스/구현 파일
- `firmware/src/StackchanExConfig.*` 및 관련 설정 구조체
- `Copy-to-SD/yaml/SC_SecConfig.yaml`와 예제 설정
- `doc/gpt4o_cores3camera.md` 및 영어 문서
- `firmware/doc/fw_design.md`
- `tests/vision_api/`의 독립 테스트 코드와 사용 설명

## 확인 방법

- 키 없이 실행 가능한 테스트로 provider 요청 JSON, 인증 헤더 구성, 응답 텍스트 추출과 오류 처리를 확인한다.
- `GEMINI_API_KEY`를 환경변수로 제공한 경우 이미지가 포함된 Gemini Developer API 통합 테스트를 실행하고 HTTP 상태 및 비어 있지 않은 텍스트 응답을 확인한다. OpenAI 호환 동작도 회귀 확인한다.
- 관련 PlatformIO 환경을 빌드해 CoreS3 realtime 카메라 빌드와 기존 realtime 구성이 유지되는지 확인한다.
- 실제 장치 카메라 캡처 및 음성 대화 주입은 하드웨어가 연결된 경우에만 별도 확인한다.
