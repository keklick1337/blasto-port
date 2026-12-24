-- Script TELPILR (OBJ) of the item COMMON in DYLAN.
-- A pillar that sinks into the ground when the switches 4, 5, 6 and 7 are all on. The lamps for them are TLTEUP. No
-- level of the disc has one.
script("TELPILR", "OBJ", function(self, s)
    local switch_exists
    -- s[-4] to s[-1]: values of the switches 4 to 7. Every change of a shared value starts the script anew.
    s:reserve(4)
    switch_exists, s[-4] = self:get_shared_value("SWITCH", 4)
    if switch_exists ~= 0 then
        switch_exists, s[-3] = self:get_shared_value("SWITCH", 5)
        if switch_exists ~= 0 then
            switch_exists, s[-2] = self:get_shared_value("SWITCH", 6)
            if switch_exists ~= 0 then
                switch_exists, s[-1] = self:get_shared_value("SWITCH", 7)
                if switch_exists ~= 0 then
                    if s[-4] ~= 0 and s[-3] ~= 0 and s[-2] ~= 0 and s[-1] ~= 0 then
                        self:spawn(part.sink)
                        return
                    end
                end
            end
        end
    end
    self:on_event(at("TELPILR"), event.shared_value_changed)
end)

-- Sinks by 3000 in 5 seconds and is gone for good.
function part.sink(self, s)
    s:wait(100)
    -- Only what is between these two heights is drawn: nothing below the height where it stood.
    self.clip_bottom_y = self.pos_y
    self.clip_top_y = self.pos_y - 10000
    self.script_short_a = 150 -- ticks left
    while true do
        local ticks_left = self.script_short_a
        self.script_short_a = self.script_short_a - 1
        if ticks_left == 0 then
            break
        end
        self.pos_y = self.pos_y + 20
        s:wait(1)
    end
    self:remove_self_with_respawn(-1)
end
