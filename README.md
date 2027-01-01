# Micro Radar

A live aircraft radar on an ESP32-2432S028R ("Cheap Yellow Display") board, with a desktop
emulator that runs the same code on a Mac.

![Traffic around Sarasota](docs/images/sim-srq.png)

- Live traffic from the [OpenSky Network](https://opensky-network.org/), in feet and knots
- Touch buttons for airport, range (5 to 80 nm) and display options
- Tap an aircraft for its altitude, climb, speed, track, squawk and position
- Starts at Sarasota Bradenton (SRQ); the airport list is in `src/app/Airports.h`

## Quick start

Needs [PlatformIO](https://platformio.org/) and, for the emulator, SDL2:

```
brew install platformio sdl2

pio test -e sim                     # unit tests
pio run -e sim                      # build the emulator
.pio/build/sim/program              # live traffic; the mouse is your finger
.pio/build/sim/program --replay src/platform/sim/samples/srq.json   # recorded traffic

pio run -t upload                   # build and flash the board
pio device monitor                  # serial log
```

The default firmware is for the board with two USB sockets. For the one with a single micro-USB
socket, add `-e cyd`.

To use your own settings in the emulator, copy `sim.example.json` to `sim.json`. On the board, join
the `MicroRadar-Setup` hotspot for Wi-Fi, then use http://microradar.local for the rest.

A free OpenSky account raises the update rate from every 218 seconds to every 22. Create an API client
on its account page and save the `credentials.json` it gives you in this folder. Git ignores it; the
emulator reads it, and the firmware build copies it in, so don't share a `firmware.bin` built with it.

## Documentation

Open `docs/index.html` in a browser: hardware, tools, programming model, graphics and emulator,
and step-by-step setup.

## Credits

Based on [micro-radar](https://github.com/AnthonySturdy/micro-radar) by Anthony Sturdy, in the
[version for this board](https://abidcg.blogspot.com/2026/07/micro-radar-cyd.html) by Abid.
MIT licence; see `src/LICENSE`.
