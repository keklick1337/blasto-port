-- Script TFIREBL (TAGGED) of the item COMMON in MATT.
-- A place in a wall or floor that throws fireballs while the player is nearer than 3200, one every 4 to 8 seconds.
-- vector_a: its middle. vector_c: its normal. vector_b: velocity of the fireball. script_int_c: 5 = quick, 6 = half as
-- quick. object_a: the fireball.
script("TFIREBL", "TAGGED", function(self, s)
    local found
    self.active = 0
    self:on_event(part.on_message_received, event.message_received, 1)
    self:claim_texture("FIREBALL")
    self:claim_texture("FIREGLOW")
    -- The part of the level may not be there yet.
    while true do
        found, self.vector_c_x, self.vector_c_y, self.vector_c_z = self:get_part_polygon_normal(0, 0)
        if found ~= 0 then
            break
        end
        s:wait(10)
    end
    while true do
        found, self.vector_a_x, self.vector_a_y, self.vector_a_z = self:get_part_center(0)
        if found ~= 0 then
            break
        end
        s:wait(10)
    end
    while true do
        if 10240000 >= game.distance_squared_to_player(self.vector_a_x, self.vector_a_y, self.vector_a_z) then
            self.script_int_c = 5 + game.random(2)
            self.vector_b_x = self.vector_c_x
            self.vector_b_y = self.vector_c_y
            self.vector_b_z = self.vector_c_z
            -- The normal has the length 4096: speed 128 or 64.
            self.vector_b_x = sar(self.vector_b_x, self.script_int_c)
            self.vector_b_y = sar(self.vector_b_y, self.script_int_c)
            self.vector_b_z = sar(self.vector_b_z, self.script_int_c)
            -- Up to 20 aside on each axis.
            local error_x = i32(game.random(40) - 20)
            self.vector_b_x = self.vector_b_x + error_x
            local error_y = i32(game.random(40) - 20)
            self.vector_b_y = self.vector_b_y + error_y
            local error_z = i32(game.random(40) - 20)
            self.vector_b_z = self.vector_b_z + error_z
            -- Shot 16; the second byte is its charge, 1 for the slow one.
            self.object_a = game.fire_shot(i32(i32(self.script_int_c - 5) << 8) | 16, self.vector_b_x, self.vector_b_y, self.vector_b_z)
            self.object_a.pos_x = self.vector_a_x
            self.object_a.pos_y = self.vector_a_y
            self.object_a.pos_z = self.vector_a_z
            self.object_a.gravity = 2
            s:wait(120 + game.random(120))
        else
            s:wait(10)
        end
    end
end)

-- Something touched, shot or woke it: takes all messages and does nothing about them. Many other surfaces use this
-- part. s[-1]: kind of the message.
function part.on_message_received(self, s)
    local got_message
    s:reserve(1)
    repeat
        got_message, s[-1] = s:receive_message()
    until got_message == 0
end
