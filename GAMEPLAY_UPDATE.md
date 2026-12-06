# Aether gameplay update

Build: run `./build.ps1` in PowerShell with MinGW g++ and Python on PATH, or `./build.sh` in MSYS2.

The distributable is **Aether.exe**. All runtime art, audio and shaders are appended to it. First launch streams them through a 64 KiB buffer into a versioned temporary cache; subsequent launches reuse it. No separate asset directory or MinGW runtime DLL is required beside the executable. Windows system DLLs and a working OpenGL driver are still required.

## Gameplay

- WASD moves, mouse looks, Shift runs, E examines evidence or interviews a nearby witness, P pauses.
- In interviews, 1-4 choose questions, Backspace restores the question list, Space leaves.
- Recover three clues, combine their numeric constraints, and enter the resulting code at the central console to stop Aether. Escape leaves the console; Escape elsewhere returns to the menu.
- The map uses one world unit per metre. Its grid spans 50 m per square. The teal route uses a bounded 5 m navigation grid around building footprints; route distance is approximate, while direct distance is shown separately.
- Witnesses use lightweight articulated low-poly characters with idle, walking, running, turning and fleeing poses. These replace the incompatible imported character rigs; source models remain untouched.
- The first-person perspective and original city art remain in place.

## Resource handling and checks

The UI wraps text in fixed scratch buffers. Navigation uses fixed-size arrays and refreshes at most twice per second. NPC rendering does not allocate models or animation clips per character. Model textures are released explicitly on world teardown, and the logging callback no longer calls itself.

`Aether.exe --smoke-test` renders gameplay, interviews, running, the evidence console and the main menu at 1280x720 and 640x480, then unloads and reloads the world six times before exiting. This is a rendering/lifecycle smoke test, not a full playthrough or formal leak-detector result.

Validated on 2026-12-04: isolated single-executable launch exited successfully after six world reloads; working-set samples near the end were 297-303 MiB. Package footer and all 435 embedded files passed structural checks. All 32 possible clue/code combinations have exactly one solution. Dialogue, terminal, gameplay and menu screenshots were visually inspected.
