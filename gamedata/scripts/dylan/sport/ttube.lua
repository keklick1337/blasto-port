-- Script ttube (TAGGED) of the item SPORT in DYLAN.
-- A lift tube with two ends: who stands on one for 20 frames is carried through the floor to the other. The ends are
-- parts of one surface, 0 with 1, 2 with 3 and so on.
-- script_int_a: when somebody stood there last, script_int_b: for how many frames, script_int_c: frames that are
-- needed. After a ride that is 12345678, so that he has to step off before the next one.
script("ttube", "TAGGED", function(self, s)
    self.script_int_c = 20
    self.script_int_b = 0
    self:on_event(part.on_message_received, event.message_received)
end)

-- Counts the frames on a tube and starts the ride. s[-5]: kind of the message, s[-4]: the part he stands on,
-- s[-3], s[-2], s[-1]: middle of the other end.
function part.on_message_received(self, s)
    local got_message, found
    s:reserve(5)
    while true do
        got_message, s[-5], s[-4] = s:receive_message()
        if got_message == 0 then
            break
        end
        -- 4: someone touches it as floor or ceiling.
        if s[-5] == 4 then
            if i32(math.abs(i32(self.script_int_a - game.game_time))) == 1 then
                self.script_int_b = self.script_int_b + 1
                if self.script_int_b > self.script_int_c then
                    self.script_int_b = 0
                    self.script_int_c = 12345678
                    -- The number of the other end: the last bit turned over. While it lies on top of the values, each
                    -- of them is one place deeper: the results go to what are s[-3], s[-2], s[-1] behind the pop.
                    s:push(s[-4] ~ 1)
                    found, s[-4], s[-3], s[-2] = self:get_part_center(s[-1])
                    s:pop(1)
                    if found ~= 0 then
                        -- Arguments: the part, x, y (the subroutine changes it, so by reference) and z.
                        s:push(s[-4], s[-3])
                        s:push_ref(-4)
                        s:push(s[-4])
                        s:call(part.carry_player, 4)
                    else
                        game.debug_print(" no connect ", "teleport id=", self.id, " subid=", s[-4])
                    end
                end
            elseif i32(math.abs(i32(self.script_int_a - game.game_time))) > 10 then
                -- Nobody was here for a while: begin anew.
                self.script_int_b = 0
                self.script_int_c = 20
            end
            self.script_int_a = game.game_time
        end
    end
    self:on_event(part.on_message_received, event.message_received)
end

-- The ride. s[-5]: the part he stands on, s[-4], s[-3], s[-2]: middle of the other end, s[-1]: the sound bank.
function part.carry_player(self, s)
    local still_far, _
    s:reserve(5)
    self.object_a = game.player
    _ = s:with(self.object_a)
    game.set_camera_offsets(-172, 0, -1978, 0, 0)
    _ = s:end_with()
    local gravity_before = self.object_a.gravity
    self:set_part_solid(s[-5], 0)
    s[-1] = game.get_ambient_sound_bank()
    s[-3] = s[-3] - 1200 -- 1200 above the other end
    local goes_up = s[-3] <= self.object_a.pos_y
    s:hold(gravity_before)
    -- The sound of the ride climbs from note 45 to 55 in two seconds on the way up, and falls on the way down.
    if goes_up then
        game.slide_sound_pitch(s[-1], 9, 45, 0, 2)
    else
        game.slide_sound_pitch(s[-1], 9, 55, 0, 2)
    end
    game.play_global_sound(s[-1], 10)
    game.play_global_sound(s[-1], 9)
    if s[-3] <= self.object_a.pos_y then
        game.slide_sound_pitch(s[-1], 9, 55, 60, 2)
    else
        game.slide_sound_pitch(s[-1], 9, 45, 60, 2)
    end
    while true do
        still_far = b2i(i32(math.abs(i32(s[-3] - self.object_a.pos_y))) > 100)
        if still_far == 0 then
            break
        end
        self.object_a.gravity = 0
        self.object_a.vel_x = 0
        self.object_a.vel_y = 0
        self.object_a.vel_z = 0
        -- Into the middle by a quarter of what is left, up or down by 200 a frame.
        self.object_a.pos_x = self.object_a.pos_x + sar(i32(s[-4] - self.object_a.pos_x), 2)
        self.object_a.pos_y = self.object_a.pos_y + 200 * sign(i32(s[-3] - self.object_a.pos_y))
        self.object_a.pos_z = self.object_a.pos_z + sar(i32(s[-2] - self.object_a.pos_z), 2)
        game.no_fall_damage = 1
        s:wait(1)
    end
    game.play_global_sound(s[-1], 11)
    game.stop_sound(s[-1], 9)
    _ = s:with(self.object_a)
    game.reset_camera_offsets()
    _ = s:end_with()
    self:set_part_solid(s[-5], 1)
    self.object_a.gravity = s:take()
    return s:ret(still_far)
end
