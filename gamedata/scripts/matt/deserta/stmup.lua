-- Script STMUP (OBJ) of the item DESERTA in MATT.
-- A rock over a vent of steam, on its way up: the steam lifts it to its highest point and holds it there, then the
-- column gets shorter from below, the rock shakes, and STMDOWN lets it fall.
-- script_int_b: highest height (mark 1). script_int_c: how many pieces the column of steam still has, script_int_d: how
-- many it had when it was whole. shot_code: the height it shakes about. param_a: 1 = stays up.
script("STMUP", "OBJ", function(self, s)
    -- s[-1]: how many ticks the column stays whole.
    s:reserve(1)
    self:spawn("SLINKO", game.get_ambient_sound_bank(), 23, 666) -- the hiss of the steam, id 666
    -- Rises more and more slowly.
    while self.pos_y > self.script_int_b do
        self.pos_y = game.approach(self.pos_y, self.script_int_b - 20, 16) - 3
        self.script_int_c = self:draw_steam_jet(1)
        s:wait(1)
    end
    s[-1] = 2 + game.random(50)
    while true do
        local ticks_left = s[-1]
        s[-1] = s[-1] - 1
        if ticks_left == 0 then
            break
        end
        self:draw_steam_jet(1)
        s:wait(1)
    end
    self.script_int_d = self.script_int_c
    self.shot_code = self.pos_y
    while true do
        -- One piece less in every tick; with param_a = 1 it is given back.
        self.script_int_c = self.script_int_c - 1
        if self.script_int_c <= 0 then
            break
        end
        if self.param_a == 1 then
            self.script_int_c = self.script_int_c + 1
        end
        self:draw_steam_jet(0)
        -- Shakes: up to 49 above, up to 49 below, by turns.
        if game.game_time & 1 == 0 then
            local middle_y = self.shot_code
            self.pos_y = middle_y - game.random(50)
        else
            local middle_y = self.shot_code
            self.pos_y = middle_y + game.random(50)
        end
        s:wait(1)
    end
    game.set_billboard_hidden(1, self.billboards & 255) -- hides the cloud below the rock
    self:stop_script("slinko")
    self:stop_loop_sound(666)
    return s:become("STMDOWN")
end)
