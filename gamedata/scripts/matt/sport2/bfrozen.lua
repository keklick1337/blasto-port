-- Script bFrozen (OBJ) of the item SPORT2 in MATT.
-- Runs on the player when an ice shot takes his last health: he stands there as a block of ice and then either melts
-- into a puddle or, when he is hit once more, breaks to pieces. Both ends cost a life.
script("bFrozen", "OBJ", function(self, s)
    local ticks_left, _
    s:reserve(1)
    -- Frozen already: only one copy of this script may run.
    if self:signal_script("frozen") ~= 0 then
        return
    end
    s:set_script_name("frozen")
    self:pause_scripts()
    self:remove_trigger(event.hit)
    self:remove_trigger(event.killed)
    s:wait(1)
    self:stop_script("die")
    self:stop_script("hit")
    -- "casper" is the invisibility power-up; it ends here.
    self:stop_script("casper")
    game.invisible = 0
    self:freeze_pose()
    self:tint_model(20, 90, 180, 1)
    s:wait(1)
    self:on_event(part.on_frozen, event.frozen)
    game.controls_locked = 1
    self:replace_sense_flags(0)
    self:spawn(at("fall"))
    -- s[-1]: ticks left of the present phase. First three seconds as a block of ice, held at one place; script_int_d
    -- and shot_code keep the x and z of that place.
    s[-1] = 90
    self.script_int_d = self.pos_x
    self.shot_code = self.pos_z
    while true do
        ticks_left = s[-1]
        s[-1] = s[-1] - 1
        if ticks_left == 0 then
            break
        end
        self.pos_x = self.script_int_d
        self.pos_z = self.shot_code
        s:wait(1)
    end
    -- Then one second of melting: the block gets flatter (4096 is the full height), with a ring of water every 8 ticks.
    -- From now on it cannot be broken any more.
    s[-1] = 30
    self:remove_trigger(event.frozen)
    while true do
        ticks_left = s[-1]
        s[-1] = s[-1] - 1
        if ticks_left == 0 then
            break
        end
        self.scale_y = self.scale_y - 130
        if s[-1] & 7 == 0 then
            local ring_x = self.pos_x
            local ring_y = self.pos_y
            local ring_z = self.pos_z
            local the_game = s:with(game)
            the_game:spawn(at("water"), ring_x, ring_y, ring_z)
            _ = s:end_with()
        end
        s:wait(1)
    end
    self:spawn(part.lose_life)
end)

-- The end of both ways: takes the player away, gives him his normal model back and asks for the scene of a lost life.
function part.lose_life(self, s)
    self:stop_script("frozen")
    self.hidden = 1
    self.health = 0
    self:restore_model()
    self:resume_scripts()
    -- 64 (0x40): lost in another way than by a normal death, a fall or drowning.
    game.request_game_exit(64)
    -- Clears the bit 0x20, "dying".
    self.flags = self.flags & -33
end

-- Event frozen: a special shot hit the block of ice (see BLAS667), and it breaks.
-- s[-1]: note of the breaking sound; s[-2]: how far the pieces have flown.
function part.on_frozen(self, s)
    s:reserve(2)
    self:stop_script("frozen")
    -- No shadow under the pieces.
    self.floor_found = 0
    self.vel_y = 0
    -- Sound 6 of the level's bank, up to 6 semitones higher than usual.
    s[-1] = game.get_sound_pitch(game.get_ambient_sound_bank(), 6, -1)
    local semitones_up = game.random(7)
    s[-1] = s[-1] + semitones_up
    local sound_bank = game.get_ambient_sound_bank()
    game.slide_sound_pitch(sound_bank, 6, s[-1], 0, 2)
    self:play_sound(game.get_ambient_sound_bank(), 6)
    s[-2] = 0
    while s[-2] < 400 do
        local scatter_step = i32(s[-2] + 16)
        s[-2] = scatter_step
        self:shatter_model(0, scatter_step, 10000)
        s:wait(1)
    end
    self:spawn(part.lose_life)
end
