# TempestPlayer

A local-first music and video player for Windows 10 and 11. Early development: it plays music and video files, lists the music in your folders by artist, album, genre and track, and has a play queue, playlists, favorites and a history. Albums play without gaps, and the media keys on your keyboard work. There is a ten-band equalizer, and you can choose the output device. Videos get their own library, continue where you stopped, and let you choose audio tracks and subtitles. Press F1 for the keyboard shortcuts. There is no release to download yet.

The design and roadmap are in [docs/PLAN.md](docs/PLAN.md).

## Building

You need:

- Visual Studio 2022 or its Build Tools, with the C++ workload and CMake
- [vcpkg](https://github.com/microsoft/vcpkg)
- Qt 6.12 or newer for MSVC 2022 x64

Set two environment variables:

- `VCPKG_ROOT`: your vcpkg folder
- `QT_ROOT_DIR`: your Qt kit folder, for example `C:\Qt\6.12.1\msvc2022_64`

Then, from a Visual Studio developer prompt:

```
cmake --preset windows
cmake --build --preset debug
ctest --preset debug
```

To run from the build folder, add `%QT_ROOT_DIR%\bin` to `PATH`. Use `--data-folder <folder>` to keep test data away from your own library.

## Plugins

The app cannot load plugins yet. A source plugin template that runs with Node.js is in [Plugins/Templates/Source](Plugins/Templates/Source).
