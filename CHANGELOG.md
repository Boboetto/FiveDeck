# Changelog

## 0.2.0

- Fixed the dark, hard-edged patches on characters. They were not shadows. When a street lamp, a spark or another local light marks
  its area, it also cleared the stencil bits that tag a pixel as a person, so the final pass over people skipped that patch. Installs
  now use the engine's narrow marking, which only writes the two bits the lights need (`diag-force-no-depth-bounds`).
- The 300 MB of translated game code is moved into 2 MB pages at start (`linux/src/huge_text.h`, `FIVEDECK_HUGE_TEXT=0` turns it
  off). The processor spends less time looking up code addresses; the saving is small (a few percent of CPU time).
- Heat, measured: at 30 fps the game uses about 4.5 cores and 7.5 to 8.5 W in total, with the same engine settings as FivePocket.
  None of the engine's timing switches, nor Turnip's tiled or direct rendering, changed the power draw by more than 0.1 W. The heat
  comes from the work the game itself does.
- Test input from a script no longer replaces the real sticks.
- `libfivepocket_vk_skip.so` (developers only): leaves out the draws of chosen shaders while the game runs, to find what paints what.

## 0.1.0

- Window, Vulkan, audio and controller layer for ArmadaOS on SDL3.
- The disc tools, the code generator and the shader translators run on x86-64 and ARM64 Linux.
- Microsoft's shader compiler built for ARM64 Linux from its sources.
- The translated game compiles and links for ARM64 Linux, starts and plays.
- Launcher with a sunset, night and day scene drawn by the GPU: story, local online, free mode, and the settings of FivePocket's launcher.
- Freezes of 0.1 to 0.5 seconds near glass are gone: 163 pixel shaders that Mesa's Turnip ran very slowly are rewritten while they load,
  with the same results (`linux/compat/straighten.h`).
- Snow and other GPU particles no longer turn into long triangles (built, not yet confirmed in the game).
- New installations start with the 30 fps cap, the console's original rate; 60 fps stays a choice in the settings.
- Closing the game early no longer costs the next start its saved pipelines.
- New icon and first screen concepts.
- Removed FivePocket's Android and iOS apps, editions, downloads and guides; FiveDeck does not use them.
