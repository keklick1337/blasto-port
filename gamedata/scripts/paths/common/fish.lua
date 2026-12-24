-- Script FISH (OBJ) of the item COMMON in PATHS.
-- A fish that bites, in the waters of DESRTSWM and CITY3.
-- param_b: ten times the height above the player at which it swims (see swim). script_int_a to script_int_c: see
-- setupAI.
script("FISH", "OBJ", function(self, s)
    self:hold_texture("fish")
    self.creator = self:get_self() -- so setupAI does not let it appear by teleport
    self.script_int_d = self.script_int_d | 2 -- lives in water
    s:call(at("setupAI"))
    self.collision_mask = 7 -- walls, floors, other actors
    -- 0x50093: sees, notices who is near, turns, in and out of water, runs the animation, keeps to the water.
    self:replace_sense_flags(327827)
    if self.param_a == 0 then
        self.param_a = 6
    end
    self.param_a = 15 -- always: DoChase starts "fishin", it bites
    self:on_event(at("hit"), event.hit)
    self:on_event(part.on_killed, event.killed)
    self:on_event(at("DoChase"), event.player_near, 1)
    self:on_event(at("DoChase"), event.sees_player, 1)
    self:on_event(at("hear"), event.message_received, 1)
    self:spawn_sibling(at("DoIdle"))
    self:spawn_sibling(at("swim"))
end)

-- It is dead: bursts into pieces and bubbles (17).
function part.on_killed(self, s)
    self:spawn("death", 17)
end
