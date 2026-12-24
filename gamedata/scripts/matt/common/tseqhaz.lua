-- Script TSEQHAZ (TAGGED) of the item COMMON in MATT.
-- A flame jet that goes on and off in a pattern while the player is nearer than 3200. The pattern is a number of the
-- level (the one with the index id): 16 bits, one after the other for 16 frames each, 1 = on. vector_a: its middle.
-- vector_b: velocity of the flames. vector_c_x: frame in which the player came near, 0 = he is far. script_int_a: the
-- pattern. script_int_b: flames left. script_int_c: counter. script_int_d: the shot, with the number of its stream of
-- flames in the upper byte, -1 = off. object_a: the newest flame.
script("TSEQHAZ", "TAGGED", function(self, s)
    local found
    self.active = 0
    -- Takes the messages and does nothing about them.
    self:on_event(at("SPITTER", "on_message_received"), event.message_received, 1)
    self.vector_c_x = 0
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
    -- All jets begin at a multiple of 16 frames.
    s:wait(16 - (game.game_time & 15))
    return s:jump(part.burn_in_pattern)
end)

-- Burns by the pattern. The jet TSEQHZL goes on here too.
function part.burn_in_pattern(self, s)
    local found, _
    self.script_int_d = -1
    while true do
        _, self.vector_a_x, self.vector_a_y, self.vector_a_z = self:get_part_center(0)
        if 10240000 >= game.distance_squared_to_player(self.vector_a_x, self.vector_a_y, self.vector_a_z) then
            if self.vector_c_x == 0 then
                self.vector_c_x = game.frame
            end
            self.script_int_a = game.get_level_value(self.id)
            -- Burns at once for 10 frames when he comes near, whatever the pattern says.
            if i32(game.frame - self.vector_c_x) <= 10 or sar(self.script_int_a, idiv(game.game_time, 16) & 15) & 1 ~= 0 then
                -- The noise of the flames: "bl01" as a number, sound 15, our number 666 for it. It starts only when it
                -- does not play.
                self:spawn("SLINKT", 825257058, 15, 666)
                -- A new stream each time it goes on. 12: flames of an enemy.
                if self.script_int_d == -1 then
                    self.script_int_d = i32(game.allocate_shot_id() << 24) | 12
                end
                -- Four flames, 2 frames apart.
                self.script_int_b = 4
                while true do
                    local flames_left = self.script_int_b
                    self.script_int_b = self.script_int_b - 1
                    if flames_left == 0 then
                        break
                    end
                    found, self.vector_a_x, self.vector_a_y, self.vector_a_z = self:get_part_center(0)
                    if found ~= 0 then
                        self.object_a = game.fire_shot(self.script_int_d, self.vector_b_x, self.vector_b_y, self.vector_b_z)
                        self.object_a.pos_x = self.vector_a_x
                        self.object_a.pos_y = self.vector_a_y
                        self.object_a.pos_z = self.vector_a_z
                        -- Only the second flame of the four has a size and tests the walls; the others are 1 and only
                        -- fly along (see flames).
                        if self.script_int_b ~= 2 then
                            self.object_a.script_short_c = 1
                        end
                    end
                    self.script_int_c = 1
                    -- Runs once.
                    while true do
                        local pauses_left = self.script_int_c
                        self.script_int_c = self.script_int_c - 1
                        if pauses_left == 0 then
                            break
                        end
                        self:move_attached_sound(666, self.vector_a_x, self.vector_a_y, self.vector_a_z)
                        s:wait(2)
                    end
                end
            else
                -- The pattern says off.
                self.script_int_d = -1
                self:stop_script("slinkt")
                self:stop_attached_sound(666)
                s:wait(16)
            end
        else
            -- He is far away.
            self:stop_script("slinkt")
            self:stop_attached_sound(666)
            self.vector_c_x = 0
            s:wait(32)
        end
    end
end
