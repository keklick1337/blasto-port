-- Script ARABDOR (OBJ) of the item DESERT1 in MATT.
-- The door of the sheik in the desert. It sinks into the ground when he is dead (script AKFC sets the shared value
-- ARABDOR 0 then), and Blasto can go on to the whirlwind.
-- script_int_a: that shared value.
script("ARABDOR", "OBJ", function(self, s)
    local found
    found, self.script_int_a = self:get_shared_value("ARABDOR", 0)
    if found == 0 then
        -- Not yet: looks again as soon as any shared value changes.
        self:on_event(at("ARABDOR"), event.shared_value_changed)
        return
    end
    if self.script_int_a ~= 0 then
        self:spawn(part.sink, 60, 75)
    end
end)

-- Lets the door sink. s[-2]: number of ticks, s[-1]: how far in each of them.
function part.sink(self, s)
    s:reserve(2)
    -- Only what is above its lower edge is still drawn, so it vanishes into the ground.
    self.clip_bottom_y = self.pos_y + sar(self.height, 1)
    self.clip_top_y = -10000
    while true do
        local ticks_left = s[-2]
        s[-2] = s[-2] - 1
        if ticks_left == 0 then
            break
        end
        self.pos_y = self.pos_y + s[-1]
        s:wait(1)
    end
end
