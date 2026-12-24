-- Script CNVSND (OBJ) of the item COMMON in BUZZ.
-- The sound of a conveyor belt, by its name: an invisible marker (TRIGOBJ) in FORT1 with a loop sound.

-- Turns the marker into a thing that neither moves nor collides and starts its loop sound.
script("CNVSND", "OBJ", function(self, s)
    self.collision_mask = 0
    self.no_object_collision = 1
    self.drag_x = 0
    self.drag_y = 0
    self.drag_z = 0
    self.gravity = 0
    -- unknown_128: nothing in the game sets it; most likely a switch of the makers that showed such markers.
    if game.unknown_128 ~= 0 then
        self.collision_kind = 32 -- counts as a pickup
    else
        self.hidden = 1
    end
    self:start_loop_sound("am01", 18, 2112) -- 2112: number of the sound at this actor
    -- The original has no end here and runs on into the next script, loopv, which is made for groups. This marker is no
    -- group, so that code has no members of its own to work on.
    return s:jump(at("loopv"))
end)
