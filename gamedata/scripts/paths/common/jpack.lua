-- Script jpack (OBJ) of the item COMMON in PATHS.
-- A rest of an earlier jetpack: its command does nothing in the finished game, and no script starts it.
script("jpack", "OBJ", function(self, s)
    s:set_script_name("jetpack")
    game.no_operation_109(1)
    game.no_operation_109(0)
end)
