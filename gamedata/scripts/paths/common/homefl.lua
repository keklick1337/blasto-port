-- Script homefl (OBJ) of the item COMMON in PATHS.
-- Notes in script_short_c that there is no floor below any more, every time that happens. No script starts it or
-- reads the note; purpose unknown.
script("homefl", "OBJ", function(self, s)
    self.script_short_c = 1
    self:on_event(at("homefl"), event.left_ground)
end)
