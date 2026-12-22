# GRIDLOCK '02

New York City, fall 2002. Skate through Hell’s Kitchen, take a cab through Midtown, or cross the bridge into New Jersey. There are twelve jobs to play through and a whole city to explore between them.

<p align="center">
  <a href="hells-kitchen.jpg"><img src="hells-kitchen.jpg" width="49%" alt="Skating toward a block party in Hell’s Kitchen"></a>
  <a href="midtown.jpg"><img src="midtown.jpg" width="49%" alt="Driving a yellow cab through Midtown at dusk"></a>
</p>

This is the game from Bijan Bowen’s Claude Opus 5.6 test. The game in [`gridlock.cpp`](gridlock.cpp) generates the streets, vehicles, people, sound effects and music at startup. This fork adds native Linux support to the original [OminousIndustries/gridlock-02](https://github.com/OminousIndustries/gridlock-02).

## Run it on macOS

You’ll need Apple’s Command Line Tools. If you don’t have them, run `xcode-select --install` in Terminal first.

Choose **Code → Download ZIP**, unzip the folder, then open Terminal in the folder containing `gridlock.cpp` and run

```sh
clang++ -std=c++17 -O2 gridlock.cpp -o gridlock \
  -framework Cocoa -framework OpenGL -framework CoreText \
  -framework CoreGraphics -framework AudioToolbox
./gridlock
```

The game uses macOS frameworks and needs no extra assets or libraries.

## Run it on Linux

The Linux build needs a C++17 compiler, pkg-config, SDL2, libepoxy, Cairo, Pango with PangoCairo, and a driver that supports OpenGL 4.1 core. On Arch Linux, the build dependencies are `clang`, `pkgconf`, `sdl2` (or an SDL2 compatibility package that provides `sdl2.pc`), `libepoxy`, `cairo`, and `pango`. The script defaults to `clang++`. Set `CXX` to use another compiler.

Build and launch from the repository root.

```sh
./build-linux.sh && ./gridlock
```

Linux saves are stored in `$XDG_DATA_HOME/GRIDLOCK 02/save.txt`. If `XDG_DATA_HOME` is unset or relative, the game uses `~/.local/share/GRIDLOCK 02/save.txt`.

The native build was verified on Arch Linux in an isolated Xvfb session with `SDL_AUDIODRIVER=dummy`. It rendered the title screen and live gameplay in Hell’s Kitchen, and keyboard input worked. Scripted graceful quit and saving remain unverified. Audible output was outside the dummy-audio test.

## First ride

Press **G** to grab your skateboard, **W** to push and **Space** to ollie. Land a trick or wreck a car, then hit **Z** to watch the replay.

| Key | Action |
| --- | --- |
| WASD or arrow keys | Move or steer |
| Mouse | Look around |
| F | Get in or out of a vehicle |
| G | Get on or off the skateboard |
| Space | Jump, ollie, hop or use the handbrake |
| Shift | Sprint, manual or wheelie |
| E | Talk, buy something or answer the phone |
| M | Open the city map |
| Z | Replay the last trick, stunt or crash |
| Tab | Show all controls |
| Esc or P | Pause |
| F11 (Linux) or Command-F (macOS) | Toggle fullscreen |

On macOS, progress is saved in `~/Library/Application Support/GRIDLOCK 02/save.txt`.
