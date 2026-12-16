#!/usr/bin/env bash
# Fumaça do APK num emulador já ligado (job android-smoke do workflow Pacotes):
# instala, abre com --smoke-test e espera até 60 s pela linha "artlab-smoke: ok" no logcat.
# Falha se o ArtLab cair (FATAL EXCEPTION ou Fatal signal do processo dele).
#
#   packaging/android/emulator-smoke.sh <pasta com o APK>
set -euo pipefail

PACKAGE=io.github.hiagolim11.artlab
apk=$(ls "$1"/ArtLab-*-android-*.apk | head -n 1)
echo "APK: $apk"
adb shell getprop ro.product.cpu.abilist
adb install -r "$apk"
adb logcat -c
adb shell am start -n "$PACKAGE/org.qtproject.qt.android.bindings.QtActivity" \
    -e applicationArguments --smoke-test

for _ in $(seq 1 60); do
    log=$(adb logcat -d)
    if grep -q "artlab-smoke: ok" <<<"$log"; then
        echo "artlab-smoke: ok"
        exit 0
    fi
    if grep -A2 "FATAL EXCEPTION" <<<"$log" | grep -q "$PACKAGE" \
        || grep "Fatal signal" <<<"$log" | grep -q "artlab"; then
        echo "O ArtLab caiu no emulador:" >&2
        tail -n 120 <<<"$log" >&2
        exit 1
    fi
    sleep 1
done
echo "Não apareceu \"artlab-smoke: ok\" no logcat em 60 s." >&2
adb logcat -d | tail -n 150 >&2
exit 1
