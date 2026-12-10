# Nintendo Switch target (experimental)

This is the desktop application (`src/app`: SDL3, SDL_GPU and the Dear ImGui
launcher) built for the Nintendo Switch homebrew environment with devkitA64
and libnx. It is a native `.nro` for the Homebrew Menu. The i960, TGP and
68000 programs still come from the host recompilation pipeline; no
interpreter, replacement game logic, ROM bytes or generated code is added.

SDL3 must be a build with the homebrew Switch backend and a private SDL_GPU
driver, `deko3d`. The ImGui `sdlgpu3` backend needs DKSH shaders for that
driver: `platform/switch/imgui/shader.vert|frag` are compiled with devkitPro's
`uam` at configure time (`dksh_header.py`), and a patched copy of
`imgui_impl_sdlgpu3.cpp` that uses them is generated in the build directory.

The hardware renderer does not start on the Switch (its shaders are
SPIR-V/DXIL/MSL only, and the deko3d driver has no storage buffers), so the
game runs on the software (CPU) renderer. The runtime fast paths
(`M2_FAST_BUS/TGP/CPU/GEO`) and `M2_FAST_GEN` are on by default
(`-DDAYTONA_SWITCH_FAST_PATHS=OFF` turns them off).

Switch-only changes in `src/app` are under `#ifdef __SWITCH__`: `main.cpp`,
`launcher.cpp`, `config.cpp`, `controls.cpp`, `gpu_device.h` and
`link_socket.cpp`. Other platforms build as before.

## Requirements

- devkitPro with devkitA64, libnx, deko3d and the tools `uam`, `nacptool`
  and `elf2nro`.
- SDL3 with the Switch backend and the deko3d GPU driver, installed for the
  devkitA64 toolchain.
- Python 3 and a host C++ compiler for the recompilation step.
- Your own ROM set: `daytona` (Revision A) or `daytona93`, as a `.zip`.

## Build

1. On the host, fetch the dependencies and generate the game code from your
   ROM set (it is never distributed):

   ```sh
   python3 scripts/setup.py --no-build
   python3 scripts/recompile.py --set daytona --build-dir build-daytona
   ```

   On a headless Linux without X11/Wayland development packages, the host
   build may need `-DSDL_UNIX_CONSOLE_BUILD=ON`.

2. Configure and build the Switch target:

   ```sh
   cmake -S platform/switch -B build-switch -G Ninja \
       -DCMAKE_TOOLCHAIN_FILE=$DEVKITPRO/cmake/Switch.cmake \
       -DSDL3_DIR=<SDL3 with deko3d>/lib/cmake/SDL3 \
       -DDAYTONA_SWITCH_ROMSET=daytona \
       -DDAYTONA_GEN_ROOT=<repo>/build-daytona/gen
   cmake --build build-switch
   ```

   The result is `build-switch/daytona.nro`. `DAYTONA_SWITCH_TITLE`,
   `DAYTONA_SWITCH_AUTHOR`, `DAYTONA_SWITCH_VERSION` and `DAYTONA_SWITCH_ICON`
   (256 x 256 JPEG) set the Homebrew Menu entry.

## Install and play

Copy `daytona.nro` and the ROM set `daytona.zip` to `sdmc:/switch/daytona/`
(the default ROM path is `sdmc:/switch/daytona/<set>.zip`) and start it from
the Homebrew Menu. Settings and saved data go to `sdmc:/switch/daytona/<set>/`.
Started with `nxlink`, the log (including a performance line every 5 s) goes
to the host.

| Action | Button |
|---|---|
| Open the launcher in game | `-` and `+` together |
| Launcher | D-pad to move, A to activate (the touch screen is untested) |
| Test | Left stick click (L3) |
| Service | Right stick click (R3) |

In Revision A's test mode: Y = GREEN (cursor up), A = RED (cursor down),
X = YELLOW (mode up), B = BLUE (mode down), `+` = START (select).

Revision A's factory setting is a linked twin cabinet and stops at
"NETWORK CHECKING". Once, in test mode, set GAME SYSTEM > LINK ID to SINGLE
and CABINET to UPLIGHT.

## Status and limitations

- Tested on a real Switch with Revision A (`daytona`): launcher, test mode,
  attract mode and a race (coin, start, circuit select, accelerator).
  Steering and sound were not checked yet. `daytona93` is untested.
- ROM sets must be `.zip`; 7z sets are not supported on the Switch.
- Software renderer only (see above).
- Link play listens on IPv4 only (libnx has no IPv6) and is untested.
- The launcher has no file picker; keep the ROM set at the default path.

## Performance

Measured on a real Switch (2026-12-11, docked, stock clocks: CPU 1020 MHz,
GPU 768 MHz, memory 1600 MHz) in the attract demo, with the software renderer:
about 19 frames/s (the arcade runs at 57.52). A frame takes about 52 ms, and
almost all of it is the 3D drawing:

| Part | ms per frame |
|---|---|
| i960 and TGP | 2.4 |
| geometry | 1.1 |
| video (software 3D drawing) | 46–49 |
| sound | 1.5 |

Screens without 3D (the boot checks and the test menu) run at full speed, at
about 7 ms per frame. Full speed in the races needs the hardware renderer,
which needs fragment storage buffers in SDL3's deko3d driver.

During the game a line in the top-left corner shows the last second's speed,
the parts of a frame, the dock state and the clocks; nxlink's log gets the
same line every 5 seconds.
