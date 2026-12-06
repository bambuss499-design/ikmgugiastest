# Sapru — Sakura ImGui interface

A native C++17 portfolio interface built with Dear ImGui, SDL2, and OpenGL. The repository vendors Dear ImGui and its SDL2/OpenGL3 backends under `third_party/imgui/`; no HTML or browser runtime is used.

Sapru is intentionally a visual-only portfolio piece. Sign-in accepts any non-empty username and password and does not contact a server. If “Remember my username” is selected, only the username is saved locally. Product launches and the 30-second spoofer screen are timed interface animations; they do not launch games, access hardware identifiers, spoof components, change the system, or modify game files.

## Build

Requirements: CMake 3.20+, a C++17 compiler, OpenGL development libraries, and SDL2 development files. If SDL2 is not installed, CMake attempts to download the pinned SDL2 2.30.11 source from the official GitHub repository during configure.

### Linux (Debian / Ubuntu)

```sh
sudo apt install build-essential cmake libsdl2-dev libgl1-mesa-dev
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
./build/sapru
```

### macOS

Install CMake and SDL2 (for example with Homebrew), then:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
./build/sapru
```

### Windows

Install Visual Studio with the C++ workload, CMake, and SDL2 development files, then configure and build with CMake. For example, from a Developer PowerShell:

```powershell
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
.\build\Release\sapru.exe
```

The first launch opens the sign-in screen. Enter any username and password. The Products tab has two 20-second launch previews and an upcoming GTA V card; Spoofer has a separate 30-second sequence.

## Third-party code

Dear ImGui core and the SDL2/OpenGL3 backends are vendored from [ocornut/imgui](https://github.com/ocornut/imgui) (MIT license, see `third_party/imgui/LICENSE.txt`). SDL2 is found on the system first, or fetched from [libsdl-org/SDL](https://github.com/libsdl-org/SDL) by CMake if needed.
