# Changes

Versions are MAJOR.MINOR.PATCH; `-rc.N` marks a candidate for a release.

## 1.0.0-rc.1

The first release: Blasto from the title to the credits on a new engine, from the player's own disc image.

**The game**

- All levels and the ways between them, enemies, weapons, the jet pack, babes, cut scenes, movies, music, speech, demos. The rules are the original's, compared with its machine code part by part.
- The scripts of the levels are Lua in `gamedata/scripts/`, with names and comments for people to read; the disc gives models, textures, sound, speech, movies and tables only.
- Ten slots for saved games with a picture of the place, autosave, and *LEFT OFF* on a phone. LOAD stands on the title beside START.
- CREDITS begin with a page of the port: who made it, and thanks to Frozen Burnside (fmil95), whose decompilation it is based on.

**Controls**

- Modern: the mouse or the right stick turns the view, Blasto runs where it looks. Or the original's.
- With the jet pack the keys to move fly, Space / A rises, left Ctrl / right shoulder sinks, and without a key he hovers. The same buttons lead up and down in water, straight or on a slant while he swims. Up at the surface stays there.
- OPTIONS, CONTROLS has a page for keyboard and mouse and one for the gamepad: two keys for every action, speed and inversion of mouse and stick, dead zone, swapped sticks, vibration, names of the buttons as on Xbox, PlayStation or Nintendo controllers. It takes the place of the original's page for the PlayStation controller.
- Touch screen: a stick where the left thumb lands, the view under the right one, buttons that show while they mean something, haptics; to be placed as you like.

**Picture**

- OpenGL 3.3 and Vulkan; any resolution, frame rate and shape of the picture; the look of the console as an option; filters.
- Sharp letters made from the game's large font. SMOOTH LETTERS off brings the pixels back.
- Soft distance: the far end of a level fades into the sky instead of vanishing in pieces.
- Clear glass: the cages of the babes, shields and other glass bodies show their nearest pane instead of all of them added up.

**Languages**

- Menus, titles, messages and the debug menu in 14 languages: Arabic, Chinese (Simplified and Traditional), English, French, German, Italian, Japanese, Korean, Polish, Portuguese, Russian, Spanish and Turkish. Speech and the pictures of the original stay English.

**For modders**

- Mods in `mods/`: pictures, sounds, texts, scripts, shapes of levels and models, levels of their own. [docs/MODDING.md](docs/MODDING.md).
- Levels and models are glTF 2.0, for Blender and others; what stands in a level, the list of levels and the demos are JSON.
- A level editor: OPTIONS, PC SETUP, LEVEL EDITOR, F2 while playing, or `--editor`. [docs/EDITOR.md](docs/EDITOR.md).
- A guide for scripts, [docs/SCRIPTING.md](docs/SCRIPTING.md), and a reference of all commands, events and fields, [docs/LUA-API.md](docs/LUA-API.md).
- A debug menu, F10 once it is switched on under GAME ([docs/DEBUG.md](docs/DEBUG.md)), a console and a log that tells what happens.

**Systems**

- Windows, Linux (x86-64 and ARM), macOS, and Android 10 or newer with Vulkan.

No person has played it from the first level to the last in one go yet. What else is missing, different or unchecked: [docs/STATUS.md](docs/STATUS.md).
