-- Script TCONVAY (TAGGED) of the item COMMON in DYLAN.
-- A conveyor belt: its texture runs, and it pushes the player in the direction that TCONDIR has set for its id. No
-- level of the disc has one.
script("TCONVAY", "TAGGED", function(self, s)
    self:on_event(part.on_message_received, event.message_received, 1)
    self.active = 0
    -- script_int_c: how far the texture has run, 0 to 2047 (half its width) in 32 ticks.
    while true do
        self:scroll_part_texture(0, "", self.script_int_c, 0, 4096, 4096)
        s:wait(1)
        self.script_int_c = self.script_int_c + 64 & 2047
    end
end)

-- s[-1]: type of the message, 4 = someone is on it; s[-2]: number of the part, not used.
function part.on_message_received(self, s)
    s:reserve(2)
    while true do
        local received
        received, s[-1], s[-2] = s:receive_message()
        if received == 0 then
            break
        end
        if s[-1] == 4 then
            s:call(part.push_player)
        end
    end
end

-- Makes the player faster by 1/128 of the direction (vector_a, length 4096): 32 a tick.
function part.push_player(self, s)
    local direction_exists, _
    direction_exists, self.vector_a_x = self:get_surface_shared_value("CONDIRX", self.id)
    local direction_missing = b2i(direction_exists == 0)
    if direction_missing ~= 0 then
        return s:ret(direction_missing)
    end
    _, self.vector_a_y = self:get_surface_shared_value("CONDIRY", self.id)
    _, self.vector_a_z = self:get_surface_shared_value("CONDIRZ", self.id)
    self.object_a = game.player
    self.object_a.vel_x = self.object_a.vel_x + idiv(self.vector_a_x, 128)
    self.object_a.vel_y = self.object_a.vel_y + idiv(self.vector_a_y, 128)
    local new_speed_z = i32(self.object_a.vel_z + idiv(self.vector_a_z, 128))
    self.object_a.vel_z = new_speed_z
    return s:ret(new_speed_z)
end
