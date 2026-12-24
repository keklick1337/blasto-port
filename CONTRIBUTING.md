# Contributing

Thank you for helping. Read [AGENTS.md](AGENTS.md) (the rules) and [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) (the plan) first; they are short.

## Reporting a problem

Say what you did, what happened and what should have happened, with

- the version (`BlastoPC --version`), the system and the graphics card,
- the newest file of `logs/`,
- a saved game from shortly before, if it happens in a certain place, or the level and where in it,
- whether the original does the same, if you know. Differences from the PlayStation version are bugs unless [docs/STATUS.md](docs/STATUS.md) names them.

**Never attach a disc image or files of the game**, nor what the import made of them (`gamedata/convert/`). Pictures of the screen are fine.

## Changing something

1. Build and test as [docs/BUILDING.md](docs/BUILDING.md) says.
2. Behaviour of the game comes from the original. Say where you learned it (address of the function, a trace, a recording) and add a test beside it if one is possible ([docs/PORTING.md](docs/PORTING.md)). Improvements that change rules or balance are options, marked `GAMEPLAY CHANGE` and off by default.
3. Nothing in `src/game/` may depend on the machine it runs on: no clock, no random numbers but the game's own, no globals (docs/ARCHITECTURE.md, section 4).
4. Run `tools/check.sh --disc /path/to/Blasto.cue`; without a disc it checks what can be checked without one, and says what it left out.
5. Small commits, English messages that say what changed for the game. Mention what you did not check.

Contributions are accepted under GPL-3.0-or-later ([COPYRIGHT.md](COPYRIGHT.md)). Do not submit anything taken from a game disc, or code from leaked or proprietary sources.

## Releases

1. `VERSION` (`1.0.0`, or `1.0.0-rc.1` for a candidate) and [CHANGELOG.md](CHANGELOG.md).
2. `tools/check.sh --disc ...` with nothing skipped.
3. A tag `v` + `VERSION` starts the release workflow, which builds, checks and publishes the packages. The same by hand: docs/BUILDING.md, "Packages".
