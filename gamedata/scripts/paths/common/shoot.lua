-- Script shoot (OBJ) of the item COMMON in PATHS.
-- A way to fight, chosen by param_a = 2 or 12 (DoChase): stays at its place, turned to the player, and shoots again
-- and again with a short pause after every 4th to 7th shot. Goes on for ever.
script("shoot", "OBJ", function(self, s)
    -- s[-6]: animation of raising the gun, not used here. s[-5]: animation of shooting. s[-4]: steps of the pause.
    -- s[-3]: shots until the next longer pause. s[-2]: 1 = it is a pear. s[-1]: not used.
    s:reserve(6)
    -- 4: only the first four letters count, so PEAR1 to PEAR3 too.
    if self:is_model_named("PEAR", 4) == 0 then
        s[-2] = 0
    else
        s[-2] = 1
    end
    self:set_anim(0)
    self:wait_anim_finished()
    -- Unless it swims or flies (bit 2 of script_int_d), it waits until it stands on something (contact flag 1024).
    if self.script_int_d & 2 == 0 then
        while self.contact_flags & 1024 == 0 do
            s:wait(1)
        end
    end
    -- No walls (1) while it stands, but floors (2).
    self.collision_mask = self.collision_mask & -2
    self.gravity = 0
    self:set_turn_divisor(6)
    self:turn_to_player()
    self.collision_mask = self.collision_mask | 2
    s[-3] = 3 + game.random(4)
    while true do
        -- Bit 16 of script_int_d: a pear with the strong shot that has to be charged first.
        if self.script_int_d & 16 == 0 or s[-2] == 0 then
            self:set_anim(s[-5])
            self:wait_anim_finished()
        else
            s:take_signal()
            self:spawn_child("chgshot")
            s:wait_signal()
        end
        self:set_anim(0)
        -- 18 ticks of pause, in which it goes back to its place: the middle of the platform below it, or its home.
        s[-4] = 0
        while s[-4] < 6 do
            if self.ground_actor ~= 0 then
                -- object_b is only borrowed to read the fields of the platform.
                local old_object_b = self.object_b
                self.object_b = self.ground_actor
                self.pos_x = game.approach(self.pos_x, self.object_b.pos_x, 8)
                self.pos_z = game.approach(self.pos_z, self.object_b.pos_z, 8)
                self.home_pos_x = self.object_b.pos_x
                self.home_pos_z = self.object_b.pos_z
                self.object_b = old_object_b
            else
                self.pos_x = game.approach(self.pos_x, self.home_pos_x, 8)
                self.pos_z = game.approach(self.pos_z, self.home_pos_z, 8)
            end
            s[-4] = s[-4] + 1
            s:wait(3)
        end
        s[-3] = s[-3] - 1
        if s[-3] < 0 then
            -- Move 2 of RunOff: stands still for the length of an animation.
            s:take_signal()
            self:spawn_child("RunOff", 2)
            s:wait_signal()
            s[-3] = 3 + game.random(4)
        end
        s:wait(1)
        s:wait(1)
    end
end)
