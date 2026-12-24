-- Script rockRot (OBJ) of the item SPIRE1 in MATT.
-- Spins one of the rocks of the spire (SPINROK) that Blasto shot at, slower and slower until it stands. A further hit
-- while it turns only adds to its speed. rotcw and rotccw start it.
-- s[-1]: the push, its sign is the direction. script_short_b: the speed, in steps of 5 angle units per tick.
script("rockRot", "OBJ", function(self, s)
    s:reserve(1)
    -- Is it turning already? Then gives the push to the script that runs, as long as the speed stays below 55.
    if self:signal_script("rockRot") ~= 0 then
        if i32(math.abs(i32(s[-1] + self.script_short_b))) < 55 then
            self.script_short_b = self.script_short_b + s[-1]
        end
        return
    end
    self.script_short_b = s[-1]
    s:set_script_name("rockRot")
    self:play_sound("am03", 40)
    while self.script_short_b ~= 0 do
        if self.script_short_b <= 0 then
            self.script_short_b = self.script_short_b + 1
        else
            self.script_short_b = self.script_short_b - 1
        end
        self.rot_y = self.rot_y + 5 * self.script_short_b
        s:wait(1)
    end
end)
