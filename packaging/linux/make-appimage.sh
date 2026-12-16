#!/usr/bin/env bash
# Monta o AppImage do ArtLab a partir de um build Release já compilado.
#
# Uso: packaging/linux/make-appimage.sh <pasta-do-build> <pasta-de-saída>
# Precisa de QT_ROOT (ou QT_ROOT_DIR) apontando para o Qt usado no build, ex.: ~/Qt/6.8.3/gcc_64.
# Baixa o linuxdeploy e o plugin do Qt para <build>/tools na primeira vez.
set -euo pipefail

if [ $# -ne 2 ]; then
    echo "Uso: $0 <pasta-do-build> <pasta-de-saída>" >&2
    exit 2
fi
build=$(realpath "$1")
mkdir -p "$2"
out=$(realpath "$2")
qt_root=${QT_ROOT:-${QT_ROOT_DIR:-}}
if [ -z "$qt_root" ]; then
    echo "Defina QT_ROOT com a pasta do Qt (ex.: ~/Qt/6.8.3/gcc_64)." >&2
    exit 2
fi
version=$(sed -n 's/^CMAKE_PROJECT_VERSION:STATIC=//p' "$build/CMakeCache.txt")
if [ -z "$version" ]; then
    echo "Não achei a versão em $build/CMakeCache.txt (o build foi configurado?)." >&2
    exit 2
fi

tools="$build/tools"
mkdir -p "$tools"
for tool in linuxdeploy linuxdeploy-plugin-qt; do
    file="$tools/$tool-x86_64.AppImage"
    if [ ! -x "$file" ]; then
        curl -fsSL -o "$file" "https://github.com/linuxdeploy/$tool/releases/download/continuous/$tool-x86_64.AppImage"
        chmod +x "$file"
    fi
done

appdir="$build/AppDir"
rm -rf "$appdir"
DESTDIR="$appdir" cmake --install "$build" --prefix /usr

export QMAKE="$qt_root/bin/qmake"
export LD_LIBRARY_PATH="$qt_root/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"  # o binário instalado não tem RPATH
export APPIMAGE_EXTRACT_AND_RUN=1          # sem FUSE (CI, contêineres)
export LINUXDEPLOY_OUTPUT_VERSION="$version"
export PATH="$tools:$PATH"                 # o linuxdeploy acha o plugin pelo PATH

work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
(cd "$work" && linuxdeploy-x86_64.AppImage --appdir "$appdir" --plugin qt --output appimage \
    --desktop-file "$appdir/usr/share/applications/artlab.desktop")

final="$out/ArtLab-$version-x86_64.AppImage"
mv "$(ls "$work"/*.AppImage | head -n 1)" "$final"
chmod +x "$final"
echo "$final"
