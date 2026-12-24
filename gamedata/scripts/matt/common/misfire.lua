-- Script misfire (OBJ) of the item COMMON in MATT.
-- A shot that comes to nothing. The game starts it on the new shot in place of the shot's own script: when a gun that
-- does not work in water is fired there (s[-1] = 1), or when the gun of an enemy fails (s[-1] = 0).
script("misfire", "OBJ", function(self, s)
    local _
    s:reserve(1)
    if s[-1] ~= 0 then
        -- Under water: bubbles, and their sound at the player. object_a is used for the player meanwhile and put back.
        local saved_object_a = self.object_a
        game.create_emitter(0, self.pos_x, self.pos_y, self.pos_z, 8, 0)
        self.object_a = game.player
        s:hold(saved_object_a)
        local player = s:with(self.object_a)
        player:spawn_sibling("RANDBUB")
        _ = s:end_with()
        self.object_a = s:take()
    end
    self:remove_self_with_respawn(-1)
end)
