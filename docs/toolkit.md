# Riftstone Toolkit 1.0.9

The Toolkit is the mod authoring edition of Riftstone for Dragon's Dogma: Dark Arisen and Dragon's Dogma Online. This full download includes the command-line tools, browser-based Riftstone Studio, audio tools, format tables, documentation and editable rules.

**Already installed Player or Toolkit 1.0.1?** Close Dark Arisen and copy your saves and backups to a separate folder. Both 1.0.1 downloads shipped the same native backup plugin. When it rotates backups it can remove unrelated files in its backup folder. Before starting the game again, move `riftstone/plugins/save_backup.asi` from your game to a folder outside the game directory. The 1.0.9 authoring ZIP leaves an already installed native plugin untouched.

## Get started on Windows

1. Install Python 3.11 or later with the Windows Python launcher or Python on PATH.
2. Extract the entire ZIP to a new folder of your choice. Keep the files inside its `riftstone` folder together. Previous Toolkit versions can stay in their own folders.
3. Double-click `Riftstone.cmd`. Choose **6** to select a game folder, then **1** for Studio or **2** for a setup check. Studio opens in your browser on this PC. In a terminal, run `Riftstone.cmd --help` for all commands. The toolkit uses Python's standard library.

Choose the client folder that contains `DDDA.exe` or `DDO.exe` and `nativePC/rom`. For a terminal session, set `RIFTSTONE_GAME` to that folder or pass `--game` to a command that accepts it. For Online server edits, also select the local Arrowgene `Files/Assets` folder containing `EnemySpawn.json` or set `RIFTSTONE_DDO_ASSETS`. The optional external ddon Python package can be installed normally or located via `DDON_HOME`, pointing to the directory containing `src/ddon`.

Try `Riftstone.cmd new "My First Mod" --here --game ddda` from an empty, writable working directory, or create a mod from Studio. Opening archives, working on mod folders and creating mod packages use the authoring tools. Some operations read the game you own. Audio conversion in `RiftstoneAudio.cmd` additionally uses your own FFmpeg executable on PATH or at `RIFTSTONE_FFMPEG`.

## Playing mods in Dark Arisen

Dark Arisen's in-game overlay and native gameplay plugins require the separate Riftstone Player installed in your game, or a compatible native build you supply. This Toolkit contains zero compiled DLLs, ASIs or EXEs. It does not install the loader on a fresh game, bundle native Studio, or supply binaries for generating a standalone Player pack. The browser Studio and CLI work from this ZIP. They can read the status, change the settings and toggle plugins already installed with your Player. The original Toolkit's native features, including enemy cap, enemy skins, LOD tuner, inclination lock, save backup, free sprint, draw distance and six-skill Warrior, depend on those separate plugin files.

Before changing a Player installation, close the game and back up your existing game-root loader, its configuration, the `riftstone` folder and your saves. If another mod uses `dinput8.dll`, keep that original file and any chain backups. To roll back a native install, restore your pre-install backup. If you have no matching backup and ownership is unclear, keep the files in place. To roll back this standalone Toolkit, open your previous Toolkit folder. Keep any mod projects you created.

See `docs/tutorial.md` for editing and packaging and `docs/ddo-solo.md` for a local server setup. `LICENSE`, `THIRD-PARTY-NOTICES.md` and the included font licenses cover the code and bundled resources.
