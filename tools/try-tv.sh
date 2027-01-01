#!/bin/bash
# Tries Tubeglow in the emulated TV that is running: starts it, uses the remote, takes pictures (shots/).
# Fails if the app is not running at the end or never showed a picture.
P=com.znidz.tubeglow; A=com.example.projectm.visualizer.MainActivity; ADB=$(command -v adb)
adb() { timeout -k 5 "${T:-60}" "$ADB" "$@"; }
mkdir -p shots
snap() { adb exec-out screencap -p > "shots/$1.png"; }
key() { for k in "$@"; do adb shell input keyevent "$k"; sleep 1; done; }
T=300 adb install "${APK:-app/build/outputs/apk/release/app-release.apk}" || exit 1
adb shell pm grant $P android.permission.RECORD_AUDIO
adb shell settings put secure immersive_mode_confirmations confirmed
sleep 40  # a television takes its time to show its own home screen
adb logcat -c
for t in 1 2 3; do adb shell am start -W -n $P/$A | grep -E "Status|TotalTime" && break; adb shell am force-stop $P; sleep 5; done
sleep 25; snap 1-start
key DPAD_RIGHT DPAD_CENTER; sleep 3  # dismisses the question about track titles
key DPAD_CENTER; sleep 2; snap 2-menu
key DPAD_DOWN DPAD_DOWN DPAD_DOWN DPAD_DOWN DPAD_DOWN; snap 3-row; key DPAD_CENTER; sleep 2; snap 4-effects
key DPAD_RIGHT DPAD_DOWN DPAD_RIGHT; sleep 2; snap 5-stronger
key DPAD_LEFT DPAD_LEFT DPAD_LEFT DPAD_UP DPAD_LEFT DPAD_LEFT DPAD_LEFT DPAD_DOWN DPAD_DOWN DPAD_LEFT DPAD_LEFT; sleep 4; snap 6-off
key DPAD_RIGHT DPAD_RIGHT; sleep 4; snap 7-tube
key BACK DPAD_DOWN DPAD_CENTER; sleep 2; snap 8-advanced
key DPAD_RIGHT DPAD_RIGHT; sleep 5; snap 9-larger
key BACK BACK; sleep 1; for i in a b c; do key DPAD_RIGHT; sleep 6; snap "next-$i"; done
key HOME; sleep 3; adb shell am start -W -n $P/$A > /dev/null; sleep 8; snap z-back
adb logcat -d > shots/log.txt
grep -E "Render size|GL:|STATS|Screen effects|No .* buffer|STARTUP" shots/log.txt | cut -c1-200 | tail -40
grep -E "FATAL|AndroidRuntime: |UnsatisfiedLink|backtrace|#0[0-9] pc" shots/log.txt | cut -c1-220 | tail -40
pip3 install -q --break-system-packages pillow; python3 - <<'P'
import base64, glob, io
from PIL import Image
files = sorted(glob.glob('shots/*.png')); sheet = Image.new('RGB', (1500, 290 * ((len(files) + 2) // 3)), (60, 60, 60))
for n, f in enumerate(files):
    try: i = Image.open(f).convert('RGB')
    except Exception as e: print(f, e); continue
    i.thumbnail((494, 280)); sheet.paste(i, (n % 3 * 500, n // 3 * 290))
b = io.BytesIO(); sheet.save(b, 'JPEG', quality=72); s = base64.b64encode(b.getvalue()).decode()
for i in range(0, len(s), 4000): print('PIC', s[i:i + 4000])
P
adb shell pidof $P > /dev/null || { echo "NOT RUNNING"; exit 1; }
grep -q "STARTUP first preset" shots/log.txt || { echo "NO PICTURE"; exit 1; }
echo "still running"
