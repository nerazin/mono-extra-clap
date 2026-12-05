#!/bin/sh
# panel_run.sh SCRIPT_DRIVER BUNDLE: runs every key script in tests/panel/ on the bundle's front end (tests/panel_script.c)
# and compares what it prints (the unit's memory as the plug-in has it, LEDs, MIDI out) with the .out beside it.
# The scripts are the ones that were run on the emulated unit in the lab and compared with it there; the .out files are
# the plug-in's own output from then, so this guards against a change, it does not prove the unit again.
# "panel_run.sh DRIVER BUNDLE write" writes the .out files anew.
cd "$(dirname "$0")" || exit 1
n=0
for f in panel/*.txt; do
   o=${f%.txt}.out
   if [ "$3" = write ]; then "$1" "$2" "$f" > "$o" 2>&1 || { echo "FAIL: $f did not run"; exit 1; }
   else "$1" "$2" "$f" 2>&1 | cmp -s - "$o" || { echo "FAIL: $f prints something else than $o"; exit 1; }; fi
   n=$((n + 1))
done
echo "PASS: $n key scripts on the front end print what they printed when they were compared with the unit"
