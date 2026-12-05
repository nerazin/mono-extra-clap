#!/bin/sh
# Every check on the bundle in build/, at once: test_core, clap_test, super_test and gui_test and the front end's keys_test,
# font_test, panel_test and key scripts, each native, on Intel (Rosetta) and with the sanitizers, and clap-trap if it is installed. Prints each one's last line, and exits 1 if any failed.
# usage: tests/check.sh   (after ./build_macos.sh; gui_test needs the window server)
cd "$(dirname "$0")/.." || exit 1
B="build/Mono Extra.clap"
W=$(mktemp -d "${TMPDIR:-/tmp}/mt_check.XXXXXX") || exit 1
trap 'rm -rf "$W"' EXIT
export TMPDIR="$W"   # what a failing test leaves goes too
CORE="-std=c99 -Wno-unused-function tests/test_core.c -lm"
CLAP="-std=c11 -Wno-unused-function -Wno-missing-field-initializers -I vendor/clap/include tests/clap_test.c"
GUI="-std=c11 -fobjc-arc -w -I vendor/clap/include tests/gui_test.m -framework Cocoa"
SAN="-fsanitize=address,undefined -fno-sanitize-recover=undefined -g"
S="$W/Mono Extra.clap"

check() {   # name, what to run; what it compiles and says goes to a file of its own
   n=$1
   names="$names|$n"
   ( sh -ec "$2" > "$W/$n.out" 2>&1; echo $? > "$W/$n.exit" ) &
}
san_bundle="mkdir -p '$S/Contents/MacOS' && cp Info.plist '$S/Contents/' &&
   xcrun clang -std=c11 -O1 $SAN -fvisibility=hidden -I vendor/clap/include -c source/mono_track_clap.c -o '$W/c.o' &&
   xcrun clang -std=c11 -fobjc-arc -O1 $SAN -fvisibility=hidden -I vendor/clap/include '-DMT_COMMIT=\"san\"' -c source/mono_track_gui.m -o '$W/g.o' &&
   xcrun clang -std=c11 -fobjc-arc -O1 $SAN -fvisibility=hidden -I vendor/clap/include '-DMT_COMMIT=\"san\"' -c source/mono_extra_gui.m -o '$W/x.o' &&
   xcrun clang $SAN -bundle '$W/c.o' '$W/g.o' '$W/x.o' -framework Cocoa -framework QuartzCore -Wl,-exported_symbol,_clap_entry -o '$S/Contents/MacOS/Mono Extra' &&
   codesign -f -s - '$S'"
if ! sh -ec "$san_bundle" > "$W/san" 2>&1; then cat "$W/san"; exit 1; fi

check "signature" "codesign --verify --strict '$B' && echo ok"
check "test_core" "cc -O2 $CORE -o '$W/tc' && '$W/tc'"
check "test_core Intel" "cc -arch x86_64 -O2 $CORE -o '$W/tc86' && '$W/tc86'"
check "test_core sanitized" "cc -O1 $SAN $CORE -o '$W/tcs' && '$W/tcs'"
check "clap_test" "xcrun clang -O2 $CLAP -o '$W/ct' && '$W/ct' '$B'"
check "clap_test Intel" "xcrun clang -arch x86_64 -O2 $CLAP -o '$W/ct86' && '$W/ct86' '$B'"
check "clap_test sanitized" "xcrun clang -O1 $SAN $CLAP -o '$W/cts' && '$W/cts' '$S'"
SUPER="-std=c11 -Wno-missing-field-initializers -I vendor/clap/include tests/super_test.c"
check "super_test" "xcrun clang -O2 $SUPER -o '$W/su' && '$W/su' '$B'"
check "super_test Intel" "xcrun clang -arch x86_64 -O2 $SUPER -o '$W/su86' && '$W/su86' '$B'"
check "super_test sanitized" "xcrun clang -O1 $SAN $SUPER -o '$W/sus' && '$W/sus' '$S'"
check "gui_test" "xcrun clang -O1 $GUI -o '$W/gt' && '$W/gt' '$B'"
check "gui_test Intel" "xcrun clang -arch x86_64 -O1 $GUI -o '$W/gt86' && '$W/gt86' '$B'"
check "gui_test sanitized" "xcrun clang -O1 $SAN $GUI -o '$W/gts' && '$W/gts' '$S'"
# Mono Extra's front end: the keyboard map, the LCD's fonts, the panel view, and the key scripts that were compared with the unit
KEYS="-std=c11 -Wall -Wextra tests/keys_test.c"
FONT="-std=c11 -Wall -Wextra tests/font_test.c -lm"
PANEL="-std=c11 -fobjc-arc -w -I vendor/clap/include tests/panel_test.m -framework Cocoa"
SCRIPT="-std=c11 -Wall -Wextra -Wno-missing-field-initializers -I vendor/clap/include tests/panel_script.c"
check "keys_test" "cc -O2 $KEYS -o '$W/kt' && '$W/kt'"
check "keys_test sanitized" "cc -O1 $SAN $KEYS -o '$W/kts' && '$W/kts'"
check "font_test" "cc -O2 $FONT -o '$W/ft' && '$W/ft'"
check "font_test sanitized" "cc -O1 $SAN $FONT -o '$W/fts' && '$W/fts'"
check "panel_test" "xcrun clang -O1 $PANEL -o '$W/pt' && '$W/pt' '$B'"
check "panel_test Intel" "xcrun clang -arch x86_64 -O1 $PANEL -o '$W/pt86' && '$W/pt86' '$B'"
check "panel_test sanitized" "xcrun clang -O1 $SAN $PANEL -o '$W/pts' && '$W/pts' '$S'"
check "key scripts" "xcrun clang -O2 $SCRIPT -o '$W/ps' && tests/panel_run.sh '$W/ps' '$PWD/$B'"
check "key scripts Intel" "xcrun clang -arch x86_64 -O2 $SCRIPT -o '$W/ps86' && tests/panel_run.sh '$W/ps86' '$PWD/$B'"
check "key scripts sanit." "xcrun clang -O1 $SAN $SCRIPT -o '$W/pss' && tests/panel_run.sh '$W/pss' '$S'"
trap_=$(command -v clap-trap || echo "$HOME/.local/bin/clap-trap")
if [ -x "$trap_" ]; then
   for r in 44100 48000 96000; do check "clap-trap $r" "'$trap_' validate '$B' --sample-rate $r"; done
   check "clap-trap state" "'$trap_' state '$B' --roundtrip"
fi
wait

bad=0
IFS='|'
for n in ${names#|}; do
   if [ "$(cat "$W/$n.exit")" = 0 ]; then printf '%-20s %s\n' "$n" "$(tail -1 "$W/$n.out" | cut -c1-100)"
   else printf '%-20s FAILED\n' "$n"; tail -20 "$W/$n.out"; bad=1; fi
done
exit $bad
