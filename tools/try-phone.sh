#!/bin/bash
# Tries Tubeglow on the emulated phone that is running: starts it, touches it, opens the menu and presses Back, takes pictures (shots/).
# Fails if the app is not running at the end or never showed a picture.
P=com.znidz.tubeglow; A=com.example.projectm.visualizer.MainActivity; ADB=$(command -v adb)
adb() { timeout -k 5 "${T:-60}" "$ADB" "$@"; }
mkdir -p shots
snap() { adb exec-out screencap -p > "shots/$1.png"; }
key() { for k in "$@"; do adb shell input keyevent "$k"; sleep 1; done; }
T=300 adb install "$APK" || exit 1
adb shell pm grant $P android.permission.RECORD_AUDIO
adb shell settings put secure immersive_mode_confirmations confirmed
sleep 10
adb logcat -c
for t in 1 2 3; do adb shell am start -W -n $P/$A | grep -E "Status|TotalTime" && break; adb shell am force-stop $P; sleep 5; done
sleep 25; snap 1-start
adb shell wm size; adb shell dumpsys window | grep -m1 mCurrentFocus
tap() { adb shell input tap "$1" "$2"; sleep 2; }
S=$(adb exec-out screencap -p | python3 -c 'import sys,struct; b=sys.stdin.buffer.read(24); print(*struct.unpack(">II", b[16:24]))'); W=${S% *}; H=${S#* }; echo "picture $W x $H"
key BACK; sleep 1  # closes the question about track titles
tap $((W/2)) $((H/2)); snap 2-touch; tap $((W/2)) $((H/2)); snap 3-touch
key KEYCODE_MENU; sleep 2; snap 4-menu
# The menu hides itself after 10 seconds, which a slow picture can use up, and then Back rightly leaves the app:
# open it afresh and press Back at once.
sleep 12; adb shell "date +%T.%N; input keyevent KEYCODE_MENU; sleep 1; input keyevent BACK; date +%T.%N"; sleep 2; snap 5-back; adb shell dumpsys window | grep -m1 mCurrentFocus | grep -q $P || { echo "BACK LEFT THE APP WITH THE MENU OPEN"; BAD=1; }
key DPAD_RIGHT; sleep 6; snap 6-next
key HOME; sleep 3; adb shell am start -W -n $P/$A > /dev/null; sleep 8; snap z-again
adb logcat -d > shots/log.txt
adb logcat -d -b events | grep -E "wm_(finish|destroy|pause|stop|create)_activity|wm_on_(create|destroy|paused)_called" | grep -i tubeglow | cut -c1-200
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
[ -z "$BAD" ] || exit 1
echo "still running"
