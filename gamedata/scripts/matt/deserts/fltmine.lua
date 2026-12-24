-- Script FLTMINE (OBJ) of the item DESERTS in MATT.
-- A floating mine. It bobs up and down in the water, blinks and beeps when Blasto comes near, and explodes after a
-- short countdown when he comes nearer still.
script("FLTMINE", "OBJ", function(self, s)
    self:enable_sense_update()
    self.collision_kind = 0
    self.no_object_collision = 1
    self.health = 3000
    self.script_int_b = self.pos_y - 100 -- the height it bobs about
    self.script_short_c = sar(self.height, 1) + self.height -- how far it bobs, times 4
    s:set_script_name("main")
    s:wait(30)
    self:spawn(part.bob)
    self:spawn(part.monitor)
end)

-- Goes up and down along a sine, once in 256 ticks.
function part.bob(self, s)
    s:set_script_name("bob")
    while true do
        self.script_short_b = self.script_short_b + 16 -- the angle of the sine
        local sine = game.sine(self.script_short_b)
        -- The sine is 4096 for 1.0. Shifting by 14 instead of 12 leaves a quarter of script_short_c.
        self.script_short_d = sar(i32(sine * self.script_short_c), 14)
        self.pos_y = self.script_int_b + self.script_short_d
        s:wait(1)
    end
end

-- One warning: a red light that fades, and a beep. s[-1]: the id for the sound of the beep.
function part.blink_and_beep(self, s)
    s:reserve(1)
    self.script_int_a = self:create_billboard(5, self.pos_x, self.pos_y, self.pos_z, 0)
    game.set_billboard_size(self.script_int_a, 50)
    local result = game.set_billboard_color(self.script_int_a, 200, 40, 70)
    self:spawn(part.beep, s[-1])
    return s:ret(result)
end

-- Fourteen quick warnings, one every other tick, then the explosion; at once when the player is within 333.
-- s[-2]: first id for the sounds, s[-1]: number of the warning.
function part.count_down(self, s)
    s:reserve(2)
    s[-1] = 1
    while true do
        local warnings_left = b2i(s[-1] <= 14)
        s[-1] = s[-1] + 1
        if warnings_left == 0 then
            break
        end
        if self.player_distance_squared < 110889 then
            self:spawn(part.explode)
            return
        end
        s:push(s[-2] + s[-1])
        s:call(part.blink_and_beep, 1)
        s:wait(2)
    end
    self:spawn(part.explode)
end

-- Watches how near the player is: within 1500 the mine warns every 16 ticks, within 850 the countdown begins.
-- s[-1]: counts up; each beep takes it as the id of its sound, and so they do not disturb each other.
function part.monitor(self, s)
    s:reserve(1)
    s:set_script_name("monitor")
    s[-1] = 1234
    while true do
        s[-1] = s[-1] + 1
        if self.player_distance_squared < 2250000 then
            if self.player_distance_squared < 722500 then
                break
            end
            if s[-1] & 7 == 0 then
                s:push(s[-1])
                s:call(part.blink_and_beep, 1)
            end
        end
        s:wait(2)
    end
    self:spawn(part.count_down, s[-1])
end

-- A beep of three ticks. s[-1]: the id of the sound.
function part.beep(self, s)
    s:reserve(1)
    local bank = game.get_main_sound_bank()
    self:start_loop_sound(bank, 60, s[-1])
    s:wait(3)
    self:stop_loop_sound(s[-1])
end

-- For one tick the mine is a blast with a box of 1250 to each side and a damage of 4000. Then come sound, fire,
-- bubbles and smoke, and it is gone for good.
function part.explode(self, s)
    self:stop_script("bob")
    self:stop_script("monitor")
    self.collision_kind = 512 -- 0x200: a blast
    self.width = 1250
    self.height = 1250
    self.depth = 1250
    self.bottom_offset = sar(self.height, 1)
    self.damage = 4000
    self:spawn_sibling("RANDBUB") -- a sound of bubbles
    s:wait(1)
    self.collision_kind = 0
    self.vel_x = 0
    self.vel_y = 0
    self.vel_z = 0
    self.forward_speed = 0
    self.width = 0
    self.height = 0
    self.depth = 0
    self.damage = 0
    self:play_sound(game.get_main_sound_bank(), 3)
    self.script_short_b = self:create_billboard(1, self.pos_x, self.pos_y, self.pos_z, 0) -- 1: an explosion
    game.set_billboard_size(self.script_short_b, 150)
    game.create_emitter(0, self.pos_x, self.pos_y - 300, self.pos_z, 16, 0) -- 0: bubbles
    game.create_emitter(27, self.pos_x, self.pos_y - 300, self.pos_z, 16, 0) -- 27: smoke above the water
    self:remove_self_with_respawn(-1)
end
