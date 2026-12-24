-- Script stomp (OBJ) of the item SPORT in DYLAN.
-- A crusher of the space port: it falls, shakes the ground and goes up again. The switch with the number of its model,
-- if there is one, makes the pauses longer.
-- script_short_a: pause between two strokes, param_a: first the moment to begin at, then the switch, then the strength
-- of the shaking, s[-1]: the sound bank, s[-2]: counts the steps of a movement.
script("stomp", "OBJ", function(self, s)
    local found
    s:reserve(2)
    self.drag_x = 0
    self.drag_y = 0
    self.drag_z = 0
    self.rot_y = 0
    self.no_object_collision = 1
    self.collision_kind = 1024 -- 0x400: a solid thing
    self.damage = 50
    self.script_short_a = 4
    s[-1] = game.get_ambient_sound_bank()
    -- Waits until the clock, counted in eights, is at 0 or 4: every second hundred of param_b begins 4 frames later.
    self.param_a = idiv(self.param_b, 100) * 4 & 7
    while b2i(game.game_time & 7 ~= self.param_a) & 7 ~= 0 do
        s:wait(1)
    end
    while true do
        s:wait(self.script_short_a)
        found, self.param_a = self:get_shared_value("SWITCH", self:get_model_number())
        if found ~= 0 then
            if self.param_a == 0 then
                self.script_short_a = 1
            else
                self.script_short_a = 55
            end
        end
        -- 6 beside the player, 1 less for each 16000000 (4000 squared) of the squared distance.
        self.param_a = 6 - idiv(self:get_player_distance_squared(), 16000000)
        -- Down: 3 steps of 560.
        s[-2] = 0
        self:play_sound(s[-1], 1)
        while true do
            local steps_left = b2i(s[-2] < 3)
            s[-2] = s[-2] + 1
            if steps_left == 0 then
                break
            end
            self.pos_y = self.pos_y + 560
            s:wait(1)
        end
        -- The impact: a small jolt, and the shaking when he is near and stands on something.
        self.pos_y = self.pos_y - 50
        s:wait(1)
        self.pos_y = self.pos_y + 50
        self:play_sound(s[-1], 0)
        self.object_a = game.player
        if self.param_a <= 6 and (self.param_a >= 1 and self.object_a.ground_triangle ~= 0) then
            self:mark_reference_point() -- raises event.reference_point_set
            game.set_rumble(self.param_a)
            game.shake_camera(self.param_a << 6)
        end
        s:wait(4)
        -- Up: 8 steps of 210, the same way, and a jolt again.
        s[-2] = 0
        while true do
            local steps_left = b2i(s[-2] < 8)
            s[-2] = s[-2] + 1
            if steps_left == 0 then
                break
            end
            self.pos_y = self.pos_y - 210
            s:wait(1)
        end
        self.pos_y = self.pos_y + 50
        s:wait(1)
        self.pos_y = self.pos_y - 50
    end
end)
