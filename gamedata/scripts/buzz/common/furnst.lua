-- Script FURNST (OBJ) of the item COMMON in BUZZ.
-- The sound of a furnace, by its name: an invisible marker (TRIGOBJ) in FORT1. There are twelve of them; the group
-- script loopv lets only three near ones sound.

-- Makes the marker a thing without collision, notes its sound for the group and joins it.
script("FURNST", "OBJ", function(self, s)
    self.collision_mask = 0
    self.no_object_collision = 1
    self.drag_x = 0
    self.drag_y = 0
    self.drag_z = 0
    self.gravity = 0
    if game.unknown_128 ~= 0 then -- never set; most likely a switch of the makers to show the markers
        self.collision_kind = 32
    else
        self.hidden = 1
    end
    -- What loopv plays here: bank, sound, number of the loop at this actor.
    self.script_int_e = 875589221 -- the four letters "en04"
    self.script_int_f = 45
    self.script_int_g = 2112
    self:join_group("FURNST", 0, "loopv")
    -- SLINKO wants bank, sound and number as its values, but nobody gives them here: it finds only zeros, no sound.
    return s:jump(at("SLINKO"))
end)
