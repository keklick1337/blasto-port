# Example mods

Three small mods to copy from. Everything in them was made for this project; there is nothing of the disc in it. How mods work is told in [docs/MODDING.md](../../docs/MODDING.md).

| Folder | Shows | What you see |
|---|---|---|
| `long_breath` | a script of the disc replaced by one of your own | under water the air lasts three times as long |
| `training_yard` | a new level made from nothing: a glTF file, what stands in it, its title, a script of its own | a yard with a channel, a lift, a policeman and a gate that leads to the first level |
| `hazard_stripes` | a picture replaced by its path, in a higher resolution | black and yellow stripes on the arches of the first hall |

To try one:

1. `hazard_stripes`: run `python3 hazard_stripes/make_picture.py`, which draws its picture (this repository keeps no pictures). `training_yard`: run `python3 training_yard/make_level.py`, which makes the level and its pictures.
2. Copy its folder into `mods/` beside the program (or in the folder of your settings and saves).
3. Start the game and switch it on under OPTIONS, PC SETUP, MODS (or in the console: `mods enable hazard_stripes`).
4. `hazard_stripes` is there at once, also in the middle of the level; `long_breath` and `training_yard` have scripts and need a restart. Into the yard: start the game with `--level YARD`, or type `level YARD` in the console.
