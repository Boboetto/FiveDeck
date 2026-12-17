# Changelog

## 0.1.0 (in development)

- Window, Vulkan, audio and controller layer for ArmadaOS on SDL3.
- The disc tools, the code generator and the shader translators run on x86-64 and ARM64 Linux.
- Microsoft's shader compiler built for ARM64 Linux from its sources.
- The translated game compiles and links for ARM64 Linux, starts and plays.
- Launcher with a sunset, night and day scene drawn by the GPU: story, local online, free mode, and the settings of FivePocket's launcher.
- Freezes of 0.1 to 0.5 seconds near glass are gone: 163 pixel shaders that Mesa's Turnip ran very slowly are rewritten while they load,
  with the same results (`linux/compat/straighten.h`).
- Snow and other GPU particles no longer turn into long triangles (built, not yet confirmed in the game).
- New installations start with the 30 fps cap, the console's original rate; 60 fps stays a choice in the settings.
- Known: hard-edged dark areas on characters in sunlight. They are there with the original shaders too.
- Closing the game early no longer costs the next start its saved pipelines.
- New icon and first screen concepts.
- Removed FivePocket's Android and iOS apps, editions, downloads and guides; FiveDeck does not use them.
