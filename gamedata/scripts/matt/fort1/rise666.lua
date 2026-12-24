-- Script RISE666 (OBJ) of the item FORT1 in MATT.
-- The model DWD66 near Evil Blasto's place: when his fight begins (BLAS667 makes the shared value RISE666) it rises by
-- its own height, disappears into the ceiling and is gone.
script("RISE666", "OBJ", function(self, s)
    local found
    found, self.script_short_a = self:get_shared_value("RISE666", 0)
    if found == 0 then
        -- Not yet: this script starts anew at the next change of a shared value.
        self:on_event(at("RISE666"), event.shared_value_changed)
        return
    end
    -- Only what is below half its height above the start is drawn, so it seems to slide into the ceiling.
    self.clip_top_y = self.pos_y - sar(self.height, 1)
    self.clip_bottom_y = self.pos_y + 6666
    -- script_int_b: height at which it stops; y grows downwards.
    self.script_int_b = self.pos_y - self.height
    while self.pos_y > self.script_int_b do
        self.pos_y = self.pos_y - 15
        s:wait(1)
    end
    self.hidden = 1
end)
