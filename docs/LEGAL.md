# Legal and scope

Royal is a macro recorder for **inputs you produce yourself**.

## What Royal does

- Records mouse and keyboard events you make while a game window is focused.
- Replays those exact events when you arm a loop, with a visible status
  indicator and a hard stop hotkey.
- Stores captures locally. Nothing leaves your machine.

## What Royal does not do

- It does not read or write a game's memory.
- It does not inspect or modify network traffic.
- It does not inject code into another process.
- It does not try to hide itself, randomize input to avoid detection, or
  otherwise evade anti-cheat systems.
- It does not ship pre-recorded macros for specific games.

## Your responsibility

Many games, including Roblox, prohibit automated gameplay in their terms of
service. Using Royal there can get an account suspended or banned, even though
Royal only sends ordinary input. Check the rules of the game you play, and use
Royal only where automation is permitted — private servers, single-player
sandboxes, your own games in Roblox Studio, or non-game desktop chores.

Royal is provided under the MIT license, without warranty. You are responsible
for how you use it.

## Third-party assets

- Syne, Manrope and Geist Mono fonts — SIL Open Font License 1.1, full texts in
  `assets/licenses/`.
- stb_truetype / stb_image_write — public domain or MIT (see
  `vendors/stb/LICENSE`).
- Nothing else. All UI artwork is generated at runtime; there are no image
  assets in the binary beyond the embedded fonts. (Previously there was placeholder branding here and
  not covered by the MIT license. Replace it before any public release.
