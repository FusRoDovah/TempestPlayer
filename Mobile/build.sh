#!/usr/bin/env bash
# Builds the Android app: Mobile/build.sh [arm64-v8a|x86_64] [Debug|Release]
# x86_64 is for the emulator. The tools are expected under $TEMPEST_DEV (E:/Dev).
set -euo pipefail
abi=${1:-arm64-v8a}
config=${2:-Release}
dev=${TEMPEST_DEV:-E:/Dev}
qt=$dev/Qt/6.12.1
case $abi in
    arm64-v8a) kit=android_arm64_v8a; triplet=arm64-android ;;
    x86_64) kit=android_x86_64; triplet=x64-android ;;
    *) echo "Unknown processor type: $abi"; exit 1 ;;
esac
export JAVA_HOME=$dev/Android/jdk ANDROID_HOME=$dev/Android/Sdk ANDROID_SDK_ROOT=$dev/Android/Sdk
export ANDROID_USER_HOME=$dev/Android/user GRADLE_USER_HOME=$dev/Android/gradle
export ANDROID_NDK_HOME=$dev/Android/Sdk/ndk/30.0.16248370
export ANDROID_NDK_ROOT=$ANDROID_NDK_HOME VCPKG_DEFAULT_BINARY_CACHE=$dev/vcpkg-cache
tools=$dev/VS2022BuildTools/Common7/IDE/CommonExtensions/Microsoft/CMake
cmake=$tools/CMake/bin/cmake.exe
root=$(cd "$(dirname "$0")/.." && (pwd -W 2>/dev/null || pwd))
build=$root/build-$abi-$config

if [ ! -f "$build/build.ninja" ]; then
    "$cmake" -S "$root" -B "$build" -G Ninja \
        -DCMAKE_MAKE_PROGRAM="$tools/Ninja/ninja.exe" \
        -DCMAKE_BUILD_TYPE="$config" \
        -DCMAKE_TOOLCHAIN_FILE="$dev/vcpkg/scripts/buildsystems/vcpkg.cmake" \
        -DVCPKG_CHAINLOAD_TOOLCHAIN_FILE="$qt/$kit/lib/cmake/Qt6/qt.toolchain.cmake" \
        -DVCPKG_TARGET_TRIPLET="$triplet" -DVCPKG_MANIFEST_DIR="$root/Mobile" \
        -DQT_HOST_PATH="$qt/msvc2022_64" -DANDROID_ABI="$abi" -DANDROID_PLATFORM=android-28 \
        -DANDROID_SDK_ROOT="$ANDROID_SDK_ROOT" -DANDROID_NDK_ROOT="$ANDROID_NDK_ROOT" \
        ${TEMPEST_OPENSSL_DIR:+-DTEMPEST_OPENSSL_DIR="$TEMPEST_OPENSSL_DIR"}
fi
"$cmake" --build "$build" --target apk --parallel "${JOBS:-10}" ${KEEP_GOING:+-- -k 0}
find "$build/Mobile" -name "*.apk" -newer "$build/build.ninja" 2>/dev/null || true
