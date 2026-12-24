-- bl_playthrough extras.lua NAME...: what lies beside the way through the game.
local P = require("pilot")
local L = require("levels")
local X = {}

local function start(level, at)
    host.begin(level, at or 0)
    L.arrive(level)
end

-- The hidden ways: whoever leaves no enemy in SPORT1 gets a continue and may see the pear in the lava of SPORT2 dance to
-- the end; that raises the way into DESRTANT, and the wizard's spell on babe 16 there, for whoever only
-- looks on, the one into FORT1 for half a minute.
function X.secrets()
    start("SPORT1")
    local continues = P.game("continues")
    L.SPORT1 { all = true }
    P.check(P.game("continues") == continues + 1, "a continue for a level without enemies")
    P.check(P.meet(188, "SPORT2"), "the pear in the lava is there")
    P.expect(1500, "the hidden way is open", function() return P.switched(177) end)
    P.settle(300)
    L.leave(9, "DESRTANT")
    P.check(not P.switched(177), "the second hidden way is shut")
    local babe = P.meet(13, "DESRTANT", 300)
    P.check(babe, "the babe and her two ants are there")
    P.expect(2000, "the second hidden way is open", function()
        if host.exists(babe) then
            local x, y, z = P.pos(babe)
            P.put(x + 5000, y - 3000, z)  -- farther than anybody sees
        end
        return P.switched(177)
    end)
    P.settle(300)
    L.leave(146, "FORT1")
end

-- FORT1: once Evil Blasto is dead the doors of the hall lead back into every level.
function X.hub()
    start("FORT1")
    local doors = {}
    for _, p in ipairs(P.tagged("HUBDOOR")) do doors[p.id] = doors[p.id] or p end
    local function through(id)
        local p = doors[id]
        local nx, nz = p.nx / 4096, p.nz / 4096
        for _, side in ipairs { -700, 700 } do
            P.go(p.x + nx * side, p.y, p.z + nz * side, P.yaw_to(p.x, p.z))
            P.turn(P.yaw_to(p.x, p.z))
            if P.wait_for(60, function() return P.game("next_level") ~= P.STAY end, P.UP) then return true end
        end
        return false
    end
    P.check(not through(0), "the doors of the hall are shut at first")
    local evil = P.meet(233, "FORT1")
    P.check(evil, "Evil Blasto is there")
    local ex, ey, ez = P.pos(evil)
    local before = host.get(evil, "rot_y") * math.pi / 2048  -- he has to see him
    P.go(ex + 1500 * math.sin(before), ey - 300, ez + 1500 * math.cos(before))
    P.expect(1500, "he is ready to fight", function() return P.alive(evil) and P.free() end)
    P.kill(evil, { limit = 9000 })
    P.expect(1500, "Evil Blasto is dead", function() return (host.shared("666DEAD", 0) or 0) ~= 0 end)
    P.settle(900)
    P.wait(60)
    local state = host.save()
    local count = 0
    for id in pairs(doors) do
        host.load(state)
        P.check(through(id) and P.game("next_level") == id, "a door of the hall leads to level %d", id)
        P.expect(1500, "he is there", function() return P.game("level_id") == id and P.loaded(P.level()) end)
        P.check(P.settle(1500), "he can be played in %s", P.level())
        count = count + 1
    end
    P.check(count == 11, "the hall has %d doors", count)
end

-- The great cannon of FORT1 is the only thing that hurts the giant in FORT8.
function X.giant()
    start("FORT1")
    L.FORT1_again { all = true }
    L.giant()
end

-- Dying: he comes back where he was safe, with one life less; the last one costs a continue; then the game is over.
function X.game_over()
    start("SPORT1")
    P.immortal = false
    local field = P.tagged("FRCFLD", 6)[1]
    local function die()
        P.expect(1500, "he can be played", P.free)
        local lives = P.game("lives")
        host.set(P.me(), "health", 1)
        P.go(field.x - 700, field.y - 300, field.z)
        P.turn(P.yaw_to(field.x, field.z))
        P.expect(300, "he runs into the force field and dies", function() return P.game("lives") < lives end, P.UP)
        return P.game("lives")
    end
    for left = 4, 0, -1 do P.check(die() == left, "%d lives are left", left) end
    for continue = 2, 0, -1 do
        P.check(die() == -1, "the last life is gone")
        P.expect(300, "the program asks if he goes on", function() return P.game("paused") ~= 0 end)
        host.tick(0, 0, 0, P.CONTINUE)
        P.wait(2)
        P.check(P.game("continues") == continue and P.game("lives") > 0, "he goes on, continues left %d", continue)
        while P.game("lives") > 0 do die() end
    end
    P.check(die() == -1, "the last life is gone")
    P.expect(1500, "the game is over", function() return host.finished() == P.TITLE end)
end

-- He breathes out under water and comes back.
function X.drown()
    start("DESRTSWM")
    P.immortal = false
    local lives = P.game("lives")
    for _, p in ipairs(host.floors("DESRTSWM")) do
        if host.water(p.x, p.z) < p.y - 3000 then
            P.go(p.x, p.y - 1200, p.z)
            break
        end
    end
    P.check(P.game("movement_mode") == P.UNDER_WATER, "he is under water")
    P.expect(6000, "he drowns", function() return P.game("lives") < lives end)
    P.check(P.settle(900), "he can be played again")
end

-- Start stops everything, Select shows the map.
function X.pause()
    start("SPORT1")
    P.tick(P.START)
    P.wait(3)
    P.check(P.game("paused") ~= 0, "the game is stopped")
    local x, y, z = P.pos()
    P.wait(30, P.UP)
    P.check(x == P.pos() and P.game("paused") ~= 0, "nothing moves")
    P.tick(P.START)
    P.wait(3)
    P.check(P.game("paused") == 0, "the game goes on")
    P.tick(P.MAP)
    P.expect(5, "the map is shown", function() return P.game("map_level") ~= 0 end)
    P.expect(30, "the map is closed", function() return P.game("map_level") == 0 and P.game("paused") == 0 end)
end

local wanted = #arg > 0 and arg or { "secrets", "hub", "giant", "game_over", "drown", "pause" }
for _, name in ipairs(wanted) do
    P.immortal = true
    X[name]()
    P.log(name .. " done")
end
