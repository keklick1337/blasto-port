-- Script ARAB (OBJ) of the item COMMON in PATHS.
-- An enemy of the desert (DESERT1): like "walker", but he always sidesteps between his shots (see homein).
-- param_a: how he attacks (see DoChase). script_int_a to script_int_d: see setupAI.
script("ARAB", "OBJ", function(self, s)
    s:call(at("setupAI"))
    self.collision_mask = 7 -- walls, floors, other actors
    -- 0x5001B: sees, notices who is near, floor below, turns, runs the animation, keeps to his ground.
    self:replace_sense_flags(327707)
    self.script_int_d = self.script_int_d | 4 -- fixed sidesteps instead of random ones
    self:on_event(at("hit"), event.hit)
    self:on_event(part.on_killed, event.killed)
    self:on_event(at("DoChase"), event.player_near, 1)
    self:on_event(at("DoChase"), event.sees_player, 1)
    self:on_event(at("hear"), event.message_received, 1)
    self:spawn_sibling(at("DoIdle"))
end)

-- He is dead: falls over (2), or bursts (6) when the last hit took far more health than he had.
function part.on_killed(self, s)
    if -100 < self.health then
        self:spawn("death", 2)
    else
        self:spawn("death", 6)
    end
end
