#!/bin/bash
K=$1; P=com.znidz.tubeglow; A=com.example.projectm.visualizer.MainActivity; ADB=$(command -v adb); adb() { timeout -k 5 "${T:-60}" "$ADB" "$@"; }; mkdir -p shots
snap() { adb exec-out screencap -p > "shots/$K-$1.png"; }
key() { for k in "$@"; do adb shell input keyevent "$k"; sleep 1; done; }
T=300 adb install "$APK" || exit 1; adb shell pm grant $P android.permission.RECORD_AUDIO; adb shell settings put secure immersive_mode_confirmations confirmed
[ "$K" = tv ] && sleep 40; for t in 1 2 3; do adb shell am start -W -n $P/$A | grep Status && break; sleep 5; done; sleep 25; key BACK
for l in 01 02 03 04 05 06 07 08 09 10 11 12 13 14; do key DPAD_RIGHT; sleep 9; snap $l; done; key KEYCODE_MENU; sleep 1; snap menu
pip3 install -q --break-system-packages pillow; python3 tools/emit.py
