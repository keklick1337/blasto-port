-- Script SPITTER (TAGGED) of the item COMMON in MATT.
-- An opening in a wall (SPORT2, SPORT3) that spits flying mines at the player: when he comes near it blinks and sounds
-- five times, then four mines come out. It does so once until he has gone far away.
-- vector_a: the middle of the opening. vector_b: velocity of a mine, straight out of the wall. script_int_c: bank of
-- the warning sound. script_int_d: warnings or mines left. object_a: the player, then the new mine.
script("SPITTER", "TAGGED", function(self, s)
    local _
    self:on_event(part.on_message_received, event.message_received, 1)
    self:on_event(part.on_model_loaded, event.model_loaded)
    -- The rest begins when the model of the mine is there.
    self:request_model("MINE", 1)
    self.active = 0
    _, self.vector_a_x, self.vector_a_y, self.vector_a_z = self:get_part_center(0)
    _, self.vector_b_x, self.vector_b_y, self.vector_b_z = self:get_part_polygon_normal(0, 0)
    -- The normal has the length 4096: times 150 / 4096 it is a speed of 150.
    self.vector_b_x = self.vector_b_x * 150
    self.vector_b_y = self.vector_b_y * 150
    self.vector_b_z = self.vector_b_z * 150
    self.vector_b_x = sar(self.vector_b_x, 12)
    self.vector_b_y = sar(self.vector_b_y, 12)
    self.vector_b_z = sar(self.vector_b_z, 12)
end)

-- Watches for the player and spits, for ever.
function part.on_model_loaded(self, s)
    local _
    while true do
        -- Nearer than about 6300.
        if game.distance_squared_to_player(self.vector_a_x, self.vector_a_y, self.vector_a_z) <= 40000000 then
            self.script_int_d = 5
            self.script_int_c = game.get_main_sound_bank()
            -- The warning: a flare for each and a sound of 3 frames, then 7 frames of silence. 1234 is our number for
            -- the sound.
            while true do
                local warnings_left = self.script_int_d
                self.script_int_d = self.script_int_d - 1
                if warnings_left == 0 then
                    break
                end
                game.set_billboard_size(self:create_billboard(5, self.vector_a_x, self.vector_a_y, self.vector_a_z, 0), 60)
                self:start_attached_sound(self.script_int_c, 60, 1234)
                self:move_attached_sound(1234, self.vector_a_x, self.vector_a_y, self.vector_a_z)
                s:wait(3)
                self:stop_attached_sound(1234)
                s:wait(7)
            end
            self.script_int_d = 4
            while true do
                local mines_left = self.script_int_d
                self.script_int_d = self.script_int_d - 1
                if mines_left == 0 then
                    break
                end
                -- The player is the creator of the mine.
                self.object_a = game.player
                local player = s:with(self.object_a)
                local mine = player:spawn_actor("MINE", "spat")
                _ = s:end_with()
                self.object_a = mine
                -- Its number in the row, so that not all bob alike.
                self.object_a.script_short_c = self.script_int_d
                self.object_a.pos_x = self.vector_a_x
                self.object_a.pos_y = self.vector_a_y
                self.object_a.pos_z = self.vector_a_z
                self.object_a.vel_x = self.vector_b_x
                self.object_a.vel_y = self.vector_b_y
                self.object_a.vel_z = self.vector_b_z
                mine = s:with(self.object_a)
                mine:face_velocity()
                _ = s:end_with()
                self.object_a.damage = 400
                game.set_billboard_size(self:create_billboard(5, self.vector_a_x, self.vector_a_y, self.vector_a_z, 0), 60)
                game.play_sound_at("en01", 9, self.vector_a_x, self.vector_a_y, self.vector_a_z)
                s:wait(35)
            end
            -- Waits until he is farther away than about 12600.
            while game.distance_squared_to_player(self.vector_a_x, self.vector_a_y, self.vector_a_z) < 160000000 do
                s:wait(45)
            end
        else
            s:wait(20)
        end
    end
end

-- Something touched, shot or woke it: takes all messages and does nothing about them. The flame jets use this part too.
-- s[-1]: kind of the message.
function part.on_message_received(self, s)
    local got_message
    s:reserve(1)
    repeat
        got_message, s[-1] = s:receive_message()
    until got_message == 0
end
