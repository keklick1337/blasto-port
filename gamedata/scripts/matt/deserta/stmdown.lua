-- Script STMDOWN (OBJ) of the item DESERTA in MATT.
-- A rock over a vent of steam, on its way down: it falls to its lowest point, lies there for a moment, begins to shake
-- as the steam gathers, and STMUP lifts it again.
-- script_int_a: lowest height (mark 0), shot_code keeps a copy. script_short_b: speed of the fall in steps of 20, later
-- a count of ticks. script_short_d: 1 = the vent is far below, and the steam is drawn as a column all the time.
-- param_a: 0 = up and down for ever, 1 = stays up, 2 = stays down.
script("STMDOWN", "OBJ", function(self, s)
    self.shot_code = self.script_int_a
    self:on_event("STMSQSH", event.touched_ground) -- somebody is below it
    self.script_short_b = 1
    while self.pos_y < self.script_int_a do
        if self.script_short_d == 0 then
            self.script_short_b = self.script_short_b + 1
        else
            -- On a column of steam it brakes over the last 500.
            self:draw_steam_jet(1)
            if i32(self.script_int_a - self.pos_y) >= 500 then
                self.script_short_b = self.script_short_b + 1
            elseif self.script_short_b > 2 then
                self.script_short_b = self.script_short_b - 2
            end
        end
        self.pos_y = self.pos_y + 20 * self.script_short_b
        s:wait(1)
    end
    if self.script_short_d == 0 then
        self:play_sound(game.get_ambient_sound_bank(), 7) -- it strikes the ground
    end
    self:remove_trigger(event.touched_ground)
    if self.script_short_d == 0 then
        -- Bounces: a tick too high, a tick too low.
        self.pos_y = self.script_int_a - 100
        if self.script_short_d ~= 0 then
            self:draw_steam_jet(1)
        end
        s:wait(1)
        self.pos_y = self.script_int_a + 50
        if self.script_short_d ~= 0 then
            self:draw_steam_jet(1)
        end
        s:wait(1)
    end
    self.pos_y = self.script_int_a
    -- Rests for 5 to 19 ticks; on a column of steam it sways meanwhile.
    if self.script_short_d == 0 then
        s:wait(5 + game.random(15))
    else
        self.script_short_b = 5 + game.random(15)
        while true do
            local ticks_left = self.script_short_b
            self.script_short_b = self.script_short_b - 1
            if ticks_left == 0 then
                break
            end
            self:draw_steam_jet(1)
            self.pos_y = self.script_int_a + 5 * ((game.game_time & 7) - 3)
            s:wait(1)
        end
    end
    self.script_int_a = self.shot_code
    game.set_billboard_hidden(0, self.billboards & 255) -- shows the cloud of steam below the rock
    -- Shakes for a second before it rises; with param_a = 2 until that changes.
    repeat
        self:play_sound(game.get_ambient_sound_bank(), 10)
        self.script_short_b = 30
        while true do
            local ticks_left = self.script_short_b
            self.script_short_b = self.script_short_b - 1
            if ticks_left == 0 then
                break
            end
            if game.game_time & 1 == 0 then
                self.pos_y = self.pos_y + 25
            else
                self.pos_y = self.pos_y - 25
            end
            if self.script_short_d ~= 0 then
                self:draw_steam_jet(1)
            end
            s:wait(1)
        end
    until self.param_a ~= 2
    self:spawn("STMUP")
end)
