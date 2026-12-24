-- Script smshwal (TAGGED) of the item SPORT in DYLAN.
-- A wall that is shot to pieces: each of its up to 21 parts breaks when a shot hits it. What is broken is
-- remembered, so that it is still broken when its piece of the level is loaded again.
-- script_int_a: an array with an entry for each part, bit 4 = broken; its number is kept as the shared value SMSHWAL.
-- script_int_b: kind of the message.
script("smshwal", "TAGGED", function(self, s)
    local found
    self:on_event(part.on_message_received, event.message_received)
    found, self.script_int_a = self:get_surface_shared_value("SMSHWAL", self.id)
    if found == 0 then
        self.script_int_a = game.create_array(21)
        self:create_surface_shared_value("SMSHWAL", self.id, self.script_int_a)
    end
    s:call(part.hide_broken_parts)
end)

-- Makes the broken parts black and lets everybody through them. If the object is awake it is done once more after
-- 5 frames, then the object sleeps. s[-1]: the part.
function part.hide_broken_parts(self, s)
    s:reserve(1)
    s[-1] = 0
    local more_parts = 0
    repeat
        local part_state = game.get_array(self.script_int_a, s[-1]) or more_parts
        if part_state & 4 ~= 0 then
            self:set_part_solid(s[-1], 0)
            self:set_part_color(s[-1], 0, 0, 0)
        end
        s[-1] = s[-1] + 1
        more_parts = b2i(s[-1] <= 20)
    until more_parts == 0
    local result
    if self.active == 0 then
        self.active = 0
        result = 0
    else
        self.active = 0
        result = 0
        s.result = result
        s:wait(5)
        result = s.result
        self:spawn(part.hide_broken_parts)
    end
    return s:ret(result)
end

-- s[-5]: the part, s[-4], s[-3], s[-2]: the place, s[-1]: pitch of the sound.
function part.on_message_received(self, s)
    local got_message
    s:reserve(5)
    while true do
        got_message, self.script_int_b, s[-5], s[-4], s[-3], s[-2] = s:receive_message()
        if got_message == 0 then
            break
        end
        -- 1: a shot hit it. Debris (emitter 6), and sound 6 up to three notes higher or lower.
        if self.script_int_b == 1 then
            game.create_emitter(6, s[-4], s[-3], s[-2], 20, 0)
            self:set_part_solid(s[-5], 0)
            self:set_part_color(s[-5], 0, 0, 0)
            s[-1] = game.get_sound_pitch(game.get_ambient_sound_bank(), 6, -1)
            local pitch_change = i32(game.random(7) - 3)
            s[-1] = s[-1] + pitch_change
            local pitch_bank = game.get_ambient_sound_bank()
            game.slide_sound_pitch(pitch_bank, 6, s[-1], 0, 2)
            local play_bank = game.get_ambient_sound_bank()
            game.play_sound_at(play_bank, 6, s[-4], s[-3], s[-2])
            game.set_array(self.script_int_a, s[-5], 4)
        end
        -- 2: its piece of the level was loaded again and is whole: break the parts anew.
        if self.script_int_b == 2 then
            self:spawn(part.hide_broken_parts)
        end
        s:wait(1)
    end
    self:on_event(part.on_message_received, event.message_received)
end
