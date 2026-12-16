# TempestPlayer

A local-first music and video player for Windows 10 and 11. Early development: there is nothing to use yet.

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

To run from the build folder, add `%QT_ROOT_DIR%\bin` to `PATH`.

## Plugins

The app cannot load plugins yet. A source plugin template that runs with Node.js is in [Plugins/Templates/Source](Plugins/Templates/Source).
