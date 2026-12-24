-- Script CAGESW (OBJ) of the item CAGEGO in PATHS.
-- A hit makes a cage swing more and the babe in it jump. Left over: no script of the game starts it.
-- object_a: the babe, script_short_a: greatest speed of the swinging in "CAGEGO", script_int_c: 0 = the hit does not
-- change the swinging.
script("CAGESW", "OBJ", function(self, s)
    if self.script_int_c ~= 0 and self.script_short_a < 100 then
        self.script_short_a = self.script_short_a + 20
    end
    -- The kind is the letters "NMVE": "BABE" plays animation 2 four times and stays on her place.
    game.send_message(self.object_a, 1163283790, 4, 2)
    self:on_event(at("CAGESW"), event.hit)
end)
