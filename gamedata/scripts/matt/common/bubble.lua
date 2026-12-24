-- Script BUBBLE (OBJ) of the item COMMON in MATT.
-- A big bubble of air that rises from a source under water (OXYGEN). It glitters in all colours and gives Blasto air
-- when he touches it. The bubble itself is a billboard, the actor has no model.
-- script_int_a: brightness, 4096 = full. script_short_b: clock of the colours. script_short_c: size.
script("BUBBLE", "OBJ", function(self, s)
    s:set_script_name("move")
    self.billboards = self:create_billboard(32, 0, 0, 0, 0)
    self:spawn_sibling(part.wait_for_player)
    self:spawn_sibling(part.grow)
    self:spawn_sibling(part.burst_at_surface)
    while true do
        -- script_short_a is not used here.
        self.script_short_a = 10
        self.script_short_b = self.script_short_b + 11
        -- Rises by 15 and trembles sideways by up to 10.
        self.pos_y = self.pos_y - 15
        local shift_x = i32(game.random(21) - 10)
        self.pos_x = self.pos_x + shift_x
        local shift_z = i32(game.random(21) - 10)
        self.pos_z = self.pos_z + shift_z
        game.set_billboard_pos(self.billboards, self.pos_x, self.pos_y, self.pos_z)
        -- Red, green and blue run through 0 to 255 one third of the way apart.
        game.set_billboard_color(self.billboards, sar(i32(self.script_int_a * (self.script_short_b & 255)), 12), sar(i32(self.script_int_a * (self.script_short_b + 80 & 255)), 12), sar(i32(self.script_int_a * (self.script_short_b + 160 & 255)), 12))
        s:wait(1)
    end
end)

-- Beside the movement: ends the bubble 200 below the surface, or after some time where there is no surface.
-- s[-1]: height of the end, or a counter.
function part.burst_at_surface(self, s)
    s:reserve(1)
    -- In spite of its name the command gives the height of the water surface.
    s[-1] = game.get_ground_height(self.pos_x, self.pos_z)
    -- 0xFFFFFF: no water here. The bubble lives 150 frames and then fades out within 32.
    if s[-1] == 16777215 then
        self.script_int_a = 4096
        s[-1] = 30
        while true do
            local waits_left = s[-1]
            s[-1] = s[-1] - 1
            if waits_left == 0 then
                break
            end
            s:wait(5)
        end
        s[-1] = 32
        while true do
            local frames_left = s[-1]
            s[-1] = s[-1] - 1
            if frames_left == 0 then
                break
            end
            self.script_int_a = self.script_int_a - 128
            s:wait(1)
        end
    else
        self.script_int_a = 4096
        s[-1] = s[-1] + 200
        while self.pos_y > s[-1] do
            s:wait(2)
        end
    end
    game.destroy_billboard(self.billboards)
    game.create_emitter(0, self.pos_x, self.pos_y, self.pos_z, 16, 0)
    self:remove_self()
end

-- Beside the movement: the bubble grows from nothing to the size 15 or so.
function part.grow(self, s)
    while true do
        local goes_on = b2i(self.script_short_c < 15)
        self.script_short_c = self.script_short_c + 1
        if goes_on == 0 then
            break
        end
        game.set_billboard_size(self.billboards, self.script_short_c)
        s:wait(1)
    end
end

-- Beside the movement: waits until the player is nearer than 500, then gives him the air.
function part.wait_for_player(self, s)
    s:wait(10)
    -- 250000 = 500 squared.
    while 250000 < self:get_player_distance_squared() do
        s:wait(3)
    end
    self:play_sound("am02", 7)
    self.object_a = game.player
    -- Half of the full 2000.
    game.air = game.air + 1000
    if game.air > 2000 then
        game.air = 2000
    end
    game.create_emitter(0, self.pos_x, self.pos_y, self.pos_z, 16, 0)
    self:stop_script("move")
    self:remove_self()
end
