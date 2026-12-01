# NyrQ // Riftstone

[Download the full Riftstone Toolkit 1.0.9](https://github.com/Nyrquellts/Riftstone/releases/tag/toolkit-v1.0.9) for the mod editor, browser Studio and audio tools.

**Already using Player or Toolkit 1.0.1?** Close Dark Arisen and copy your saves and backups to a separate folder. Those two releases shipped the same native backup plugin, which can prune unrelated files in its backup folder. With the game closed, move `riftstone/plugins/save_backup.asi` out of the game folder before playing again. Installing the authoring Toolkit leaves that old native plugin in place.

[![Discord — Bug Reports & Community](https://img.shields.io/badge/Discord-Bug%20Reports%20%26%20Community-5865F2?style=for-the-badge&logo=discord&logoColor=white)](https://discord.gg/xSY8kyECKt) [![Status: Alpha](https://img.shields.io/badge/status-ALPHA-00f0ff?style=for-the-badge)](#) [![License: MIT](https://img.shields.io/badge/License-MIT-3fb950?style=for-the-badge)](LICENSE)

**🐞 Found a bug?** Report it on the [Discord](https://discord.gg/xSY8kyECKt).

**A modding & modernization suite for Dragon's Dogma: Dark Arisen** (and a preservation toolkit for the
shut-down Dragon's Dogma Online). Free, open-source (MIT), and it ships **zero Capcom assets** — it only
reads and rewrites files in the copy of the game *you own*, on your own machine.

> ⚠️ **Alpha — early, in-progress release.** The modding toolkit is byte-for-byte proven on the whole
> game, but the in-game plugins are still being playtested, so expect bugs and rough edges.
> Riftstone loads mods from an overlay. Back up existing loader files, settings and saves before installing or rolling back.
>
> 🐞 **Report bugs & get help on Discord:** https://discord.gg/xSY8kyECKt

---

## What it does

For a fresh Python/HTML Toolkit installation, see the [Toolkit guide](docs/toolkit.md). It lists the authoring tools in the full ZIP and the native features that require a separate Player installation.

**1. Modernizes Dark Arisen** — a drop-in loader (`dinput8.dll`) plus native plugins that lift old engine
limits. **The loader and plugins never modify your game files** — your mods load from an overlay folder,
and `nativePC` is left untouched: since 1.0.1 Dark Arisen mods install only through that overlay.
Player feature availability and defaults depend on its release. `Riftstone - Start Here.cmd` shows the features installed in your game.

- **Bigger battles** — the engine's hard 10-enemy limit becomes **30 by default, up to 64**.
- **Pawn inclination lock** — Come! / Help! / Go! stop dragging your main pawn toward Guardian.
- **Free out-of-combat sprint** — no stamina drain while you're not in a fight.
- **Less pop-in**, **longer draw distance** and a **six-skill Warrior**.
- **Missing-texture guard** — a missing texture draws a neutral placeholder and is logged instead of
  crashing to desktop (catches a common crash, not all of them).
- **Archive guard** (1.0.1) — when the game asks for a file before its archive has been read (a skipped
  cutscene, a slow drive), it gets that file's own bytes from the archive instead of stopping with
  "Failed open file".
- **Diagnostics panel** (press **Insert**) — active enemies, frame rate, memory headroom, plugin status.
  For about 12 seconds after the game starts, a small **RUNNING** notice in the top-right corner shows that
  Riftstone is loaded.
- **DXVK integration** — chains DXVK's `d3d9.dll` to relieve the 32-bit game's address-space pressure.
- **Collision crash guard** (1.0.4, on) — a frame with more hit shapes than the game's table of 800 (a city
  full of Archydras) made the game read past its table and crash; the table now holds 4,096 and the read stops
  at its end.
- **Any enemy in any stage** (1.0.4) — the game loads enemy models per stage, so an Archydra placed in the
  Tower never appeared. `stage_enemies` makes a stage also load the enemies it is given (up to 16 a stage: an
  Archydra, Chimeras and Drakes together, say), and installing a mod writes those lines for it.
- **Bigger memory pools** (1.0.4, off) — the game's fixed pools for enemies, physics, collision and effects
  made larger before the game builds them, and every request a full pool refuses logged.
- **Reports that never freeze the game** (1.0.5) — after a crash, or 20 seconds with no frame while the game
  is in front, the loader writes a report with every thread's state. 1.0.4 paused the game to write it and
  could freeze it for good (an alt-tab with ReShade); 1.0.5 writes it from a snapshot of the game, which
  pauses nothing.
- **Gets along with other mods' `dinput8.dll`** (1.0.6) — another mod's `dinput8.dll` used to stand where the
  loader goes. Start Here's fix renames it to `dinput8_chain.dll` and the loader starts it too, so both run.
  Older mods' DLLs go in `riftstone\legacy`, and `riftstone\logs\patches.txt` names who changed which of the
  game's code, so two mods over the same bytes, or a crash in changed code, point at a mod.
- **Experience, economy and vocation stats** (1.0.6, off) — `xp_scale`: experience from kills and quests
  times 0.1 to 2, and a flatter curve at high levels; `economy`: shop prices, gold, Rift Crystals and the
  chance of drops, each multiplied; `vocation_stats`: a rest at an inn gives the Arisen and the main pawn the
  stats their current vocation would have given them at every level.
- **Smoother grass and trees** (1.0.6) — vegetation fades between its levels of detail over 0.75 seconds
  instead of one step a frame (0.11 s at 150 fps, close to a pop).

> **Honesty:** every plugin is verified in a test harness against the *real* game code; their *in-game
> feel* is still being playtested. The file-format toolkit below, by contrast, is byte-for-byte proven
> across the entire game. The start-up notice (1.0.3) has been drawn in the actual game (`loader.log`,
> 2026-10-07). Of 1.0.4's: the collision guard has patched the game in play (its log); an Archydra, Chimeras
> and Drakes loading together in a stage that never had them are proven in the test harness, not yet seen in
> game. 1.0.5's reports are proven in the harness (24 of 24 written while a thread held the game's memory
> lock, where 1.0.4 froze at 3 of 7), not yet in game. 1.0.6's features and the placement editor are proven in
> their harnesses and tests, not yet in game.

**2. A full modding toolkit (Studio)** — a local browser app (sends nothing anywhere), or the CLI:

- Unpack/repack any archive **byte-for-byte** (verified on all 8,536), and edit parameters, all 7
  languages of text, and every texture (11,221) as plain files.
- Place enemies, encounters, scripted waves, and **whole procedurally-generated dungeons** on a stage's
  real walkable ground (its navigation mesh, decoded from the exe), with every spawn point checked
  reachable on foot.
- Set out enemies you pasted on one spot in a shape (scatter, ring, camp, line, wedge, flank) on that
  ground, each facing the way the shape says, as far apart as the game spaces them (1.0.4). Or export mods
  as files to copy over the game's own, for your own game (to share a mod, make a package).
- Change the game's own enemy placements on a **3D map** of the stage's real ground (1.0.6): pick one, drag it
  (it stays on walkable ground), turn it, give it another enemy, resize it, make it tougher or delete it, and
  undo any of it.
- Edit your party in the save (1.0.6): copy your main pawn into the hired slots, or set any character's
  level, vocation, stats and skills.
- Studio also builds as one Windows program that needs no Python (`native/studio`, 1.0.6): features,
  settings, overhaul profiles, graphics and live stats.
- Add custom items (shops, recipes, drops); rebalance any enemy.
- Port resources and body-matched monsters between Dark Arisen and DDO.
- Share mods as **packages with no game data**: deltas and recipes that each player's Riftstone turns back
  into the mod from their own game. Mods that change the same group lists or layouts **merge** instead of
  hiding each other. Installing someone else's mod also loads the enemies it places in stages that never had
  them (1.0.4).

**3. Dragon's Dogma Online preservation** (if you own DDO) — solo rebalance, a monster bridge, and gear
dyes, all generated from *your own* DDO files. See [docs/ddo-solo.md](docs/ddo-solo.md).

---

## Requirements

- **Your own PC game files** for game-specific authoring. The Toolkit accepts either a detected Steam copy or a compatible client folder that you select. Native Player compatibility depends on the executable build.
- **Windows 10/11 (64-bit)**. No Visual C++ Redistributable is needed: the loader and plugins import only
  functions Windows 7 already has, from Windows' own DLLs.
- **Python 3.11+** — only for the toolkit/Studio; the player package needs no Python.

## Install (players)

Player and Studio 1.0.7 was withdrawn from the public Nexus Files tab after antivirus detections. The source updates here do not provide antivirus clearance for that download. [Nexus file history](https://www.nexusmods.com/dragonsdogma/mods/1174?tab=files)

The 1.0.9 source changes how Studio cleans up its self-test files and how the save-backup plugin rotates old backups. Studio creates a new private test folder. Backup rotation verifies ownership and contents before removing a snapshot. Legacy and edited saves are preserved. When the session index cannot be read and session pins are enabled, rotation pauses. [Backup behavior and tests](native/plugins/save_backup/README.md)

If you previously installed that version and want to roll back, close the game and restore your pre-install backup. If Start Here preserved another mod's loader, first compare the active `dinput8.dll` against the packaged `riftstone\loader\dinput8.dll`. When the bytes match, move the active copy into a backup folder. Restore `dinput8_chain.dll` under its original name only if you have confirmed it belongs to the original mod. Keep both files if ownership is unclear. Keep your saves, overlays and settings.

## Use the toolkit

Toolkit 1.0.8 can update an existing 1.0.6 or 1.0.7 toolkit. Extract the update separately and run **Apply Toolkit Update**. The installer checks existing files and backs them up before replacing them. A fresh source checkout already contains the toolkit changes. In `Riftstone.cmd`, option **6** selects your Dark Arisen or Online client and, optionally, your Arrowgene assets folder. [Toolkit download and instructions](https://www.nexusmods.com/dragonsdogma/mods/1174?tab=files&file_id=4916)

```
Riftstone.cmd             # a double-click works too: a menu (Studio, check my setup, features, logs)
Riftstone.cmd studio      # the browser app
Riftstone.cmd doctor      # check your setup
Riftstone.cmd plugins     # turn Riftstone's features on and off
```

New here? Start with **[docs/tutorial.md](docs/tutorial.md)**. Format details are in
[docs/formats.md](docs/formats.md); the loader/runtime in [docs/runtime.md](docs/runtime.md).

## Build from source

```
native\loader\build.cmd                 # the loader (needs Visual Studio C++ tools, x86)
native\plugins\<name>\build.cmd         # each plugin
tools\test_all.cmd                      # the test gate (unit tests + corpus proofs)
```

---

## Is it safe?

- **Open-source (MIT)** — read every line. Studio runs on your PC only and sends nothing anywhere.
- **No piracy / no game rips** — Riftstone contains zero Capcom assets. It reads and rewrites files in
  the copy of the game you own.
- **Single-player** — nothing to get banned from.

## Legal

Riftstone is an independent, open-source project. It is not affiliated with, endorsed by, sponsored by, or
produced by Capcom Co., Ltd. "Dragon's Dogma", "Dragon's Dogma Online" and "Capcom" are trademarks or
registered trademarks of Capcom Co., Ltd. All game assets remain the property of their respective owners.
Riftstone's own code is released under the **MIT License** ([LICENSE](LICENSE)); see
[THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md).

## Credits

Designed and written by **NryQ**. Special thanks and heavy kudos to **LDKSuperDante (Austin Shelton)**
— author of **Dragon's Dogma Remastered** and **Project: Dragonforged** — for foundational research on
Grigori combat state machines, shadow-table architecture, and enemy-wave concepts that helped inform
Riftstone's encounter systems. Support his work and watch for his releases:
[Patreon](https://www.patreon.com/DragonsDogmaRemastered) ·
[Nexus](https://www.nexusmods.com/dragonsdogma/users/23347084) ·
[GitHub](https://github.com/LDKSuperDante) · [Discord](https://discord.gg/wUAq2mbcyK) ·
[YouTube](https://www.youtube.com/@austinshelton8438). Thanks also to everyone whose open tools and
research this learned from, and to the Dragon's Dogma modding community.

**Bug reports & community:** [Discord](https://discord.gg/xSY8kyECKt)  ·  **Support:** [Ko-fi](https://ko-fi.com/nryquellts) · [Patreon](https://patreon.com/c/NryQuellts)
