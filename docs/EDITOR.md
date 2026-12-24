# The level editor

The editor changes levels of the game and makes new ones: what stands in them, their shape, their light, sky and water. It writes a mod, in the files [MODDING.md](MODDING.md) and [FORMATS.md](FORMATS.md#open-files) describe, so what it makes plays in the normal game and can be given to others. The imported game itself is never changed.

- [Start](#start) · [Your mod](#your-mod) · [The window](#the-window) · [Moving about](#moving-about)
- [Things](#things) · [Shape of the level](#shape-of-the-level) · [Textures](#textures) · [Moving objects](#moving-objects) · [The level as a whole](#the-level-as-a-whole)
- [A new level](#a-new-level) · [Try it](#try-it) · [Check](#check) · [Console commands](#console-commands)

## Start

```sh
BlastoPC --editor --level SPORT1 --mod my_mod
```

Without `--mod` the editor takes the mod of the last time, or asks for one at the first save. In the menus: OPTIONS, PC SETUP, LEVEL EDITOR (from the pause menu: GAME OPTIONS, LEVEL EDITOR). While you play, **F2** opens the level you are in at the place of the camera, and F2 again goes on with the game where it stood. In the console (`~`): `editor`, or `editor open CITY1`.

(The developer panels that F2 used to show are on Shift+F2.) A keyboard and a mouse are needed; there is no editor for touch screens.

## Your mod

*File, Mod...* chooses a mod or makes one: an id of small letters, digits and `_`, and a name. A new one is a folder with a `mod.json` in `mods/` of your user folder, and is switched on at once. Saving (Ctrl+S) writes

| File in the mod | |
|---|---|
| `convert/levels/<NAME>.glb` | the shape of the level |
| `convert/levels/<NAME>.json` | what stands in it, sky, fog, lights |
| `convert/levels.json` | title, number and sounds of a new level or one with another title |
| `convert/textures/LEVEL1/BLF/<NAME>/*.png` | textures of your own, at once when they are imported |

Each file is written beside its place and then renamed, so a crash leaves the old one. Nothing else is touched. An amber dot at the level's name means unsaved changes; leaving, closing the level and ending the program ask about them.

If two mods change the same level, the later one in the list wins as a whole.

## The window

- **Contents** (left): everything in the level by kind, with a search and a filter. A click selects, a double click looks at it.
- **Library** (left, below): what can be placed, all characters and models of the game.
- **The picture**: names float at things, those without a model have a small sign.
- **Properties** (right): the values of what is selected; with several selected, those that are the same, and a change goes to all.
- **Level** (right, a tab): title, sounds, sky, fog, lights, horizon, water, groups.
- **Textures**, **Problems**, **History** (below). A click in the history goes back to that step.
- *Window* has more: the script editor, scripts of the game, textures, models with their animations, and sounds: [EDITOR-PANELS.md](EDITOR-PANELS.md). "Place" in the model viewer and "Use in the level" in the texture browser put it into your hand here; the script browser jumps to a placement that uses a script.

Windows can be dragged by their tabs to other places; *Window, Arrange windows anew* undoes that. Several levels can be open, each has a tab with its own undo.

Hold the pointer over anything for a word about it. F1 lists all keys.

## Moving about

| | |
|---|---|
| Right button held | look around; with W A S D fly, Q down, E up, Shift faster, Alt slower, the wheel sets the speed |
| Wheel | closer, further away |
| Middle button held | sideways |
| Alt + left button | around what is under the pointer, or around the selection |
| Arrows, Page Up, Page Down | fly without the mouse |
| F | look at the selection |
| 5, 7, 8, 9 | free camera, from above, from the front, from the side |

Selecting: a click; Shift adds, Ctrl adds or takes away; dragging draws a frame. **1** things, **2** vertices, **3** edges, **4** faces.

Tools: **Q** select, **W** move, **E** rotate, **R** scale. Drag an arrow for one direction, a square for two. *Snap* (S) keeps to steps of the grid, `[` and `]` halve and double them; Ctrl while dragging turns it off. V snaps to vertices.

Ctrl+Z, Ctrl+Y undo and redo everything, saved or not.

## Things

Choose something in the library, click where it shall stand. The model stands as in the game at the start of its first movement. The script that things of this kind usually have is filled in; another one can be chosen, or written ("</>" opens it).

*Properties* shows the direction, the values its script reads (the tooltip has the line of the script), the path, and when it appears:

- **Path**: up to eight waypoints. *Add a point* makes the next one. Some scripts, such as those of platforms, keep speeds and pauses in these numbers; the tooltip says which is what.
- **Wakes up within**: how near the player must come. *View, Ranges* draws it. Whatever the distance, nothing appears within about 4 m of the player.
- **Hidden group**: a thing with a group waits until a script shows the group. *Level, Groups* sets which are there from the start.
- *Everything else* has all 36 numbers.

End drops a thing to the floor, `,` and `.` turn it. A level begins at start point 1; points 2 and 3 are for scripts and doors that lead here.

**Waypoints** are places by number, at most 255. **Marks** are the paths of moving objects and places of scripts. **Link points** are where a level meets the next without loading.

## Shape of the level

The world is made of triangles, painted with light: a face carries the colour of its corners. New shapes: **B**, choose plane, wall, box, room (a box seen from inside), ramp, stairs or cylinder; drag its foot on the ground, then click at its height. R turns ramps and stairs.

With faces selected (4; a double click takes the whole flat surface, L all that is connected):

- **X** pulls them out; so does Shift while dragging an arrow. Delete, Ctrl+D, N turn over, M merge corners, subdivide, fill, mirror.
- *Kind*: texture, colour only, water, invisible. An invisible face still stops the player: that is how the game makes railings and hidden walls.
- *Collision*: whether anything is stopped, the ground (steps on it, slides, hurts), whether shots or the camera pass. **Alt+3** shows the level as the collision sees it, coloured by ground, **I** the invisible walls.
- *Animated by a script*: `TFLAREB` is a blue flare, `TCONVAY` a conveyor. `ENDLEV` is an exit: choose the level it leads to.

*Shade* paints light from above onto what is selected. Points of faces that touch move together, so no gaps open.

Ctrl+C and Ctrl+V work between levels: a house with its textures, a lift with its path, an enemy with its waypoints.

Too large faces are cut when saving, and the lists the game needs for drawing and collision are built anew. A level has at most 4096 cells of 16 m, 64 x 64 for example.

### From Blender and other programs

*File, Import a file...*, or drop it onto the window: `.glb` or `.obj`. 1 m is 256 units; Blasto is 2.9 m high. A material with the name of a texture of the level gets that texture. To change a whole level in Blender instead: [MODDING.md](MODDING.md#change-a-level-or-a-model-in-blender).

## Textures

The list shows those of this level; choose another level, or all, above it. Double-click one to put it onto the selected faces, or take the brush (**T**) and click faces; Ctrl+click takes the texture of a face. A texture of another level comes along.

**+** beside the list takes a picture of your own (`.png`, best 32 to 128 pixels a side; it is shown at any size, but counts as at most 256). The name of the file is its name.

The field under *Look* shows how the texture lies: drag the triangles in it, or use its buttons: flat, fit, continue over the edge, turn, mirror, size.

## Moving objects

Doors, lifts, platforms and boxes are pieces with a script. Select faces, *Faces to a moving object*, give it a name (8 letters) and a script. *Path* in its properties are the places it goes to, for scripts that use them (`WPPLAT` goes from one to the next and back to the first). The quickest way: copy one that does what you want out of a level.

## The level as a whole

*Level* has the picture of the sky, the colour and the distance of the fog (with the fog button on, as you see it), the three lights on Blasto and the enemies, a horizon far below, the tint under water, the groups, and the numbers scripts of the level read.

## A new level

*File, New level...*: a name of at most 8 letters. It begins with a floor and a start point, sounds of `SPORT1` (*Level* has others) and the first free number from 50 on.

What you place brings its scripts: in levels of mods the game loads a part of the scripts of the disc as soon as something needs it.

To get there: `BlastoPC --level NAME`, `level NAME` in the console, or make an exit in another level (`ENDLEV`, *Leads to*). Save first: only then the level is in the list. The game remembers the state of a level when one comes back only for numbers below 32, and shows titles below 63; see [MODDING.md](MODDING.md#a-new-level).

## Try it

**F5** plays the level as it is, saved or not, from the ground below the camera; Shift+F5 from the start point. F5 or F2 comes back, with everything as you left it. Saved games are not touched while trying.

In `SPORT1` the script of the ship at the original start takes the player along for the opening. Trying from near there therefore ends up at the ship; begin a little further away.

## Check

**F8**: no ground under the start, things whose model or script does not exist, faces without area or texture, waypoints that are not there, no way out. A click goes there. Levels of the disc have a few of these too; they do no harm there.

## Console commands

Everything can be done by commands, also from outside: `--exec "exec FILE"` runs the lines of a file, `wait N` lets N frames pass. Numbers are units of the game: 256 are a metre, y grows downwards.

| `editor ...` | |
|---|---|
| `open NAME`, `new NAME`, `save`, `save_all`, `close [force]` | |
| `mod ID`, `mod new ID NAME` | the mod to save into |
| `play [1..3]`, `resume` | from the camera or a start point; back |
| `info`, `list [words]`, `problems` | |
| `select KIND N...`, `select name COP`, `select picture NAME`, `add ...` | kinds: `placement object start waypoint mark link face` |
| `ground X Y Z` | selects the face below a place |
| `move X Y Z`, `turn DEGREES [x\|y\|z]`, `size F \| X Y Z`, `extrude [N]` | what is selected |
| `place NAME X Y Z [DEGREES] [SCRIPT]` | also `start waypoint mark link` |
| `shape KIND X Y Z X Y Z [QUARTERS]` | `plane wall box room ramp stairs cylinder` |
| `import FILE [SCALE]` | `.glb`, `.obj`, `.png` |
| `set FIELD VALUE`, `clear FIELD` | of things: `object`, `script`, a parameter by name or number |
| `face FIELD VALUE` | `texture effect colour surface collision visible translucent water instance part layer` |
| `level FIELD VALUE` | `background fog_start fog_colour horizon horizon_y horizon_colour water_colour` |
| `path X Y Z` | another place for the selected moving object |
| `camera [X Y Z [YAW] [PITCH]]`, `view free\|top\|front\|side`, `focus` | |
| `step N`, `angle DEGREES`, `turn_on NAME`, `turn_off NAME` | `snap grid fog sky lines hidden ranges ...` |
| `window NAME`, `panel NAME [words]` | see [EDITOR-PANELS.md](EDITOR-PANELS.md) |
| `undo`, `redo`, `copy`, `paste`, `duplicate`, `delete`, `faces`, `things`, `to_object`, `to_level`, `flip`, `weld`, `uv_fit`, ... | one press each, by the names in `gamedata/text/en.json`, `editor.do.*` |
| `mouse X Y [down\|up] [right\|middle]`, `key NAME [down\|up]`, `pixel X Y Z` | for tests: parts 0..1 of the picture |

```sh
SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy BlastoPC --fixed-step --editor --level SPORT1 --mod my_mod \
  --exec "exec change.txt"
```
