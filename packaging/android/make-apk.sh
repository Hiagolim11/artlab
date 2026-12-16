#!/usr/bin/env bash
# Gera o APK do ArtLab para Android (arm64), assinado.
#
#   packaging/android/make-apk.sh <pasta de build> <pasta de saída>
#
# Saída: <pasta de saída>/ArtLab-<versão>-android-arm64.apk
#
# Precisa do Qt para Android e do Qt do desktop (o Qt do Android usa as ferramentas do desktop),
# do SDK e do NDK do Android e de um JDK 17 ou mais novo. Os caminhos vêm destas variáveis:
#   QT_ANDROID        Qt para Android  (padrão: $HOME/Qt/6.8.3/android_arm64_v8a)
#   QT_HOST_PATH      Qt do desktop    (padrão: $HOME/Qt/6.8.3/gcc_64)
#   ANDROID_SDK_ROOT  SDK do Android   (padrão: $ANDROID_HOME ou $HOME/Android/Sdk)
#   ANDROID_NDK_ROOT  NDK              (padrão: $ANDROID_SDK_ROOT/ndk/26.1.10909125)
#
# Assinatura: com ANDROID_KEYSTORE_BASE64 (o .keystore em base64) e ANDROID_KEYSTORE_PASSWORD
# definidas, usa essa chave (apelido "artlab"). Sem elas, usa uma chave de depuração criada em
# <pasta de build>/debug.keystore: o APK instala, mas não atualiza um APK assinado com outra chave.
set -euo pipefail

if [ $# -ne 2 ]; then
    echo "uso: $0 <pasta de build> <pasta de saída>" >&2
    exit 2
fi

SRC=$(cd "$(dirname "$0")/../.." && pwd)
mkdir -p "$1" "$2"
BUILD=$(cd "$1" && pwd)
OUT=$(cd "$2" && pwd)

QT_ANDROID=${QT_ANDROID:-$HOME/Qt/6.8.3/android_arm64_v8a}
QT_HOST_PATH=${QT_HOST_PATH:-$HOME/Qt/6.8.3/gcc_64}
ANDROID_SDK_ROOT=${ANDROID_SDK_ROOT:-${ANDROID_HOME:-$HOME/Android/Sdk}}
ANDROID_NDK_ROOT=${ANDROID_NDK_ROOT:-$ANDROID_SDK_ROOT/ndk/26.1.10909125}
BUILD_TOOLS=$ANDROID_SDK_ROOT/build-tools/34.0.0
export ANDROID_SDK_ROOT ANDROID_NDK_ROOT

for path in "$QT_ANDROID/bin/qt-cmake" "$QT_HOST_PATH/bin" "$ANDROID_NDK_ROOT/source.properties" \
            "$BUILD_TOOLS/apksigner" "$BUILD_TOOLS/zipalign"; do
    if [ ! -e "$path" ]; then
        echo "Não encontrei $path (veja as variáveis no começo deste script)." >&2
        exit 1
    fi
done

"$QT_ANDROID/bin/qt-cmake" -S "$SRC" -B "$BUILD" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DQT_HOST_PATH="$QT_HOST_PATH" \
    -DANDROID_SDK_ROOT="$ANDROID_SDK_ROOT" \
    -DANDROID_NDK_ROOT="$ANDROID_NDK_ROOT" \
    -DQT_ANDROID_ABIS=arm64-v8a
cmake --build "$BUILD" --target apk

VERSION=$(sed -n 's/^CMAKE_PROJECT_VERSION:STATIC=//p' "$BUILD/CMakeCache.txt")
UNSIGNED=$(find "$BUILD/src/app/android-build" -path '*/outputs/apk/release/*.apk' | head -n 1)
if [ -z "$VERSION" ] || [ -z "$UNSIGNED" ]; then
    echo "O build terminou sem APK (versão \"$VERSION\")." >&2
    exit 1
fi

APK="$OUT/ArtLab-$VERSION-android-arm64.apk"
ALIGNED="$BUILD/artlab-aligned.apk"
"$BUILD_TOOLS/zipalign" -p -f 4 "$UNSIGNED" "$ALIGNED"

if [ -n "${ANDROID_KEYSTORE_BASE64:-}" ] && [ -n "${ANDROID_KEYSTORE_PASSWORD:-}" ]; then
    KEYSTORE=$(mktemp "$BUILD/release-XXXXXX.keystore")
    trap 'rm -f "$KEYSTORE"' EXIT
    printf '%s' "$ANDROID_KEYSTORE_BASE64" | base64 -d > "$KEYSTORE"
    "$BUILD_TOOLS/apksigner" sign --ks "$KEYSTORE" --ks-key-alias artlab \
        --ks-pass env:ANDROID_KEYSTORE_PASSWORD --key-pass env:ANDROID_KEYSTORE_PASSWORD \
        --out "$APK" "$ALIGNED"
else
    KEYSTORE="$BUILD/debug.keystore"
    if [ ! -f "$KEYSTORE" ]; then
        keytool -genkeypair -keystore "$KEYSTORE" -storepass android -keypass android \
            -alias androiddebugkey -keyalg RSA -keysize 2048 -validity 10000 \
            -dname "CN=Android Debug,O=Android,C=US" >/dev/null
    fi
    "$BUILD_TOOLS/apksigner" sign --ks "$KEYSTORE" --ks-key-alias androiddebugkey \
        --ks-pass pass:android --key-pass pass:android --out "$APK" "$ALIGNED"
    echo "Aviso: assinado com chave de depuração (defina ANDROID_KEYSTORE_BASE64 e ANDROID_KEYSTORE_PASSWORD para a chave do ArtLab)."
fi
rm -f "$ALIGNED" "$APK.idsig"

echo "APK: $APK"
