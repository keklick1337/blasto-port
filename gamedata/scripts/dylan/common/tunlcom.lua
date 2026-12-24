-- Script tunlcom (COMMON) of the item COMMON in DYLAN.
-- Runs on a group of turning tunnel pieces (ROTUNL, ROTUNLX) and counts the angle for all of them. The switch with the
-- number of the group stops it with 0; without such a switch it always turns.
script("tunlcom", "COMMON", function(self, s)
    -- object_a and object_b are used for numbers: object_a 1 = turns, object_b the angle (4096 = a full turn).
    self.object_a = 1
    -- script_int_b: speed for each tick, from script_int_a, which the pieces set; 6 if it is 0.
    self.script_int_b = self.script_int_a
    if self.script_int_b == 0 then
        self.script_int_b = 6
    end
    while true do
        s:wait(1)
        local group_number = self.number
        local turns = self.object_a
        -- Asked through the first piece, which knows its level. Two values are pushed for it: s[-2] the number,
        -- s[-1] object_a, into which the value of the switch is written.
        local piece = s:with(self.first_member)
        s:push_ref(self, "number", group_number)
        s:push_ref(self, "object_a", turns)
        local _
        _, s[-1] = piece:get_shared_value("SWITCH", s[-2])
        s:pop(2)
        _ = s:end_with()
        if self.object_a ~= 0 then
            self.object_b = self.object_b + self.script_int_b & 4095
        end
    end
end)
