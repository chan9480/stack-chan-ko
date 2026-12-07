
## Send camera images to an AI provider (CoreS3 only)

![](../images/gpt4o_camera.jpg)

> **stack-chan-ko realtime build**: build the `m5stack-cores3-realtime-camera` environment. It captures a photo, sends it to the selected provider (OpenAI/Gemini) for a short description and injects that into the live conversation. A capture is currently started with the web API `POST /look` (body: an optional hint). The "touch the forehead" / "touch the camera image" notes below describe the upstream non-realtime build.


As shown in this photo, you can capture an object with the camera, touch the forehead and start a conversation, allowing you to ask questions such as "What is this?"

Select the camera-image description API in `Copy-to-SD/app/AiStackChanEx/SC_ExConfig.yaml`:

```yaml
vision:
  provider: "gemini"  # openai or gemini
  model: ""           # empty uses the provider default
```

For Gemini, set a Google AI Studio Gemini Developer API key in `apikey.vision` in `Copy-to-SD/yaml/SC_SecConfig.yaml`. If OpenAI is selected and `apikey.vision` is empty, the firmware continues to use `apikey.aiservice`. This setting is independent of the realtime voice provider.

See [`tests/vision_api/README.md`](./../tests/vision_api/README.md) for API request checks. Pass keys through environment variables; do not save them in source or test output.


> The camera is disabled by default in platformio.ini by commenting it out as follows. To enable it, enable DENABLE_CAMERA.
> ```
> build_flags=
>   -DBOARD_HAS_PSRAM
>   -DARDUINO_M5STACK_CORES3
>   ;-DENABLE_CAMERA
>   ;-DENABLE_FACE_DETECT
> ```
>
> If you want to turn off the camera during execution, touch the camera image on the LCD. The camera image will no longer be displayed and you will be able to talk normally without image input.
