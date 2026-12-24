# The editor's panels

Five panels show what the disc and the mods have and write into the mod being edited: scripts (editor and browser), textures, models, sounds. They know nothing of the map editor; [src/editor/panels/host.h](../src/editor/panels/host.h) is all they need from the program around them. Their look comes from `src/editor/style`, taken over from silent-hill-pc.

They are windows of the [level editor](EDITOR.md): menu "Window", or in the console

```
editor panel models                 opens one: lua, scripts, textures, models, sounds
editor panel models show BLASTO     drives it by words, for tests and pictures; a wrong word lists the right ones
```

## What is written, and where

Only the folder of the mod being edited is written, whole files, first beside their place and then renamed. A file of the disc is replaced by one at the same path in the mod; "Original" removes the mod's file, and the disc's shows again. Exports go into `exports/` of the user's folder. Without a mod the panels only show.

| What | Path in the mod |
|---|---|
| a script of the disc, changed | `scripts/<module>/<item>/<name>.lua` |
| a new script | `scripts/mods/<name>.lua` |
| a texture | `convert/textures/....png` |
| a sample, a line of speech | `convert/sounds/<BANK>/NNN.wav`, `convert/speech/....wav` |

Saving a script sets `"scripts": true` in `mod.json`, without which the game does not run a mod's Lua. See [MODDING.md](MODDING.md).

## Script editor

Scripts open in tabs. One of the game's is read only until "Copy into my mod". "New" makes one from a template. "Save and play" plays the level that is open in the editor with the files as they are now.

Commands, fields and events are those of `src/game/script/commands.def`, `events.def` and `src/game/state/fields.def`, so a new command is known here as soon as the game has it. While typing, a list offers names (also scripts, models, sound banks and levels between quotes), and the call at the caret is described. The first mistake is shown with its line; names the game does not have are marked too. A wait where the script cannot stop is one of the mistakes. [SCRIPTING.md](SCRIPTING.md) explains how scripts run, [LUA-API.md](LUA-API.md) lists all they can use.

| Keys | |
|---|---|
| Ctrl+N, Ctrl+O, Ctrl+S, Ctrl+W | new, open, save, close |
| F5 | save and play: the level that is open in the editor, from where one looks |
| Ctrl+Space | the list of names; Tab or Enter takes one, Esc closes it |
| Ctrl+F or Ctrl+H, F3, Shift+F3 | find and replace, next, previous |
| Ctrl+G | go to a line |
| F12, or Ctrl and a click | to the script named at the caret |
| Tab, Shift+Tab, Ctrl+/, Ctrl+D | lines in, out, comment, double |
| Ctrl+Z, Ctrl+Y | undo, redo |
| Ctrl+wheel | size of the text |
| F1 | the reference at the side |

## Script browser

All scripts by module or by level, a search in names or in the texts, and for the chosen one what starts it: lines of other scripts, and placements of levels. A script that neither starts may be started by the program itself, or by nothing.

## Textures

By level or model, with holes shown over a chequered ground; "Alpha" shows the bits: white solid, grey blends where the surface asks for it, black a hole. "Replace" takes a PNG of any size; the texture coordinates stay, so its proportions should be the same.

## Models

Bodies with bones, objects, and the moving objects of each level, drawn by the game's own drawer. The left button turns, the wheel comes closer. Clips are those of `chardef.lua`; "All frames" shows also what no clip names. A model with polygons on one side only is turned so that they are seen. Polygons that the game does not draw (for the collision, or black until an effect colours them) are violet outlines.

## Sounds

Sounds by bank, those of the level first; music; speech. They are played by the game's own player. A sound is a sample at a note: "Play the file" plays the sample as it is. Music is notes on samples, so a piece cannot be replaced by a WAV here, only its instruments.

## For programmers

`class Panels` (`panels.h`) makes all five over one `Library` and connects them. The head of `host.h` tells how to show them; `src/editor/ui/panel_windows.cpp` is a complete host. Its doors lead into the level: "use this texture" lays a picture on the chosen faces or into the Paint tool, "place this model" gives it to the Place tool, a placement in the list of a script's uses is chosen and shown.

Tests: `editor_panels`. The logic, the code field under a keyboard and the writing of files need nothing; with `BLASTO_DATA` every script is compiled and checked for unknown names, every model is loaded and every texture decoded.
