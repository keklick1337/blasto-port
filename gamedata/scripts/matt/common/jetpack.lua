-- Script jetpack (OBJ) of the item COMMON in MATT.
-- The jetpack on Blasto's back: uses up its fuel, draws flames and gauge, makes its noise and blinks when the fuel runs
-- low. The flying itself is done by the game, which sets script_short_a and script_short_c.
-- script_short_b: fuel, 3000 = full. script_short_a, script_short_c: frames the left and the right jet still burn.
-- billboards: the warning light, in its third byte. script_int_a: the sound, not used further.
script("jetpack", "OBJ", function(self, s)
    local _
    self:on_event(part.on_deflected, event.deflected)
    self:on_event(part.on_jetpack_refueled, event.jetpack_refueled)
    self:on_event(part.on_jetpack_lost, event.jetpack_lost)
    self:load_effect_textures(5)
    -- He has one already: that one is filled up (event 32) and this one goes away.
    if self.parent.jetpack ~= 0 then
        self.object_a = self.parent.jetpack
        local worn_jetpack = s:with(self.object_a)
        worn_jetpack:raise_event(32)
        _ = s:end_with()
        self:remove_self()
        return
    end
    -- Bone 15 (the number given is the bone + 1), 1 = the place for a jetpack.
    self:attach_to_bone(self.parent, 16, 1)
    self.pos_x = 0
    self.pos_y = -15
    self.pos_z = -20
    self.script_short_b = 3000
    self.object_a = game.player
    if self.object_a.mount ~= 0 or game.movement_mode ~= 0 then
        return s:jump(part.jets)
    end
    -- On the ground and with free hands: asks for the animations of flying (set 2) early.
    _ = s:with(self.object_a)
    game.select_player_anim_set(2, 0)
    _ = s:end_with()
    return s:jump(part.jets)
end)

-- The engine starts, with fuel for the first time or again.
function part.jets(self, s)
    self:set_light_color(220, 220, 220)
    s:wait(1)
    self.script_short_a = 0
    self.script_short_c = 0
    s:set_script_name("jets")
    return s:jump(part.run_until_low)
end

-- The usual state, until less than a tenth of the fuel is left.
function part.run_until_low(self, s)
    repeat
        s:call(part.burn_one_frame)
    until self.script_short_b < 300
    self:spawn(part.run_with_warning)
end

-- Full again, from a pickup or a new life; begins anew without the warning light.
function part.on_jetpack_refueled(self, s)
    self.script_short_b = 3000
    self.hidden = 0
    self:stop_script("jets")
    self:spawn(part.jets)
    game.destroy_billboards(self.billboards)
    self.billboards = 0
    self:on_event(part.on_jetpack_refueled, event.jetpack_refueled)
end

-- Subroutine, one frame long: each jet that burns takes one unit of fuel; then sound, flames and gauge.
function part.burn_one_frame(self, s)
    -- Whatever the last command gave. It goes back to the caller, who does not look at it.
    local result
    if self.script_short_a > 0 then
        self.script_short_a = self.script_short_a - 1
        self.script_short_b = self.script_short_b - 1
    end
    if self.script_short_c > 0 then
        self.script_short_c = self.script_short_c - 1
        self.script_short_b = self.script_short_b - 1
    end
    -- 666: number of the loop sound.
    if self.script_short_a | self.script_short_c == 0 then
        result = self:get_loop_sound(666)
        if result ~= 0 then
            self:stop_loop_sound(666)
        end
    else
        s:call(part.update_sound)
        result = s.result
    end
    self:draw_jetpack_flames()
    s.result = result
    s:wait(1)
    result = s.result
    return s:ret(result)
end

-- Subroutine: starts the noise of the jets; below 16 frames of burning it becomes softer (0 as usual, -100 silent).
function part.update_sound(self, s)
    local result
    if self:get_loop_sound(666) == 0 then
        result = self:start_loop_sound("bl01", 21, 666)
        self.script_int_a = result
    else
        result = b2i(self.script_short_a + self.script_short_c < 16)
        if result == 0 then
            self:set_loop_sound_volume(666, 0)
        else
            result = -100 + sar(100 * (self.script_short_a + self.script_short_c), 4)
            self:set_loop_sound_volume(666, result)
        end
    end
    return s:ret(result)
end

-- Little fuel is left: a red light at the back flashes in every fourth frame, and the pack is dark between.
function part.run_with_warning(self, s)
    s:set_script_name("jets")
    self.light_dir_x = 0
    self.light_dir_y = 0
    self.light_dir_z = -20000
    -- The light is kept in the third byte of billboards.
    local light_in_byte = i32(self:create_billboard(4, 0, -125, -200, 1) << 16)
    self.billboards = self.billboards | light_in_byte
    game.set_billboard_color(sar(self.billboards, 16) & 255, 150, 30, 30)
    game.set_billboard_size(sar(self.billboards, 16) & 255, 18)
    game.set_billboard_depth_bias(sar(self.billboards, 16) & 255, 60)
    while true do
        if game.game_time & 3 == 0 then
            game.set_billboard_hidden(0, sar(self.billboards, 16) & 255)
            self:set_light_color(220, 220, 220)
        else
            game.set_billboard_hidden(1, sar(self.billboards, 16) & 255)
            self:set_light_color(0, 0, 0)
        end
        s:call(part.burn_one_frame)
        if self.script_short_b < 0 then
            break
        end
        -- Fuel was added in another way than by the event.
        if self.script_short_b > 300 then
            return s:jump(part.run_until_low)
        end
    end
    s:call(part.shut_down)
    -- Empty: he keeps it on his back and waits for fuel.
    while self.script_short_b <= 0 do
        s:wait(10)
    end
    return s:jump(part.jets)
end

-- Subroutine: the jets are off, he falls or stands (movement mode 0), the pack is dark.
function part.shut_down(self, s)
    game.movement_mode = 0
    self:stop_loop_sound(666)
    game.destroy_billboards(self.billboards)
    self.billboards = 0
    self:set_light_color(0, 0, 0)
    return s:ret(0)
end

-- He loses the jetpack: it explodes on his back. Raised by scenes, as before the last fight in FORT5.
-- s[-3] to s[-1]: the place of the explosion.
function part.on_jetpack_lost(self, s)
    local _
    s:reserve(3)
    -- Asks for the animation set 3, swimming.
    _ = s:with(self.parent)
    game.select_player_anim_set(3, 0)
    _ = s:end_with()
    s:wait(30)
    -- 495 above his position and 65 behind him, turned the way he looks.
    s[-3] = 0
    s[-2] = -495
    s[-1] = -65
    local offset_x = s[-3]
    local offset_y = s[-2]
    local offset_z = s[-1]
    local wearer = s:with(self.parent)
    -- The command writes its result back into the three values. While they are pushed all others lie 4 deeper.
    s:push_ref(-3, offset_x)
    s:push_ref(-3, offset_y)
    s:push_ref(-3, offset_z)
    s:push(1)
    s[-4], s[-3], s[-2] = wearer:local_to_world(s[-4], s[-3], s[-2], s[-1])
    s:pop(4)
    _ = s:end_with()
    game.set_emitter_color(game.create_emitter(8, s[-3], s[-2], s[-1], 8, 0), 140, 140, 140)
    game.set_billboard_size(self:create_billboard(1, s[-3], s[-2], s[-1], 0), 47)
    self:play_sound("amfx", 3)
    self.parent.jetpack = 0
    self.parent.jetpack_bone = 0
    game.movement_mode = 0
    self:remove_self()
end

-- He gets into water, or a script takes the jetpack from him: it goes out, shrinks to nothing and is gone.
-- script_short_d: frames left.
function part.on_deflected(self, s)
    local _
    self:stop_script("jets")
    s:call(part.shut_down)
    self.script_short_b = 0
    self.script_short_d = 8
    -- Set 3: swimming.
    _ = s:with(self.parent)
    game.select_player_anim_set(3, 0)
    _ = s:end_with()
    while true do
        local frames_left = self.script_short_d
        self.script_short_d = self.script_short_d - 1
        if frames_left == 0 then
            break
        end
        -- 4096 is the full size; it goes down from 7/8 to 0.
        local size = self.script_short_d * 512
        self.scale_x = size
        self.scale_y = size
        self.scale_z = size
        s:wait(1)
    end
    self.parent.jetpack = 0
    self.parent.jetpack_bone = 0
    self:remove_self()
end
