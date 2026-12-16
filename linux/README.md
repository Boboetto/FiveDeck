# FiveDeck: FivePocket on ArmadaOS (ARM64 Linux)

## Status (2026-12-16)

Tested on a Retroid Pocket 6 (Snapdragon 8 Gen 2, Adreno 740) with ArmadaOS 20261109 and Mesa Turnip 26.2.6.

| Part | State |
|---|---|
| Window and Vulkan presentation | works on the console: 1920x1080, about 115 pictures per second of a plain colour |
| Audio output | works on the console: steady 48 kHz, no gaps in a 15 second test |
| Controller | recognised; the button mapping is not tested yet |
| XMA sound decoder | builds and opens on the console; no game audio decoded yet |
| Runtime | 20 of 28 units compile unchanged; the other 8 need headers the builder makes from the discs |
| Host tools and shader translators | build on x86-64 Linux; a hand-made shader passes the whole chain |
| Reading the discs | works: the supported disc release is recognised, its executable decoded as expected |
| Translating the game's PowerPC code to C++ | works on the PC **and on the console itself** (12 seconds), with byte-identical results |
| Translating the game's shaders | in progress |
| Compiling the translated code for ARM64 Linux | **not done** |
| First start of the game | **not done** |
| One Flatpak that does everything on the console | planned, see below |

## The plan: everything on the console

One Flatpak for handhelds that run ArmadaOS. You copy your two disc images to the console (a microSD card is a good place), open FiveDeck,
pick the discs and the language, and press Install. The console translates and compiles the game from your discs; no PC is needed. The setup
screen goes away only after the installation is complete and checked. If something fails it stays, says what is wrong and continues from
where it stopped. The Flatpak will contain no game files.

None of this can be downloaded yet.

## How it works

FivePocket's game library asks Android for little: a window, an audio stream, log output and shared memory. `compat/` provides those
functions on SDL3, and `libfivepocket_vk.so` stands in as the Vulkan loader the library already accepts from outside, turning its Android
window surface into an SDL one. So the runtime's sources stay as they are. `src/` is the launcher.

## Build what exists today

These steps are for developers, on an x86-64 Linux PC with `podman`, `curl` and `unzip`, and about 10 GB free:

```
git clone https://github.com/Boboetto/FiveDeck.git
cd FiveDeck/linux
./fetch.sh --accept-dxc-license     # FivePocket's 1.3.0 builder and Microsoft's shader compiler, checked by SHA-256
./build.sh                          # container, tools, decoder, launcher, tests
```

`--accept-dxc-license` means you accept [Microsoft's licence](https://github.com/microsoft/DirectXShaderCompiler/blob/v1.9.2607/LICENSE.TXT)
for that compiler. Nothing needs to be installed on the console: no rpm-ostree packages.

To try the window, audio and controller on the console (SSH on, desktop mode):

```
scripts/deploy-selftest.sh user@console-address 15
```

It shows a changing colour, plays a quiet tone and prints each button you press. If no controller is found, start it from Steam, which
presents the built-in controls as a gamepad.

## Your discs

The finished port will need your own Disc 1 (Install) and Disc 2 (Play) as ISO images. Do not upload them, or anything made from them, to
this repository, its issues or anywhere else.
