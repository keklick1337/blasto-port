-- Script VENT (OBJ) of the item CITY1 in MATT.
-- A row of vents that turn about the x axis, in Alienville. The one placed in the level leads: it makes a copy of
-- itself at every mark of its model, and every 11 seconds lets three of them stop for two seconds.
-- shot_code: how fast this vent turns, in angle units per tick (512 = an eighth of a turn).
-- Of the leader: script_short_b = number of copies, script_int_b = array of the copies, script_int_c = the copy chosen.
script("VENT", "OBJ", function(self, s)
    local _
    self.ignore_platform = 1
    self.flags = self.flags | 256 -- 0x100: purpose unknown
    self:replace_sense_flags(131072) -- 0x20000: stays when the player is far away
    self:spawn(part.turn)
    -- A copy has a creator and does nothing else by itself.
    if self.creator ~= 0 then
        return
    end
    self.shot_code = 512
    self:on_event(part.on_too_far, event.too_far)
    self.script_short_b = self:get_mark_count_of_model()
    self.script_int_d = 666 -- purpose unknown
    if self.script_short_b ~= 0 then
        self.script_int_b = game.create_array(self.script_short_b)
        self.script_short_a = self.script_short_b
        while self.script_short_a ~= 0 do
            self.script_short_a = self.script_short_a - 1
            self.object_a = self:spawn_actor("VENT", "VENT", self:get_model_number())
            game.set_array(self.script_int_b, self.script_short_a, self.object_a)
            -- Neighbours turn in opposite directions.
            self.object_a.shot_code = -512
            if self.script_short_a & 1 ~= 0 then
                self.object_a.shot_code = self.object_a.shot_code * -1
            end
            _, self.object_a.pos_x, self.object_a.pos_y, self.object_a.pos_z = self:get_mark_of_model(self.script_short_a)
            s:wait(1)
        end
    end
    s:wait(10)
    while true do
        local has_choice = self.script_short_b > 1
        local chosen = game.random(self.script_short_b)
        self.script_int_c = chosen
        -- Three stop at a time. The odd "or" values are what the original has left when an array is missing; it uses
        -- them as the object.
        if not has_choice or chosen == 0 then
            -- The leader and copy 0 at a quarter of a turn, copy 1 at half a turn.
            self:spawn(part.stop_for_a_while, 1024)
            local without_array = 1024
            local copy = game.get_array(self.script_int_b, 0) or without_array
            self.object_a = copy
            copy = s:with(self.object_a)
            copy:spawn(part.stop_for_a_while, 1024)
            _ = s:end_with()
            without_array = 1024
            local next_copy = game.get_array(self.script_int_b, 1) or without_array
            self.object_a = next_copy
            next_copy = s:with(self.object_a)
            next_copy:spawn(part.stop_for_a_while, 2048)
            _ = s:end_with()
        else
            -- The chosen copy and the one before it at a quarter of a turn, the leader at half a turn.
            local previous_index = i32(self.script_int_c - 1)
            local previous_copy = game.get_array(self.script_int_b, previous_index) or previous_index
            self.object_a = previous_copy
            previous_copy = s:with(self.object_a)
            previous_copy:spawn(part.stop_for_a_while, 1024)
            _ = s:end_with()
            local without_array = 1024
            local chosen_copy = game.get_array(self.script_int_b, self.script_int_c) or without_array
            self.object_a = chosen_copy
            chosen_copy = s:with(self.object_a)
            chosen_copy:spawn(part.stop_for_a_while, 1024)
            _ = s:end_with()
            self:spawn(part.stop_for_a_while, 2048)
        end
        s:wait(330)
    end
end)

-- Turns the vent with the speed in shot_code, all the time.
function part.turn(self, s)
    while true do
        self.rot_x = self.rot_x + self.shot_code
        s:wait(1)
    end
end

-- Slows the vent down, stops it at an angle for two seconds, and lets it speed up in the other direction.
-- s[-4]: the angle to stop at, s[-3]: change of the speed per tick, s[-2]: the speed it shall have afterwards.
function part.stop_for_a_while(self, s)
    s:reserve(4)
    s[-2] = -self.shot_code
    if self.shot_code <= 0 then
        s[-3] = 5
    else
        s[-3] = -5
    end
    while i32(math.abs(self.shot_code)) > 70 do
        self.shot_code = self.shot_code + s[-3]
        s:wait(1)
    end
    -- Slow enough: goes on turning until the angle comes by, then brakes hard.
    while i32(math.abs(i32((self.rot_x & 4095) - s[-4]))) > 75 do
        s:wait(1)
    end
    while i32(math.abs(self.shot_code)) > 4 do
        self.shot_code = sar(self.shot_code, 2)
        s:wait(1)
    end
    self.shot_code = 0
    s:wait(60)
    if s[-2] <= self.shot_code then
        s[-3] = -5
    else
        s[-3] = 5
    end
    while i32(math.abs(s[-3])) < i32(math.abs(i32(self.shot_code - s[-2]))) do
        self.shot_code = self.shot_code + s[-3]
        s:wait(1)
    end
    self.shot_code = s[-2]
end

-- The leader is about to be taken out of the level: removes all the copies, one per tick, then itself.
-- script_short_a counts them.
function part.on_too_far(self, s)
    local _
    self.script_short_a = self.script_short_b
    while true do
        local copies_left = self.script_short_a
        self.script_short_a = self.script_short_a - 1
        if copies_left == 0 then
            break
        end
        local copy = game.get_array(self.script_int_b, self.script_short_a) or copies_left
        self.object_a = copy
        copy = s:with(self.object_a)
        copy:remove_self()
        _ = s:end_with()
        s:wait(1)
    end
    self:remove_self()
end
