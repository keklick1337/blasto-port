# Blasto PC

An unofficial PC port of **Blasto** (PlayStation, 1998): a new engine that plays the game from your own disc image. No emulator is involved. Models, textures, sound, speech and movies are read from your disc; the game's scripts are here as Lua.

**It is based on [blasto-decomp](https://github.com/fmil95/blasto-decomp), the decompilation of the original game by Frozen Burnside ([fmil95](https://github.com/fmil95)).** Without that work there would be no port. PC port: Vladislav Tislenko ([keklick1337](https://github.com/keklick1337)).

**State: the first release, 1.0.0-rc.1.** Every level, movie and menu is there, from the first start to the credits, and the parts were compared with the original's machine code. A test plays it by buttons from a new game to both endings, helped over the ways between ([docs/WALKTHROUGH.md](docs/WALKTHROUGH.md)); no person has done so yet. That, and everything else that differs or is not checked, is listed honestly in [docs/STATUS.md](docs/STATUS.md).

<table>
  <tr>
    <td width="50%"><img src="docs/images/space-port.jpg" alt="Blasto in the Uranian space port"><br>The Uranian space port</td>
    <td width="50%"><img src="docs/images/teleporter.jpg" alt="Coloured blocks in space, a yellow light above Blasto"><br>Space port, on the way to the escape pod</td>
  </tr>
  <tr>
    <td><img src="docs/images/dunes.jpg" alt="Blasto shoots while he swims below a waterfall"><br>Uranian dunes</td>
    <td><img src="docs/images/depths.jpg" alt="Under water between plants and mines"><br>Depths of Uranus</td>
  </tr>
  <tr>
    <td><img src="docs/images/spire.jpg" alt="A green hill in a sea of lava"><br>The spire maze</td>
    <td><img src="docs/images/fortress.jpg" alt="Aliens shoot at Blasto beside a stream of lava"><br>Bosc's fortress</td>
  </tr>
  <tr>
    <td><img src="docs/images/alienville.jpg" alt="Blasto between the walls of Alienville"><br>Alienville</td>
    <td><img src="docs/images/controls.jpg" alt="The page with the keys"><br>Two keys for every action</td>
  </tr>
</table>

## Playing

1. Unpack the package for Windows (10 or newer, x64) or Linux (x86-64 or ARM, glibc 2.35 or newer) into a folder of your own. On macOS (13.3 or newer, not tried on a real Mac yet) drag the app out of the disk image. On a phone or tablet with Android 10 or newer install the APK.
2. Have a disc image of the **North American release** (SCUS-94412) ready: a `.cue` with its `.bin`, or a `.zip` of them.
3. Start `BlastoPC`. It asks for the image, unless it lies beside the program, and reads it once. After that the image is not needed.

| | Keyboard and mouse | Controller |
|---|---|---|
| Move, look | WASD, mouse | left stick, right stick |
| Jump; up in water and with the jet pack | Space | A / cross |
| Down in water and with the jet pack | left Ctrl | right shoulder |
| Shoot, special weapon | left button, right button | X / square, B / circle |
| Sniper view | middle button, C | left shoulder |
| Walk | Shift | right shoulder |
| Dodge left, right | Q, E | triggers |
| Press a button | F | Y / triangle |
| Map, pause | Tab, Escape | back, start |

All of it can be changed under OPTIONS, CONTROLS; *STYLE: ORIGINAL* brings back the controls of the PlayStation. F11 switches full screen. **[docs/PLAYING.md](docs/PLAYING.md)** has the rest: options, saved games, command line, and what to do when something goes wrong.

## Features

- The rules of the original: its 30 ticks a second, its arithmetic, its random numbers, its scripts, translated into Lua ([gamedata/scripts](gamedata/scripts)).
- OpenGL 3.3 and Vulkan, any resolution and frame rate (the picture is interpolated between the ticks), wide screens, edge smoothing, texture filtering, a longer view; or the picture of the console, and filters such as a CRT.
- Keyboard, mouse and controllers with free bindings, modern or original controls, vibration. On a phone buttons on the screen that show while they mean something, to be placed as you like.
- Autosave and ten slots for saved games; the original's movies, music with its changes by danger, speech.
- Menus in 14 languages: Arabic, Chinese (Simplified and Traditional), English, French, German, Italian, Japanese, Korean, Polish, Portuguese, Russian, Spanish and Turkish. Speech and the pictures of the original stay English.
- A [level editor](docs/EDITOR.md) in the game: F2 while playing.
- A [debug menu](docs/DEBUG.md) for modders and the curious: switch it on under OPTIONS, PC SETUP, GAME and press F10 while playing.
- Mods in `mods/`: pictures, sounds, texts and scripts ([docs/MODDING.md](docs/MODDING.md), with two [examples](examples/mods); scripts in Lua: [guide](docs/SCRIPTING.md) and [reference](docs/LUA-API.md)).

Not there: an online mode (the groundwork is, see [docs/MULTIPLAYER.md](docs/MULTIPLAYER.md); `--players 2` splits the screen as an experiment), other releases of the disc, subtitles.

## Building

[docs/BUILDING.md](docs/BUILDING.md). In short: CMake, a C++20 compiler, SDL3 and a shader compiler, then `cmake -S . -B build -G Ninja && cmake --build build`.

## For developers

[CONTRIBUTING.md](CONTRIBUTING.md) is the way in; [AGENTS.md](AGENTS.md) and [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) are the rules and the plan, [docs/ENGINE.md](docs/ENGINE.md) is the engine's interface, [docs/FORMATS.md](docs/FORMATS.md) describes the game's files, [docs/PORTING.md](docs/PORTING.md) how the original's code is ported and checked. Changes are in [CHANGELOG.md](CHANGELOG.md).

## Thanks and license

- **Thank you, Frozen Burnside ([fmil95](https://github.com/fmil95))**, author of **[blasto-decomp](https://github.com/fmil95/blasto-decomp)**, and everyone who worked on it. The decompilation shows how the original does what it does: the rules, the numbers, the file formats and the scripts of this port were learned from it. If you like the port, visit the decompilation too: it is still going on and welcomes help.
- The engine comes from **[Silent Hill PC](https://github.com/keklick1337/silent-hill-pc)** by Vladislav Tislenko (keklick1337).
- The people who made Blasto in 1998: their names follow in the game under CREDITS.
- SDL, Lua, Dear ImGui and the other libraries: [COPYRIGHT.md](COPYRIGHT.md).

GPL-3.0-or-later. Blasto is © Sony Computer Entertainment, which has nothing to do with this project.
