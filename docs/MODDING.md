# Mods

A mod is a folder that is put beside the game. It can replace any file of the game (pictures, sounds, music, levels, models, texts, shaders) and any script, and it can bring new scripts and new levels. Nothing of the game is changed by it: take the folder away and everything is as before. Three mods to copy from are in [examples/mods](../examples/mods).

## Install and switch on

1. Put the folder into `mods/` beside the program, or into `mods/` in the folder of your settings and saves (the program names it at the start of its log).
2. Start the game and switch it on under OPTIONS, PC SETUP, MODS. New mods are always off at first.
3. A mod with only pictures and texts can apply at once (`"requires_restart": false`); all others after a restart.

The console (the key left of `1`) can do more: `mods` lists what was found and what is wrong with it; `mods enable <id>`, `disable`, `up`, `down` and `files` do what they say. The choice is kept in `load_order.json`. When two mods bring the same file, the later one in the list wins. `mods reload` reads pictures and texts again while the game runs: handy while you paint. `modimport <zip or folder> install` copies a mod into place.

What is wrong with a mod is in the log and in the list: a mistake in `mod.json`, an unreadable picture, an error in a script with its line. A script that fails is stopped, and the game goes on.

## mod.json

```json
{
  "id": "hazard_stripes",
  "name": "Hazard stripes",
  "version": "1.0.0",
  "description": "The arches of the first hall get stripes.",
  "requires_restart": false
}
```

| Key | Meaning |
|---|---|
| `id` | letters, digits, `_`, `-`, `.`; never changed later |
| `name`, `version`, `description`, `authors`, `homepage` | for the player. The version has three numbers |
| `scripts` | `true` is needed for a mod with Lua files; without it they are not read |
| `gameplay` | `true` when rules or balance change. Set it honestly: several players will have to agree on it |
| `requires_restart` | `false`: applies at once. Not for mods with scripts |
| `min_engine_version`, `dependencies`, `optional_dependencies`, `conflicts`, `load_after`, `load_before`, `priority` | what it needs, and its place among other mods |

## Replace a file

A file of the mod takes the place of the file with the same path below `gamedata/`. The import made `gamedata/convert/` from your disc; look there for what you want to change ([FORMATS.md](FORMATS.md#imported-data) lists it):

| Path | What |
|---|---|
| `convert/textures/LEVEL1/BLF/<level>/*.png` | pictures of a level |
| `convert/textures/LEVEL1/BOF/<model>/*.png`, `BLO/...` | pictures of figures and things |
| `convert/textures/LEVEL1/TIM/`, `PRELOAD/` | front end, effects, display |
| `convert/sounds/`, `convert/speech/` | WAV files |
| `convert/levels/<level>.glb` | the shape of a level: [below](#change-a-level-or-a-model-in-blender) |
| `convert/levels/<level>.json` | what stands in it: figures, things, starts |
| `convert/models/<model>.glb` | figures with their bones and all their frames, and things |
| `convert/levels.json` | the list of the levels, merged like the texts: [a new level](#a-new-level) |
| `text/<language>.json` | texts; only the lines you change, they are merged: [another language](#another-language) |
| `shaders/*.frag`, `*.vert` | shaders ([ENGINE.md](ENGINE.md#5-files-and-mods-enginevfs-enginemods)) |

Pictures may be of any size: the game keeps measuring in the size of the original, so a picture of 256 x 256 in place of one of 64 x 64 is just sharper. The colours of a level's polygons are multiplied with it, so keep it bright. Transparent texels are holes; how alpha and blending belong together is in [FORMATS.md](FORMATS.md#textures).

**Do not give away files of the disc**, not even changed ones. What you painted, recorded or wrote yourself is yours to share.

Mods made for the first version, with levels and models in the formats of the disc below `convert/raw/`, go on working. A `.glb` in the same mod wins over them.

## Another language

A file `text/<code>.json` in a mod is a language: it appears under OPTIONS, PC SETUP, GAME, LANGUAGE. `<code>` is the code of the language, such as `cs` or `uk`; a system in that language takes it at the first start.

1. Copy `gamedata/text/de.json`, or another language you know, and translate its texts. `"language.name"` is the name of the language in itself.
2. A text that starts with `ui.` has its English in the key: `"ui.START GAME"`. For the others it is in `en.json`; the titles of the levels (`title.*`) are in `gamedata/convert/tables/titles.json`, where `+` stands for `?`.
3. Keep `{0}`, `{press}`, `*` and `#`: the program puts numbers, keys and pictures of buttons there. A missing text stays English.

Latin and Cyrillic letters are drawn in the manner of the game, with their accents. A letter it cannot draw puts the whole text into an ordinary font: the program's own, or one of the system, which the log names. A character no font has is shown as `?`.

To give a translation to the project, send the file; `python3 tools/scripts/make_text_fonts.py` puts new Arabic, Chinese, Japanese or Korean characters into the program's fonts, and the test `view_hud` says when one is missing.

## Change a level in the editor

The game has one: F2 while playing, or `--editor --level SPORT1 --mod my_mod`. It places enemies and items, changes the shape and the textures, makes new levels, tries them at once and writes the files below into your mod: [EDITOR.md](EDITOR.md).

In a level whose file comes from a mod, the game loads the script a placement or a face asks for by itself, also when no script of the level loads its part of the disc's modules (`load_module_item`). Levels of the disc run as they always did.

## Change a level or a model in Blender

Levels and models are ordinary glTF 2.0. What the names and numbers in them mean is in [FORMATS.md](FORMATS.md#open-files). The steps below follow Blender's documentation; nobody has gone through them in Blender itself yet, so check your file with step 6.

1. For a model with bones set the scene to **30 frames a second** first (Output Properties, Frame Rate): one frame of the file is one frame of the game.
2. File, Import, glTF 2.0: `gamedata/convert/levels/SPORT1.glb`, or a model from `convert/models/`. The pictures are found by themselves. A level is large: 1 m in Blender is 256 units of the game, Blasto is 2.9 m high.
3. Change it. Keep in mind:
   - The **name of a material** says what a polygon is: `rock metal` is the picture `rock` with the steps of metal, `wall` an invisible wall. For another floor take a material that is there, or copy one and change the words.
   - Leave the names of the nodes `object ...`, `mark ...`, `link ...` and the custom properties of the root as they are. Moving a mark moves what the scripts do there.
   - `walls` is invisible in the game but stops the player: move it with what it belongs to.
   - The light is painted into the vertex colours (`COLOR_0`). New meshes without any are as bright as their picture.
   - In a model with bones every corner follows one bone, the one with the most weight. Which frames are which movement is fixed by their number, so keep the length of the animation.
4. File, Export, glTF 2.0, **format glTF Binary (.glb)**. Under Include: Custom Properties on. Under Data, Mesh: UVs, Normals and all vertex colours, also those no material uses. For a model with bones: Animation on, a single one with all frames, sampled at every frame.
5. Put it into your mod under the same path: `mods/my_mod/convert/levels/SPORT1.glb`. New pictures of a level go to `convert/textures/LEVEL1/BLF/SPORT1/<name>.png`; a material finds its picture by the name of the file.
6. Ask what the game makes of it:

   ```sh
   blasto-convert check mods/my_mod/convert/levels/SPORT1.glb --data gamedata/convert
   ```

   It lists the pictures, objects, links and starts it found, and what is wrong: words it does not know, pictures that are missing, polygons that cannot be used, vertex colours that got lost. The same goes into the game's log. (The program is in `tools/blasto-convert/` of a [build](BUILDING.md).)
7. Switch the mod on, start the game with `--level SPORT1` or type `level SPORT1` in the console. What you change later shows when the level begins again (`level SPORT1`), new pictures after `mods reload`.

What Blender cannot keep is computed again: the sides of polygons that stop somebody, the cells of the level, triangles from larger polygons. If the light looks paler than before, the second set of vertex colours (`COLOR_1`) was not exported: light above that of the picture is only there.

The things that stand in a level are lines of text, easier to change in an editor for text:

```json
{"object": "COP", "script": "COP", "position": [1280, 0, -2560], "yaw": 2048}
```

`position` is in units of the game (y grows downwards), `yaw` 4096 for a full turn. `parameters` are what the script reads; look at others of the same kind.

## A new level

`examples/mods/training_yard` is a small one, made by a script from nothing. Its parts:

| File of the mod | |
|---|---|
| `convert/levels.json` | `{"levels": [{"number": 30, "name": "YARD", "title": ["..."], "sounds": "SPORT1"}]}`. Free numbers: 4, 5, 6, 10, 11, 13, 16, 18, 19, 20, 22, 30, 31 and from 50 to 999; only below 32 does the game remember the state of the level when the player comes back in the same game, and only below 63 is there a title. The name has at most 8 letters |
| `convert/levels/YARD.glb` | its shape. No exact data, grid or custom properties are needed |
| `convert/levels/YARD.json` | what stands in it. The start of the player is in it too |
| `convert/textures/LEVEL1/BLF/YARD/*.png` | its pictures |
| `scripts/mods/yard.lua` | the script of the level, `script("YARD", "LEVEL", ...)`; with it `"scripts": true` in `mod.json` |

To get there: `--level YARD`, `level YARD` in the console, or from another level through a floor whose material says `fx:ENDLEV:31:0`: the number of the level plus one. The way out of the new one is the same: `fx:ENDLEV:1:0` leads to SPORT1. Of two mods that use the same number for different levels the later one is left out and named in the log; with the same name the later one wins, as with files. A saved game in a level of a mod needs that mod.

## Replace or add a script

Lua files in `scripts/mods/` of the mod are read when a level's world is made. A script with the name of one of the game's takes its place:

```lua
script("dive", "OBJ", function(self, s)
    ...
end)
```

[SCRIPTING.md](SCRIPTING.md) tells the language: how a script waits, what `self`, `game` and `s` are, and the [Lua reference](LUA-API.md) has all commands, events and fields. The game's scripts are in `gamedata/scripts/`; read there what a script does, then write your own. `examples/mods/long_breath` does it with the script that counts the air under water.

- Numbers are whole; use `//`, not `/`. No `math.random` (there is `game.random`), no clock, no files: the same input must give the same game, for saved games, replays and more than one player.
- A script has 5 million instructions at a time and all scripts together 256 MB. A level may hold 8192 scripts and 4096 actors; who asks for more is stopped.
- A saved game remembers which scripts it was made with. With other mods its level begins anew, with the same lives and continues.
- `lua print(game.player.health)` in the console reads a value while the game runs.
