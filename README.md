# Tubeglow

Music visuals for Android TV and Google TV, drawn as if on an old television: round circles, glow, scanlines and a curved tube.

**State:** an early test. It has not been tried on a real TV yet.

Tubeglow is a changed version of [ProjectM TV](https://github.com/johnneerdael/projectm-tv) 2.3.57 by John Neerdael, which uses [projectM](https://github.com/projectM-visualizer/projectm), the open-source rewrite of Winamp's MilkDrop by Ryan Geiss. It is not made or supported by either project: please don't report Tubeglow's problems to them.

## What is different from ProjectM TV

Changed on 31 December 2026:

- **Round circles.** Visuals are drawn on a square as wide as the screen, and the middle is shown. The top and bottom are cropped. (`tools/projectm-patches/0039-keep-circles-round.patch`)
- **Screen effects.** Glow, scanlines, curved tube and noise, each Off, Low, Medium or High. The visuals are drawn small and stretched by the effects. (`core/src/main/cpp/screen_effects.cpp`)
- **Sizes of 360, 480 and 540 lines**, under Advanced > Resolution. 360 is the default.
- **Aims for 60 fps** instead of 30. Visuals are still only skipped below 15 fps.
- **Memory estimates** allow for the square.
- Its own name, icon and app ID, so it installs next to ProjectM TV. Automatic updates are removed: **Update** in the menu looks for a newer version when you choose it, and choosing it again installs it.
- **Camcorder text** in the menu, and a **clock** you can switch on. The letters are Terminus Font's (`tools/make-font.py`).

## Use

Play music on the same TV with another app, then open Tubeglow. Left and right on the remote change the visual, OK opens the menu, Back closes it. On a phone or tablet, tap for the menu and swipe left or right to change the visual.

## Build

GitHub builds every push to `main` (`.github/workflows/build.yml`) and tries the app on an emulated TV, updating itself included. A new version number in `app/build.gradle`, with its "New in" in `docs/release-notes.md`, is then published on the Releases page. Releases are signed with the key in the repository's secrets `ANDROID_KEYSTORE_B64` and `ANDROID_KEYSTORE_PASS`, and are not made without it. On your own computer: `git submodule update --init --recursive`, then `./gradlew :app:assembleRelease`.

## Licence

LGPL 2.1, like ProjectM TV and projectM: see [LICENSE](LICENSE). The visuals and textures are described in [docs/THIRD_PARTY.md](docs/THIRD_PARTY.md).

## In a browser

https://tubeglow.stdenys.workers.dev is the same engine as a web page, with about 150 of the visuals. It plays music files, a demo tune, the microphone or the computer's own sound (Chrome or Edge).

`web/public/` is the site. Cloudflare deploys it from `main` (`web/wrangler.jsonc`). `web/build.sh` builds the engine, and `web/make-source.sh` the source code that the site offers for download: run it after changing either.
