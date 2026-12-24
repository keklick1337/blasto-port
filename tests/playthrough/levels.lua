-- What there is to do in every level, from where he comes in to where he goes out (docs/WALKTHROUGH.md). Each function
-- begins with the player in the level and ends with him in the next one; options.all: every enemy, babe and item too.
local P = require("pilot")
local C = require("clear")
local B = require("bosses")
local L = {}

-- The game is saved, played on, taken back and played again: the same must happen.
local function save_and_load()
    local state = host.save()
    local before = host.hash()
    local function on()
        for i = 1, 60 do host.tick(i % 20 < 10 and P.UP | P.FIRE or P.RIGHT) end
        return host.hash()
    end
    local first = on()
    P.check(host.load(state), "the saved game is read")
    P.check(host.hash() == before, "the loaded game is the saved one")
    P.check(on() == first, "the loaded game goes on like the saved one")
    host.load(state)
end
L.save_and_load = save_and_load

-- Can he not pass a force field or door made of the polygons of a tag?
local function shut(tag, id)
    local found, hits = 0, 0
    local near = P.tagged(tag, id)[1]
    P.check(near, "there is a %s %d", tag, id)
    for _ = 1, 15 do  -- only what is near him is in the way of anything
        P.put(near.x - near.nx * 1000 // 4096, near.y, near.z - near.nz * 1000 // 4096)
        P.tick()
    end
    for _, p in ipairs(P.tagged(tag, id)) do
        if math.abs(p.ny) < 3000 then
            found = found + 1
            local x, y, z = p.nx * 300 // 4096, p.ny * 300 // 4096, p.nz * 300 // 4096
            if host.cast(p.x + x, p.y + y, p.z + z, -2 * x, -2 * y, -2 * z, 1)
                or host.cast(p.x - x, p.y - y, p.z - z, 2 * x, 2 * y, 2 * z, 1) then
                hits = hits + 1
            end
        end
    end
    return hits > found // 2  -- behind one or the other of them there may be a wall
end
L.shut = shut

local function press(id)
    P.stay_in(P.level())
    P.check(P.switched(id) or P.press(id), "switch %d is on", id)
    P.wait(60)
    P.settle(600)
end
-- A field that is there until its switch is used.
local function field(id, switch)
    P.check(shut("FRCFLD", id), "the force field %d is on", id)
    press(switch or id)
    P.check(not shut("FRCFLD", id), "the force field %d is off", id)
end
local function babes(...)
    for _, babe in ipairs { ... } do P.check(host.babe_state(babe) == 1, "babe %d is saved", babe) end
end

-- Everything the level has; `rest` names what may be left and why it cannot be done here.
local function clear(options, rest)
    rest = rest or {}
    local left = C.clear { skip = rest.skip, no_switch = rest.no_switch }
    for _, kind in ipairs { "enemies", "babes", "switches" } do
        local unexpected = {}
        for _, what in ipairs(left[kind]) do
            local index = tonumber(tostring(what):match("^%d+"))
            if not (rest[kind] or {})[index] then unexpected[#unexpected + 1] = tostring(what) end
        end
        P.check(#unexpected == 0, "%s left: %s", kind, table.concat(unexpected, " "))
    end
    P.log("cleared; items left " .. #left.items .. (#left.lost > 0 and "; taken back: " .. table.concat(left.lost, "; ") or ""))
end

-- For a look at a level in the middle of the game: BL_PLAY_STATES=directory keeps the game as it is when a level begins.
local function begun(what)
    P.log(what)
    local directory = os.getenv("BL_PLAY_STATES")
    if not directory then return end
    local file = assert(io.open(string.format("%s/%06d_%s.state", directory, host.ticks(), P.level()), "wb"))
    file:write(host.save())
    file:close()
end
local function arrive(level)
    P.expect(1500, "he comes to " .. level, function() return P.level() == level and P.loaded(level) end)
    P.check(P.settle(1500), "he can be played in %s", level)
    P.wait(30)
    P.settle(900)
    begun("begins")
end
L.arrive = arrive
-- Over the end of a level, with the loading screen.
local function leave(id, level)
    P.stay_in(P.level())
    P.check(P.stand_on("ENDLEV", id), "the way out %d takes him", id)
    arrive(level)
end
L.leave = leave
-- Through the parts between the levels.
local function walk(...)
    for _, to in ipairs { ... } do
        P.cross(to)
        P.settle(600)
    end
    if P.level() ~= "DESRTSWM" and P.level() ~= "CITY3" then P.surface() end  -- those begin under water
    begun("walked in")
end

-- SPORT ------------------------------------------------------------------------------------------------------------

function L.SPORT1(options)
    field(6)
    save_and_load()
    field(1)
    if options.all then
        clear(options)
        babes(1, 9)
    end
    leave(2, "SPORT2")
end

function L.SPORT2(options)
    field(5)
    field(6)
    save_and_load()
    field(7)
    field(8)
    field(1)
    if options.all then
        clear(options, { enemies = { [63] = true, [125] = true, [300] = true } })  -- their flags are never set
        babes(2, 3, 4)
    end
    leave(3, "SPORT3")
end

function L.SPORT3(options)
    field(5)
    field(50)
    field(51)
    save_and_load()
    if options.all then
        clear(options, { skip = { [227] = true }, enemies = { [227] = true, [306] = true, [296] = true, [297] = true } })
        babes(5, 6)
    end
    B.zbody(227, "SPORT3")
    if options.all then clear(options, { enemies = { [306] = true } }) end
    walk("SP3TOSWP")
    L.SP3TOSWP()
end
-- Behind the swamp a bridge comes down for whoever stands before it, and a capsule takes him into the desert.
function L.SP3TOSWP()
    P.stay_in("SP3TOSWP")
    local before = P.tagged("TDRAWBR", 1)[1]
    P.go(before.x, before.y - 60, before.z)
    local bridge = P.actor("DRAWBR")
    P.expect(300, "the bridge comes down", function() return bridge and host.get(bridge, "rot_z") >= 600 end)
    local x, y, z = P.pos(P.actor("EPOD"))
    local top = P.floor(x, y - 2000, z, 3000)
    P.go(x, top and top - 60 or y - 700, z)
    P.expect(60, "the capsule takes him", function() return P.game("controls_locked") ~= 0 end)
    arrive("DESERT1")
end

-- DESERT -----------------------------------------------------------------------------------------------------------

function L.DESERT1(options)
    for _, id in ipairs { 1, 2, 8, 9 } do press(id) end
    save_and_load()
    walk("DES2ANT2", "DESRTANT")
    L.DESRTANT(options)
    walk("DES2ANT1", "DESERT1")
    walk("DES2SWM1", "DESRTSWM")
    L.DESRTSWM(options)
    walk("DES2SWM3", "DESERT1")
    if options.all then
        clear(options, { skip = { [538] = true }, enemies = { [538] = true } })
        babes(10, 11, 12, 13, 14, 15)
    end
    B.sheik(538, "DESERT1")
    walk("DES2CIT")
    L.DES2CIT(options)
end
function L.DESRTANT(options)
    press(3)
    save_and_load()
    if options.all then
        clear(options)
        babes(16)
    end
end
function L.DESRTSWM(options)
    press(4)
    save_and_load()
    if options.all then
        clear(options)
        babes(7, 17)
    end
end
-- The whirlwind on the roof carries him into the city.
function L.DES2CIT()
    P.stay_in("DES2CIT")
    for _, floor in ipairs(P.tagged("VORTEXP", 77)) do
        P.go(floor.x, floor.y - 100, floor.z)
        if P.wait_for(60, function() return P.game("controls_locked") ~= 0 end) then break end
    end
    P.check(P.game("controls_locked") ~= 0, "the whirlwind takes him")
    arrive("CITY1")
end

-- CITY -------------------------------------------------------------------------------------------------------------

function L.CITY1(options)
    field(50)
    for _, id in ipairs { 5, 1, 2 } do press(id) end
    save_and_load()
    if options.all then
        clear(options, { enemies = { [149] = true } })
        babes(18, 19, 20, 21)
    end
    leave(16, "SPIRE1")
end
function L.SPIRE1(options)
    save_and_load()
    if options.all then
        clear(options, { enemies = { [45] = true, [46] = true } })
        babes(22, 23, 24, 25, 26, 27, 28, 29)
    end
    walk("SPR2FRT", "FORT1")
end
function L.CITY3(options)
    press(33)
    save_and_load()
    if options.all then clear(options) end
    walk("SEW2SPIR", "FORT1")
end

-- FORT -------------------------------------------------------------------------------------------------------------

function L.FORT1(options)
    if options.all then
        clear(options)
        babes(8)
    end
    save_and_load()
    walk("FRT2LCV", "FORT7")
end
-- The great cannon lies here; only it hurts the giant in FORT8.
function L.FORT1_again(options)
    if options.all then
        P.check(P.touch(P.meet(102, "FORT1"), 60, function() return host.weapon() == L.CANNON end), "he has the cannon")
    end
    walk("FRT2RCV", "FORT8")
end
function L.FORT1_last(options)
    if options.all then
        for babe = 1, 35 do babes(babe) end
        local door = P.meet(175, "FORT1", 300)
        P.check(door, "the door of the babes is there")
        local x, y, z = P.pos(door)
        local sx, sy, sz = P.stand_near(x, y - 500, z, { 2000, 1500, 3000, 1000 })
        P.go(sx, sy, sz, P.yaw_to(x, z))
        P.expect(900, "the door of the babes opens for him", function() return P.game("controls_locked") ~= 0 end)
        P.check(P.settle(3000), "he comes out again")
        P.check(P.game("blasto_nude") ~= 0, "as one sees")
    end
    walk("FRT2THN", "FORT5")
end
function L.FORT7(options)
    for _, id in ipairs { 2, 3, 16 } do press(id) end
    save_and_load()
    if options.all then
        clear(options)
        babes(30, 31, 32)
    end
    walk("CIT2SEWR", "CITY3")
end
L.CANNON = 8
function L.giant()
    local giant = P.meet(244, "FORT8")
    P.check(giant, "the giant is there")
    P.wait(60)
    local health = host.get(giant, "health")
    P.kill(giant, { limit = 300 })
    P.check(host.get(giant, "health") == health, "the pistol does not hurt him")
    for _ = 1, 5 do
        if P.alive(giant) then P.kill(giant, { limit = 200, button = P.CIRCLE, distances = { 3000, 2500, 3500 } }) end
    end
    P.check(not P.alive(giant), "the giant is dead, shots left %d", select(2, host.weapon()))
    P.wait_for(300, function() return not host.exists(giant) end)
    P.settle(600)
end
function L.FORT8(options)
    if options.all and host.weapon() == L.CANNON then L.giant() end
    for _, id in ipairs { 1, 12 } do press(id) end
    save_and_load()
    if options.all then
        clear(options, { enemies = { [244] = true } })
        babes(33, 34, 35)
    end
    leave(82, "FORT1")
end
function L.FORT5(options)
    save_and_load()
    B.finale()
end

return L
