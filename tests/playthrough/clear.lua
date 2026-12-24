-- Plays a level bare: every switch is used, every enemy shot, every babe set free, every item taken, until a round
-- over the whole level brings nothing new.
local P = require("pilot")
local C = {}

C.ENEMY, C.BABE, C.ITEM = 1, 2, 3

-- Is it still to be done? Things that wait for a flag of the level come when the flag is set.
local function open(p)
    local flag = p.p[11]
    return p.gone == 0 and p.model ~= "" and (flag == 0 or host.level_flag(flag) ~= 0)
end
local function gone(level, index)
    return function() return P.loaded(level) == nil or host.placement(index, level).gone == 1 end
end

-- After whatever happened to him he stands in the level again; else the last state is taken back.
local function sane(run, what)
    if P.settle(900) and P.level() == run.level and P.loaded(run.level) and P.game("next_level") == P.STAY then
        run.safe = host.save()
        return true
    end
    run.lost[#run.lost + 1] = string.format("%s: next %d, locked %d, paused %d, health %d", what, P.game("next_level"),
        P.game("controls_locked"), P.game("paused"), P.my("health"))
    P.say("taken back after " .. run.lost[#run.lost])
    host.load(run.safe)
    return false
end

local function enemy(run, p)
    local a = P.meet(p.index, run.level)
    if not a then return P.say("not there", p.index, p.model) end
    local health = host.get(a, "health")
    local dead = P.kill(a, { limit = math.max(700, health), charged = run.tries[p.index] % 2 == 0,
        at = p.model == "TURRET" and p or nil })
    P.wait_for(150, function() return not host.exists(a) end)  -- whoever leaves too early finds him alive again
    P.wait(20)
    -- What only went out of his reach is there again the next time.
    if sane(run, p.model .. " " .. p.index) and dead and gone(run.level, p.index)() then
        P.say("killed", p.index, p.model, health)
        return true
    end
end
local function babe(run, p)
    local a = P.meet(p.index, run.level)
    if not a then return end
    P.wait(10)
    local saved = function() return host.babe_state(p.babe) == 1 end
    if p.model:find("^CAGE") then  -- the cage falls apart when its switch is on, and she gets out of it
        P.wait(100)
        a = P.actor("BABE")
        if not a then return sane(run, "babe " .. p.babe) and saved() end
    end
    if not saved() and host.exists(a) then P.run_into(a, 60, saved) end
    if not saved() and host.exists(a) then P.touch(a, 30, saved) end
    P.wait(3)
    return sane(run, "babe " .. p.babe) and saved()
end
local function item(run, p)
    local a = P.meet(p.index, run.level)
    if not a then return end
    local taken = function() return not host.exists(a) or gone(run.level, p.index)() end  -- some come back later
    P.touch(a, 40, taken)
    P.wait(3)
    if sane(run, p.model .. " " .. p.index) and taken() then
        run.taken[p.index] = true
        return true
    end
end

-- options: skip = { [index of a placement] = true }, objects = true: also what scripts make of plain objects,
-- rounds, only = { kinds }. Gives what is left.
function C.clear(options)
    options = options or {}
    local run = { level = P.level(), lost = {}, tries = {}, taken = {}, safe = host.save() }
    local skip = options.skip or {}
    local switches = {}
    for _, polygon in ipairs(host.tagged(run.level)) do
        local tag = polygon.tag
        if (tag == "BUTTON" or tag == "BUTTONB" or tag == "XENSWCH") and not (options.no_switch or {})[polygon.id] then
            switches[polygon.id] = tag
        end
    end
    local count = #host.placements(run.level)
    for round = 1, options.rounds or 12 do
        local done = 0
        for id, tag in pairs(switches) do
            P.stay_in(run.level)
            if not P.switched(id) and P.press(id, tag) then done = done + 1 end
            P.wait(60)
            sane(run, tag .. " " .. id)
        end
        for i = 0, count - 1 do
            local p = host.placement(i, run.level)
            local tries = run.tries[i] or 0
            local act = p.kind == C.ENEMY and enemy or p.kind == C.BABE and babe
                or (p.kind == C.ITEM or p.model == "MINE" or p.model == "TRIGOBJ" and tries < 2 and not p.script:find("SND")
                    and p.script ~= "WTFLSN") and item
            if act and open(p) and not skip[i] and not run.taken[i] and tries < (options.tries or 10) then
                if P.game("lives") < 3 then host.set(0, "lives", 5) end  -- the end of the lives has its own test
                run.tries[i] = tries + 1
                if act(run, p) then done = done + 1 end
                if not P.loaded(run.level) then sane(run, p.model .. " " .. i) end  -- he went over to a neighbour
            end
        end
        P.say("round", round, done)
        if done == 0 then break end
    end
    local left = { enemies = {}, babes = {}, items = {}, switches = {}, lost = run.lost }
    for id in pairs(switches) do
        if not P.switched(id) then left.switches[#left.switches + 1] = id end
    end
    for i = 0, count - 1 do
        local p = host.placement(i, run.level)
        local list = p.kind == C.ENEMY and left.enemies or p.kind == C.BABE and left.babes or p.kind == C.ITEM and left.items
        if list and p.gone == 0 and p.model ~= "" and not run.taken[i] and not (p.kind == C.BABE and host.babe_state(p.babe) == 1) then
            list[#list + 1] = string.format("%d:%s@%d%s", i, p.model, p.p[11], open(p) and "!" .. (run.tries[i] or 0) or "")
        end
    end
    return left
end

return C
