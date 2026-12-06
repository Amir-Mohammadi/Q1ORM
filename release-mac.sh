#!/usr/bin/env bash
set -euo pipefail

die() {
    printf 'ERROR: %s\n' "$*" >&2
    exit 1
}



detect_qt() {
    # Respect manually configured Qt installation
    if [[ -n "${QTDIR:-}" ]]; then
        echo "$QTDIR"
        return 0
    fi

    # macOS: Search standard Qt installation directory
    if [[ "$OSTYPE" == "darwin"* ]]; then
        local qt_root="$HOME/Qt"

        [[ -d "$qt_root" ]] || return 1

        local qt_version
        local qt_path

        for qt_version in "$qt_root"/*; do
            [[ -d "$qt_version/macos" ]] || continue

            qt_path="$qt_version/macos"

            if [[ -f "$qt_path/lib/cmake/Qt6/Qt6Config.cmake" ]]; then
                echo "$qt_path"
                return 0
            fi
        done
    fi

    return 1
}


PROJECT="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"

# Detect OS
OS_NAME="$(uname -s)"
case "$OS_NAME" in
    Darwin)
        BUILD_SUBDIR="build-macos"
        JOBS="$(sysctl -n hw.logicalcpu 2>/dev/null || getconf _NPROCESSORS_ONLN 2>/dev/null || echo 4)"
        PLATFORM_LABEL="macOS"
        ;;
    Linux)
        BUILD_SUBDIR="build-ubuntu"
        JOBS="$(nproc 2>/dev/null || getconf _NPROCESSORS_ONLN 2>/dev/null || echo 4)"
        PLATFORM_LABEL="Ubuntu/Linux"
        ;;
    *)
        BUILD_SUBDIR="build-release"
        JOBS="$(getconf _NPROCESSORS_ONLN 2>/dev/null || echo 4)"
        PLATFORM_LABEL="$OS_NAME"
        ;;
esac

# Separate directory to avoid changing your existing build tree.
BUILD="$PROJECT/$BUILD_SUBDIR"
RELEASE="$PROJECT/Releases/Release-0.1"


QT="$(detect_qt)" || die 

command -v cmake >/dev/null 2>&1 || die "CMake is not installed."

echo "============================================"
echo "          Q1ORM $PLATFORM_LABEL Builder"
echo "============================================"
echo "Project : $PROJECT"
echo "Build   : $BUILD"
echo "Release : $RELEASE"
echo "Parallel: $JOBS jobs"

cmake_args=(
    -S "$PROJECT"
    -B "$BUILD"
    -DCMAKE_BUILD_TYPE=Release
    -DQ1ORM_BUILD_TOOLS=ON
)

# If QTDIR is provided, use that Qt installation.
# Otherwise let find_package() in CMake locate Qt.
if [[ -n "$QT" ]]; then
    [[ -d "$QT" ]] || die "QTDIR does not exist: $QT"
    cmake_args+=("-DCMAKE_PREFIX_PATH=$QT")
    echo "Qt      : $QT"
else
    echo "Qt      : default CMake discovery"
fi

echo
echo "[1/5] Configuring..."
cmake "${cmake_args[@]}"

echo
echo "[2/5] Building library..."
# Your current build tree indicates that the library target is Src.
cmake --build "$BUILD" \
    --target Src \
    --config Release \
    --parallel "$JOBS"

echo
echo "[3/5] Building tools..."
cmake --build "$BUILD" \
    --target ExampleProjectModifier \
    --config Release \
    --parallel "$JOBS"

echo
echo "[4/5] Building all targets..."
cmake --build "$BUILD" \
    --config Release \
    --parallel "$JOBS"

echo
echo "[5/5] Installing..."
cmake --install "$BUILD" \
    --config Release \
    --prefix "$RELEASE"

echo
echo "Installed files:"
find "$RELEASE" -maxdepth 2 \( -type f -o -type l \) -print

echo
echo "Build and installation completed."
echo "Note: Qt runtime libraries are not bundled by this script."

