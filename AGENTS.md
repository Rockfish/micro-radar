# Notes for coding agents

Aircraft radar for an ESP32-2432S028R board (no PSRAM, 240x320 SPI screen, resistive touch), plus a
desktop emulator. C++17, PlatformIO. The README covers use; `docs/*.html` covers design.

## Layout

- `src/app/` - the whole program, shared by both targets. No Arduino, SDL or OS headers here; only
  the standard library, LovyanGFX and ArduinoJson. New host features go through `Platform.h`.
- `src/platform/cyd/` - ESP32 host. `src/platform/sim/` - desktop host.
- `src/test/` - unit tests, run on the desktop.
- `files/` - the original downloads, for reference. Don't edit.

## Check your work

```
pio test -e sim
pio run -e sim
pio run -e cyd_st7789        # the owner's board
pio run -e cyd               # older board revision; same code, other panel driver
```

To see the screen without a window, script it. Output is identical on every run:

```
.pio/build/sim/program --config sim.example.json --replay src/platform/sim/samples/srq.json \
    --tap 30,15 --shot out.png
```

Use `--replay` while developing: every live request spends OpenSky credits.

## Rules that are easy to break

- **Threads.** `OpenSkyClient` and `HttpClient` run on the fetch thread; everything else in `app/`
  runs on the drawing thread. They exchange data only through `FetchWorker`.
- **Memory.** Large contiguous blocks are scarce. Don't hold a whole reply in memory, and don't add
  another full-size sprite.
- **Time.** `app/` never reads a clock; use the `nowMs` passed in. It wraps, so compare
  `now - start >= interval`.
- **Drawing.** The middle square is drawn in `canvas` and pushed whole. The bar and text panel are
  redrawn only when they change.
- **Units.** Data stays in OpenSky's metres and m/s; convert in `Units.h` when displaying.
- **Versions** in `platformio.ini` are pinned. Upgrade one at a time, building every target.
- **Secrets.** The repository is public. `sim.json` and `credentials*.json` are ignored; keep it so.
  Never print their contents. `embed_credentials.py` copies the login into the firmware, so
  `.pio/` holds it too.
- **Third-party files.** The seller's manual and pictures and the blog's PDF guide are ignored because
  we have no licence to republish them. Link to the source instead.

## Style

- Put callers above the functions they call.
- Comments explain why, not what.
- Update `docs/` when behaviour or options change.
