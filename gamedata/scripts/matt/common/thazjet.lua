-- Script THAZJET (TAGGED) of the item COMMON in MATT.
-- A flame jet in FORT5 that burns as long as the player is nearer than 3200.
-- vector_a: its middle. vector_b: velocity of the flames. script_int_d: the shot, with the number of its stream of
-- flames in the upper byte, -1 = off. script_int_c: counter. object_a: the newest flame.
script("THAZJET", "TAGGED", function(self, s)
    local found, _
    self.active = 0
    -- Takes the messages and does nothing about them.
    self:on_event(at("SPITTER", "on_message_received"), event.message_received, 1)
    -- The part of the level may not be there yet.
    while true do
        found, self.vector_b_x, self.vector_b_y, self.vector_b_z = self:get_part_polygon_normal(0, 0)
        if found ~= 0 then
            break
        end
        s:wait(30)
    end
    -- The normal has the length 4096: speed 32.
    self.vector_b_x = sar(self.vector_b_x, 7)
    self.vector_b_y = sar(self.vector_b_y, 7)
    self.vector_b_z = sar(self.vector_b_z, 7)
    _, self.vector_a_x, self.vector_a_y, self.vector_a_z = self:get_part_center(0)
    self.script_int_d = -1
    while true do
        if 10240000 >= game.distance_squared_to_player(self.vector_a_x, self.vector_a_y, self.vector_a_z) then
            -- A new stream each time it goes on. 12: flames of an enemy.
            if self.script_int_d == -1 then
                self.script_int_d = i32(game.allocate_shot_id() << 24) | 12
            end
            -- The noise of the flames: "bl01" as a number, sound 15, our number 666 for it. It starts only when it does
            -- not play.
            self:spawn("SLINKT", 825257058, 15, 666)
            found, self.vector_a_x, self.vector_a_y, self.vector_a_z = self:get_part_center(0)
            if found ~= 0 then
                self.object_a = game.fire_shot(self.script_int_d, self.vector_b_x, self.vector_b_y, self.vector_b_z)
                self.object_a.pos_x = self.vector_a_x
                self.object_a.pos_y = self.vector_a_y
                self.object_a.pos_z = self.vector_a_z
            end
            self.script_int_c = 4
            -- 8 frames until the next flame; the sound stays at the jet, which may move.
            while true do
                local pauses_left = self.script_int_c
                self.script_int_c = self.script_int_c - 1
                if pauses_left == 0 then
                    break
                end
                self:move_attached_sound(666, self.vector_a_x, self.vector_a_y, self.vector_a_z)
                s:wait(2)
            end
        else
            -- He is far away: off.
            self.script_int_d = -1
            self:stop_script("slinkt")
            self:stop_attached_sound(666)
            s:wait(32)
        end
    end
end)
