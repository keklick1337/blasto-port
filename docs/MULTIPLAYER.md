# Multiplayer

There is no multiplayer mode yet, and none is offered in the menus. This page says what the simulation and the session layer can do today, how a session over a network works, and what is left to do for cooperative play.

## What exists

| Part | Where | Checked by |
|---|---|---|
| A world with up to four players who come and go | `src/game/` | `multiplayer` in ctest |
| Host and client: snapshots, events, inputs, prediction | `src/session/` (`bl_session`) | `session` in ctest |
| Message bytes, simulated bad network, optional WebRTC link | `src/net/` | `sh_tests` |
| Several local players on a split screen (experimental) | `BlastoPC --players N` | by eye, `sh_tests` for the controllers |

### Players in a world

- `TickInput::join` and `leave` are bit masks of slots. A player who joins gets a full set of lives and appears beside another one, on a floor. Who leaves takes his actors with him.
- Each slot has its own camera, controls, weapons, ammunition, health, air, jetpack, lives and continues. Enemies look at the nearest player. A picked up weapon belongs to who took it.
- **Scripts** know one player at a time (`game.player` and what belongs to it). It is the owner of the script, else the one who set it off, else the one the calling script had, else the nearest. A script that takes away the controls keeps its player until it gives them back, so a scene never jumps from one to another. The others play on meanwhile.
- **Levels.** The original loads the level somebody is in and one neighbour, and so does the port. A neighbour somebody stands in is never dropped at a gate. When a script closes a level, players still in it are brought to the others. A level change takes everybody along.
- **Death** concerns one player: the others go on while he comes back. The game is lost when everybody has lost his last life.
- **One player's game is untouched by all this:** the traces of 31 levels over 1500 ticks are the same bytes as before.

### Split screen, experimental

    BlastoPC --players 2

The first player has keyboard and mouse. When there are as many controllers as players, controller *n* is player *n*'s and the first can use both; with fewer, the controllers go to the players after the first. Two players share the screen as an upper and a lower half, three and four as quarters. Each part has its own camera, bars, prompts and crosshair.

Limits: the menus, the map, the options and the sound are the first player's; any player can pause for all; screen effects that need the whole picture (blur of the feedback effect) are left out; a saved game keeps all players, but whether they are there is decided by `--players`. Nobody has played like this with real controllers.

For tests, `--input FILE` can be given once for each player.

## A session

One program is the **host**. Its world counts; it plays slot 0. The others are **clients**. The program carries the bytes: `Host` and `Client` hand out packets and take what came, over any transport with a reliable and an unreliable channel (`net/transport/peer_link.h` has both).

    client                                host
      Hello (protocol)            ->
                                  <-      Welcome (slot, or 255: no place)
                                  <-      Whole x n  (the state in pieces of 16 KB)
      Input (number, inputs,      ->                                         every tick, unreliable
             last snapshot)
                                  <-      Tick (inputs played, change of state)  every tick, unreliable
                                  <-      Events                                 when there are any
      Bye                         ->

- **State.** A snapshot is `World::save_state()` with the borders of its parts (`StateIo::Part`: one for each actor, script, effect, ...). A change is written part by part against a snapshot the client has said it holds, then packed. Every change carries a checksum of its result. A client that is too far behind gets the whole state again.
- **Inputs** have numbers. Each packet repeats all that the host has not used yet, so a lost one costs nothing. The host keeps at most four waiting; when one is missing the last input is used again.
- **Prediction.** The client loads the newest state and runs the same simulation ahead with its own inputs the host has not used and the last inputs of the others. Its player obeys at once, and as the simulation is deterministic the guess is right as long as nobody else does something new. It goes 15 ticks ahead at most.
- **Smoothing.** When a correction moves an actor, `Smoother` gives the picture an offset that fades by a quarter each tick; more than 2500 units is a jump and is shown as one.
- **Events** (sounds, music, speech, shakes) come from the host only. A guess makes no sound.

### Measured

Three clients who press at random, delays from the simulated network:

| | |
|---|---|
| Whole state | 18 to 30 KB packed (87 to 197 KB raw) |
| Change for a tick | 1.6 to 2.9 KB on average, 4 to 8.6 KB at most |
| To each client, a state every tick | 390 to 680 kbit/s |
| To each client, every third tick (`HostSettings::snapshot_every`) | 150 to 275 kbit/s |
| Events | about 3 kbit/s |
| From a client | about 5 kbit/s |
| 60 +- 30 ms and 8 % loss | 8 of 1800 inputs came too late |

A client that joins in the middle has the host's state, hash for hash.

## What is left for online play

1. **Connecting:** exchange of the WebRTC offers (by a code to paste, or a small server), a lobby, names. `PeerLink` was only tried between two ends in one process and is not in the packages (`SH_NET`).
2. **The program:** `app/game/session.h` runs a `World` directly; a hosted and a joined session need to stand beside it, fed by `Host::tick` and `Client::tick`. The view has to add `Smoother::offset` to the positions it draws and take `Client::events` instead of the world's.
3. **A check that both have the same game:** version of the program, imported data and mods. Today only `kProtocol` is compared; bytes of another layout are refused by their checksum, not explained.
4. **Pauses.** The menus, the title of a level and the wait after a death stop the world for everybody. Online the menu should not.
5. **Rules for two:** whether lives are shared, who may start a level change, what a scene does to those who are far away. Such rules would be options marked `GAMEPLAY CHANGE`.
6. **Own sounds at once.** The sound of the own gun comes after a round trip. The client could play what its guess gives and drop the host's copy.
7. **Size.** `Tick` packets are often larger than 1200 bytes and are split by the transport, so one lost fragment loses the packet. Every third tick, or leaving out what is far from the client, would help.
8. **Trust.** The host believes no state from a client, only inputs, and the readers check every length; but nothing limits how much a client sends.

Known limits of the simulation with several players: only two neighbouring levels are there at once, so the party stays within them; in the levels flown with a jetpack only a player who joins beside a flying one gets one; the bosses were not fought by two.
