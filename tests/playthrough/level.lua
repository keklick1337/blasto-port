-- bl_playthrough level.lua LEVEL [all]: one level from its beginning to its end.
local P = require("pilot")
local L = require("levels")
host.begin(arg[1], 0)
L.arrive(arg[1])
L[arg[1]] { all = arg[2] == "all" }
P.log("done, " .. P.checks .. " checks, lives " .. P.game("lives"))
