# File formats

What the files of Blasto (NTSC USA, SCUS-944.12) hold and what the numbers mean. The readers are in `src/formats/blasto/` (`blasto::fmt`); this document explains what a renderer, the collision, the animation and the sound need beyond the comments there. Everything is little endian, except the insides of the PsyQ music files. Offsets are hexadecimal. `[800595F4]` is an address of the original program: the function that does it, or the table.

How it was verified: every file of the disc parses, all bytes are accounted for (the exceptions are named here), and `blasto-view-export` draws models and levels from these structures.

- [Conventions](#conventions) · [Archive](#archive-blastolfs-blastodat) · [Textures](#textures) · [Static polygons](#static-polygons) · [BLO](#blo-static-models) · [BLF](#blf-levels) · [BOF](#bof-models-with-bones) · [NMC](#nmc-placements) · [Small files](#small-files) · [Sound banks](#sound-banks-vh-vhb) · [Music](#music-mmd-mdi) · [Speech](#speech-xh-xa) · [Movies](#movies-str) · [Open files](#open-files) · [Imported data](#imported-data) · [Tools](#tools) · [Open points](#open-points)

## Conventions

**Coordinates.** x right, **y down**, z forward: right-handed, as the GTE has it. Integers everywhere; a level is some 100 000 units across, Blasto about 750 high, a grid cell 4096. For a y-up right-handed system (glTF) negate y and z. World positions are 32 bits, vertices 16 bits relative to a block, bone or object.

**Angles.** 4096 = 360 degrees. Not wrapped where values are interpolated.

**Fixed point.** 4096 = 1.0 for matrices, scales and the normals of the collision. The normals in the files are 32768 = 1.0.

**Colours.** 8 bits per channel. On a textured polygon 128 = 1.0 (the texture unchanged, up to 2.0 and then clamped); on an untextured one 255 is full.

**Front side.** A polygon is visible when its corners run clockwise on the screen (y down), `nclip > 0`. Every polygon is single-sided but the water (type 17), which skips the test and is seen from below too.

**Screen.** 512 x 240 stretched to 4:3, centre at the middle, projection distance 240 [80040168]. Divide by z: `sx = 256 + x * 240 / z`, after the view matrix, whose axes are scaled by the camera's `view_scale`.

**Time.** The game runs at 30 ticks a second.

**Names** are up to 8 characters, padded with NUL. Files are looked up in upper case.

## Archive: BLASTO.LFS, BLASTO.DAT

`BLASTO.LFS` is an array of 24-byte entries, `BLASTO.DAT` the data. Reader: `lfs.h`.

| At | Type | Meaning |
|---|---|---|
| 00 | char[16] | name |
| 10 | s32 | offset in BLASTO.DAT; negative: a directory whose first entry is number `-offset` |
| 14 | s32 | size |

Entry 0 leads to the root directory (entry 2); entry 1 is leftover memory. A directory ends at an entry with offset 18 and size 1, or 0 and 0. Files named `OVERRUN` are slack and not files. 540 entries.

## Textures

A colour word is `STP << 15 | b << 10 | g << 5 | r`. The hardware's rule, for every picture of the game:

| Word | On an opaque polygon | On a translucent polygon | Alpha after conversion |
|---|---|---|---|
| 0000 | not drawn | not drawn | 0 |
| STP clear | solid | solid | 255 |
| STP set (8000 too: black) | solid | blended | 128 |

So alpha 128 means "blend this texel if the polygon is translucent" and not half opacity. `to_rgba8` gives a hole the colour of its neighbours, so that filtering draws no dark edge.

**Blending** (ABR field of the GPU): 0 `(back + colour) / 2`, 1 `back + colour`, 2 `back - colour`, 3 `back + colour / 4`. Levels, static models and models with bones always use **1, additive**. A translucent polygon does not write depth: the original sorts by depth and has no z-buffer.

**TIM files** (`parse_tim_texture`): 4, 8 or 16 bits, some with several palettes one after another. A place in video memory other than (0, 0) is fixed; otherwise the game finds one.

**Embedded pictures** of BLO, BOF and BLF have a 12-byte descriptor:

| At | Type | Meaning |
|---|---|---|
| 0 | s16 | width in texels |
| 2 | s16 | height |
| 4 | s16 | bits per texel, 4 or 8 |
| 6 | s16 | index into the texture names of the level; meaningless in stand-alone models |
| 8 | s32 | offset of the texels (from the descriptor in BLO and BOF, from a base in BLF) |

The palette follows the texels directly. Its size differs: BLF and BLO store 16 colours for 4 bits and **64 for 8 bits**, BOF always 256.

**Names.** Polygons of a level name a texture by its index into the level's list. The game then looks the *name* up among everything it has loaded: the level's own cells, its objects, neighbouring levels and `LEVEL1/PRELOAD/*.TIM`. Names are the last 8 characters of the artists' paths (`pix/tele`, `/elevpad`), so take them as they are. Some names in the lists (`gr_power`, `rush_fl1`, ...) have no picture anywhere; no polygon uses them.

## Static polygons

One record serves drawing and collision in BLF and BLO. Reader: `static_polygon.h`.

| At | Type | Meaning |
|---|---|---|
| 00 | s16[3] | normal, 32768 = 1.0; the game shifts it right by 3 on loading |
| 06 | u16 | plane word, see below |
| 08 | s16[3] | corner 0 |
| 0E | u16 | flags |
| 10 | s16[3] | corner 1 |
| 16 | u8 | instance of the effect script |
| 17 | u8 | part: the group an effect script addresses |
| 18 | s16[3] | corner 2 |
| 1E | u16 | bits 0-3 depth layer, bits 4-7 skip count of the collision (0 in every file) |
| 20 | u8[3] | colour of corner 0 |
| 23 | u8 | bit 7: translucent |
| 24, 28 | u8[3] | colours of corners 1 and 2 |
| 2C, 30, 34 | u8[2] | u, v of the corners in texels (textured only) |
| 36 | s16 | texture (textured only) |

Sizes: type 1 (coloured) 44 bytes, type 3 (textured) 56, type 17 (**water surface**: drawn as type 3, never collides) 56 [800BFCD4]. An **invisible** polygon is the first 32 bytes alone: a wall for the collision or a trigger.

**Depth layer**: the polygon is sorted `layer * 32` steps further back. With a z-buffer it is a depth bias for decals and the walls behind them.

### Flags

| Bits | Meaning |
|---|---|
| 000F | surface, see below |
| 0010 | does not stop collision queries of kind 1 (projectiles, the camera) |
| 0020 | while the player stands on it the camera comes lower and closer |
| 0040 | an invisible polygon that an effect script may use |
| 0080 | on most polygons; read by nothing |
| 0100 | no collision. The game also sets it on degenerate triangles |
| 0200 | current: pushes who swims there; `instance` numbers the direction, which the scripts hold |
| FC00 | effect script, signed: 1..64 is the entry in the list of effect names, 0 none |

| Surface | Textures that carry it | In the code |
|---|---|---|
| 0 | most | |
| 1 | tiles, stadium seats | |
| 2 | rock, sandstone | |
| 4 | some floors of FORT8 | the player does not come back here after a death |
| 5 | invisible water surfaces | height is reported, nothing stops at it |
| 6 | the pads of crushers | as 4 |
| 7 | lava, hot floors, vents, flames | hurts; as 4 |
| 9 | metal, boxes | |
| A | conveyors, crusher panels | as 4; touching it pushes the player off with a sound |
| B | waterfalls | the current is stronger |
| C | sand | |
| D | grass, mud | |
| E | | no collision |
| F | in no file | hurts |

The surface is also the low digit of the number of footstep and landing sounds. Surfaces 3 and 8 are not named here because no code asks for them.

### Effects

A polygon with an effect number belongs to an instance (script name, `instance`) of an effect script. The script starts when the cell is loaded, and moves the texture coordinates (offset and scale in 1/4096 [800817E8]) or sets the colours of the polygons with a given `part`. Moving textures, blinking lights and switches all work this way; there is no flag for "animated".

### Collision

Loading [800595F4] turns the plane word into `distance & FFFC | class`: bit 0 = `|ny| >= 2` (counts as floor or ceiling), bit 1 = `|nx| >= 2 or |nz| >= 2` (counts as wall), normals being 4096 = 1.0. The class is 0 for a polygon with flag 0100 and no effect. The class bits stay part of the distance.

A query [80059A3C] is a start, a direction and a kind:

1. Kinds 1 and 32 test every class, 4 and 8 floors, 3 and 16 walls.
2. Cells of the start and of the end. Positions are taken relative to the cell's block (below), so everything fits in 16 bits.
3. The lists are sorted by the y of corner 0. Only polygons with that y inside the segment's range plus and minus A8C are looked at.
4. `d = (n . p >> 12) - planeWord` for both ends. The normals point into the solid, so a hit needs `d(start) <= 0` and `d(end) >= 0`: polygons stop from their front only. For the polygons of actors and level objects both signs are strict [8005AD00].
5. The hit point `start + dir * t`, `t = (-d0 << 12) / (|d0| + |d1|)`, must lie in the triangle, tested in the two axes across the largest component of the normal [8005A940].
6. Not with flag 0100, surface E, or flag 0010 and kind 1. Surface 5 only moves the reported height.
7. The segment is cut at the hit and the search goes on, so the last hit is the nearest.

Polygons with an effect are remembered as well, and the nearest one's script gets an event, also for polygons with flag 0100 (not for kind 1).

## BLO: static models

`LEVEL1/BLO/*.BLO`, and the objects at the end of a level. Reader: `blo.h`. Offsets count from the start of the BLO.

| At | Type | Meaning |
|---|---|---|
| 00 | s32[3] | size of the box |
| 0C | s32[3] | its lower corner |
| 18 | s32 | size of the file |
| 1C | s32[20] | number of polygons by type; 1 and 3 occur |
| 6C | s32 | number of textures |
| 70 | s32 | effect names, 16 x char[8] |
| 74 | s32 | polygons: all of type 1, then all of type 3 |
| 78 | s32 | texture descriptors |
| 7C | s32 | bytes of the texture block |
| 80 | s32[3] | centre: the vertices are relative to it |
| 90 | u8 | not 0: texture numbers go to the level's list |
| 94 | | names and links of a level's object, see BLF; B8 bytes in all |

## BLF: levels

`LEVEL1/BLF/<level>.BLF`. Reader: `blf.h`.

| At | Type | Meaning |
|---|---|---|
| 00, 08 | s32 | columns (x), rows (z); 04 is 1 |
| 0C | s32[3] | corner of cell (0, 0) |
| 18 | s32[3] | size of a cell, 4096 each |
| 24, 28 | s32 | size of the file, 2C |
| 2C | s32 | effect names, 64 x char[8] |
| 30, 34 | s32 | objects: offset, count |
| 38, 3C | s32 | marks: offset, count; 16 bytes each, x y z and an unused word |
| 40, 50 | s32 | texture names: count, offset; char[8] each |
| 44, 48 | s32 | link points: offset, count; x y z id |
| 4C | s32 | 5 |
| 6C | | cell records, columns x rows, row by row |

A **cell record** has 60 bytes:

| At | Type | Meaning |
|---|---|---|
| 00 | s32 | offset of the cell's data |
| 04 | s16[20] | polygons by type, visible and invisible |
| 2C | s16[20] | of these visible |
| 54 | u16 | number of pictures |
| 58 | s32 | where the pictures' offsets count from |
| 5C | s32 | bytes of the pictures |

The data begins with **another copy of the record. Fields 58 and 5C are right only in that copy**; the one in the table is stale in every file. Then for each type 1, 3, 17 the visible polygons and the invisible ones (32 bytes each), then the picture descriptors.

The lists are sorted by the y of corner 0. Vertices are relative to a block of 0x4000 units, not to the cell:

    block = ((origin + cellSize * index + 0x100000) & ~0x3FFF) - 0x100000      for x and z
    world = block + vertex                                                      y is absolute

`LevelCell::origin_x/z` is that block. The same picture is stored in every cell that uses it, always with the same content.

The game draws the 10 x 10 cells around the player. The fog mixes the colour of each corner towards the background colour (towards black for translucent polygons) by `(z - drawDistance) * 4 / 4096`; nothing is drawn beyond `drawDistance + 0x1B58`. The texture multiplies the mixed colour, so it still shows in full fog. Polygons whose first corner is more than 9500 above or below the eye are left out. The background colour fills the screen first.

**Link points** join levels; both can be loaded at once. The id is the number of a line in LEVELS.LK: points of the same id 0..49 in two levels are the same place, so the difference of their coordinates is the offset between the levels. The id + 100 is another place, different in the two levels, whose distance from the player decides when the other level is loaded and unloaded.

An **object** (door, lift, platform) is a B8-byte record: a copy of the header of its BLO, with

| At | Type | Meaning |
|---|---|---|
| 80 | s32[3] | position in the level |
| 91, 92 | u8 | its path: number of the first mark of the level, count |
| 94 | char[8] | name, by which placements ask for it |
| 9C | s32 | offset of its BLO in this file |
| A0 | char[8] | default script |
| A8 | s32 | activation distance |

`LEVEL1/BLF/BLFHEAD.BLH` holds, by level number, the bytes between the header and the data of the first cell (64 x s32). The game needs it to read a level's directory in one go; the port does not.

**Under water** [800A4F2C, 8007DAE8], while the camera is below the water surface, the level's picture sways: each corner moves by `cos((screenY + tick) * 2 pi / 64) * 8` pixels of 512 in x, and a tint lies over the screen (NMC tags 18, 19).

## BOF: models with bones

`LEVEL1/BOF/*.BOF`, `LEVEL1/PRELOAD/*.BOF`. Reader: `bof.h`.

| At | Type | Meaning |
|---|---|---|
| 00 | u32 | 0BADCAFE |
| 04 | s32 | bones |
| 08 | s32 | frames |
| 0C | s32 | version 103; the game refuses others |
| 10 | s32 | bytes of a frame |
| 14 | s32 | size |
| 18 | s32[20] | polygons by type: 1, 3, 16 |
| 68, 6C | s32 | textures: count, offset of the descriptors |
| 90, 94, 98, 9C | s32 | offsets of polygons, vertices, frames, bones |

**Bone**, 28 bytes: 00 u16 offset in a frame; 02 u16 offset of its vertices; 04 u16 index of its first child (0: none); 06 u8 FF = last of its siblings, otherwise the next record is the next sibling; 07 u8 bit 0 = fixed offset; 08 char[4] name; 0C s16[3] offset from the parent.

The **number** of a bone, by which scripts and code name it, counts from 1 in drawing order: a bone, its children, its next sibling.

**Vertices** of a bone: s32 count, then 12 bytes each: s16[3] position relative to the bone, u16 slot at 08. Polygons name slots. One vertex belongs to one bone; there are no weights. A polygon may join vertices of several bones, which is how joints bend.

**Polygon**: 00 u16[3] slots; 08, 10, 18 s16[3] normals; 20 u8[3] colour, 23 bit 7 translucent. Type 3 goes on: 24, 26, 28 u8[2] texture coordinates; 2A s16 texture; 36 u16 group whose texture coordinates the game may shift (1, 2: faces). Sizes 36, 56, 36 [800BFDB4].

**Normals are in the space of the whole model at rest** and are *not* turned by the bones: the light on an arm does not change when it moves. That is how the original looks.

### Frames

Each bone has 4 bytes, or 8 without a fixed offset:

    rx =   s8(b0) * 16 | (b3 & 7) << 1
    ry = -(s8(b1) * 16 | (b3 >> 3 & 7) << 1)
    rz = -(s8(b2) * 16 | (b3 >> 6) << 2)
    tx = s8(b4) << (b7 & 3) + 3,  ty = s8(b5) << (b7 >> 2 & 7) + 3,  tz = s8(b6) << (b7 >> 5) + 3

Rotation matrix `Rz * Ry * Rx`; `world = parent * (R * v + t)`. Between two frames each number is interpolated as an integer, `a + ((b - a) * f >> 8)`, f = 0..255 [8004EDD0..8004EEA0].

The bone that carries the walk (root motion) is drawn without its turn about y and without x and z: these move the actor. `pose()` takes its index.

Animations have no names in the file. Their ranges are data of the script module `CHARDEF.GP` (command 460: number, first and last frame, counted from 1).

`LEVEL1/ANIMDAT.STE` serves the player's long animations, which the game reads from the disc while they play: 14 x s32, the offset of the frames in the BOF of each stream (`SkinModel::frames_at`). The port has all frames in memory and does not need it.

### Light

The colour of a corner is the polygon's colour times, for each channel [8003E160, 8007CC2C]:

    100 * 16 / 4096 + sum over 3 lights of  colour * clamp(direction . normal / 4096, 0, 32767) / 4096 / 4096

with normals of 32767 = 1. The directions point towards the light and are far longer than 1, so a light is full over most of the lit side and the edge is hard.

| Light | Direction | Colour |
|---|---|---|
| 1 | 27000, -5000, 5000 | 165 165 165 |
| 2 | -27000, -5000, -5000 | 0 0 0 |
| 3 | the actor's own, (0, 0, 32000) unless a script sets it, in the space of the actor | its own, 128 128 128 |

Lights 1 and 2 are fixed in the world: turn them by the inverse rotation of the actor. Scripts change all of these for flashes. Models with bones have no fog.

**Type 16** mirrors the picture `ENVIRO` (Blasto's trousers), unlit; so does every polygon of an actor with a tint [8004E24C]. With the normal n turned by the actor and then twice by the view (the original's product, not a true mirror), `u = acos(-nx) * 128 / pi`, `v = acos(-ny) * 128 / pi`, so only the upper left quarter of the picture is used [8007D608].

Where a water surface cuts an actor, the corners on the far side of it take the actor's tint colour.

**Odd files.** `PEARCG.BOF` has one polygon with slots no vertex fills; the reader drops it. `BCCHAIR`, `GUN1`, `MINE`, `BLASTOKF` (version 1.2), `BLAST` and `FRED` (1.1) are older versions and used by nothing.

## NMC: placements

`LEVEL1/NMC/<level>.NMC`. Records of `s32 type, s32 length in words including these two, data`. Reader: `nmc.h`.

| Type | Data |
|---|---|
| 1 | s32 version, 12 |
| 2 | char[8] background: `LEVEL1/TIM/BGROUNDS/<name>.TIM`; `BLACK` and `NULL` for none |
| 4 | three light directions and colours, those of the table above; the game skips them |
| 5 | placements, below |
| 9 | s32[3] background colour, also of the fog |
| 10 | s16[64] visibility groups shown from the start |
| 12 | s32 height y of the horizon plane |
| 13 | u8[3] its colour |
| 14 | s32 it is translucent |
| 15 | s32 its blend mode |
| 16 | s32 its speed s: the texture moves by `(tick * 16 >> s) & 31` texels along u and v |
| 17 | s32 there is one |
| 18 | u8[3] tint of the screen under water |
| 19 | s32 its blend mode |
| 20, 21 | stored, read by nothing |
| 22 | s32 draw distance; 0 means DAC |
| 255 | the end; its length word is meaningless |

The **horizon plane** [800A2C3C] is a horizontal plane of 60 000 units around the camera, made of 6000-unit squares with the picture `LAVA` (32 x 32, repeated), drawn behind everything. Its colour fades to black by `z / 16384`. It is the glow below the stadium, the clouds over the desert, and so on.

**Placements** (type 5): 00 s32 count; 0C 256 waypoints of x, y, z, yaw (all 0: unused); 100C 256 bytes of leftover memory; 110C s16[52], numbers for the scripts of the level (when the flame jets `TSEQHZL` burn: a bit for each 16 ticks); 1174 three start points of x, y, z, 0; 11A4 their yaws; 11B0 the placements:

| At | Type | Meaning |
|---|---|---|
| 00 | char[8] | object: one of the level's, or a character of `CHARDEF.GP` |
| 08 | char[8] | script |
| 10 | u8[5] | bit n: parameter n is present; 3 bytes of padding follow |
| 18 | s32 each | the values of the parameters present, without 23..30, which are flags |

Parameters 0, 1, 2 position, 3 yaw, 11 visibility group, 22 load priority, 31 activation radius; the script gives the others their meaning. The game skips objects whose name does not begin with a letter.

## Small files

Reader: `level_files.h`, which also has the list of level names by number.

- **LEVEL1/LEVELLNK/LEVELS.LK**, text: `number FROM TO way distance` in each line up to `End`. The other level is loaded when the player is nearer than the distance to link point `number + 100` of the level he is in, and one of the two is unloaded when he is 1024 farther than that from the point of both. `way` 1: only from FROM to TO, 2: only from TO to FROM, 3: both. Some lines name levels that are not on the disc.
- **LEVEL1/PRELOAD/FILELIST**, text: files to load at the start, up to `End`.
- **LEVEL1/MAPS/MAPINFO**: 13 records of 40 bytes: 29A, level, scale x, offset x, scale y, offset y, quarter turns (-1..2), three unused words. Point on the map picture: `(world - offset) / (scale >> 12)`, plus 64 across and 24 down; across is the world's x and down its z, exchanged when the number of turns is odd. Pictures: `MAP<level + 1>A.TIM`, `B.TIM`.
- **LEVEL1/KEYDEMOS/KEY\<level + 1>_1.KEY**: the pad's buttons, u16 for each tick. The demo ends when fewer than 11 are left.

## Sound banks: VH, VHB

`LEVEL1/AUDIO/<name>.VH` is a PsyQ VAB header in which the game keeps its own table of sounds; `.VHB` the samples one after another. Reader: `sound_bank.h`.

| At | Type | Meaning |
|---|---|---|
| 00 | char[4] | id: `amfx`, `spt1`. Scripts and code name banks by it |
| 04 | s32 | offset of the sound table. It lies in the unused program slots |
| 08 | s32 | slot of the bank, -1 for any free one from 8 |
| 0C | u8 | number of sounds |
| 12, 14, 16 | u16 | programs, tones, samples |
| 18, 19 | u8 | volume, pan |
| 20 | 128 x 16 | programs: 0 tones, 1 volume, 2 priority, 3 mode, 4 pan |
| 820 | programs x 16 x 32 | tones. Only programs that have tones own a block, in order |
| then | u16[256] | sizes of the samples / 8; the first is 0 |

Tone: 00 priority, 01 mode (4: reverb), 02 volume, 03 pan, 04 centre note, 05 fine tune (1/128 semitone), 06 07 lowest and highest note, 08..0B vibrato and portamento, 0C 0D bend range in semitones, 10 12 ADSR registers of the sound chip, 16 sample from 1.

**Pitch**: a tone at its centre note plays the sample at 44100 Hz; `rate = 44100 * 2 ^ ((note + fine/128 - centre - fineTune/128) / 12)`.

**Sound**, 24 bytes: what `play sound (bank, n)` means.

| At | Type | Meaning |
|---|---|---|
| 00 | u16 | bits 0-4 kind |
| 02 | u8 | aliases: number in the target bank |
| 04 | s8 | sequence: which of the music, -1 when there is one only |
| 05, 06 | u8 | program, tone |
| 07, 08 | u8 | note, fine |
| 0C | u8 | volume, 0..127 |
| 0E | s16 | pan in degrees: 0 ahead, 90 right, 180 behind |
| 12 | u8 | volume setting: 0 effects, 1 music, 2 speech |
| 14 | u32 | target: id of a music (kind 2), id of a bank (7, 8), slot (9, 10) |

Kinds: 0 starts and is forgotten; 1, 3 tracked, can be changed and stopped; 2 music; 7..10 another bank's sound (by id 7, 8; by slot 9, 10; 8 and 10 keep this entry's volume and pan); 11 the first idle one of the next `program` entries; 13 unused.

**Volume** [800758C0]: `bank * 43 * program / 127 * tone / 127 * v / 127` in the sound chip's units (16383 is full, so one voice reaches a third of it); bank, program and tone pan each weaken one side linearly (64 is the centre). **Pan** [80075BAC]: degrees become 0..127 with 64 in front, sounds behind are mirrored to the front and weakened by up to a quarter.

**Which banks and music a level has** is a table of the program [800C15AC], 80 bytes for each level: name, up to 8 bank ids, music file, its bank, first sound to play, reverb type and depth, kind of ambient sound. The import writes it to `tables/songs.json`.

## Music: MMD, MDI

Reader: `music.h`. A header of 16 bytes, then a PsyQ SEP (a set of sequences) or, in `DISCO.MDI`, a SEQ. The insides are big endian.

| At | Type | Meaning |
|---|---|---|
| 00 | char[4] | id, named by the sounds of kind 2 |
| 04 | s16 | 1: a set |
| 06 | s16 | number of sequences |
| 08 | char[4] | id of the bank |
| 10 | char[4] | `pQES`, then a u16 (SEQ: u32) version |

A sequence of a set: u16 number, u16 ticks per quarter, u24 tempo in microseconds for a quarter, u8[2] time signature, u32 length, events. A SEQ has the same without number and length.

The events are those of MIDI with running status, with two differences: the tempo event `FF 51` **has no length byte**, and note-off is a note-on with velocity 0.

**Tempo.** The sequencer works in whole beats a minute: the tempo of the header is rounded, that of an event is cut. It is called 120 times a second and advances a multiple of 1/10 tick each time. `sequencer_ticks_per_second` gives the exact speed, up to a percent off the nominal one.

**Loops.** Controller 99 = 20 begins a loop, and the next controller 98 or 6 is the number of rounds (127: for ever); 99 = 30 ends it.

**Markers.** Controller 99 = 40, then each controller 98 gives a byte to an interpreter [80096AE8]. It has 8 variables (0..7, values 0..127, also set by scripts), a global *intensity* which the scripts raise in a fight, and a flag "skip" for each sequence. This is how the music follows the game: the sequences are sections, and at the end of one a marker chooses the next.

| Byte | Meaning |
|---|---|
| 00 n | continue only if intensity > n, else skip |
| 01 n | only if intensity = n |
| 02 n | only if intensity < n |
| 03 | stop this sequence |
| 04, 05 | begin and end of a block: after a failed condition everything up to 05 is skipped instead of one command |
| 06 v n | only if variable v-1 < n |
| 07 v n | only if variable v-1 > n |
| 08 | the next number of a sequence is 16 higher |
| 0B m n ... | record macro m-1 of n bytes |
| 0C..0F | run macro 0..3 |
| 10..17 | stop this sequence; start number `variable - 1`, and all queued ones |
| 18..1F | queue sequence `variable - 1` |
| 20..2F n v ... | table t: n rows of channel (from 1), low, high; v = variable from 1, 0: intensity |
| 30..3F | mute with table t: a channel sounds only while low <= value <= high |
| 40..4F | stop this sequence; start number 0..15, and all queued ones |
| 50..5F | queue sequence 0..15 |
| 60..67 n | variable = n |
| 68..6F | variable + 1 |
| 70..77 | variable - 1 |
| 78..7F n | only if variable = n |

A failed condition skips the next command with its operands, or the block that follows it.

## Speech: XH, XA

`XA/<name>.XH` indexes `XA/<name>.XA`. Reader: `speech.h`.

XH: 00 id, written backwards (`gldm` is `mdlg`); 04 char[80] path; 88 s32 number of lines (MAINDIAG 342, CANNED 10); 8C s32 first sector of the groups 1, 2, ... Group 0 begins at 0.

The XA holds 15 lines side by side. **Line n is channel n % 15 of group n / 15**: the sectors `group + channel + 16 * k`. Channel 15 is filler. Sector 31 of a group is a data sector: u16 for each channel, the **length of the line in sectors of the disc**, 150 to the second, counted from the start of the group. Later sectors of the channel belong to nothing.

The sound is XA-ADPCM, 4 bits, mono, 37 800 Hz (coding byte 0). Sectors of coding 4 are silent filler.

`ENDCAP*.XA` and `RATDOGG.GRR` are named by no program of the disc: they are distance on the disc.

## Movies: STR

`LEVEL1/MOVIES/*.STR`: PsyQ streams, 320 x 240 at 15 pictures a second, bitstream version 2. Every 8th sector is sound, XA-ADPCM, 4 bits, stereo, 37 800 Hz.

| File | Pictures | |
|---|---|---|
| BLASTINT | 1152 | the opening |
| BOSCINT | 1980 | |
| ENDING, ENDINGN | 1740 | the two endings |
| INT | 468 | |
| EXIT | 129 | |

Sound sectors have 2324 bytes of data, so a file made of 2048-byte sectors is broken. The import keeps whole sectors of 2352 bytes: `movies/<name>.STR` can be opened as a disc image (`sh::disc::Image`) with the movie at sector 0. `ENDCAP*.STR` are padding.

## Open files

What the import makes of levels, models, placements and demos, and what the game reads: glTF 2.0 binary (`.glb`) and JSON. Reader and writer: `src/formats/open/` (`blasto::open`), glTF itself `src/formats/gltf/`. Every glTF program opens them; written for Blender. A disc file that has an open form is not needed any more.

**Two ways to read.** A file that nobody changed since this program wrote it is taken number by number: every polygon in its place, with the normals, planes and flags of the disc. A file that another program wrote, new or changed, is *built*: what the original's build tool computed is computed here. Which way it is tells a block at the start of the binary part ("Exact numbers"); nobody has to say it.

### Space

1 metre = 256 units, so Blasto is 2.9 m high and a cell 16 m wide. Game (x, y, z) = file (x, -y, -z) * 256, rounded to whole units; corners turn the other way round (0, 2, 1), so that faces are seen from their front as usual. Normals of levels and static models point **into** the solid in the game and out of it in the file.

### Level geometry

`levels/<NAME>.glb`. The names of nodes and materials say what a thing is, because names come through every modeller. Blender's `.001` behind a name is dropped.

| Node | |
|---|---|
| `geometry`, `walls`, `water` | the level: visible, invisible, water. The names are for people; the materials decide, and any other mesh belongs to the level too |
| `object NN NAME script:X path:F+N` | a moving thing with a script (OBJ record): place, mesh around it; `path`: its marks F to F+N-1. NN is only the order. At most 8 letters for NAME and X. Meshes below the node belong to it |
| `mark N` | point N of the scripts, 0 to 255 |
| `link ID` | a point where another level is joined |

The root holds extra data (`blasto_level`, a JSON text; "custom property" in Blender): the grid, the list of pictures with their sizes, effects, boxes of the objects. Without it the level loads as well, with a grid of its own.

A mesh has POSITION, NORMAL, TEXCOORD_0, `COLOR_0` and `COLOR_1`. `COLOR_0` is what other programs show, linear, up to "the picture unchanged"; `COLOR_1` is the number of the game, which goes up to twice that. Who edits colours edits `COLOR_0`: where the two do not fit any more, it wins. If a program writes only one set, light above that of the picture is lost, and the game says so in its log.

### Names of materials

Words with a space between them. The first one is the picture (its file counts, if the material has one, not the word), or `colour` for none, or `wall` for an invisible polygon that only stops things; a space within a name is written `~`. A material called `wall` that has a picture is visible. Then, in any order:

| Word | |
|---|---|
| `tile` `rock` `unsafe` `passable` `crusher` `lava` `metal` `conveyor` `waterfall` `sand` `grass` `ghost` `hurts` `surface3` `surface8` | the [surface](#flags), one of them |
| `shot_through` `near_camera` `marker` `no_collision` `current` | the [flags](#flags) 0010, 0020, 0040, 0100, 0200 |
| `fx:SCRIPT:I:P` | the [effect](#effects): script, instance I, part P (0 when left out) |
| `id:I:P` | instance and part without an effect |
| `water` | a water surface (type 17). The disc's: `/pix/h2o water surface3 no_collision add` |
| `add` | translucent, additive |
| `layer:N`, `skip:N` | depth layer and the numbers for the collision, as in the record |
| `textured` | a textured polygon whose picture is missing |

`fx:#5` and `#3` name an entry by its number where the name says nothing. An unknown word is reported and does nothing. Examples: `pix_floor metal`, `wall shot_through`, `/elevpad metal near_camera fx:ENDLEV:2:0`.

### How a level is built

`build_cells` in `level_build.h`; an editor works on `loose_polygons` and calls it.

- A visible polygon goes to the cell its centre is in. Each other cell it touches gets an invisible copy for the collision; an invisible one goes to all it touches.
- The lists of a cell are ordered by the y of the first corner, the corners of a polygon by y.
- The grid stays as it is and grows by whole cells; its height counts only what collides. A new one starts at a multiple of 16 m. At most 4096 cells.
- Normals are those of the file as long as they stand upright on the polygon (within 25 degrees) and it is flat shaded, else computed. The plane is the mean over the corners.
- Colliding polygons taller than 10.5 m are cut, because the search of the original jumps over taller ones.
- Triangles without an area are left out; quads and larger are triangles already in glTF.
- A picture may repeat over 256 texels of a triangle, e.g. four times 64. What needs more is reported: divide it.

Compared with the disc (`blasto_open` in ctest, all 35 levels, 274 735 polygons in cells): 213 are not in the cell the original has them in, 581 are there in addition, 435 planes and 69 normals differ by more than a rounding. In 45 starts of 15 levels the player stands within 4 units of where he stands on the disc's numbers after 300 ticks.

### Models

`models/<NAME>.glb`, one namespace for both kinds; a skin in the file tells them apart. LEVEL1/BLO and BOF win over PRELOAD.

**Without bones** (BLO): one mesh, materials as in levels. Root data `blasto_model`.

**With bones** (BOF): nodes `boneNN NAME`, NN the number the scripts and the attached things use; a mesh with a skin; materials `NN` (the picture) or `colour`, with `mirror` (type 16), `add` and `face:1`, `face:2` (the pictures of the face that change). The file has one animation, `frames`, with **all frames of the model in a row at 30 a second**; frame N (counted from 0) is at N / 30 s. Which frames are a run or a jump is in the script module CHARDEF, not in the model, so keep the order and the length, or change the table with it. The rest pose is frame 0.

Read from another program: a vertex goes to the bone with the most weight (the original has no blending); rotations have the game's steps of 0.18 degrees, 0.35 for the third angle; a bone that moves does so in steps of 1/32 m, or larger for wide ways. Several animations are put one behind the other by name order in the file. Against the disc's 86 models: no bone turned, 61 of 370 895 bone keys beside by at most 5 units, no corner beside.

### Exact numbers

The binary part begins with `BLASTOX1`, two sums (of the JSON and of the rest) and what glTF cannot hold: for each cell its polygons as number of the triangle, normal and plane word; for models with bones the whole model. If a sum is wrong, somebody else wrote the file, and the block is ignored. `blasto-convert exact` computes and adds it.

### Placements, demos, the list of levels

`levels/<NAME>.json` is the NMC in words, one line for each thing: `{"object": "COP", "script": "COP", "position": [x, y, z], "yaw": 2048, "parameters": {"5": 5}}`, units and axes of the game. Missing fields have the values of an empty NMC; an unknown one is an error with its line.

`demos/<NAME>.json`: the buttons as `[buttons, ticks]`.

`levels.json` holds all levels: `number` (in scripts and saves), `name` (of the files, at most 8 letters), `title` (lines), `sounds` (the level whose music and sounds it takes), `map` (from MAPINFO); and `links` (LEVELS.LK). The files of mods are merged into it, levels by name and links by number; a file that would make the list wrong is left out as a whole. Numbers up to 31 are remembered when the player comes back to a level in the same game; the disc leaves 4, 5, 6, 10, 11, 13, 16, 18, 19, 20, 22, 30 and 31. A title needs a number below 63. The highest is 999.

## Imported data

`gamedata/convert/`, written by `src/import/`:

| Path | Contents |
|---|---|
| `version.json` | `import_version`, `game`; written last |
| `levels/<NAME>.glb`, `.json`, `levels.json`, `models/<NAME>.glb`, `demos/<NAME>.json` | [Open files](#open-files) |
| `textures/<archive path>.png` | TIM files; further palettes `.1.png`, `.2.png` ... |
| `textures/LEVEL1/BLF/<level>/<name>.png` | the level's pictures by `texture_file_name(name)`: lower case, `_` for other characters |
| `textures/LEVEL1/BOF/<model>/NN.png`, `BLO` | the model's pictures by number |
| `textures/index.json` | for each: source, name, size, bits, palettes, and whether it has `holes`, `translucent` and `solid` texels |
| `sounds/<BANK>/NNN.wav` | samples by number, 44100 Hz at the centre note, loop in the `smpl` chunk |
| `sounds/<BANK>.json` | programs, tones and the table of sounds |
| `music/<NAME>.json` | sequences; an event is `[tick, kind, channel, ...]` |
| `speech/<NAME>/NNN.wav`, `<NAME>.json` | lines by number, with their length |
| `movies/<NAME>.STR` | see above |
| `tables/songs.json` | sound of the levels |
| `tables/animation_streams.json` | ANIMDAT.STE |
| `raw/**` | all files of the archive as they are; only with `blasto-import --raw` |

The alpha of the PNG files is the one of the table under Textures. The game reads the open file first. A file of the disc's format below `raw/` is read where there is no open one, or when a mod brings it and no open one of the same name: mods made for the first version go on working.

**What stays as it is on the disc:**

| | Why |
|---|---|
| `movies/*.STR` | played as they are. Another format would mean a lossy second compression or files many times the size |
| Models of versions 1.1 and 1.2 (`BCCHAIR`, `GUN1`, `MINE`, `BLASTOKF`, `BLAST`, `FRED`) | the original refuses them too, and nothing names them |
| `BLFHEAD.BLH`, `FILELIST`, `*.XH`, `ENDCAP*`, `RATDOGG.GRR` | tables of where things lie in other files, the list of what to load first, and padding: the port needs none of it |

They are in `raw/` with `--raw`, the movies always in `movies/`. What a TIM has and a PNG cannot hold (number of bits, place in video memory) is in `textures/index.json`.

## Tools

    blasto-import IMAGE OUTDIR [--threads N] [--raw] [--quiet]
    blasto-convert check FILE... [--data DIR]          a .glb or .json: what the game makes of it, what is wrong with it
    blasto-convert open FILE|FOLDER... OUT             files of the disc to open ones
    blasto-convert raw FILE.json OUT.(NMC|KEY)         placements and demos back
    blasto-convert exact IN.glb OUT.glb [--data DIR]   a file of another program with the exact numbers
    blasto-view-export FILE OUT.png --raw DIR [--yaw N --pitch N | --eye X,Y,Z --at X,Y,Z | --start N]

`--data` is `gamedata/convert`, `--raw` its `raw`. BLF, BLO, BOF and TIM are not written: nothing reads them but the console. `blasto-view-export` draws files of the disc on the processor and knows all of the above except the fog of the water, effects, and the horizon plane.

Tests: `ctest -R "blasto_formats|blasto_open|blasto_new_level"`. With `BLASTO_DATA` set to an import with `--raw` they read all files of the archive; with `BLASTO_DISC` they import the whole disc.

## Open points

- Polygon flag 0080, NMC tags 20 and 21: no reader found in the decompiled code. Parts of it are still assembly, so "read by nothing" means nothing found.
- The names of the surfaces are taken from their textures.
- No file of a modeller was at hand when the open files were made: what Blender does to names, colours and extra data is from its documentation, and was only imitated by a program.
- `ANIMDAT.STE`, `BLFHEAD.BLH` are described from the code that reads them; the port does not use them.
