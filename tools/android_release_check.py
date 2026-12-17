#!/usr/bin/env python3
"""Release-only Android fixtures and real APK lifecycle smoke on an adb device."""
import json
import re
import subprocess
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "android/build/release-check"
PACKAGE = "dev.aino.mobilegallery"


def adb(*args, binary=False):
    result = subprocess.run(["adb", *map(str, args)], check=True, capture_output=True)
    return result.stdout if binary else result.stdout.decode("utf-8", errors="replace").strip()


def screenshot(name):
    time.sleep(0.5)
    data = adb("exec-out", "screencap", "-p", binary=True)
    if not data.startswith(b"\x89PNG\r\n\x1a\n"):
        raise RuntimeError("Device screenshot is not a PNG")
    (OUT / (name + ".png")).write_bytes(data)


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    obj = ROOT / "android/build/obj/x86_64"
    for name in ("touch", "icons", "ime_edits", "image_sampling", "image_sampling_scalar"):
        probe = "aino_android_" + name + "_probe"
        remote = "/data/local/tmp/" + probe
        adb("push", obj / probe, remote)
        adb("shell", "chmod", "755", remote)
        result = adb("shell", remote)
        (OUT / (probe + ".txt")).write_text(result + "\n", encoding="utf-8")
        print(probe, "PASS", result, flush=True)

    adb("shell", "wm", "size", "480x900")
    adb("shell", "wm", "density", "180")
    adb("shell", "settings", "put", "system", "accelerometer_rotation", "0")
    adb("shell", "settings", "put", "system", "user_rotation", "0")
    adb("shell", "setprop", "debug.aino.profile", "1")
    adb("install", "-r", ROOT / "android/build/aino-gallery.apk")
    adb("logcat", "-c")
    adb("shell", "am", "start", "-W", "-n", PACKAGE + "/android.app.NativeActivity")
    time.sleep(2)
    pid = adb("shell", "pidof", PACKAGE)
    if not pid:
        raise RuntimeError("Gallery did not remain running")
    screenshot("controls-light")
    adb("shell", "input", "tap", "187", "83")
    screenshot("list-light")
    for _ in range(5):
        adb("shell", "input", "swipe", "250", "800", "250", "210", "250")
    screenshot("list-end")
    adb("shell", "input", "tap", "299", "83")
    screenshot("about-light")
    adb("shell", "input", "tap", "415", "619")
    screenshot("about-dark")
    adb("shell", "input", "tap", "74", "83")
    screenshot("controls-dark")

    # Settle control animations, then check that the actual native render loop
    # stops submitting frames. This is an idle check, not a device FPS benchmark.
    time.sleep(3)
    before = adb("logcat", "-d", "--pid=" + pid, "-s", "aino-perf:I", "*:S")
    last_frame = max(map(int, re.findall(r"frame=(\d+)", before)), default=0)
    if not last_frame:
        raise RuntimeError("No native render profiling evidence")
    time.sleep(3)
    idle_log = adb("logcat", "-d", "--pid=" + pid, "-s", "aino-perf:I", "*:S")
    (OUT / "idle-log.txt").write_text(idle_log, encoding="utf-8")
    after_frame = max(map(int, re.findall(r"frame=(\d+)", idle_log)), default=0)
    if after_frame != last_frame:
        raise RuntimeError("Idle Gallery continued rendering frames")
    meminfo = adb("shell", "dumpsys", "meminfo", PACKAGE)
    (OUT / "meminfo.txt").write_text(meminfo, encoding="utf-8")

    # Activity pause/resume and a surface configuration change must remain live.
    adb("shell", "input", "keyevent", "KEYCODE_HOME")
    time.sleep(0.5)
    adb("shell", "am", "start", "-W", "-n", PACKAGE + "/android.app.NativeActivity")
    adb("shell", "settings", "put", "system", "user_rotation", "1")
    time.sleep(1)
    screenshot("landscape-dark")
    adb("shell", "settings", "put", "system", "user_rotation", "0")
    time.sleep(1)
    screenshot("resumed-dark")
    if adb("shell", "pidof", PACKAGE) != pid:
        raise RuntimeError("Gallery process restarted during lifecycle checks")
    log = adb("logcat", "-d", "--pid=" + pid)
    (OUT / "lifecycle-log.txt").write_text(log, encoding="utf-8")
    if re.search(r"FATAL EXCEPTION|Fatal signal|ANR in", log):
        raise RuntimeError("Gallery lifecycle emitted a fatal diagnostic")
    (OUT / "result.json").write_text(json.dumps({
        "api": adb("shell", "getprop", "ro.build.version.sdk"),
        "abi": adb("shell", "getprop", "ro.product.cpu.abi"),
        "fixtures": 5, "idle_frames_3s": 0, "lifecycle": "passed",
        "note": "Emulator validation; no physical device performance claim."
    }, indent=2) + "\n", encoding="utf-8")
    print("PASS APK startup, navigation, idle render stop, pause/resume and rotation", flush=True)


if __name__ == "__main__":
    try:
        main()
    finally:
        OUT.mkdir(parents=True, exist_ok=True)
        diagnostic = subprocess.run(["adb", "logcat", "-d"], capture_output=True)
        (OUT / "device-log.txt").write_bytes(diagnostic.stdout)
        subprocess.run(["adb", "shell", "setprop", "debug.aino.profile", "0"], check=False)
