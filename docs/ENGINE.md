# The engine

General modules, taken from [Silent Hill PC](https://github.com/keklick1337/silent-hill-pc) and adapted (COPYRIGHT.md). Namespace `sh::`, CMake targets `sh_*`. Nothing here knows Blasto. This file is the reference of what the game code uses; the headers say the rest.

Rules that hold everywhere:

- Main thread only, unless a header says otherwise (`Vfs` and the mods registry can be read from any thread, the mixer locks itself).
- Errors come as `sh::Result<T>` (`formats/common/status.h`): `if (!r) use(r.error()); else use(r.value());`. No exceptions.
- Ids (`TextureId`, `MeshId`, `VoiceId`, ...) are plain values, 0 = none, tested with `if (id)`. A stale id is harmless.

| Folder | Target | What |
|---|---|---|
| `src/app` | `bl_shell`, `BlastoPC` | the program: main loop, settings, commands (section 1) |
| `src/render/rhi`, `device` | `sh_rhi`, `sh_device` | graphics interface over OpenGL 3.3, Vulkan and SDL3 GPU; window and device |
| `src/render/gfx` | `sh_gfx` | matrices, blend modes, textures, render targets |
| `src/render/mesh3d` | `sh_mesh3d` | 3D: meshes, materials, scenes |
| `src/render/draw2d`, `text` | `sh_draw2d`, `sh_text` | 2D: sprites, rectangles, text; fonts |
| `src/render/post`, `frame` | `sh_post`, `sh_frame` | post-processing; the frame that ties all of it together |
| `src/audio` | `sh_audio` | mixer, ADSR, reverb, streams, output device |
| `src/input` | `sh_input` | actions, bindings, controllers |
| `src/media` | `sh_fmv` | the console's movies (.STR) |
| `src/i18n` | `sh_i18n` | texts by key, bidirectional text, Arabic shaping, fonts for missing characters |
| `src/engine/*` | `sh_log`, `sh_crash`, `sh_engine_version`, `sh_utf8`, `sh_desktop`, `sh_vfs`, `sh_mods`, `sh_hooks`, `sh_console`, `sh_config`, `sh_loop`, `sh_script`, `sh_devtools` | services |
| `src/net` | `sh_net` | byte format of messages, optional peer link; used by `src/session` |
| `src/formats/*` | `sh_common`, `sh_disc`, `sh_iso9660`, `sh_png`, `sh_tim`, `sh_audio_formats`, `sh_gltf` | general file formats |

## 1. The program and the game interface (`src/app`)

`Application` (application.h) owns the window, devices, settings and clock and calls a `Game` (game.h):

```cpp
class MyGame final : public blasto::app::Game {
    sh::Result<void> init(Services& s) override;     // add actions, commands, settings; load
    void tick(const std::array<sh::input::Snapshot, sh::input::kPlayers>& input) override;  // 30 a second
    void render(const FrameInfo& f) override;        // once a frame: blend the last two ticks by f.alpha
    void shutdown() override;                        // devices still exist
};
int main(...) { Application app(options); MyGame game; return app.run(game); }
```

- `Services` hands out everything below: `config, files, mods, hooks, commands, strings, input, audio, renderer, profiler, clock, panels`, the folders, the command line (`launch.image`, `launch.level`), and `quit()`, `progress(0..1, text)` (draws a loading picture now), `reload_files()` (call it after new files were written, for example by the import: folders are indexed when they are opened).
- Order of a frame: events, `frame_input()`, `tick()` 0 to 5 times, sound, `render()`, frame counter, panels, console, post-processing, present. `render()` is not called while the window is minimised.
- `FrameInfo`: `alpha` (0 = state before the last tick, 1 = after), `seconds`, `time`, `fly_view` (use it as the view matrix when not null).
- Optional overrides: `frame_input(seconds)` (once a frame before the ticks: input that every picture shows, such as the turn of the view), `handle_event`, `wants_mouse_look()` (hides the pointer, motion arrives in `Snapshot::mouse_dx/dy`), `camera_pose()` (start of the fly camera; without it there is none), `debug_lines()`.
- The clock stops while the window has no focus (`pause_unfocused`) and on F6. A game's own pause menu is the game's state.
- `src/app/test_scene.cpp` is a complete small game that uses every part; run it with `--test-scene`.

Keys of the program: `~` console, F2 level editor (while playing), Shift+F2 developer panels, F3 frame counter, F4 fly camera, F6 pause, F7 one tick, F10 debug menu (when it is switched on, [DEBUG.md](DEBUG.md)), F11 or Alt+Enter fullscreen, F12 screenshot (Shift: without overlays).

**Runs without a player.** `SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy BlastoPC --user-dir DIR --frames 120 --screenshot out.png --exec "wait 30" --exec "key Space 5"`. With `--frames` or `--screenshot` every frame is exactly 1/60 s, so the same command gives the same picture, and settings are not saved. `--exec` lines run in order; `wait N` holds the queue N frames. `--record-audio out.wav` records what would be heard. `--set name=value` changes settings for the run and saves nothing. OpenGL and Vulkan work offscreen; `sdlgpu` needs a display (Xvfb does).

## 2. Drawing: the frame (`render/frame/renderer.h`)

`sh::frame::Renderer`, in `services.renderer`. The program calls `begin_frame()` and `end_frame()`; the game draws between them:

```cpp
auto& r = services.renderer;
scene.clear();                      // sh::mesh3d::Scene, kept between frames
scene.add(mesh, model, material);
r.draw_scene(scene, camera, {0, 0, 0, 1});          // the 3D picture; a later call draws over it
r.canvas().sprite(texture, {10, 10, 64, 64});       // 2D over it, in 320 x 240 units
```

- `aspect()` is the picture's width / height, for the projection. `draw_scene`'s last argument is a viewport in fractions of the picture (split screen).
- `canvas()`: units of the original's 320 x 240 picture, centred: in a wide picture x runs from `canvas().left()` (negative) to `canvas().right()`. Draws at the window's resolution, after the post-processing.
- `set_canvas_part(viewport)`: what follows on the canvas belongs to that part of the picture and is cut at its edges; without an argument the whole again.
- `overlay()`: the whole window in pixels, for developer tools.
- Off-screen pictures: `ViewId v = r.create_view(w, h, samples)`; each frame `r.draw_view(v, scene, camera, clear)`; use `r.view_texture(v)` like any texture; `resize_view`, `destroy_view`.
- `ui_font()` (Inter SemiBold), `mono_font()` (JetBrains Mono); `ui_font().add_file(...)` adds faces for characters they lack.
- `capture_png(file, clean)`, `capture(callback, clean)`.
- Settings (resolution, MSAA, filtering, post-processing) are the player's; the program applies them.

### Textures (`render/gfx/textures.h`)

```cpp
gfx::TextureId t = r.textures().create(w, h, rgba, {.wrap_u = gfx::Wrap::Clamp, .name = "hud"});
r.textures().update(t, x, y, w, h, rgba);   // a rectangle
r.textures().destroy(t);                    // after this frame's draws
```

Pixels are RGBA8, not premultiplied, top row first. Defaults: repeat, mip levels built here, the player's filtering. Set `mips = false` for textures changed every frame, `filtering` to fix it for one texture. An unknown id draws white.

### 3D (`render/mesh3d/mesh3d.h`)

Eye space is OpenGL's (+X right, +Y up, looking along -Z). World space is yours: for PlayStation coordinates use `view_from_ps1` below.

```cpp
std::vector<mesh3d::Vertex> v;   // x y z, u v (0..1), rgba, normal = pack_normal({0,1,0})
mesh3d::MeshId m = r.meshes().create_mesh(v, indices);   // or create_mesh(triangles); dynamic = true to update_mesh()
mesh3d::Material mat{.texture = t, .blend = gfx::Blend::Average, .texel_blend = true};
scene.add(m, model, mat);                      // whole mesh
scene.add(m, model, mat, first, count);        // a range of its indices
scene.add_dynamic(triangles, mat, model);      // made this frame, copied
scene.add_billboard(center, right, up, {u0, v0, u1, v1}, {128, 128, 128, 255}, mat);
scene.fog = mesh3d::Fog::depth_cue(near, far, {r, g, b});   // or Fog::between(near, far, color), Fog::none()
```

- **Colours**: the PlayStation rule by default. A vertex colour of 128 leaves a texture as it is, 255 doubles it; without a texture 255 is full. `Material::color_scale` forces one rule; `tint` multiplies (its fourth value is the opacity of blended draws).
- **Blend modes** (`gfx::Blend`): `Opaque`, `Alpha`, and the console's `Average` (B/2+F/2), `Add` (B+F), `Subtract` (B-F), `AddQuarter` (B+F/4).
- **`texel_blend`** is the STP bit: texture alpha 255 = opaque, 128 = blends, 0 = hole, all in one draw. Without it every visible texel of a blended draw blends. `Subtract` always blends every texel.
- **Order**: `Layer::Background` in the order added, without depth (sky); `Layer::World` opaque, then blended from far to near by the centre of the mesh or batch (`sort_offset` helps coplanar ones); `Layer::Front` over everything with its own depth.
- `lit = true` multiplies by `scene.lighting` (ambient and up to three directions); `depth_bias` moves decals towards the camera in world units; `cull` is off by default; `uv_offset` scrolls.
- `scene.far_fade` (`mesh3d::FarFade`): what is far from the eye goes over into the background layers, per sample and in any order of drawing. It needs the alpha of the target and no pass of its own. `Material::far_fade = false` leaves a draw out; `presence` hides one as if it were far; `covers_all` on a sky that fills the picture spares a layer.
- Fog is by eye depth, not distance. `depth_cue` is the console's 1/z curve.

Matrices (`render/gfx/math.h`, column vectors, `clip = P * V * M * v`): `translation, scaling, rotation_x/y/z, perspective(fov_y, aspect, near, far), look_at, inverse, interpolate(before, after, alpha)`, and for the console's data:

```cpp
camera.view = gfx::view_from_ps1(gfx::from_ps1(rotation3x3_4096, translation));   // +Y down, +Z forward world
camera.projection = gfx::perspective_ps1(h, 320, 240, r.aspect() / (4.f / 3.f), near, far);  // screen = h * x / z
```

### 2D (`render/draw2d/canvas.h`)

```cpp
auto& c = r.canvas();
c.rect({x, y, w, h}, Color::rgb(0x102040, 0.8f));      c.frame(rect, 1.f, color);
c.sprite(tex, to, source_in_texels, {.color = Color::ps1(128, 128, 128), .blend = gfx::Blend::Add, .flip_x = true});
c.quad(tex, {upper_left, upper_right, lower_left, lower_right});    // Points with uv 0..1 and a colour each
c.triangles(tex, points);   c.line(...);   c.gradient(...);   c.fill({0, 0, 0, fade});
c.push_clip(rect);  ...  c.pop_clip();
c.text(r.ui_font(), x, y, "Text", {.size = 12, .align = Align::Center, .wrap = 200, .shadow = {0, 0, 0, 0.8f}});
auto [w, h] = c.measure(font, text, style);   auto lines = c.wrap(font, text, style);
```

Drawn in the order of the calls. An empty source rectangle is the whole texture. `opaque = true` for movies and views (their alpha is not read). `to_units(px, py)` turns the pointer's pixels into units.

A bitmap font from the game's own pictures: `text::SheetFont f(textures, cell_height); f.add('A', sheet, x, y, w, h, advance); f.set_space(6); f.set_fold_case(true); f.set_fallback(&r.ui_font());`

## 3. Sound (`src/audio`)

```cpp
auto shot = audio::load_sound(wav_bytes).value();     // SoundPtr; loop points from the smpl chunk
audio::VoiceId v = mixer.play(shot, {.volume = 0.8f, .pan = 0.2f, .pitch = 1.1f, .group = audio::Group::Effects,
                                     .adsr = {adsr1, adsr2}});   // SPU register words; default: no envelope
mixer.set_gains(v, left, right);                      // or set_volume(v, volume, pan), set_pitch, set_reverb
mixer.stop(v);                                        // key off: the release plays; cut(v) = now
audio::StreamId music = mixer.play_stream(audio::open_wav_stream(files.open("convert/music/x.wav")).value(),
                                          {.group = audio::Group::Music, .loop = true, .fade_in = 0.5f});
mixer.stop_stream(music, 1.f);                        // fades; also fade_stream, pause_stream, stream_seconds
mixer.set_reverb(mode, depth);                        // the SPU's reverb modes 0..9, PlayParams::reverb per voice
int id = mixer.add_step(120, [&] { sequencer.step(); }); // called so often a second of rendered sound; remove_step(id)
```

- 44.1 kHz stereo, 64 voices; a full mixer drops the lowest `priority`. Groups: Effects, Music, Speech, Interface, Movie, each with the player's volume; `pause_group`.
- `pause(v, bool)` holds one voice, `set_rate(v, hz)` plays its frames that fast, `set_stream_gains(id, left, right)` places a stream.
- The game's own sound on top of this is `src/view/sound` (docs/STATUS.md, "Sound").
- A producer of samples: `open_push(channels, rate)`, `push`, `close_push`, `pushed_frames_played` (a clock).
- Tests: make a `Mixer`, call `render(out, frames)`; `prefetch()` before it when streams play.

## 4. Input (`src/input/input.h`)

```cpp
const auto fire = input.add({.id = "fire", .label = "Fire", .group = "Combat", .keys = "Mouse1, Left Ctrl", .pad = "pad:x"});
const auto turn = input.add({.id = "turn", .label = "Turn", .axis = true, .keys = "-A, +D", .pad = "pad:leftx"});
// in tick(input): const auto& s = input[player];
if (s[fire].pressed) ...   s[fire].down   s[fire].released   s[turn].value   s.mouse_dx
```

- Add actions in `init()`; the program then loads `bind_<id> = keys | pad` from config.cfg. The syntax of bindings is at the top of input.h.
- A press shorter than a tick still gives one snapshot with `pressed` and `down`. For menus that run per frame make your own `Sampler(input)` and call `sample(player)`; `skip(player)` when a menu opens.
- `prompt(id, player)` names the binding on the device used last ("Space", "Cross", "LB"). Controls menu: `actions()`, `bindings()`, `begin_capture(column)`, `poll_capture()`, `bind()`, `users_of()`, `reset_bindings()`.
- `rumble(player, low, high, ms)`; `set_players(n)`: controller n belongs to player n, the keyboard to player 0; with fewer controllers than players they go to the players after the first. Up to four.

## 5. Files and mods (`engine/vfs`, `engine/mods`)

For those who make mods: [MODDING.md](MODDING.md).

`services.files` is `gamedata/` with the enabled mods over it. Paths are relative, `/`, any case.

```cpp
auto bytes = files.read("convert/textures/hud/ammo.png");     // optional<vector<uint8_t>>
auto text = files.read_text("config/weapons.json");
auto source = files.open("convert/music/a01.wav");             // unique_ptr<ByteSource>: read_at(offset, dst, count)
auto names = files.list("scripts/mods");   files.exists(path);   files.host_path(path);
auto layers = files.read_all("text/en.json");                  // every layer's copy, lowest first, for data that is merged
```

A mod is a folder `mods/<folder>/` with `mod.json`; its files lie at the paths they replace (`mods/hd/convert/textures/hud/ammo.png`):

```json
{"id": "hd", "name": "Sharp pictures", "version": "1.0.0", "min_engine_version": "0.1.0", "load_after": ["other"], "scripts": false}
```

Other keys: `dependencies`, `optional_dependencies`, `conflicts`, `load_before`, `priority`, `gameplay`, `replace`, `game`, `requires_restart`. `"scripts": true` is needed for Lua files. A mod put into the folder is off until it is switched on (`mods enable hd`); the player's order and choice are kept in `load_order.json`. Console: `mods`, `modimport`. A mod can replace a shader: `shaders/mesh.frag` and so on for OpenGL, `shaders/mesh.frag.spv` (SPIR-V) for the others; the originals are in the `shaders/` folders of `src/render/`.

## 6. Lua (`engine/script`)

```cpp
script::State lua({.name = "game"});
lua.add_functions("world", kFunctions, &world);     // luaL_Reg table; upvalue 1 is &world
if (auto r = lua.run_layers(services.script_layers("scripts/core/hud.lua"), "scripts/core/hud.lua"); !r) ...
lua.call("on_enter", {std::int64_t{3}, std::string("A01")});     // logs a failure, returns false
script::Value v;  lua.call("damage", {10.5}, &v);
```

- Sandbox: base, `table`, `string`, `math`, `utf8`. Not there: files, `os`, `io`, `require`, `load`, coroutines, `math.random` (bind the World's generator), bytecode.
- Limits: 5 million instructions a call, 64 MB a state (`Options`). Going over is a script error.
- An error is logged with a traceback once; repeats are counted (`errors()`), so a script that fails every tick does not flood the log.
- `pairs()` has the same order in every run with the same history of the table: the hash seed is fixed. Lua numbers may be floats: keep simulation values integers (`//`, not `/`).
- Mods: each mod's copy of a file runs in its own globals over the game's; `extend("name", function(base, ...) ... end)` wraps a function, `mod.id` names the mod. `call()` finds the outermost one.
- Calling a function kept in a table from C++: push it and its arguments on `raw()`, then `call_stack(arguments, results, "what")`.
- `HookBinding(lua, hooks::bus())` gives scripts `hooks.on(event, fn, {priority=, id=})` and `hooks.off(token)`. The game emits: `hooks::Event e("player.hurt", true); e.set("damage", d); bus.emit(e); if (e.cancelled()) ...; d = e.get_int("damage");`
- `snippet(code, output)` runs a console line. There is no `lua` command yet: the game registers one for its state.

## 7. Settings, console, log

```cpp
auto& shake = config.add_int("camera_shake", 100, 0, 100, "Strength of the camera shake, percent.");   // shake.get()
auto& mode = config.add_string("controls", "modern", "...", {"modern", "original"});
config.on_change(shake, [] { ... });      // console and menus change it with set()
```

config.cfg is made on the first start; saving keeps comments and unknown lines. The program's own settings are in `app/settings.cpp`.

```cpp
commands.add({.name = "god", .help = "No damage.", .group = "cheats",
              .args = {{.name = "on", .type = ArgType::Bool, .optional = true}},
              .run = [&](console::Context& c, const console::Args& a) {
                  god = a.boolean(0, !god);  c.out.info(god ? "on" : "off");
                  return sh::Result<void>::ok();
              }});
```

Arguments are checked before `run`; `values` or `complete` give Tab completion. Built in: `help, alias, echo, clear, history, set, reset, settings, saveconfig, mods, modimport, hooks, hooks_trace, quit, version, screenshot, wait, exec, key, window, fullscreen, preset, pause, step, speed, fly, panels, wireframe, gpu, console`. The game adds `level, screen, save, load, pos, lua, god, noclip, go, give`.

Log: `SH_LOG_INFO(MAP, "level %s: %d cells", name, n);` with `ERROR WARN INFO DEBUG TRACE` and the categories of `sh_log.h` (GAME FS TEXTURE MODEL ANIM SPAWN EVENT MAP FMV AUDIO INPUT RENDER SAVE IMPORT CONFIG CONSOLE SCRIPT NET). Arguments are not evaluated when the level is off. Setting `log = "script=debug,*=info"`. Files: `<user dir>/logs/`; a crash writes its call chain there.

Developer panels: `services.panels.add_panel("Actors", [] { ImGui::Text(...); });` (Dear ImGui, shown with Shift+F2). Frame counter sections: `sh::loop::ProfileScope scope(services.profiler, "particles");`

## 8. Texts (`i18n/strings.h`)

`services.strings("menu.options")` gives the text of the player's `language`, else English, else the key. `strings.format("hud.lives", {"3"})` fills `{0}`. Files: `gamedata/text/<language>.json`, flat objects; mods merge into them. A file there is a language of the LANGUAGE page, under the name in its `language.name` (`services.languages()`). The font of the program draws Latin, Greek and Cyrillic letters and what the texts use of Arabic, Chinese, Japanese and Korean (`third_party/fonts/noto-sans`); anything else comes from the fonts of the system (`src/render/text/system_fonts.h`). `sh::text::visual_order()` puts right-to-left text in the order it is drawn; `Canvas::text` and `GameFonts` call it.

## 9. Movies (`media/fmv/movie.h`)

```cpp
auto movie = fmv::Movie::open(files.host_path("convert/movies/INT.STR"), &services.audio);   // Result<unique_ptr<Movie>>
// every frame:
movie->update(f.seconds);  movie->upload(r.textures());
if (movie->texture()) c.sprite(movie->texture(), {0, 0, 320, 240}, {}, {.opaque = true});
if (movie->finished()) movie->release(r.textures());   // then drop it; stop() skips
```

Files hold raw sectors of 2352 bytes (as the import writes them) or 2336. The sound is the clock.

## 10. Network (`src/net`)

Only building blocks: `net::Writer` / `Reader` (bounds-checked little-endian and varint messages), `Netem` (simulated delay, jitter, loss) and `PeerLink` (WebRTC data channels, reliable and unreliable, through NAT). The link is built with `-DSH_NET=ON` when the sources of libdatachannel and Mbed TLS are there (`cmake/net.cmake`); by default it is off and `transport_available()` is false. The game's messages are in `src/session` ([MULTIPLAYER.md](MULTIPLAYER.md)); lobby and signaling do not exist.
