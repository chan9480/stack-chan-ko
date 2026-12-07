# Realtime API

- [Overview](#overview)
- [How to setup](#how-to-setup)
  - [YAML① (Wi-Fi、API key)](#yaml-wi-fiapi-key)
  - [YAML② (LLM)](#yaml-llm)
  - [YAML③ (Servo)](#yaml-servo)
  - [Build and write](#build-and-write)
- [How to use](#how-to-use)
  - [Real-time conversation](#real-time-conversation)
- [Function Calling and MCP](#function-calling-and-mcp)

## Overview
By using Realtime API, you can enjoy conversations with response speeds closer to real time than ever before.
Compatible with OpenAI Realtime API and Gemini Live API.

## How to setup
To enable the Realtime API, do the following:

・Create YAML files (3 types) and save them to the SD card
・Build and write

### YAML① (Wi-Fi、API key)
SD card folder：/yaml  
File name：SC_SecConfig.yaml

Set the Wi-Fi password and the selected realtime voice provider's key in `apikey.aiservice`. STT and TTS are not used for native realtime audio.

```yaml
wifi:
  ssid: "********"
  password: "********"

apikey:
  stt: "********"       # ApiKey of SpeechToText Service (OpenAI Whisper/ Google Cloud STT 何れかのキー)
  aiservice: "********" # Voice provider key (OpenAI Realtime or Gemini Live)
  tts: "********"       # ApiKey of TextToSpeech Service (VoiceVox / ElevenLabs / OpenAI 何れかのキー)
```

### YAML② (LLM)
SD card folder：/app/AiStackChanEx  
File name：SC_ExConfig.yaml

Select the realtime voice provider with `llm.provider`: `openai` or `gemini`. Existing configs can keep using `llm.type: 0` for OpenAI or `llm.type: 3` for Gemini Live.
Set enableMemory=true to enable long-term memory (recording summaries in SPIFFS).  
For details about long-term memory, see 3. Personalization in [Basic Usage](basic_usage_en.md).

```yaml
llm:
  type: 0               # Backward-compatible selection
  provider: "gemini"    # openai or gemini
  enableMemory: true    # true to enable long-term memory
```

For Gemini Live voice, put the Google AI Studio Gemini API key in `apikey.aiservice`. `apikey.vision` is a separate camera-analysis setting. Future realtime providers can be added as independent implementations registered in the realtime LLM factory.

### YAML③ (Servo)
SD card folder：/yaml  
File name：SC_BasicConfig.yaml

Configure the servo type, port, etc. according to [Basic Usage  2.1.Initial Setup with YAML](./basic_usage_en.md#sc_basicconfigyaml). If you are not using servos, you can omit this.


### Build and write
As shown below, select "env:m5stack-core2(s3)-realtime" in the VSCode (Platformio) GUI and run build and write.  

![](../images/realtime_api_select_env.png)


## How to use

> This section describes stack-chan-ko on the StackChan kit (CoreS3).

### Real-time conversation
1. After boot the RoboEyes face appears and the Gemini Live (or OpenAI) session connects. No prompt text is shown while idle.
2. **Tap the head touch sensor twice quickly** to start: a rising chime plays and "듣는 중..." (listening) appears at the bottom of the screen. Tap twice again to stop (falling chime).
3. After Stack-chan answers it keeps listening, but only in a conversation the user started with the double tap. After lines Stack-chan says on its own (petting / fall / battery remarks, bedtime greeting, scheduled messages) the mic stays off.
4. The conversation ends after 30 seconds without speech.
5. Double-tapping the head while Stack-chan is talking cuts it off and starts listening right away.

- Touching the screen only makes Stack-chan look toward the touch; it does not start listening.

## Function Calling and MCP
Function calling and MCP implemented using function calling can also be used. By default, Function Calling enables the clock and alarm functions, allowing you to respond to requests such as "What time is it now?" or "Set an alarm for three minutes". For MCP, you need to start the MCP server on a Linux PC and configure the destination MCP server with YAML. For details, see [here](mcp.md).
