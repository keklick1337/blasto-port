-- Script lookat1 (OBJ) of the item COMMON in PATHS.
-- Moves the head of an enemy, or the eye of EYEBOT: while he idles (script_short_a = 1) it looks to the left and the
-- right in turn, else at the player.
-- Argument s[-2]: how far to the side, 4096 = a full turn. s[-1] is not used.
-- script_short_c: the present side, negative = the other one.
script("lookat1", "OBJ", function(self, s)
    s:reserve(2)
    s:set_script_name("lookat1")
    self.script_short_c = s[-2]
    self:set_sense_flags(32) -- turns the head
    self:on_event(part.on_looks_at_target, event.looks_at_target, 1)
    while true do
        if self.script_short_a ~= 1 then
            self:look_at_player()
        else
            self:look_at_yaw(4095 & self.rot_y + self.script_short_c)
        end
        s:wait(1)
    end
end)

-- The head has got there: now to the other side.
function part.on_looks_at_target(self, s)
    self.script_short_c = -self.script_short_c
end
