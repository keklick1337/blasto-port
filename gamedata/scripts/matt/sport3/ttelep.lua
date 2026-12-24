-- Script tTELEP (TAGGED) of the item SPORT3 in MATT.
-- A teleporter: two groups of polygons. Whoever stands still at part 0 is taken to part 1; there is no way back.
-- TTELEP in COMMON loads this item.
-- vector_a: middle of part 0, vector_b: middle of part 1, vector_c: the way the player is moved.
-- object_a: the player, then the camera. script_int_c: the billboard of the effect.
script("tTELEP", "TAGGED", function(self, s)
    local found, _
    self:claim_texture("CLONE")
    self.active = 0
    -- Throws away the messages the polygons get when somebody touches or hits them.
    self:on_event(at("TFIREBL", "on_message_received"), event.message_received, 1)
    -- Waits until both parts are there.
    while true do
        found, self.vector_a_x, self.vector_a_y, self.vector_a_z = self:get_part_center(0)
        local entrance_missing = found == 0
        found, self.vector_b_x, self.vector_b_y, self.vector_b_z = self:get_part_center(1)
        if not entrance_missing and found ~= 0 then
            break
        end
        s:wait(10)
    end
    while true do
        local too_far = 490000 < game.distance_squared_to_player(self.vector_a_x, self.vector_a_y, self.vector_a_z)
        -- In spite of its name is_player_firing is 1 when he stands idle.
        local player_busy = game.is_player_firing() == 0
        if not too_far and not player_busy then
            -- Within 700 and standing still: the beam (24) appears around him and shrinks by 5 per tick.
            self.object_a = game.player
            self.script_int_c = self:create_billboard(24, self.object_a.pos_x, self.object_a.pos_y, self.object_a.pos_z, 0)
            game.set_billboard_size(self.script_int_c, 100)
            local beam = self.script_int_c
            local game_scripts = s:with(game)
            game_scripts:spawn(at("scaleIt"), beam, -5)
            _ = s:end_with()
            s:wait(8)
            self.vector_c_x = self.vector_b_x - self.object_a.pos_x
            self.vector_c_y = self.vector_b_y - self.object_a.pos_y
            self.vector_c_z = self.vector_b_z - self.object_a.pos_z
            self.object_a.pos_x = self.vector_b_x
            self.object_a.pos_y = self.vector_b_y
            self.object_a.pos_z = self.vector_b_z
            self.object_a.forward_speed = 0
            self.object_a.vel_x = 0
            self.object_a.vel_y = 0
            self.object_a.vel_z = 0
            self.object_a.move_speed = 0
            game.reset_player_trail()
            -- The same beam where he arrives.
            self.script_int_c = self:create_billboard(24, self.object_a.pos_x, self.object_a.pos_y, self.object_a.pos_z, 0)
            game.set_billboard_size(self.script_int_c, 100)
            beam = self.script_int_c
            game_scripts = s:with(game)
            game_scripts:spawn(at("scaleIt"), beam, -5)
            _ = s:end_with()
            -- The camera goes the same way. x is added twice and y not at all: a mistake of the original.
            self.object_a = game.camera
            self.object_a.pos_x = self.object_a.pos_x + self.vector_c_x
            self.object_a.pos_x = self.object_a.pos_x + self.vector_c_x
            self.object_a.pos_z = self.object_a.pos_z + self.vector_c_z
        else
            s:wait(5)
        end
    end
end)
