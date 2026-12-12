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

The 3D is drawn by the hardware (GPU) renderer, the default on the Switch:
the software (CPU) renderer is too slow there (below). Its shaders,
`src/app/gpu/m2.hlsl`, are ported by hand to GLSL in `platform/switch/gpu`
(keep the two in step) and compiled to DKSH with `uam` at build time. They
read the texture RAM, luma RAM, colour table and tilemap data from fragment
storage buffers, which the deko3d driver must support (storage buffer slot N
is GLSL `binding = N`). The runtime fast paths
(`M2_FAST_BUS/TGP/CPU/GEO`) and `M2_FAST_GEN` are on by default
(`-DDAYTONA_SWITCH_FAST_PATHS=OFF` turns them off).

Switch-only changes in `src/app` are under `#ifdef __SWITCH__`: `main.cpp`,
`launcher.cpp`, `config.cpp`, `config.h`, `controls.cpp`, `gpu_device.h`,
`gpu/gpu_renderer.cpp` and `link_socket.cpp`. Other platforms build as before.

## Requirements

- devkitPro with devkitA64, libnx, deko3d and the tools `uam`, `nacptool`
  and `elf2nro`. deko3d is v0.5.0 with a fix of the blend state's alpha
  destination factor: the `switch` branch of
  [nx-version/deko3d](https://github.com/nx-version/deko3d) (8e57907), installed over
  the package's.
- SDL3 with the Switch backend and the deko3d GPU driver (with read-only
  storage buffers in the vertex and fragment stages), installed for the devkitA64
  toolchain: the `switch` branch of [nx-version/SDL](https://github.com/nx-version/SDL)
  (d8209bd; SDL release-3.4.12 with the Switch backend of
  [sdl3-switch](https://github.com/nx-version/sdl3-switch) and the driver). Its
  `docs/README-switch-deko3d.md` has the build commands.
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
- The hardware renderer is not pixel-exact (as on the desktop). Its picture
  was compared with the software renderer's by eye only.
- Link play listens on IPv4 only (libnx has no IPv6) and is untested.
- The launcher has no file picker; keep the ROM set at the default path.

## Performance

Measured on a real Switch (2026-12-11, docked, stock clocks: CPU 1020 MHz,
GPU 768 MHz, memory 1600 MHz) in the attract demo, CPU time per frame:

| Part | Hardware renderer (default) | Software renderer |
|---|---|---|
| i960 and TGP | 2.5 ms | 2.4 ms |
| geometry | 0.8–1.5 ms | 1.1 ms |
| video | 0.2 ms | 46–49 ms (the 3D drawing) |
| sound | 1.1–1.8 ms | 1.5 ms |
| whole frame | 4.7–6.1 ms | about 52 ms |
| frames/s | 57–58 (full speed, the arcade's 57.52) | about 19 |

The GPU's time per frame (the deko3d driver's `DK3D_STATS=1`, passed through
nxlink as `-- --env DK3D_STATS=1`), docked, in the attract demo:

| Mode (GPU clock) | Super sampling | 3D target | GPU busy per frame | Pictures shown |
|---|---|---|---|---|
| Docked (768 MHz) | Off | 896 x 384 | 1.4–3.8 ms (8–22%) | every frame |
| Docked (768 MHz) | 2x | 1792 x 768 | 9.1–10.6 ms (55–64%) | every frame |
| Handheld (307 MHz) | Off | 896 x 384 | 2.8–8.9 ms (17–53%) | every frame |
| Handheld (307 MHz) | 2x | 1792 x 768 | 23–30 ms (100%) | about 33–43 a second |

The game itself runs at 57–58 frames/s in all four (the CPU stays at
1020 MHz). Off, the default, keeps every picture in both modes (the longest
handheld frame's GPU work was 10.1 ms of 17.4). 2x is for docked play only: in
handheld mode the GPU cannot finish a picture every frame, and the speed
line's frames/s (the game's frames) does not show it. 3x and 4x were not
measured.

During the game a line in the top-left corner shows the last second's speed,
the parts of a frame, the dock state and the clocks; nxlink's log gets the
same line every 5 seconds.
