# FiveDeck for developers

## Status (2026-12-16)

Tested on a Retroid Pocket 6 (Snapdragon 8 Gen 2, Adreno 740) with ArmadaOS 20261109 and Mesa Turnip 26.2.6.

| Part | State |
|---|---|
| Window and Vulkan presentation | works on the console: 1920x1080, about 115 pictures per second of a plain colour |
| Audio output | works on the console: steady 48 kHz |
| Controller | works (Xbox Series target of InputPlumber) |
| XMA sound decoder | works in the game |
| Host tools and shader translators | build on x86-64 and ARM64 Linux |
| Reading the discs, translating the PowerPC code | works on the PC **and on the console itself** (12 seconds), with byte-identical results |
| Translating the game's shaders | works on the PC, same pack as FivePocket's; on the console a sample gives identical results |
| Compiling the translated code for ARM64 Linux | works on the PC (404 units, `scripts/compile-game.py`); on the console not yet |
| Installing the game's data on the console | works (`scripts/install-data.py`, resumable, checked by SHA-256) |
| First start of the game | **works**: the story plays from its beginning, 25 to 60 fps, limited by the GPU in heavy scenes |
| Launcher | works: modes and settings. Local online and free mode need a story save first |
| One Flatpak that does everything on the console | planned |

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
