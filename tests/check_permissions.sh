#!/bin/sh
# Read aapt dump badging from stdin to check both permissions and features.
set -eu
profile=${1:?expected motion, sound or vision}
case "$profile" in
    motion) mic=0; camera=0 ;;
    sound)  mic=1; camera=0 ;;
    vision) mic=1; camera=1 ;;
    *) echo "Unknown sensing profile $profile" >&2; exit 2 ;;
esac
report=$(cat)
if ! printf '%s\n' "$report" | grep -q '^package:'; then
    echo "Missing package in aapt report" >&2
    exit 1
fi
if ! printf '%s\n' "$report" | grep -Fq "uses-feature: name='oculus.software.handtracking'"; then
    echo "$profile must require hands-only tracking in the packaged manifest" >&2
    exit 1
fi
check() {
    present=0
    if printf '%s\n' "$report" | grep -Fq "name='$1'"; then present=1; fi
    if [ "$present" != "$2" ]; then
        echo "$profile expects $1 present=$2, observed $present" >&2
        exit 1
    fi
}
check android.permission.INTERNET 0
check android.permission.CAMERA 0
check com.oculus.permission.HAND_TRACKING 1
check android.permission.RECORD_AUDIO "$mic"
check horizonos.permission.HEADSET_CAMERA "$camera"
