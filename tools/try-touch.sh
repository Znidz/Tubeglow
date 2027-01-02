#!/bin/bash
# Tries Tubeglow by touch in the emulated phone that is running: tap for the menu, a row, outside to close, a swipe for the next visual.
P=com.znidz.tubeglow; A=com.example.projectm.visualizer.MainActivity; ADB=$(command -v adb); BAD=""
adb() { timeout -k 5 "${T:-60}" "$ADB" "$@"; }
mkdir -p shots; snap() { adb exec-out screencap -p > "shots/$1.png"; }
bad() { echo "BAD: $1"; BAD=1; }
views() { adb shell dumpsys activity top | tr -d '\r'; }
shown() { views | grep -qE "\{[0-9a-f]+ V.*app:id/$1\}"; }                # the view is there and not GONE
# A menu closes by itself after 10 seconds, which a slow machine can use up before it has answered: so what should open gets three tries,
# each from a closed menu, and is asked about before any picture is taken.
opens() { local v=$1 t; shift; for t in 1 2 3; do sleep 12; "$@"; shown $v && { [ $t = 1 ] || echo "$v: seen at try $t"; return 0; }; done; return 1; }
tap_picture() { adb shell input tap $((W/4)) $((H/2)); sleep 1; }
tap_row() { tap_picture; adb shell input tap $XY; sleep 1; }
T=300 adb install ~/apk/app-release.apk || exit 1
adb shell pm grant $P android.permission.RECORD_AUDIO; adb shell settings put secure immersive_mode_confirmations confirmed; adb shell settings put global hide_error_dialogs 1; sleep 10; adb logcat -c
for t in 1 2 3; do adb shell am start -W -n $P/$A | grep -E "Status|TotalTime" && break; adb shell am force-stop $P; sleep 5; done
sleep 25; snap 1-start; adb shell input keyevent BACK; sleep 2               # closes the question about track titles
read W H < <(adb exec-out screencap -p | python3 -c 'import sys,struct; print(*struct.unpack(">II", sys.stdin.buffer.read(24)[16:24]))'); echo "picture $W x $H"
shown overlay_menu && bad "the menu is open before a tap"
opens overlay_menu tap_picture || bad "a tap does not open the menu"; snap 2-menu
sleep 12; shown overlay_menu && bad "the menu does not close by itself"; adb shell input tap $((W/4)) $((H/2)); sleep 1
adb shell input swipe $((W*3/4)) $((H*4/5)) $((W*3/4)) $((H/5)) 400; sleep 1; snap 3-scrolled
adb shell input tap $((W/4)) $((H/2)); sleep 2; snap 4-closed; shown overlay_menu && bad "a tap beside it does not close the menu"
N() { adb logcat -d | grep -cE "$1"; }; adb logcat -d > shots/before.txt
adb shell input swipe $((W*3/4)) $((H/2)) $((W/4)) $((H/2)) 300; sleep 7; snap 5-swiped
adb logcat -d > shots/log.txt; echo "--- said after the swipe"; tail -n +$(($(wc -l < shots/before.txt) + 1)) shots/log.txt | grep -iE "preset|projectm" | cut -c1-200 | head
shown overlay_menu && bad "a swipe opened the menu"
XY=$(views | python3 tools/find-view.py row_music_category); echo "row at $XY"
[ -n "$XY" ] && { opens mood_menu tap_row || bad "a tap on a row does nothing"; snap 6-mood; } || bad "no row to tap"
# The website: the row is below the fold, so the menu is scrolled to its end first
focus() { adb shell dumpsys window | grep -m1 mCurrentFocus; }
for t in 1 2 3; do sleep 12; tap_picture; adb shell input swipe $((W*3/4)) $((H*4/5)) $((W*3/4)) $((H/5)) 150; sleep 1; adb shell input swipe $((W*3/4)) $((H*4/5)) $((W*3/4)) $((H/5)) 150; sleep 1; snap 7-end
  XY=$(views | python3 tools/find-view.py row_website end); [ -n "$XY" ] && adb shell input tap $XY; sleep 5; focus | grep -q $P || break; done
focus; focus | grep -q $P && bad "the website does not open"; snap 8-website
grep -E "FATAL|AndroidRuntime: |UnsatisfiedLink|backtrace|#0[0-9] pc" shots/log.txt | cut -c1-220 | tail -40
pip3 install -q --break-system-packages pillow; python3 - <<'E'
import base64, glob, io
from PIL import Image
files = sorted(glob.glob('shots/*.png')); sheet = Image.new('RGB', (1500, 290 * ((len(files) + 2) // 3)), (60, 60, 60))
for n, f in enumerate(files):
    try: i = Image.open(f).convert('RGB')
    except Exception as e: print(f, e); continue
    i.thumbnail((494, 280)); sheet.paste(i, (n % 3 * 500, n // 3 * 290))
b = io.BytesIO(); sheet.save(b, 'JPEG', quality=72); s = base64.b64encode(b.getvalue()).decode()
for i in range(0, len(s), 4000): print('PIC', s[i:i + 4000])
E
adb shell pidof $P > /dev/null || bad "not running"; grep -q "STARTUP first preset" shots/log.txt || bad "no picture"
[ -z "$BAD" ] && echo "touch works" || exit 1
