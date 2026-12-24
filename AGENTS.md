# Blasto PC — guide for contributors and coding agents

Blasto PC is a C++20 engine that plays Blasto (PlayStation, NTSC USA, SCUS-944.12) from the player's own disc image. The engine comes from [silent-hill-pc](https://github.com/keklick1337/silent-hill-pc) and was adapted; the game is data and Lua. Read [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) first: it is the contract between the parts.

## Hard rules

- **No game files in the repository.** Nothing extracted or converted from a disc image is committed: no models, textures, sound, video, fonts, with two exceptions by the owner's decision: the scripts in `gamedata/scripts/`, translated into Lua (COPYRIGHT.md, section 4), and the screenshots in `docs/images/` that README.md shows. Check `git status` before committing. Work files go into `.tmp/` (ignored).
- **The decompilation is a specification.** Behaviour comes from [blasto-decomp](https://github.com/fmil95/blasto-decomp) (a checkout beside this one, `../blasto-decomp`, read only: never edit it). Write the behaviour anew in readable C++/Lua: named fields, real types, no pointer arithmetic on raw memory, no PlayStation emulation in `src/`. A function that carries a routine of the original over names its address once in its comment, like `// [80042EF0]`, so the two can be compared.
- **The game plays like the original, about 1:1.** Integer arithmetic of the simulation rounds as the original did: 32-bit wrap, division truncating towards zero, arithmetic right shift, the same order of random numbers. Improvements (widescreen, interpolation, resolution, controls) are presentation or options; a change of balance or rules is an option marked `GAMEPLAY CHANGE`, off by default.
- **The simulation is ready for multiplayer** (docs/ARCHITECTURE.md, section 4). No mutable globals or statics in `src/game/`, no wall clock, no platform random numbers, no rendering or audio calls from the simulation: it reads inputs per player and writes state and events.
- **Honest results.** A stub is marked `TODO(port)` and listed in docs/STATUS.md; a check that fails is reported as failing.

## Code

- C++20, `.clang-format` (Google style, 4 spaces, 120 columns). Engine code keeps the namespace `sh::` (fixes can be carried between the two projects); the game's code is `blasto::`.
- Comments say only the non-obvious "why", in English.
- A change of `commands.def`, `fields.def` or `events.def` goes with an entry in `tools/scripts/lua_api.json`; `python3 tools/scripts/gen_lua_api.py` then writes docs/LUA-API.md anew.
- Every module declares its CMake target in its own `CMakeLists.txt`: `sh_<name>` for the engine, `bl_<name>` for the game.
- Dependencies are vendored in `third_party/`; nothing is installed into the system.

## Working in parallel

- Several people work in this tree at once. Stay in the directories you own; ask for a change elsewhere or keep it minimal and separate.
- Use a build directory of your own: `.tmp/build-<name>`.
- `git add` explicit paths and `git commit` only those; if `index.lock` is held, wait and retry. Never `git add -A`, `git stash`, `git reset`, `git checkout` of files or anything else that touches other people's changes. Never push.
- No co-authors in commits: no `Co-Authored-By` lines and no other mention of the tools that helped.
- Run the game and the tests without a visible window: `SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy`.
