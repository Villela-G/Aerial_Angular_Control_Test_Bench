| Author | Last editor | Last modified |
|---|---|---|
| Guilherme Villela | Guilherme Villela | 2026-09-15 |

# Build and flash in STM32CubeIDE

**Runs**: a fresh clone compiled and flashed on the NUCLEO-F401RE.
**Firmware**: any. **Hardware**: NUCLEO-F401RE over USB (ST-LINK).

## Purpose

The IDE project files (`.project`, `.cproject`, `Drivers/`, linker scripts)
are gitignored; each clone generates them once from the `.ioc`.

## Prerequisites

- STM32CubeIDE with the STM32Cube FW_F4 **1.28.3** pack.
- A workspace folder **outside** the repository.

## Steps

1. Clone into a folder named `educational_aerial_bench` (same as the `.ioc`;
   CubeIDE requires the project name to equal the `.ioc` name).
2. Open `educational_aerial_bench.ioc` in STM32CubeMX (toolchain STM32CubeIDE)
   and click *Generate Code*.
3. In STM32CubeIDE: *File > Import > General > Existing Projects into
   Workspace*, root = the repo folder, "Copy projects into workspace"
   **unchecked**.
4. Choose the application: edit `#define APP_MODE` in `Core/Src/main.c`, or
   set it per build in *Project > Properties > C/C++ Build > Settings > MCU GCC
   Compiler > Preprocessor* (e.g. `APP_MODE=1`). *Project > Build Project*.
   Expect 0 errors and 0 warnings.
5. *Run > Debug* (or *Run*) with the board connected; ST-LINK flashes and
   starts the firmware. LD2 blinks for a second.

## Expected result

LD2 blinks for 1 s and the board waits for B1 (no console prompt on the lean firmware).

## Known failures

| Symptom | Cause | Fix |
|---|---|---|
| Stray `.metadata/` in the repo | Repo folder used as workspace | Delete it, pick a workspace outside the repo |
| Project name mismatch | Folder renamed | Folder must be `educational_aerial_bench` |
