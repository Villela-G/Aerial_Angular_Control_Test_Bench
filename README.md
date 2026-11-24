| Author | Last editor | Last modified |
|---|---|---|
| André Carmona Hernandes | Guilherme Villela | 2026-11-09 |

# educational\_aerial\_bench

Esse projeto serve para controlar a bancada de testes para aprendizado de controladores e sistemas embarcados com foco em drone.

## Firmware

V1 (release `v1.0`) has three builds, chosen at compile time with `APP_MODE`
(see [docs/architecture/README.md](docs/architecture/README.md)): the motor
acquisition sequence (default: load cell and motor Hall counts for the thrust
and RPM curves), the arm angle PID in three forms, and the arm encoder ground
truth. After boot, press the blue B1 button to open the temporary serial menu
on the ST-LINK virtual COM port (115200 8N1): it picks the motor or the PID
form, or calibrates the ESCs. Reset the board to choose another option.
Procedures are in [docs/runbooks](docs/runbooks/README.md).

V1 has the thrust and RPM curves of the left motor only. The right motor Hall
board was fixed on 2026-11-09 (#71); its curve is not measured yet.

## Opening in STM32CubeIDE

The IDE project files (`.project`, `.cproject`, `Drivers/`, linker scripts)
are gitignored, so each clone creates them once:

1. Clone into a folder named `educational_aerial_bench` (same as the `.ioc`).
2. Open `educational_aerial_bench.ioc` in STM32CubeMX (toolchain
   STM32CubeIDE) and click *Generate Code*. Requires the STM32Cube FW_F4
   1.28.3 pack.
3. In STM32CubeIDE, with a workspace **outside** the repo: *File > Import >
   General > Existing Projects into Workspace*, root = the repo folder,
   "Copy projects into workspace" unchecked.

Never pick the repo folder as the workspace, and remove any stray `.metadata/`.
