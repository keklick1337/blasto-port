# Copyright and licensing

Blasto PC is a program that plays Blasto (PlayStation, 1998) from the player's own disc image. **It is GPL-3.0-or-later, and no files of the game disc are distributed with it.** The full license text is in [LICENSE](LICENSE).

## 1. The engine

The engine of this program is the engine of **Silent Hill PC**, <https://github.com/keklick1337/silent-hill-pc>, Copyright (C) 2026 Vladislav Tislenko (keklick1337), GPL-3.0-or-later. It was copied from there, reduced to its general parts and adapted. That covers `src/engine/`, `src/render/`, `src/audio/`, `src/input/`, `src/i18n/`, `src/media/`, `src/net/`, the general formats in `src/formats/`, `cmake/`, and the tests in `tests/engine/` and `tests/framework/`; the scripts and workflows that make packages (`tools/ci/`, `.github/`) follow its as well. Only the engine comes from there: nothing of Silent Hill, its data or its rules is in this repository.

## 2. The game's port

Everything else (`src/app/`, `src/game/`, `src/view/`, `src/import/`, `src/scripts/`, `src/formats/blasto/`, `tools/`, `gamedata/`, `docs/`, the icon in `assets/icon/`) was written for this project, Copyright (C) 2026 Vladislav Tislenko (keklick1337) and the contributors of Blasto PC, GPL-3.0-or-later.

How the original behaves was learned from **blasto-decomp**, <https://github.com/fmil95/blasto-decomp>, MIT License, Copyright (c) 2026 Federico Milesi (Frozen Burnside, fmil95), a decompilation of the game, on which this port is based. Our thanks to its author and to everyone who worked on it.

This program is free software: you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, either version 3 of the License, or (at your option) any later version. It is distributed in the hope that it will be useful, but **without any warranty**; without even the implied warranty of merchantability or fitness for a particular purpose.

## 3. Third-party components

Each keeps its own license.

| Component | Where | License |
|---|---|---|
| SDL 3.4.18 | compiled into the packages (`tools/deps/fetch.sh`), not in the repository | zlib |
| HIDAPI, yuv2rgb (parts of SDL) | the same | BSD 3-Clause each |
| Lua 5.4.7 | `third_party/lua/` | MIT (notice in `src/lua.h` there) |
| Dear ImGui 1.92.5, with the font ProggyClean | `third_party/imgui/` | MIT (`LICENSE.txt` there, `assets/licenses/LICENSE-imgui.txt`) |
| miniz | `third_party/miniz/` | MIT |
| stb_image, stb_truetype | `third_party/stb/` | MIT or public domain |
| cgltf | `third_party/cgltf/` | MIT |
| volk | `third_party/volk/` | MIT (`LICENSE.md` there) |
| Vulkan Memory Allocator | `third_party/vma/` | MIT (`LICENSE.txt` there) |
| Vulkan-Headers | `third_party/vulkan-headers/` | Apache-2.0 or MIT (`LICENSE.md` there) |
| Inter | `third_party/fonts/inter/`, compiled into the program | SIL Open Font License 1.1 |
| JetBrains Mono | `third_party/fonts/jetbrains-mono/`, compiled into the program | SIL Open Font License 1.1 |
| Noto Sans (Arabic, Chinese, Japanese, Korean; cut down) | `third_party/fonts/noto-sans/`, compiled into the program | SIL Open Font License 1.1 |
| SDL_GameControllerDB | `assets/gamecontrollerdb.txt` | zlib (`assets/licenses/LICENSE-SDL_GameControllerDB.txt`) |
| libgcc, libstdc++ | linked into the packages | GPL-3.0-or-later with the GCC Runtime Library Exception 3.1 |
| MinGW-w64 runtime, winpthreads | linked into the Windows package | Zope Public License 2.1, public domain and others; MIT and BSD 3-Clause (`tools/ci/notices/`) |
| libdatachannel, libjuice, usrsctp, plog, Mbed TLS | not in the repository and not in the packages; only in builds with `SH_NET=ON` | MPL-2.0, MPL-2.0, BSD 3-Clause, MIT, Apache-2.0 |

A package has the full texts in `licenses/`; `tools/ci/package.sh` puts them there.

## 4. Game data

Blasto and all of its code, data, characters, names, text, pictures and sound are © Sony Computer Entertainment. Sony is not affiliated with this project and has not endorsed it.

**The scripts.** `gamedata/scripts/` is this project's translation into Lua of the script modules of the game (`MODULES/*.GP`). The Lua, the names in it and the translator (`src/scripts/`) were made here and are offered under GPL-3.0-or-later as far as they are ours; what the scripts describe, the course of the game's levels and characters, is Sony's.

**The screenshots.** `docs/images/` holds pictures of the running game, shown in README.md to tell what the program does. What they show is Sony's.

No file of the disc is in this repository or in any release. The player supplies a legally obtained disc image; the program reads it on the first start and writes what it needs into `gamedata/convert/` beside itself, on the player's own computer.

## 5. Contributing

Contributions are accepted under GPL-3.0-or-later. Do not submit models, pictures, sound, movies or other files taken from a game disc.
