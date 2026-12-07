# Function Calling (tools the AI can use)

With Function Calling the LLM picks a predefined function (tool) and its arguments; the robot runs it and returns the result to the LLM.
Tool definitions and implementations live in `firmware/src/llm/ChatGPT/FunctionCall.cpp` (shared by Gemini Live and OpenAI Realtime).

## Tools in the realtime build (`m5stack-cores3-realtime`)

| Tool | What it does |
|---|---|
| `get_time` / `get_date` / `get_week` | Current time, date, weekday |
| `timer` / `timer_change` | Set / cancel a timer (alarm or power off) |
| `get_weather` | Weather (wttr.in) |
| `get_air_quality` | Fine dust (AirKorea or a public proxy) |
| `get_school_meal` | School meals (Korean NEIS API) |
| `get_todos` / `get_schedules` | To-dos and schedules (Nexusive, when a key is set) |
| `play_sound` | Play an SD sound effect |
| `get_volume` / `set_volume` | Speaker volume 0–100 % |
| `get_brightness` / `set_brightness` | Screen brightness 0–100 % (0 % still shows the eyes) |
| `set_avatar_expression` | Change the face to match the conversation |
| `update_memory` | Save long-term memory (when memory is enabled) |

MCP server tools can be added too: see [MCP](mcp_en.md).

## Upstream tools not used in this fork

- Wake word register / enable / delete: wake word support is compiled out (`-DENABLE_WAKEWORD` removed).
- `set_sleep_mode` ("good night" sleep): removed together with night mode.
- `reminder`, `ask` and other extension tools: `USE_EXTENSION_FUNCTIONS` is off. Use the scheduled messages in the web settings instead.
