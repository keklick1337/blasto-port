# From the first level to the last

What each level needs, in the order of the game, read out of the scripts and the level data and played by the tests in `tests/playthrough/`. Numbers behind `#` are the ids of tagged polygons (`BUTTON#6` is switch 6), numbers in brackets those of the level's placements.

Everywhere: a switch wants the use button (triangle); a babe is saved by touching her, a caged one after her switch; what a script calls a flag stays as it is when the level is left and entered again. Blasto begins with 5 lives and 3 continues. The last life costs a continue, the last continue the game. Save points and the beginning of a level save the game.

## The way

```
SPORT1 - SPORT2 - SPORT3 - (swamp boss) - SP3TOSWP
  - DESERT1 with DESRTANT and DESRTSWM - (sheik) - DES2CIT
  - CITY1 - (eye) - SPIRE1 - FORT1 - FORT7 - CITY3 - FORT1 - FORT8 - FORT1 - FORT5 - ending
```

FORT1 is the hall in the middle of the last part: each time another of its doors is open. Names with a 2 or TO in them are the passages between levels; one walks, flies or swims through them without a loading screen. `ENDLEV#n` is a floor that ends the level when he stands on it.

| Level | Needed to get on | Way out | Babes |
|---|---|---|---|
| SPORT1 | `BUTTON#6` puts out the force field 6, `BUTTON#1` the one before the way out | `ENDLEV#2` to SPORT2 | 1, 9 |
| SPORT2 | the force fields 5, 6, 7, 8 and 1, each by the switch of its number | `ENDLEV#3` to SPORT3 | 2, 3, 4 |
| SPORT3 | the force fields 5, 50, 51; then the swamp boss | platforms to SP3TOSWP, then the capsule | 5, 6 |
| DESERT1 | `BUTTON#1`, 2, 8, 9, one switch each in DESRTANT and DESRTSWM; then the sheik | through his door to the whirlwind in DES2CIT | 10 to 15 |
| DESRTANT | `BUTTON#3` | DES2ANT1, back to DESERT1 | 16 |
| DESRTSWM | `BUTTON#4`, under water | DES2SWM1 to 3, back to DESERT1 | 7, 17 |
| CITY1 | the force field 50, `BUTTON#5`, 1, 2; the flying eye guards the last part | `ENDLEV#16` to SPIRE1 | 18 to 21 |
| SPIRE1 | nothing but the way up | SPR2FRT to FORT1 | 22 to 29 |
| FORT1, first time | nothing | FRT2LCV to FORT7 | 8 |
| FORT7 | `BUTTON#2`, 3, 16 | CIT2SEWR to CITY3 | 30 to 32 |
| CITY3 | `BUTTON#33`, under water: opens the door to FORT5 in FORT1 | the shaft SEW2SPIR to FORT1 | |
| FORT1, second time | nothing | FRT2RCV to FORT8 | |
| FORT8 | `BUTTON#1`, 12 | `ENDLEV#82` to FORT1 | 33 to 35 |
| FORT1, last time | nothing | FRT2THN to FORT5 | |
| FORT5 | the last fight | the ending | |

## Bosses and scenes

- **Swamp boss, SPORT3 (227).** Two hearts at his sides; they are hit only from their own side. When he is dead the platforms to the way out rise out of the swamp.
- **SP3TOSWP.** A bridge comes down for whoever stands before it. Standing still on the capsule behind it begins the flight to the desert; until then DESERT1 is there but not visible.
- **Sheik, DESERT1 (538).** 12800 health, after a scene at his door. The door opens when he is dead.
- **DES2CIT.** The whirlwind on the roof (`VORTEXP#77`) carries Blasto into the city.
- **Eye, CITY1 (26).** 10000 health; sets switch 99 when it is dead.
- **Giants, CITY1 (149) and FORT8 (244).** Not needed. The pistol does nothing to them; the mega cannon does, and the only one of the game lies in FORT1 (102). The first guards a jetpack.
- **Evil Blasto, FORT1 (233).** Not needed. He begins when he sees the player from the front. Once he is dead the doors of the hall lead into eleven levels, for whoever has left something behind.
- **FORT5.** The scene begins on the way to the throne. Two robots, the large one with 32000 health; then its head in a second hall, shot at until it crashes. The last scene begins when Blasto **stands still** on the piece of floor that is left (`SAFPATH#0`); running over it is not enough.

## The endings

- After the last scene the movie `ENDING` plays, then the credits (nine pictures of eight seconds), then the title.
- With all 35 babes saved the door of the babes in FORT1 (175) opens, there is a scene behind it, and the movie at the end is `ENDINGN`.
- Either ending puts VIEW BABES and the list of the codes into the title for good (`game_finished` in `config.cfg`).

## What is hidden

- SPORT1 left without a living enemy gives a continue.
- That also brings the pear in the lava of SPORT2 (188) to dance. Let it dance to the end, for some 500 ticks, without disturbing it: a floor rises that leads to DESRTANT at once (`ENDLEV#9`).
- Whoever comes to DESRTANT that way finds babe 16 on her way to a wizard with two ants (13). Seen from afar his spell succeeds, she turns into a chicken, and for half a minute a floor leads to FORT1 (`ENDLEV#146`). This leaves out the rest of the desert, CITY1 and SPIRE1. The babe counts as saved.
- `BUTTON#2`, 3, 4 and so on in the SPORT levels move platforms and open cages; babe 4 comes after a robot policeman and four further switches, babe 6 wants switch 4.

## What cannot be reached on the disc either

- The enemies 63, 125 and 300 of SPORT2 and the turrets 45 and 46 of SPIRE1 wait for flags that no script sets.

## Playing it by script

```sh
export BLASTO_DATA=$PWD/build/gamedata/convert
P=build/tests/playthrough/bl_playthrough
$P tests/playthrough/game.lua                # the shortest way from a new game to the ending
$P tests/playthrough/game.lua all            # every enemy, switch and babe on the way, and the other ending
$P tests/playthrough/level.lua CITY1 all     # one level
$P tests/playthrough/extras.lua secrets hub giant game_over drown pause
```

The player is played with buttons only: shots kill, switches are used, floors and doors take him on. What the script does for him: it puts him near the next thing to do, as nobody looks for a path, and fills up his health and air between fights. It never touches a flag. `BL_PLAY_VERBOSE=1` says more, `BL_PLAY_STATES=DIR` keeps the game as it is at the beginning of every level. In the middle of every level the game is saved, played on, taken back and played again; both must end alike.
