-- What the playthrough scripts have in common: a player who looks where he is told, shoots, uses switches and waits.
-- Everything happens by the buttons of the pad (docs/ORACLE.md, "Input file"). Only his place is changed from outside,
-- because nobody finds a path for him, and his health and air are filled up between fights.
local P = {}

P.L2, P.R2, P.L1, P.R1 = 0x0001, 0x0002, 0x0004, 0x0008
P.USE, P.CIRCLE, P.JUMP, P.FIRE = 0x0010, 0x0020, 0x0040, 0x0080
P.MAP, P.START = 0x0100, 0x0800
P.UP, P.RIGHT, P.DOWN, P.LEFT = 0x1000, 0x2000, 0x4000, 0x8000
P.STAY, P.TITLE, P.WON = -1, -2, -3
P.CONTINUE, P.CLOSE_MAP = 2, 5
P.UNDER_WATER = 4  -- movement_mode
P.verbose = os.getenv("BL_PLAY_VERBOSE") ~= nil

function P.log(...)
    print(string.format("%6d %-8s", host.ticks(), P.level()), ...)
end
function P.say(...)
    if P.verbose then P.log(...) end
end

-- State -----------------------------------------------------------------------------------------------------------

function P.game(field) return host.get(0, field) end
function P.me() return host.get(0, "player") end
function P.my(field) return host.get(P.me(), field) end
function P.pos(actor)
    actor = actor or P.me()
    return host.get(actor, "pos_x"), host.get(actor, "pos_y"), host.get(actor, "pos_z")
end
local names = { [0] = "SPORT1", "SPORT2", "SPORT3", "BABES", [7] = "DESERT1", [8] = "DESRTANT", [9] = "DESRTSWM",
    [12] = "CITY1", [14] = "CITY3", [15] = "SPIRE1", [17] = "FORT1", [21] = "FORT5", [23] = "FORT7", [24] = "FORT8",
    [25] = "DES2ANT1", [26] = "DES2ANT2", [27] = "DES2SWM1", [28] = "DES2SWM2", [29] = "DES2SWM3", [37] = "SPR2FRT",
    [40] = "CIT2SEWR", [41] = "SEW2SPIR", [44] = "FRT2RCV", [45] = "FRT2LCV", [46] = "FRT2THN", [47] = "SP3TOSWP",
    [48] = "DES2CIT" }
-- The parts between the levels, which are never the start of a game.
function P.is_part(name) return name:find("2%a%a%a") ~= nil or name == "FRT7TO1" end
function P.level() return names[host.get(0, "level_id")] or "?" end
function P.loaded(name)
    for _, level in ipairs(host.levels()) do
        if level.name == name and level.state == 1 then return level end
    end
end
-- Actors of a model that are there, the nearest first; without a name all of them.
function P.actors(model)
    local found, px, py, pz = {}, P.pos()
    for _, a in ipairs(host.actors()) do
        if a ~= P.me() and (not model or host.name(a) == model) then
            local x, y, z = P.pos(a)
            found[#found + 1] = { a = a, d = (x - px) ^ 2 + (y - py) ^ 2 + (z - pz) ^ 2 }
        end
    end
    table.sort(found, function(p, q) return p.d < q.d end)
    for i, f in ipairs(found) do found[i] = f.a end
    return found
end
function P.actor(model) return P.actors(model)[1] end
function P.placement(model, script)
    for _, p in ipairs(host.placements()) do
        if p.model == model and (not script or p.script == script) then return p end
    end
    error("no " .. model .. " in " .. P.level(), 2)
end

-- Checks ----------------------------------------------------------------------------------------------------------

P.checks = 0
function P.check(right, what, ...)
    P.checks = P.checks + 1
    if not right then
        local x, y, z = P.pos()
        error(string.format("%s, tick %d, at %d %d %d: ", P.level(), host.ticks(), x, y, z) .. string.format(what, ...), 2)
    end
    P.say("ok: " .. string.format(what, ...))
end

-- Time ------------------------------------------------------------------------------------------------------------

P.immortal = true
P.each_tick = {}  -- functions called after every tick
local function fill_up()
    if not P.immortal or P.my("flags") & 0x2000 ~= 0 then return end  -- without his head he has to die
    if P.my("health") > 0 and P.my("health") < 3000 then host.set(P.me(), "health", 6000) end
    if P.game("movement_mode") == P.UNDER_WATER and P.game("air") < 500 then host.set(0, "air", 2000) end
end
local shown = 0
function P.tick(buttons)
    fill_up()
    -- The map comes by itself when he finds a part of it: he looks at it and closes it.
    shown = P.game("map_level") ~= 0 and P.game("paused") ~= 0 and shown + 1 or 0
    host.tick(shown % 10 == 9 and P.JUMP or shown > 0 and 0 or buttons or 0)
    for _, f in pairs(P.each_tick) do f() end
end
function P.wait(ticks, buttons)
    for _ = 1, ticks do P.tick(buttons) end
end
-- Until the condition holds; false after the limit.
function P.wait_for(limit, condition, buttons)
    for _ = 1, limit do
        local found = condition()
        if found then return found end
        P.tick(type(buttons) == "function" and buttons() or buttons)
    end
    return condition()
end
function P.expect(limit, what, condition, buttons)
    local found = P.wait_for(limit, condition, buttons)
    P.check(found, "%s", what)
    return found
end
function P.free()  -- can he be played?
    return P.game("paused") == 0 and P.game("controls_locked") == 0 and P.game("title_state") == 0
end
-- Waits until he can be played: titles, cut scenes, the return after a death. false: it takes too long.
function P.settle(limit)
    for _ = 1, limit or 600 do
        if P.free() and host.body("death") == 0 and P.my("health") > 0 then return true end
        P.tick()
    end
    return false
end

-- Place and direction ---------------------------------------------------------------------------------------------

function P.yaw_to(x, z)
    local px, _, pz = P.pos()
    return math.floor(math.atan(x - px, z - pz) * 2048 / math.pi + 0.5) & 0xFFF
end
function P.turn(yaw)
    yaw = math.floor(yaw) & 0xFFF
    host.set(P.me(), "rot_y", yaw)
    for _, field in ipairs { "wanted_yaw", "aim_yaw", "previous_aim_yaw" } do host.set_body(field, yaw) end
end
function P.put(x, y, z, yaw)
    local me = P.me()
    x, y, z = math.floor(x), math.floor(y), math.floor(z)
    for axis, value in pairs { x = x, y = y, z = z } do
        host.set(me, "pos_" .. axis, value)
        host.set(me, "prev_pos_" .. axis, value)
        host.set(me, "vel_" .. axis, 0)
    end
    host.set_body("fall_start_y", y)
    host.set_body("takeoff_speed", 0)
    host.set(me, "forward_speed", 0)
    host.set(me, "move_speed", 0)
    if yaw then P.turn(yaw) end
end
-- A swimmer who was put on dry land swims there: only the surface of a water ends it.
function P.surface()
    for _, p in ipairs(host.floors(P.level())) do
        local surface = host.water(p.x, p.z)
        if P.game("movement_mode") ~= P.UNDER_WATER then return end
        if surface < 0xFFFFFF then
            for _ = 1, 10 do
                P.put(p.x, surface - 600, p.z)
                P.tick()
            end
        end
    end
end
-- Far away nothing is loaded yet: he is held there until something is.
function P.go(x, y, z, yaw)
    P.put(x, y, z, yaw)
    for _ = 1, 25 do
        P.tick()
        if P.my("being_removed") ~= 0 then break end
        local px, py, pz = P.pos()
        if (px - x) ^ 2 + (py - y) ^ 2 + (pz - z) ^ 2 > 300 ^ 2 then P.put(x, y, z, yaw) end
    end
end


-- Is there a floor below a place, at most `depth` down? Its height and surface.
local kFloors, kWalls = 4, 3
local kLava, kCrusher, kConveyor = 7, 6, 10
function P.floor(x, y, z, depth)
    local hit, _, fy, _, _, surface, tag = host.cast(math.floor(x), math.floor(y), math.floor(z), 0, depth or 3000, 0, kFloors)
    if hit then return fy, surface, tag end
end
function P.sees(x, y, z, tx, ty, tz)
    x, y, z = math.floor(x), math.floor(y), math.floor(z)
    return not host.cast(x, y, z, math.floor(tx) - x, math.floor(ty) - y, math.floor(tz) - z, 1)
end
-- A place to stand that sees a point: at one of the distances, `turn` tells where to begin to look.
function P.stand_near(x, y, z, distances, turn, above)
    for _, distance in ipairs(distances) do
        for i = 0, 15 do
            local angle = ((turn or 0) + i * 5) * math.pi / 8
            local sx, sz = x + distance * math.sin(angle), z + distance * math.cos(angle)
            for _, up in ipairs { 200, above or 500, 1500, 100 } do
                local fy, surface, tag = P.floor(sx, y - up, sz, up + 1500)
                if fy and surface ~= kLava and surface ~= kCrusher and surface ~= kConveyor and tag == 0
                    and host.water(math.floor(sx), math.floor(sz)) > fy - 300
                    and P.sees(sx, fy - 700, sz, x, y, z) then
                    return math.floor(sx), fy - 40, math.floor(sz)
                end
            end
        end
    end
end

-- Switches, exits ------------------------------------------------------------------------------------------------

-- The polygons of a tag, those with a number only: name of the tag, place, normal.
function P.tagged(tag, id)
    local found = {}
    for _, polygon in ipairs(host.tagged()) do
        if polygon.tag == tag and (not id or polygon.id == id) then found[#found + 1] = polygon end
    end
    return found
end
function P.switched(id) return (host.shared("SWITCH", id) or 0) ~= 0 end
-- Goes to the wall with a switch, looks at it and presses use.
function P.press(id, tag)
    for _, polygon in ipairs(P.tagged(tag or "BUTTON", id)) do
        local nx, nz = polygon.nx / 4096, polygon.nz / 4096
        if nx * nx + nz * nz > 0.3 then
            for _, distance in ipairs { 200, 300, 120 } do
                local x, z = polygon.x + nx * distance, polygon.z + nz * distance
                P.go(x, polygon.y, z)
                local floor = P.floor(x, polygon.y - 300, z, 1500)
                P.put(x, floor and floor - 40 or polygon.y + 460, z, P.yaw_to(polygon.x, polygon.z))
                P.settle(60)
                P.turn(P.yaw_to(polygon.x, polygon.z))
                if P.game("movement_mode") == P.UNDER_WATER then  -- there he lies before it
                    P.put(x, polygon.y, z, P.yaw_to(polygon.x, polygon.z))
                    host.set(P.me(), "rot_x", 0xC00)
                end
                P.wait(2, P.USE)
                for _ = 1, 25 do
                    if floor == nil then P.put(x, polygon.y + 460, z) end
                    P.tick()
                    if P.switched(id) then return true end
                end
                for i = 1, 70 do  -- what hangs too low for his hand he reaches when he leans on it
                    if P.switched(id) then return true end
                    P.tick(i < 40 and P.UP or i < 43 and P.USE or 0)
                end
            end
        end
    end
    return P.switched(id)
end
-- Stands on the way out until the game goes to the next level.
function P.stand_on(tag, id, limit)
    for _, polygon in ipairs(P.tagged(tag, id)) do
        P.go(polygon.x, polygon.y - 300, polygon.z)
        P.put(polygon.x, polygon.y - 60, polygon.z)
        for _ = 1, limit or 60 do
            P.tick()
            if P.game("next_level") ~= P.STAY then return P.game("next_level") end
        end
    end
end

local function squared(p, x, y, z) return (p.x - x) ^ 2 + (p.y - y) ^ 2 + (p.z - z) ^ 2 end
local function way_between(from, to)
    for _, way in ipairs(host.ways(from)) do
        if way.to == to then return way end
    end
end
-- He stands on one floor of `level` after the other, the nearest to a place first, until `done` holds.
local function stand_until(level, place, fits, done)
    local floors = {}
    for _, p in ipairs(host.floors(level)) do
        if fits(p) then floors[#floors + 1] = { p = p, d = squared(p, place.x, place.y, place.z) } end
    end
    table.sort(floors, function(p, q) return p.d < q.d end)
    for i = 1, #floors, math.max(1, #floors // 40) do
        local p = floors[i].p
        P.put(p.x, p.y - 60, p.z)
        for _ = 1, 25 do
            P.tick()
            if done() then return true end
        end
    end
    return done()
end

-- Beside a way into another level both are loaded, and whoever stands far from it is taken for being in the nearer one.
-- As he jumps from place to place he first has to stand where only `level` can be meant.
function P.stay_in(level, near, from)
    local loaded = host.levels()
    if #loaded < 2 then return true end
    local other = from or loaded[1].name == level and loaded[2].name or loaded[1].name
    local here, there = way_between(level, other), way_between(other, level)
    if not here or not there then return false end
    local reach = (here.distance + 1100) ^ 2
    return stand_until(level, near or { x = here.ax, y = here.ay, z = here.az }, function(p)
        local to_here = squared(p, here.ax, here.ay, here.az)
        return to_here > reach and to_here < squared(p, there.ax, there.ay, there.az)
    end, function() return #host.levels() == 1 or from and P.level() == level end)
end

-- Walks over into the level or connecting part `to`; there is no loading screen between them.
function P.cross(to)
    local from = P.level()
    local here = way_between(from, to)
    P.check(here, "%s leads to %s", from, to)
    if not P.loaded(to) then P.stay_in(from) end
    local loaded = P.loaded(to) or stand_until(from, { x = here.ax, y = here.ay, z = here.az }, function(p)
        return squared(p, here.ax, here.ay, here.az) < (here.distance * 0.95) ^ 2
    end, function() return P.loaded(to) end) or P.wait_for(60, function()  -- it begins in the water or in the air
        if P.loaded(to) then return true end
        P.put(here.ax, here.ay, here.az)
    end)
    P.check(loaded, "%s is loaded at the way from %s", to, from)
    -- A part between two levels ends at the next one: he goes there.
    local on
    for _, way in ipairs(host.ways(to)) do
        if way.to ~= from and P.is_part(to) then on = { x = way.ax, y = way.ay, z = way.az } end
    end
    if not P.stay_in(to, on, from) and on then  -- no ground: a shaft he swims up; he stays under water where he was
        P.put(here.ax, here.ay, here.az)
        P.wait(30)
        P.wait_for(100, function()
            P.put(on.x, on.y, on.z)
            return P.level() == to
        end)
    end
    P.check(P.level() == to, "he went from %s to %s", from, to)
end

-- The actor of a placement of a loaded level by its index, nil when it is not there.
function P.placed(index, level)
    if level and not P.loaded(level) then return nil end
    local p = host.placement(index, level)
    return p.actor ~= 0 and p.actor or nil, p
end
-- Brings the player near a placement until the thing is there; things do not appear closer than 1000. nil: it does not.
function P.meet(index, level, limit)
    local a, p = P.placed(index, level)
    if a then return a, p end
    if level then P.stay_in(level) end
    local turn, x, y, z = index % 8
    for tick = 0, limit or 60 do
        if tick % 20 == 0 then
            turn = turn + 1
            x, y, z = p.x + 1400 * math.sin(turn), p.y - 300, p.z + 1400 * math.cos(turn)
            local floor = P.floor(x, y, z, 1500)
            if floor then y = floor - 40 end
        end
        P.put(x, y, z)
        P.tick()
        if level and not P.loaded(level) then return nil end
        a = P.placed(index, level)
        if a then return a, p end
    end
    return nil, p
end
-- Steps into a thing and stays there.
function P.touch(actor, ticks, done)
    for _ = 1, ticks or 30 do
        if not host.exists(actor) or done and done() then return true end
        local x, y, z = P.pos(actor)
        P.put(x, y, z)
        P.tick()
    end
    return done and done() or not host.exists(actor)
end

-- Fighting --------------------------------------------------------------------------------------------------------

local function alive(actor)
    return host.exists(actor) and host.get(actor, "being_removed") == 0 and host.get(actor, "health") > 0
end
P.alive = alive

-- He runs into something from a short way off.
function P.run_into(actor, ticks, done)
    if not host.exists(actor) then return done() end
    local x, y, z = P.pos(actor)
    local sx, sy, sz = P.stand_near(x, y - 300, z, { 900, 700, 1200, 500 }, host.ticks() % 16)
    if not sx then return false end
    P.put(sx, sy, sz, P.yaw_to(x, z))
    P.turn(P.yaw_to(x, z))
    for _ = 1, ticks or 60 do
        if done() then return true end
        if host.exists(actor) and P.game("controls_locked") == 0 then
            x, y, z = P.pos(actor)
            P.turn(P.yaw_to(x, z))
        end
        P.tick(P.UP)
    end
    return done()
end

-- Shoots an actor dead. He stands where he can see it and is put to another place when that takes too long.
-- options.at: the place he looks at while he looks for a stand, for what hides in the ground.
function P.kill(actor, options)
    options = options or {}
    local limit, turn, held = options.limit or 900, 0, nil
    local first, button = host.get(actor, "health"), options.button or P.FIRE
    local started = host.ticks()
    local moved = -1000
    while alive(actor) and host.ticks() - started < limit do
        local x, y, z = P.pos(actor)
        if options.at then x, y, z = options.at.x, options.at.y, options.at.z end
        local middle = y - host.get(actor, "height") // 2
        if host.ticks() - moved > (options.stay or 60) then
            moved = host.ticks()
            turn = turn + 1
            local sx, sy, sz
            local depth = host.water(x, z)
            if y > depth + 500 then  -- it swims: he dives beside it
                local a = turn * 2.1
                sx, sy, sz = x + 900 * math.sin(a), y, z + 900 * math.cos(a)
                if not P.sees(sx, sy, sz, x, y, z) then sx, sz = x + 500 * math.sin(a), z + 500 * math.cos(a) end
            else
                sx, sy, sz = P.stand_near(x, middle, z, options.distances or { 1100, 1500, 800, 2000, 2600 }, turn * 3)
            end
            -- Nowhere to stand, or not at its height: he falls past it again and again.
            if sx and (turn % 3 ~= 0 or y > depth) then
                held = nil
            else
                local a, r = turn * 2.1, turn % 2 == 0 and 1300 or 700
                sx, sy, sz = x + r * math.sin(a), middle + 450, z + r * math.cos(a)
                held = { sx, sy, sz }
            end
            P.put(sx, sy, sz, P.yaw_to(x, z))
            P.tick()
            if not alive(actor) then break end
        end
        if held then P.put(held[1], held[2], held[3])
        elseif host.body("in_air") ~= 0 and host.ticks() - moved > 25 then moved = -1000 end
        P.turn(P.yaw_to(x, z))
        -- Armour throws weak shots back: he holds the button until the shot is charged.
        local charged = options.charged or host.get(actor, "flags") & 1 ~= 0
        if charged then P.tick((host.ticks() - moved) % 24 < 21 and button or 0)
        else P.tick((host.ticks() - moved) % 6 < 3 and button or 0) end
    end
    return not alive(actor), first
end

return P
