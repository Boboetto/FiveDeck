<p align="center"><img src="linux/icon/icon.png" width="180" alt="FiveDeck icon: a large V before a sunset with palm trees"></p>
<h1 align="center">FiveDeck</h1>
<p align="center"><strong>Your own Xbox 360 copy of a 2013 open-world game, running natively on ArmadaOS handhelds.</strong></p>

> **In development. The game starts and plays on the test console, but there is nothing to install yet.**

FiveDeck translates the game from your own two discs into a native ARM64 Linux program. It is not an emulator. No game files are included, and
they never will be: you need your own Disc 1 (Install) and Disc 2 (Play).

## Everything on the console

That is the goal: one Flatpak, no PC.

1. Copy your two disc images to the console. A microSD card is a good place.
2. Open FiveDeck, choose the discs and the game's language, and press **Install**.
3. Leave the console charging until it finishes, then press **Play**.

The setup screen goes away only after the installation is complete and checked. If something fails, it stays, says what is wrong and
continues from where it stopped.

| Setup (concept) | Launcher on the Retroid Pocket 6 |
|---|---|
| <img src="docs/images/setup-concept.png" width="420" alt="Concept of the setup screen: two discs and the language"> | <img src="docs/images/launcher-rp6.png" width="420" alt="FiveDeck 0.2.0 launcher on the Retroid Pocket 6: Story, Local online, Free mode, Settings, Exit"> |

Text and subtitles come in the languages on the discs: English, French, German, Italian, Spanish, Mexican Spanish, Portuguese, Polish,
Russian, Korean and Chinese.

## What works today

**Status: fully working.** The game runs perfectly on a Retroid Pocket 6 (Snapdragon 8 Gen 2) with ArmadaOS.

<p align="center"><img src="docs/images/gameplay-rp6.jpg" width="860" alt="GTA V running with FiveDeck on a Retroid Pocket 6: a night street race in Vinewood"></p>

| | |
|---|---|
| The game | starts and plays from the beginning of the story; 30 fps cap by default, up to 60. Short first-time hitches are known |
| Launcher | story, local online, free mode and all of FivePocket's picture, frame rate and world settings |
| Audio output, built-in controller | work |
| Reading the discs and translating the game's code | works on the console, identical to the PC's result |
| Translating the game's shaders | the console's tools give the PC's results on a sample |
| Compiling the translated game | works on a PC; on the console not yet |
| Installer, Flatpak | not done yet |

Local online and free mode start from a copy of your story saves, so they open after the story's first save.

Other ArmadaOS handhelds are untested. Details and build steps for developers: [linux/README.md](linux/README.md).

## Rules

- Use only discs you own. Do not ask for, link or share disc images here.
- Never share what FiveDeck makes from your discs: translated code, shaders, caches or saves. See [LEGAL.md](LEGAL.md).

## ☕ Support

This project is free and made in my spare time. If it helped you, a donation keeps me updating it, fixing it on new ArmadaOS / Proton / FEX / Mesa versions and starting new ports for ARM64 Linux handhelds:

<a href="https://paypal.me/jebbasta/5USD"><img src="https://img.shields.io/badge/Donate-%245-00457C?style=for-the-badge&logo=paypal&logoColor=white" alt="Donate $5"></a> <a href="https://paypal.me/jebbasta/10USD"><img src="https://img.shields.io/badge/Donate-%2410-00457C?style=for-the-badge&logo=paypal&logoColor=white" alt="Donate $10"></a> <a href="https://paypal.me/jebbasta/15USD"><img src="https://img.shields.io/badge/Donate-%2415-00457C?style=for-the-badge&logo=paypal&logoColor=white" alt="Donate $15"></a> <a href="https://paypal.me/jebbasta"><img src="https://img.shields.io/badge/Any%20amount-PayPal-0079C1?style=for-the-badge&logo=paypal&logoColor=white" alt="Donate any amount"></a>

A ⭐ or a bug report with logs helps too. Thank you! 💜

🇮🇹 Ti è stato utile? Puoi supportarmi su [paypal.me/jebbasta](https://paypal.me/jebbasta).

## Credits and licence

FiveDeck is a fork of [FivePocket](https://github.com/marcm0de/FivePocket) by marcm0de and its contributors, who wrote the runtime, the
renderer and the disc builder it stands on. Please report FiveDeck's problems here, not to them. Everyone else whose work is used is named
in [CREDITS.md](CREDITS.md) and [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md).

FiveDeck is developed with the help of [Claude Code](https://claude.com/claude-code).

Free software under the [GNU GPL, version 3 or later](COPYING). FiveDeck is an independent fan project, not affiliated with or endorsed by the
game's publisher or developer, Microsoft, ArmadaOS, Retroid, Valve or FivePocket's author. All trademarks belong to their owners.
