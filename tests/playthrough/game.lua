-- bl_playthrough game.lua [all]: the whole game from its first level to the last scene, in one run.
-- all: every enemy that can be beaten, every switch, all 35 babes and with them the other ending.
local P = require("pilot")
local L = require("levels")
local options = { all = arg[1] == "all" }

local function in_level(level)
    P.check(P.level() == level, "the game is in %s", level)
end
local function door(index)  -- where a door of FORT1 stands, or nil when it is gone
    local actor = P.meet(index, "FORT1", 60)
    P.wait(5)
    return actor and host.exists(actor) and string.format("%d %d %d", P.pos(actor))
end

host.begin("SPORT1", 0)
L.arrive("SPORT1")
for _, level in ipairs { "SPORT1", "SPORT2", "SPORT3", "DESERT1", "CITY1", "SPIRE1" } do
    in_level(level)
    L[level](options)
end

in_level("FORT1")
P.check(door(185), "the door 12 of the fortress is shut")
P.check(door(391), "the door 33 of the fortress is shut")
L.FORT1(options)
in_level("FORT7")
L.FORT7(options)
in_level("CITY3")
L.CITY3(options)

in_level("FORT1")
P.check(not door(391), "the door 33 of the fortress is open")
L.FORT1_again(options)
in_level("FORT8")
L.FORT8(options)

in_level("FORT1")
P.check(not door(185), "the door 12 of the fortress is open")
L.FORT1_last(options)
in_level("FORT5")
P.check((P.game("blasto_nude") ~= 0) == options.all, "the ending is the %s one", options.all and "other" or "normal")
L.FORT5(options)
P.check(host.finished() == P.WON, "the game is won")
P.log("won, " .. P.checks .. " checks, lives " .. P.game("lives") .. ", continues " .. P.game("continues"))
