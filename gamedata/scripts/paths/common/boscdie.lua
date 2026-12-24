-- Script BOSCDIE (OBJ) of the item COMMON in PATHS.
-- Bosc in the last scene of the game (FORT5). ROBOTH starts it when the robot's head is destroyed. This is only the
-- starter: it stops Blasto and loads the scene BOSCDM.
script("BOSCDIE", "OBJ", function(self, s)
    local player
    self:replace_sense_flags(65536) -- 0x10000: only runs his animation
    game.debug_print("start ", "section BOSCDIE", " see blasto")
    self.object_a = game.player
    game.controls_locked = 1
    player = s:with(self.object_a)
    player:set_anim(0)
    player = s:end_with()
    self.object_a.move_speed = 0
    if s:is_script_loaded("BOSCDM") == 0 then
        s:load_module_item("PATHS", "BOSCDM", 1)
    end
    self:spawn("BOSCDM")
end)
