# Realtime API

- [概要](#概要)
- [設定方法](#設定方法)
  - [YAMLの設定① (Wi-Fi、APIキー)](#yamlの設定-wi-fiapiキー)
  - [YAMLの設定② (LLM)](#yamlの設定-llm)
  - [YAMLの設定③ (サーボ)](#yamlの設定-サーボ)
  - [ビルド＆書き込み](#ビルド書き込み)
- [使い方](#使い方)
  - [실시간 대화](#실시간-대화)
- [Function Calling及びMCP](#function-calling及びmcp)
- [TTSとの組み合わせ (OpenAI Realtimeのみ)](#ttsとの組み合わせ-openai-realtimeのみ)
  - [設定方法](#設定方法-1)

## 概要
Realtime APIを利用することで、従来よりもリアルタイムに近い応答速度で会話を楽しむことができます。OpenAI Realtime API 及び Gemini Live APIに対応しています。  

## 設定方法
Realtime APIを有効にするために次の設定を行います。

・YAMLファイル（3種類）を作成しSDカードに保存(※)  
・ビルド＆書き込み

> ※ AtomS3RはSDカード非対応のため、SPIFFSにYAMLファイルを書き込みます。書き込み方法は[こちら](./atoms3r.md)を参照ください。

### YAMLの設定① (Wi-Fi、APIキー)
SDカードフォルダ：/yaml  
ファイル名：SC_SecConfig.yaml

Wi-FiパスワードとAPIキー(aiservice)を設定します。STTとTTSは使用しないため設定不要です。

```yaml
wifi:
  ssid: "********"
  password: "********"

apikey:
  stt: "********"       # ApiKey of SpeechToText Service (OpenAI Whisper/ Google Cloud STT 何れかのキー)
  aiservice: "********" # 선택한 음성 provider 키 (OpenAI Realtime / Gemini Live)
  tts: "********"       # ApiKey of TextToSpeech Service (VoiceVox / ElevenLabs / OpenAI 何れかのキー)
```

### YAMLの設定② (LLM)
SDカードフォルダ：/app/AiStackChanEx  
ファイル名：SC_ExConfig.yaml

Realtime音声providerを `llm.provider` で選択します。OpenAI Realtimeは `openai`、Google AI Studioの音声対話は `gemini` を指定してください。旧設定では `llm.type: 0` がOpenAI、`llm.type: 3` がGemini Liveとして引き続き利用できます。
enableMemory=true にすると長期記憶（SPIFFSに要約を記録）が有効になります。  
長期記憶に関する詳細は[基本的な使用方法](basic_usage.md)の 3.パーソナライズ を参照ください。

```yaml
llm:
  type: 0               # 既存設定との互換用
  provider: "gemini"    # openai または gemini
  enableMemory: true    # true で長期記憶を有効化
```

`SC_SecConfig.yaml` の `apikey.aiservice` には、選択した音声providerのAPIキーを設定します。Geminiの音声会話にはGoogle AI StudioのGemini APIキーをここに設定してください。`apikey.vision`はカメラ分析用の別設定です。新しいproviderは独立クラスとして追加し、Realtime LLM factoryに登録します。

### YAMLの設定③ (サーボ)
SDカードフォルダ：/yaml  
ファイル名：SC_BasicConfig.yaml

サーボの種類、ポート等を[基本的な利用方法 2.1.YAMLによる初期設定](./basic_usage.md#sc_basicconfigyaml)に従い設定します。サーボを使わない場合は省略して問題ありません。

### ビルド＆書き込み
下図のように、VSCode(Platformio)のGUIで"env:m5stack-xxx-realtime"を選択してビルド＆書き込みを実行します。  

![](../images/realtime_api_select_env.png)


## 使い方

> 이 절은 stack-chan-ko(StackChan 키트, CoreS3) 기준입니다.

### 실시간 대화
1. 부팅 후 RoboEyes 눈이 나타나면 Gemini Live(또는 OpenAI) 세션에 연결됩니다. 대기 중에는 화면에 안내 문구가 없습니다.
2. **머리 위 터치 센서를 짧게 두 번 톡톡** 두드리면 올라가는 차임과 함께 화면 아래에 "듣는 중..."이 뜨고 대화가 시작됩니다. 다시 두 번 톡톡하면 내려가는 차임과 함께 멈춥니다.
3. 스택짱이 대답을 마치면 다시 듣습니다. 이 "대답 뒤 계속 듣기"는 사용자가 두 번 톡톡으로 시작한 대화에서만 동작합니다. 쓰다듬기·넘어짐·배터리 멘트, 취침 인사, 예약 안내처럼 스택짱이 먼저 말한 뒤에는 마이크가 켜지지 않습니다.
4. 30초 동안 말이 없으면 대화가 끝납니다.
5. 스택짱이 말하는 중에 두 번 톡톡하면 말을 끊고 바로 듣습니다.

- 화면 터치는 누른 쪽을 바라보기만 하고 대화를 시작하지 않습니다.
- 웹 설정의 "지금 발화"(`/speak_now`)나 예약 메시지로 스택짱이 먼저 말하게 할 수 있습니다.

## Function Calling及びMCP
Function Callingと、Function Callingを応用して実装したMCPも使用可能です。Function Callingはデフォルトで時計、アラーム機能が有効になっており、「今何時？」や「3分のアラームをセットして」という要求に応えることができます。MCPはLinux PCでMCPサーバを起動し、YAMLで接続先MCPサーバの設定をする必要があります。詳細は[こちら](mcp.md)を参照ください。

## TTSとの組み合わせ (OpenAI Realtimeのみ)
VOICEVOX等（※）のTTSを組み合わせることで、お好みの声に変更することができます（ただし、応答の遅延は若干増えます）。

> ※動作確認はVOICEVOXとAquesTalkで行っています。デバイス毎の対応状況は次の通りです（SRAM容量などによる制約）
> |デバイス|VOICEVOX|AquesTalk|
> |---|---|---|
> |Core2|×|〇|
> |CoreS3|〇|〇|
> |AtomS3R|×|×| 

> Note:  
> 技術的には、Realtime APIの出力をストリーミングのテキストのみに設定し、「。」、「？」、「！」の区切り文字を受信したタイミングでTTSに渡しています。TTSで発話しながら次の区切り文字までのテキストを受信することで、次のテキストの発話までの遅延を抑えています。

### 設定方法
platformio.iniの[realtime_api]セクションのbuild_flagsにDREALTIME_API_WITH_TTSを追加してビルド、書き込み。

```yaml
[realtime_api]
build_flags = 
	-DREALTIME_API
	-DREALTIME_API_WITH_TTS
```

SDカードの/app/AiStackChanEx/SC_ExConfig.yaml で使用したいTTSを設定。
> 動作確認はVOICEVOXとAquesTalkで行っています。AquelTalkを使用する場合は別途[こちら](./tts_aquestalk.md)に記載しているセットアップも必要です。

```yaml
tts:
  type: 0                            # 0:VOICEVOX  1:ElevenLabs  2:OpenAI TTS  3:AquesTalk 4:ModuleLLM

  model: ""                          # VOICEVOX, AquesTalk (modelは未対応)
  #model: "eleven_multilingual_v2"    # ElevenLabs
  #model: "tts-1"                     # OpenAI TTS
  #model: "melotts-ja-jp"             # ModuleLLM (日本語)  ※モデル指定なしの場合は英語

  voice: "3"                         # VOICEVOX (ずんだもん)
  #voice: "AZnzlk1XvdvUeBnXmlld"      # ElevenLabs
  #voice: "alloy"                     # OpenAI TTS
  #voice: ""                          # AquesTalk (voiceは未対応)

```
