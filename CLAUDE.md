# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

Second Movement is the firmware for [Sensor Watch](https://www.sensorwatch.net): C99 on a bare-metal ARM microcontroller, also buildable as a browser simulator.

## Commands

```sh
git submodule update --init --recursive    # gossamer, tinyusb, littlefs, utz

# Hardware build (arm-none-eabi-gcc) -> build/firmware.uf2
make BOARD=sensorwatch_red DISPLAY=classic
make install                               # copy to watch in bootloader mode (double-tap reset; WATCHBOOT drive)

# Simulator build (emscripten) -> build-sim/firmware.html
emmake make BOARD=sensorwatch_red DISPLAY=classic
python3 -m http.server -d build-sim        # open http://localhost:8000/firmware.html

make clean                                 # required after changing BOARD, DISPLAY or any header
make -C tests/wumpus                       # the only test suite; native compiler with ASan/UBSan
```

- `BOARD`: `sensorwatch_pro`, `sensorwatch_green`, `sensorwatch_red` (Sensor Watch Lite), `sensorwatch_blue`. `DISPLAY`: `classic`, `custom`. Both are mandatory.
- Optional: `TIMESET=year|day|minute` seeds the clock from the build machine; `NOSLEEP=1` disables low energy mode.
- There is no linter. CI (`.github/workflows/build.yml`) builds every board × display combination for both hardware and simulator, and runs the wumpus tests.
- `flake.nix` and `.devcontainer/` provide toolchains.

## Architecture

**Layers**, bottom up:
- `gossamer/` (submodule): chip support, `main()`, and the make rules (`make.mk`, `rules.mk`). It calls the `app_init` / `app_setup` / `app_loop` hooks that `movement.c` implements.
- `watch-library/`: watch peripheral API (display, RTC, buzzer, sensors). `shared/` is common code; `hardware/` and `simulator/` are two implementations of the same API, chosen by `EMSCRIPTEN`. An API change usually needs both.
- `movement.c` / `movement.h`: the application framework. It owns the event loop, button handling, face switching, timeouts, sleep, time zones, settings and background tasks. Faces should go through `movement_*` functions for these.
- `watch-faces/{clock,complication,demo,sensor,settings,io}/`: one `.c`/`.h` pair per face.

**Face contract.** A face is a `watch_face_t` of `setup`, `activate`, `loop`, `resign` and optional `advise`, defined as a macro in its header. `movement.h` documents each callback in detail. The points that matter most:
- `setup` runs at boot *and again after every wake from low energy mode*. Allocate the context only when `*context_ptr == NULL`; configure pins and peripherals on each call.
- `loop` should pass unhandled events to `movement_default_loop_handler`, and returns `true` if the watch may sleep. A face that overrides MODE must still provide a way to leave.
- In `EVENT_LOW_ENERGY_UPDATE` and `EVENT_BACKGROUND_TASK`, peripherals are off. Low energy updates must not wake them; a background task that does must restore them.
- A face that raises the tick frequency must reset it to 1 Hz in `resign`.
- `advise` is polled once a minute for every face, foreground or not.

**Adding a face.** Run from inside `template/`, since the script uses relative paths:

```sh
cd template && python3 watch_face.py <clock|complication|demo|sensor|settings> <name> --author-name "..."
```

It creates the files and registers them in `movement_faces.h` and `watch-faces.mk`. Put the face in `watch_faces[]` in `movement_config.h` to include it in the firmware.

**Configuration.** `movement_config.h` sets the face list and order, the default settings, and `MOVEMENT_SECONDARY_FACE_INDEX`. That index is computed as an offset from the end of the list, so adding or removing faces can change which ones are secondary.

**Persistence.** Settings are a packed 32-bit `movement_settings_t`, saved as `settings.u32` on the littlefs filesystem (`filesystem/`) and mirrored to RTC backup register 0. Faces can claim spare backup registers with `movement_claim_backup_register()`. Over USB, `shell/` offers a serial console for inspecting the filesystem.

**`legacy/`** holds faces and libraries from the original Movement firmware. It is not part of the build.

## Build pitfalls

- **Editing a header does not trigger a rebuild; run `make clean` first.** This includes `movement_config.h`, so a changed face list is otherwise silently left out of the firmware. The dependency flags in `gossamer/make.mk` expand so that every compile overwrites one file, `build/.d`.
- All object files land flat in the build directory, so source basenames must be unique across the whole tree.
- A new source file that isn't a face must be added to `SRCS` in the `Makefile`, and a new directory to `INCLUDES`.
- `tests/wumpus` compiles the real `wumpus_face.c` against a stub `movement.h`. If that face starts using another Movement or watch-library call, add it to the stub.
