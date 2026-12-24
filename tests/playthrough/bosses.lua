-- The fights that need more than "stand somewhere and shoot".
local P = require("pilot")
local B = {}

-- He stands in the air at a place of his choice, looks at a point and fires.
local function hover(x, y, z, tx, tz, buttons)
    P.put(x, y, z, P.yaw_to(tx, tz))
    P.turn(P.yaw_to(tx, tz))
    P.tick(buttons)
end
B.hover = hover

-- SPORT3: the two hearts are only hit from the side they sit on.
function B.zbody(index, level)
    local body = P.meet(index, level, 200)
    P.check(body, "the boss of the swamp is there")
    P.expect(400, "his hearts beat", function() return host.get(body, "object_b") ~= 0 and host.get(body, "object_c") ~= 0 end)
    for _, side in ipairs { { "object_b", 1024 }, { "object_c", 3072 } } do
        local started = host.ticks()
        while host.exists(body) and host.get(body, side[1]) ~= 0 and host.ticks() - started < 3000 do
            local heart = host.get(body, side[1])
            local x, y, z = P.pos(heart)
            local bx, _, bz = P.pos(body)
            local yaw = (host.get(body, "rot_y") + side[2]) * math.pi / 2048
            hover(bx + 2600 * math.sin(yaw), y + 200, bz + 2600 * math.cos(yaw), x, z, host.ticks() % 6 < 3 and P.FIRE or 0)
        end
        P.check(not host.exists(body) or host.get(body, side[1]) == 0, "%s is destroyed after %d ticks", side[1],
            host.ticks() - started)
    end
    P.expect(600, "the way over the swamp is open", function() return host.shared("SPHINCT", 0) end)
    P.expect(900, "the boss is gone", function() return not host.exists(body) end)
end

-- Shoots at whatever carries one of the names until `done` holds.
function B.shoot(names, limit, done, options)
    options = options or {}
    local started = host.ticks()
    while not done() and host.ticks() - started < limit do
        local target
        for _, name in ipairs(names) do
            for _, a in ipairs(P.actors(name)) do
                if P.alive(a) and host.get(a, "hidden") == 0 then target = target or a end
            end
        end
        if target and P.free() then
            P.kill(target, { limit = options.stay or 120, charged = true, distances = options.distances })
        else
            P.tick()
        end
    end
    P.check(done(), "%s is beaten after %d ticks", names[1], host.ticks() - started)
end

-- DESERT1: the sheik on his chicken comes after a scene; his death opens the door ARABDOR.
function B.sheik(index, level)
    P.check(P.meet(index, level, 200), "the sheik is there")
    P.expect(400, "his scene begins", function() return P.game("controls_locked") ~= 0 end)
    P.expect(3000, "the fight begins", function() return host.shared("ARABGO", 0) and P.free() end)
    B.shoot({ "ARABKFC" }, 6000, function() return host.shared("ARABDOR", 0) ~= nil end)
end

-- FORT5: the last fight. Two robots, then the head alone in a second hall until it crashes at the end of the path there;
-- the last scene begins when he stands still on the safe floor. finished() is then P.WON.
function B.finale()
    local at = P.loaded("FORT5")
    P.go(-at.x, -60 - at.y, 2000 - at.z)
    P.turn(0)
    P.expect(300, "the scene before the last fight begins", function() return P.game("controls_locked") ~= 0 end, P.UP)
    P.expect(2000, "the last fight begins", function() return P.free() and P.actor("ROBOTB") end)
    B.shoot({ "ROBOTB" }, 9000, function() return P.actor("ROBOTH") end, { distances = { 3000, 2400, 3600, 1800 } })
    P.settle(1500)
    B.shoot({ "ROBOTH" }, 9000, function() return P.actor("ROBOTH") == nil or host.shared("SAFPATH", 0) ~= nil end,
        { distances = { 3000, 2400, 3600, 1800 } })
    P.expect(600, "the safe floor waits for him", function() return #P.tagged("SAFPATH", 0) > 0 end)
    for _, floor in ipairs(P.tagged("SAFPATH", 0)) do
        P.put(floor.x, floor.y - 60, floor.z)
        if P.wait_for(40, function() return P.game("controls_locked") ~= 0 end) then break end
    end
    P.check(P.game("controls_locked") ~= 0, "he stands on the safe floor and the last scene begins")
    P.expect(6000, "the game is won", function() return host.finished() == P.WON end)
end

return B
