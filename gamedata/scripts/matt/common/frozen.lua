-- Script frozen (OBJ) of the item COMMON in MATT.
-- An enemy turns to ice from the player's freezer or ice bomb. A frozen one drops to the ground and breaks when it is
-- hit again or falls deep. (Blasto himself has the script bFrozen.)
-- s[-12]: 0 = freezer: dies, melts away after three seconds; 1 = ice bomb: goes on living after two seconds; 2 = there
-- is too much to draw already: just a crack and ice splinters.
-- What is kept for the thawing: s[-11] flags, s[-10] height, s[-9] collision_kind, s[-8] senses, s[-7] health,
-- s[-6] bottom_offset, s[-5] gravity, s[-4] drag_y, s[-3] collision_mask, s[-2] damage. s[-1]: pitch of the sound.
script("frozen", "OBJ", function(self, s)
    local _
    s:reserve(12)
    if s[-12] == 2 then
        -- The sound of breaking ice, up to 6 notes higher.
        s[-1] = game.get_sound_pitch(game.get_ambient_sound_bank(), 6, -1)
        local pitch_change = game.random(7)
        s[-1] = s[-1] + pitch_change
        local sound_bank = game.get_ambient_sound_bank()
        game.slide_sound_pitch(sound_bank, 6, s[-1], 0, 2)
        self:play_sound(game.get_ambient_sound_bank(), 6)
        game.set_emitter_color(game.create_emitter(7, self.pos_x, self.pos_y, self.pos_z, 16, 35), 10, 90, 180)
        self:remove_self_with_respawn(-1)
        return
    end
    -- Frozen already.
    if self:signal_script("frozen") ~= 0 then
        return
    end
    s:set_script_name("frozen")
    -- Weak shots no longer bounce off (1). 1152 = 0x480: no shot into the head, a sound of its own when hit.
    s[-11] = self.flags
    self.flags = self.flags & -2
    self.flags = self.flags | 1152
    s[-2] = self.damage
    self.damage = 0
    if s[-12] == 0 then
        -- For good: the scripts it had are ended.
        self:pause_scripts()
        self:set_respawn_delay(-1)
        self:remove_trigger(event.hit)
        self:remove_trigger(event.killed)
        self:stop_script("control")
        self:stop_script("die")
        self:stop_script("shoott")
        self:stop_script("shoott2")
        s:wait(1)
        self:stop_script("die")
        self:stop_script("hit")
        self:on_event(part.on_killed, event.killed)
    else
        -- For a time: scripts and triggers only pause. So much health that no shot kills it; on_hit breaks the ice.
        self:pause_triggers()
        s[-7] = self.health
        self.health = 10000
        s:wait(1)
        self:pause_scripts(1)
        self:on_event(part.on_hit, event.hit, 1)
    end
    -- A stiff, translucent blue figure.
    self:freeze_pose()
    self:tint_model(20, 90, 180, 1)
    s:wait(1)
    if s[-12] ~= 0 then
        s[-8] = self.sense_flags
        s[-10] = self.height
        s[-6] = self.bottom_offset
        s[-5] = self.gravity
        s[-4] = self.drag_y
        s[-9] = self.collision_kind
        s[-3] = self.collision_mask
    end
    self:replace_sense_flags(0)
    self.height = sar(self.height, 2)
    self.bottom_offset = sar(self.bottom_offset, 2)
    -- Not under water (y grows downwards): it falls.
    if self.water_y > self.pos_y then
        self:spawn(at("fall"))
    end
    -- 2048: a target for shots, no longer an enemy.
    self.collision_kind = 2048
    self:spawn(part.fallset)
    -- script_short_b: frames left.
    if s[-12] == 0 then
        self.script_short_b = 90
        self.health = 1
    else
        self.script_short_b = 60
    end
    -- Stays where it is sideways. script_int_d: x, shot_code: z.
    self.script_int_d = self.pos_x
    self.shot_code = self.pos_z
    while true do
        local frames_left = self.script_short_b
        self.script_short_b = self.script_short_b - 1
        if frames_left == 0 then
            break
        end
        self.pos_x = self.script_int_d
        self.pos_z = self.shot_code
        s:wait(1)
    end
    if s[-12] ~= 0 then
        -- Thaws: everything as it was before.
        self.sense_flags = s[-8]
        self.flags = s[-11]
        self.collision_kind = s[-9]
        self.health = s[-7]
        self.height = s[-10]
        self.bottom_offset = s[-6]
        self.damage = s[-2]
        self.gravity = s[-5]
        self.drag_y = s[-4]
        self.collision_mask = s[-3]
        self:restore_model()
        self:stop_script("faLLing")
        self:stop_script("faLLset")
        self:remove_trigger(event.touched_ground, part.on_touched_ground)
        self:remove_trigger(event.hit, part.on_hit)
        self:resume_scripts()
        self:resume_triggers()
        return
    end
    -- Melts: within a second it shrinks to nearly nothing (4096 = usual height), with rings of water around it.
    self:remove_trigger(event.killed)
    self.script_short_b = 30
    while true do
        local frames_left = self.script_short_b
        self.script_short_b = self.script_short_b - 1
        if frames_left == 0 then
            break
        end
        self.scale_y = self.scale_y - 130
        if self.script_short_b & 7 == 0 then
            local ring_x = self.pos_x
            local ring_y = self.pos_y
            local ring_z = self.pos_z
            local world = s:with(game)
            world:spawn(at("water"), ring_x, ring_y, ring_z)
            _ = s:end_with()
        end
        s:wait(1)
    end
    self:set_respawn_delay(-1)
    self:remove_self()
end)

-- Beside it: once it falls faster than 150 per frame it will break on the ground.
function part.fallset(self, s)
    s:set_script_name("faLLset")
    while self.vel_y < 150 do
        s:wait(1)
    end
    self:on_event(part.on_touched_ground, event.touched_ground)
end

-- It has fallen deep and strikes the ground.
function part.on_touched_ground(self, s)
    self:remove_all_triggers()
    s:call(part.break_ice)
end

-- Frozen for a time and hit. s[-1]: who or what hit it, kept in object_b.
function part.on_hit(self, s)
    s:reserve(1)
    self.object_b = s[-1]
    if self:signal_script("frozen") == 0 then
        return
    end
    -- A further shot of the freezer (weapon 6) does nothing.
    if game.player ~= self.object_b and self.object_b.shot_code & 255 == 6 then
        self.health = 10000
        return
    end
    self:remove_trigger(event.hit, part.on_hit)
    s:call(part.break_ice)
end

-- Frozen for good and hit: with a health of 1 every hit kills. s[-1]: who or what hit it.
function part.on_killed(self, s)
    s:reserve(1)
    self.object_b = s[-1]
    if game.player == self.object_b or self.object_b.shot_code & 255 ~= 6 then
        s:call(part.break_ice)
        return
    end
    -- A further shot of the freezer does nothing.
    self.health = 1
    self:on_event(part.on_killed, event.killed)
end

-- Subroutine: the figure flies apart in pieces of ice, and the enemy is gone for good.
-- s[-2]: how far the falling apart has gone, s[-1]: pitch of the sound.
function part.break_ice(self, s)
    s:reserve(2)
    self:stop_script("frozen")
    -- Flag 65536: it was just charging a shot and has a glow for it.
    if self.flags & 65536 ~= 0 then
        game.destroy_billboards(self.billboards)
        self.billboards = 0
    end
    self.floor_found = 0
    self.collision_kind = 0
    self.no_object_collision = 1
    self.collision_mask = 0
    self.vel_y = 0
    self:remove_all_triggers()
    s:stop_other_scripts()
    s[-1] = game.get_sound_pitch(game.get_ambient_sound_bank(), 6, -1)
    local pitch_change = game.random(7)
    s[-1] = s[-1] + pitch_change
    local sound_bank = game.get_ambient_sound_bank()
    game.slide_sound_pitch(sound_bank, 6, s[-1], 0, 2)
    self:play_sound(game.get_ambient_sound_bank(), 6)
    -- 25 frames. Mode 0 scatters; the third number is not used in this mode.
    s[-2] = 0
    while s[-2] < 400 do
        local step = i32(s[-2] + 16)
        s[-2] = step
        self:shatter_model(0, step, 10000)
        s:wait(1)
    end
    self:set_respawn_delay(-1)
    self:remove_self()
    return s:ret(-1)
end
