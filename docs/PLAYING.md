# Playing

## What you need

- Your own disc of **Blasto, North America** (SCUS-94412), as an image: a `.cue` with its `.bin`, the `.bin` alone (2352-byte sectors), or a `.zip` of them. Other releases are not read. No file of the game comes with the program.
- Windows 10 or 11 (64 bit), or Linux (x86-64) with glibc 2.35 or newer: Ubuntu 22.04, Debian 12, Fedora 36, SteamOS 3 and later ones.
- Or a phone or tablet with Android 10 or newer and Vulkan 1.1: see [On a phone](#on-a-phone).
- A graphics card with OpenGL 3.3 or Vulkan 1.3.
- About 350 MB on the disk for the data read from the disc.

## First start

1. Unpack the package into a folder of your own (not `Program Files`): settings, saves and data are kept in it. If the folder cannot be written to, they go to your user directory (`%APPDATA%\blasto-pc`, `~/.local/share/blasto-pc`).
2. Put the image beside the program or into a folder `data` there. Or skip this: the program asks.
3. Start `BlastoPC.exe`, or `./BlastoPC` on Linux.

The program reads the disc once, with a progress bar; this takes from some seconds to a minute. After that the image is not needed. If no image was found, press the button to choose the file or drop it on the window. When the import is done, the game fills the screen; *F11* or *Alt+Enter* switch between window and full screen.

Windows may warn about an unknown publisher, because the program is not signed: *More info*, *Run anyway*.

On Linux `./BlastoPC --install-desktop` puts the game into the applications menu (of your user only, with the path the folder has now); `--uninstall-desktop` takes it out again.

**Updating:** unpack the new version over the old folder. `config.cfg`, `saves/`, `mods/` and the imported data stay. If a version reads the disc differently, it imports once more by itself; keep the image for that.

**Removing:** delete the folder. Nothing else is written anywhere.

## On a phone

1. Copy the APK to the phone and open it; Android asks once whether this source may install programs. Take `arm64-v8a`; `universal` runs on everything but is larger.
2. Have the disc image on the phone: the `.bin`, or a `.zip` of `.cue` and `.bin`. (Android gives the program one file, so the `.cue` alone is not enough.)
3. Start **Blasto PC**, touch *Choose the disc image* and pick the file. It is read once, in some seconds. Afterwards it is only needed again when an update reads the disc differently.

| On the screen | |
|---|---|
| Left half | run: the stick appears where the thumb lands. A small push walks |
| Right half | drag to turn the view |
| Pistol | shoot; hold it to charge. A finger that slides off it turns the view meanwhile |
| Star | special weapon, there while he has one |
| Double arrow up | jump; up in water and with the jet pack |
| Bent arrow | somersault backwards. In water and with the jet pack: arrows down, to dive and sink |
| Arrows left and right | dodge. Not there with the jet pack, where the stick goes sideways (with STYLE: ORIGINAL the right one hovers) |
| Button with an arrow on it | press what he stands in front of, there only when there is something to press |
| Crosshair | sniper view while held; a short touch keeps it until the next one |
| Map, pause | above on the right. The phone's *back* pauses as well |

Buttons that mean nothing at the moment are not shown. In menus: touch a line, drag a list or a bar, *back* or the arrow above on the left leaves. In a movie a touch shows the button that skips it.

Under **SETTINGS, CONTROLS, TOUCH SCREEN**: *ARRANGE THE BUTTONS* (drag them; a second finger changes the size; the tick keeps it, the arrow puts all back), size, opacity, speed of the view, haptics. With a controller or a keyboard the buttons disappear until the screen is touched again.

Who leaves the game finds it paused. Where he was is saved as well, as *LEFT OFF* on the LOAD page, in case the phone ends the program in the meantime.

**VIDEO**: the phone starts with 60 pictures a second. *FRAME LIMIT* offers what the display can do; 120 needs more of the battery. *RENDER SCALE* and *SMOOTH EDGES* help a slow phone.

Settings, saves, mods and logs are in `Android/data/io.github.keklick1337.blastopc/files` of the internal storage; a computer sees them over USB. **Removing the program removes them too**: copy `saves/` first. An update over the old version keeps them; if it reads the disc differently, it asks for the image once more.

## Controls

The *modern* style (default): mouse and right stick turn the view, Blasto runs where it looks and shoots where it points.

| | Keyboard and mouse | Controller |
|---|---|---|
| Move | W A S D, arrow keys | left stick, cross |
| Look | mouse | right stick |
| Jump; up in water and with the jet pack | Space | A / cross |
| Down in water and with the jet pack | left Ctrl | right shoulder |
| Shoot | left button | X / square |
| Special weapon | right button, R | B / circle |
| Camera, sniper view | C, middle button | left shoulder |
| Walk | left Shift | right shoulder |
| Dodge left, right | Q, E | triggers |
| Somersault backwards | X, or left Ctrl with Space | press the right stick |
| Press a button | F | Y / triangle |
| Map | Tab, M | back |
| Pause | Escape, P | start |

In menus: arrow keys or W A S D, *Enter* or *Space* to choose, *Escape* to go back; or the mouse with its wheel; or the controller.

**The jet pack** starts with a second jump in the air. Then the keys to move fly level, *up* and *down* rise and sink, both together go on a slant. Without a key he stays where he is, and that burns fuel like flying does; *down* burns none.

**In water** he swims where the picture looks. *Up* and *down* go straight up and down, or on a slant while he swims. *Up* at an edge climbs out.

Everything can be changed under **OPTIONS, CONTROLS**, also while playing (GAME OPTIONS in the pause menu). Every action has two fields for keys: choose one and press the new key; *Delete* empties it. A key that another action had is taken from it, and the line below says from which. On the bird of the desert, backwards and jump gets off. **STYLE: ORIGINAL** brings back the controls of the PlayStation, where Blasto turns and the camera follows. Controllers are recognised when plugged in; Xbox, PlayStation, Switch and many others work without setting up.

| Keys of the program | |
|---|---|
| F11, Alt+Enter | full screen or window |
| F12 | screenshot into `screenshots/` (with Shift: without overlays) |
| F3 | frame rate, times, profiler |
| F6, F7 | stop the time, one step |
| F10 | the [debug menu](DEBUG.md), when it is switched on under GAME |
| F2 | the [level editor](EDITOR.md), and back |
| Shift+F2, F4 | developer panels, free camera |
| `~` | console (`help` lists the commands) |

## Options

Under **OPTIONS, PC SETUP**, while playing under **GAME OPTIONS** in the pause menu. Click a value or its arrows, drag the bars, scroll with the wheel; the right mouse button goes back. Keys and controllers work as well.

- **VIDEO**: window or full screen, shape of the picture, resolution, vsync, frame limit, edge smoothing, texture filter, field of view, draw distance. *SOFT DISTANCE*: what is far away fades into the sky, and what appears or is left behind far away does so softly; off, it comes and goes at once as on the console (*LIKE THE ORIGINAL* switches it off).
- **PICTURE**: *LIKE THE ORIGINAL* (4:3, the console's resolution and colours) or *ENHANCED* (sharp, wide, a little glow), and filters such as a CRT on top. *SMOOTH LETTERS* off shows the letters as the console had them, *CLEAR GLASS* off the glass.
- **SOUND**: a volume for each kind of sound, and how much Blasto talks.
- **CONTROLS**, also on the title under OPTIONS: *STYLE*, crosshair, aim help (the original's way of pulling shots to the target; for controllers and the touch screen unless changed). *KEYBOARD AND MOUSE*: all keys, speed of the mouse, inverted look. *GAMEPAD*: all buttons, speed and inverted look of the stick, dead zone, swapped sticks, vibration, and whether the buttons are called as on Xbox, PlayStation or Nintendo controllers.
- **GAME**: language of the program's texts (14 of them; the first start takes the system's), autosave, health bar, pause in the background, how much the log tells. Speech and pictures of the original stay English.
- **MODS**: what lies in `mods/`.

All of it is in `config.cfg`, a text file with an explanation of every value; delete it to begin anew. A few settings are only there or in the console: `renderer` (`gl`, `vulkan`, `sdlgpu`), `anisotropy`, `audio_latency`, and `log` by category.

The game runs at its original 30 ticks a second; the picture between two of them is interpolated, so any frame rate is smooth.

## Saved games

- The game saves by itself at the beginning of a level and at save points (**AUTOSAVE**), and wherever the original lets you save. The files are in `saves/`; copy them to keep or move them.
- **SAVE GAME** in the pause menu shows ten slots; one in use is replaced only after a question. **LOAD** on the title and **LOAD GAME** in the pause menu list them with what the game has saved by itself (*AUTO*). *Delete* (X / square) or a click on *ERASE* removes one. With the mouse, the first click shows a game, the second takes it.
- Slot 1 is `0001.save`, and `0001.png` its picture; the picture may be missing. Files with other names are listed as well.
- Loading puts back the whole level as it was. After an update of the program a save can begin its level again from the start; lives and continues stay.

## Command line

`BlastoPC --help` lists everything. The useful ones:

| Option | |
|---|---|
| `--image FILE` | the disc image to read |
| `--import` | read it and end, without a window |
| `--level NAME` | begin in a level: `SPORT1`, `CITY1`, `DESERT1`, ... |
| `--players N` | 2 to 4 players on a split screen, the first with keyboard and mouse, the others with controllers; experimental |
| `--user-dir DIR` | keep settings, saves and logs there |
| `--set NAME=VALUE` | a setting for this run only, for example `--set renderer=vulkan` |
| `--log-file FILE` | write the log there |

## When something goes wrong

- **"Not a disc image this program can read"**: choose the `.cue`, or the `.bin` with raw sectors of 2352 bytes. An `.iso` of 2048 bytes a sector has lost the movies and the speech. If the `.cue` names a `.bin` of another name, choose the `.bin`.
- **"No graphics device"**, a black window or wrong colours: update the driver of the graphics card; then try the other interface, `BlastoPC --set renderer=vulkan`, and keep it with `renderer = vulkan` in `config.cfg`.
- **Slow**: under VIDEO less edge smoothing, a lower resolution or render scale. F3 shows the times.
- **No sound**: check the volumes and the device the system plays on; crackling goes away with a higher `audio_latency` (80).
- **Linux, no file dialog**: it needs a desktop portal (`xdg-desktop-portal`) or `zenity`. Drop the file on the window or use `--image`.
- **The data is damaged** (the import was cut short, the disk was full): delete `gamedata/convert/` and start again.
- **A mod breaks the game**: take it out of `mods/`.
- **It crashed**: the program says where the report is: the newest file in `logs/`, which names what it was doing. Send that file, what you did, and the text after `--version`. Saved games are not touched by a crash.

What is known to differ from the original is in `docs/STATUS.md` of the sources.
