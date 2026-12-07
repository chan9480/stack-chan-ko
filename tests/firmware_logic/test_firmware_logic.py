"""Offline checks for stack-chan-ko firmware logic.

- Compiles tests/firmware_logic/logic_tests.cpp against firmware/src/logic/*.h
  (the headers the firmware includes) with the host C++ compiler and runs it.
- Compiles the real json_Functions initializer from FunctionCall.cpp with the
  m5stack-cores3-realtime defines and checks that it is valid JSON with the
  expected tools (a broken literal silently gives Gemini zero tools).
- Source contracts for wiring that can't run on the host.

Run: python3 -m unittest discover -s tests/firmware_logic -v
"""
import json
import os
import re
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SRC = ROOT / "firmware/src"
CXX = shutil.which("c++") or shutil.which("g++") or shutil.which("clang++")


def compile_and_run(cpp_text_or_path, extra_args=(), include=SRC):
    with tempfile.TemporaryDirectory() as tmp:
        if isinstance(cpp_text_or_path, Path):
            src = cpp_text_or_path
        else:
            src = Path(tmp) / "t.cpp"
            src.write_text(cpp_text_or_path, encoding="utf-8")
        exe = Path(tmp) / "t.out"
        cmd = [CXX, "-std=c++17", "-Wall", "-I", str(include), *extra_args, str(src), "-o", str(exe)]
        build = subprocess.run(cmd, capture_output=True, text=True)
        if build.returncode != 0:
            raise AssertionError("compile failed:\n" + build.stderr)
        run = subprocess.run([str(exe)], capture_output=True, text=True, timeout=60)
        return run.returncode, run.stdout + run.stderr


@unittest.skipUnless(CXX, "needs a host C++ compiler")
class LogicHeaderTests(unittest.TestCase):
    def test_logic_headers(self):
        code, out = compile_and_run(Path(__file__).with_name("logic_tests.cpp"))
        self.assertEqual(code, 0, out)
        self.assertIn("0 failed", out)


def function_declarations(defines):
    """Compile FunctionCall.cpp's json_Functions initializer and return the JSON."""
    text = (SRC / "llm/ChatGPT/FunctionCall.cpp").read_text(encoding="utf-8")
    start = text.index("String json_Functions")
    init = text[text.index("=", start) + 1:]
    # The initializer ends at the first ';' outside a string literal.
    i, in_str, esc = 0, False, False
    while True:
        ch = init[i]
        if in_str:
            if esc: esc = False
            elif ch == "\\": esc = True
            elif ch == '"': in_str = False
        elif ch == '"': in_str = True
        elif ch == ";": break
        i += 1
    init = init[:i]
    prog = "#include <cstdio>\n"
    prog += "".join("#define %s\n" % d for d in defines)
    prog += "static const char* json_Functions =\n" + init + ";\n"
    prog += "int main(){ std::fputs(json_Functions, stdout); return 0; }\n"
    code, out = compile_and_run(prog)
    if code != 0:
        raise AssertionError(out)
    return json.loads(out)


@unittest.skipUnless(CXX, "needs a host C++ compiler")
class FunctionDeclarationTests(unittest.TestCase):
    # m5stack-cores3-realtime: REALTIME_API + ARDUINO_M5STACK_CORES3, no
    # ENABLE_WAKEWORD, no USE_EXTENSION_FUNCTIONS.
    DEFINES = ("REALTIME_API", "ARDUINO_M5STACK_CORES3")

    def test_cores3_realtime_tools_parse_and_match(self):
        names = [f["name"] for f in function_declarations(self.DEFINES)]
        self.assertEqual(len(names), len(set(names)), "duplicate tool names")
        for expected in ("update_memory", "set_avatar_expression", "timer", "timer_change",
                         "get_weather", "get_air_quality", "get_school_meal", "get_todos",
                         "get_schedules", "play_sound", "get_volume", "set_volume",
                         "get_brightness", "set_brightness", "get_date", "get_time", "get_week"):
            self.assertIn(expected, names)
        for removed in ("set_sleep_mode", "register_wakeword", "wakeword_enable", "delete_wakeword"):
            self.assertNotIn(removed, names)

    def test_every_tool_has_object_parameters(self):
        for f in function_declarations(self.DEFINES):
            self.assertEqual(f["parameters"]["type"], "object", f["name"])
            for req in f["parameters"].get("required", []):
                self.assertIn(req, f["parameters"]["properties"], f["name"])

    def test_every_declared_tool_is_executed(self):
        exec_src = (SRC / "llm/ChatGPT/FunctionCall.cpp").read_text(encoding="utf-8")
        body = exec_src.split("String FunctionCall::exec_calledFunc", 1)[1]
        for f in function_declarations(self.DEFINES):
            self.assertIn('strcmp(name, "%s")' % f["name"], body, f["name"] + " has no handler")


class WiringContractTests(unittest.TestCase):
    def read(self, rel):
        return (SRC / rel).read_text(encoding="utf-8")

    def test_firmware_includes_the_tested_headers(self):
        self.assertIn('#include "logic/Easing.h"', self.read("ServoCustom.cpp"))
        self.assertIn('#include "logic/ServoSafety.h"', self.read("ServoCustom.cpp"))
        self.assertIn('#include "logic/SpeakMotion.h"', self.read("main.cpp"))
        self.assertIn('#include "logic/DeviceLevels.h"', self.read("llm/ChatGPT/FunctionCall.cpp"))
        self.assertIn('#include "logic/DeviceLevels.h"', self.read("Brightness.cpp"))

    def test_servo_moves_are_clamped_and_eased(self):
        src = self.read("ServoCustom.cpp")
        move = src.split("void ServoCustom::moveAbs", 1)[1].split("\n}\n", 1)[0]
        self.assertIn("logic::clamp_pitch_abs(absY)", move)
        self.assertIn("logic::ease_position", move)
        for fn in ("moveToOrigin", "moveTo(int degX, int degY, uint32_t"):
            body = src.split("void ServoCustom::" + fn, 1)[1].split("\n}\n", 1)[0]
            self.assertIn("moveAbs(", body, fn + " must go through moveAbs")

    def test_speaking_motion_has_its_own_switch_and_keeps_torque(self):
        main = self.read("main.cpp")
        self.assertIn("speak_motion_update(speakMotion, talking && idle_motion_speak_motion()", main)
        self.assertIn("&& !talking);", main)   # no torque release while talking

    def test_brightness_is_applied_on_the_loop_task(self):
        tools = self.read("llm/ChatGPT/FunctionCall.cpp")
        set_b = tools.split('strcmp(name, "set_brightness")', 1)[1].split("else if", 1)[0]
        self.assertIn("brightness_request(", set_b)
        self.assertNotIn("setBrightness", set_b)
        self.assertIn("brightness_tick();", self.read("main.cpp"))

    def test_barge_in_releases_audio_on_the_websocket_task(self):
        gem = self.read("llm/Gemini/GeminiLive.cpp")
        tick = gem.split("void GeminiLive::onWebSocketTick()", 1)[1]
        barge = tick.split("if (interruptRequest)", 1)[1].split("return;", 1)[0]
        self.assertIn("exitMutexAudio();", barge)
        self.assertIn("dropTurnAudio = true;", barge)
        self.assertIn("beginUserConversation();", barge)
        self.assertIn("if (p_this->dropTurnAudio) continue;", gem)

    def test_chime_never_blocks_the_loop(self):
        chime = self.read("main.cpp").split("static void play_chime", 1)[1].split("\n}\n", 1)[0]
        self.assertIn("pdMS_TO_TICKS(500)", chime)
        self.assertNotIn("enterMutexAudio()", chime)

    def test_reactions_draw_decorations(self):
        self.assertIn("ROBOEYES_DECO_BLUSH", self.read("PetReaction.cpp"))
        shake = self.read("BodyShake.cpp")
        self.assertIn("ROBOEYES_DECO_DIZZY", shake)
        self.assertIn("ROBOEYES_DECO_SWEAT", shake)
        self.assertIn("draw_decoration();", self.read("face/RoboEyesView.cpp"))

    def test_eye_overrides_resolved_in_one_place(self):
        view = self.read("face/RoboEyesView.cpp")
        self.assertEqual(view.count("g_eyes.eyeLyNext = 0;"), 1)
        self.assertIn("g_thinking ? OV_THINK : (g_listening ? OV_LISTEN : OV_NONE)", view)

    def test_screen_tap_turns_the_head_relative_to_now(self):
        touch = self.read("ScreenTouch.cpp")
        self.assertIn('#include "logic/TouchLook.h"', touch)
        self.assertIn("roboeyes_view_look(", touch)
        # The old path only set avatar gaze, which RoboEyes overwrote every frame.
        self.assertNotIn("avatar.setGaze", touch)
        main = self.read("main.cpp")
        self.assertIn("screen_touch_take_look(", main)
        self.assertIn("logic::touch_look_target(looking ? lookX : curX, looking ? lookY : curY", main)
        self.assertIn("curX = tgtX; curY = tgtY;", main)
        view = self.read("face/RoboEyesView.cpp")
        self.assertIn("touching ? OV_TOUCH :", view)

    def test_motor_features_are_independent(self):
        idle = self.read("IdleMotion.cpp")
        task = idle.split("static void idle_task", 1)[1].split("\nvoid idle_motion_init", 1)[0]
        self.assertIn("c.minIntervalSec, c.maxIntervalSec, c.energy", task)   # 표정 timer
        self.assertNotIn("gesture_play", task)                                 # no gestures from 표정/행동
        self.assertIn('doc["motionEnergy"]   | c.energy', idle)               # old single energy seeds 행동
        main = self.read("main.cpp")
        self.assertIn("logic::idle_head_update(idleHead, idleHeadOn, millis(), idle_motion_head_gap_ms()", main)
        self.assertIn("bool idleHeadOn = idle_motion_motion_enabled() && !talking", main)
        self.assertIn("if (idle_motion_speak_motion()) { gazeTarget(tgtX, tgtY);", main)

    def test_gestures_follow_the_expression_in_one_place(self):
        callers = []
        for path in SRC.rglob("*.cpp"):
            text = path.read_text(encoding="utf-8", errors="ignore")
            for line in text.splitlines():
                if "gesture_play(" in line and "void gesture_play" not in line and not line.strip().startswith("//"):
                    callers.append(path.name)
        self.assertEqual(sorted(set(callers)), ["Gesture.cpp"], callers)
        gest = self.read("Gesture.cpp")
        self.assertIn("if (!idle_motion_gesture_enabled()) return;", gest)
        self.assertIn("gesture_follow_expression_tick();", self.read("main.cpp"))

    def test_settings_page_ids_match(self):
        html = (ROOT / "firmware/incbin/settings.html").read_text(encoding="utf-8")
        js = (ROOT / "firmware/incbin/settings.js").read_text(encoding="utf-8")
        ids = set(re.findall(r'id="([^"]+)"', html))
        used = set(re.findall(r"\$\('([^']+)'\)", js))
        self.assertEqual(sorted(used - ids), [], "settings.js uses ids missing from settings.html")
        self.assertEqual(len(re.findall(r'id="', html)), len(ids), "duplicate ids in settings.html")

    def test_night_mode_and_wakeword_are_gone(self):
        for rel in ("main.cpp", "WebAPI.cpp", "mod/AiStackChan/RealtimeAiMod.cpp", "face/RoboEyesView.cpp"):
            text = self.read(rel)
            self.assertNotIn("night_mode_", text, rel)
            self.assertNotIn("wakeword_rt_", text, rel)
        self.assertFalse((SRC / "NightMode.cpp").exists())
        self.assertFalse((SRC / "WakeWordRt.cpp").exists())


if __name__ == "__main__":
    unittest.main()
