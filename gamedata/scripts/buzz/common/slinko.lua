-- Script SLINKO (OBJ) of the item COMMON in BUZZ.
-- Gives an actor a loop sound and does not give up until it plays: a voice may not be free at first. Used by saucers,
-- hover boards, tanks, eyes, missiles, steam and others.

-- Arguments: s[-3] bank, s[-2] sound, s[-1] number of the loop at this actor. Tries twice a second.
script("SLINKO", "OBJ", function(self, s)
    s:reserve(3)
    s:set_script_name("slinko")
    while self:get_loop_sound(s[-1]) == 0 do
        self:start_loop_sound(s[-3], s[-2], s[-1])
        s:wait(15)
    end
end)
