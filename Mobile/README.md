# TempestPlayer for Android

The phone app shares Core, Application, the mpv backend and the extension hosts with the Windows app. Its interface is its own, in this folder. Not included on purpose: Discord, Spotify and the connection to other Tempest apps.

## Build

`Mobile/build.sh <abi> [Release|Debug]` with `arm64-v8a` for phones or `x86_64` for the emulator. It needs Qt for Android with the image formats module, the Android SDK and NDK, a JDK and vcpkg; the script names the variables it reads. The APK it makes is unsigned.

Third-party parts are pinned: libmpv in `third_party/mpv/Android.cmake` (LGPL build), OpenSSL in `third_party/openssl`.

## Differences from Windows

- Video is drawn through OpenGL (`MpvVideoSurface`), not Direct3D.
- The bundled mpv is older (client API 2.2): `loadfile` has no index argument.
- AES for extensions comes from OpenSSL instead of Windows.
