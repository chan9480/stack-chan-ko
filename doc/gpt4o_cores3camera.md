
## カメラ画像をAIに入力（CoreS3のみ）

![](../images/gpt4o_camera.jpg)

> **stack-chan-ko 실시간 빌드 기준**: `m5stack-cores3-realtime-camera` 환경으로 빌드합니다. 이 빌드에서는 카메라로 찍은 사진을 선택한 provider(OpenAI/Gemini)에 보내 짧은 설명을 받고, 그 설명을 진행 중인 대화에 넣어 스택짱이 말하게 합니다. 현재 촬영은 웹 API `POST /look`(본문: 무엇을 볼지 힌트)으로 시작합니다. 아래 "額をタッチ", "カメラ画像の部分をタッチ" 설명은 업스트림의 비 실시간 빌드 기준입니다.


この写真のように、対象物をカメラで捉えた状態で額部分をタッチして会話を開始することで、「これは何？」といった質問が可能になります。

カメラ画像の説明APIは `Copy-to-SD/app/AiStackChanEx/SC_ExConfig.yaml` の `vision.provider` で選択します。

```yaml
vision:
  provider: "gemini"  # openai または gemini
  model: ""           # 空欄なら provider の既定モデル
```

Geminiを選ぶ場合は、`Copy-to-SD/yaml/SC_SecConfig.yaml` の `apikey.vision` にGoogle AI Studioで作成したGemini Developer APIキーを設定します。OpenAIを選び `apikey.vision` を空欄にした場合は、従来どおり `apikey.aiservice` を使います。Realtime音声対話のprovider設定とは独立しています。

実際の画像API要求を確認するテストは [`tests/vision_api/README.md`](./../tests/vision_api/README.md) にあります。APIキーは環境変数から渡し、ソースやテスト出力には保存しないでください。


> カメラは初期状態ではplatformio.iniで以下のようにコメントアウトし無効化しています。有効化する際はDENABLE_CAMERAを有効化してください。
> ```
> build_flags=
>   -DBOARD_HAS_PSRAM
>   -DARDUINO_M5STACK_CORES3
>   ;-DENABLE_CAMERA
>   ;-DENABLE_FACE_DETECT
> ```
>
> 実行中にカメラをOFFにしたい場合はLCDのカメラ画像の部分をタッチしてください。カメラ画像が表示されなくなり、通常の画像入力なしの会話になります。
