-- Script VORTEXP (TAGGED) of the item COMMON in PATHS.
-- The place of the whirlwind on the roof of DES2CIT, unseen polygons of the level: who runs into them starts the scene
-- VORTEXO, which carries him into the city.
script("VORTEXP", "TAGGED", function(self, s)
    self:on_event(part.on_message_received, event.message_received)
end)

-- Something touched it. script_int_a: kind of the message, 3 = as a wall; script_int_b: the part.
function part.on_message_received(self, s)
    local _
    -- s[-2], s[-1]: x and z of the player at the moment of the touch.
    s:reserve(2)
    repeat
        local received
        received, self.script_int_a, self.script_int_b = s:receive_message()
        if received == 0 then
            self:on_event(part.on_message_received, event.message_received)
            return
        end
    until self.script_int_a == 3
    self.object_a = game.player
    s[-2] = self.object_a.pos_x
    s[-1] = self.object_a.pos_z
    -- Only once: further touches are thrown away.
    self:on_event("mesnull", event.message_received, 1)
    game.debug_print("vortex hit", "wait floor")
    -- In the air he falls straight down before the scene begins.
    while self.object_a.ground_triangle == 0 do
        s:wait(1)
        self.object_a = game.player
        self.object_a.pos_x = s[-2]
        self.object_a.pos_z = s[-1]
    end
    game.controls_locked = 1
    local player = s:with(self.object_a)
    player:spawn_actor("", "VORTEXO")
    _ = s:end_with()
    game.debug_print("vortex hit", "hit floor")
end
