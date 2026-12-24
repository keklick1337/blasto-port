-- Script swimq (OBJ) of the item COMMON in PATHS.
-- Keeps a swimmer at the height script_int_a, faster than swim and without following anybody: whoever writes
-- script_int_a moves it. Nothing in the game starts it.
script("swimq", "OBJ", function(self, s)
    -- s[-3]: the height it should have, then the speed that is needed. s[-2]: not used.
    -- s[-1]: the highest place it may take.
    s:reserve(3)
    s:set_script_name("hover")
    -- 1/4096 of the speed is left along x and z, all of it along y.
    self:set_drag(1, 4096, 1)
    self:set_gravity(0)
    -- pos is now the middle of the body, not the feet.
    self.bottom_offset = idiv(self.height, 2)
    self.script_int_a = self.pos_y
    self.vel_y = 10
    while true do
        -- A tenth of param_b higher (y grows downwards), but with the head not above the surface.
        s[-3] = self.script_int_a - idiv(self.param_b, 10)
        local highest_y = i32(self.water_y + (self.height - self.bottom_offset))
        local wanted_y = s[-3]
        s[-1] = highest_y
        if wanted_y < highest_y then
            s[-3] = s[-1]
        end
        -- 2500/4096 of the way that is left.
        s[-3] = idiv(i32(i32(self.pos_y - s[-3]) * 2500), 4096)
        if i32(math.abs(s[-3])) <= 50 then
            -- Near its height: softly up and down, 10 at most.
            self.vel_y = self.vel_y - sign(s[-3])
            if self.vel_y > 10 then
                self.vel_y = 10
            end
            if self.vel_y < -10 then
                self.vel_y = -10
            end
        else
            -- Far away: quickly there, 60 at most.
            self.vel_y = self.vel_y - s[-3]
            if self.vel_y > 60 then
                self.vel_y = 60
            end
            if self.vel_y < -60 then
                self.vel_y = -60
            end
        end
        s:wait(1)
    end
end)
